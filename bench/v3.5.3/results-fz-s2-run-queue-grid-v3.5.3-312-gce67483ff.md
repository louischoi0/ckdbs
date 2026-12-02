# FZ-S2: the run queue's wait by core and by cause - scenario 5, 1 to 8 cores

Measured 2026-12-02 14:55 to 15:09 (KST) on `wf-fz` at `ce67483ff`
(`v3.5.3-312-gce67483ff`, FZ-S1's review commit), for
`instructions/v3.2.0/workorder-fz-run-queue-wait.md` FZ-S2. Raw samples,
each cell's shape, client output and ASH window: `archive/fz/s2/`; the
tables below are `archive/fz/fzsumm.py`'s output (`archive/fz/s2/summary.md`).

## Stamp

- **Binaries**: `kds_server` and eqbench built `Release` by
  `archive/fz/build.sh` at `ce67483ff`: `kds_server` `27ababc4...`,
  eqbench `4085d53b...` (each cell's `binaries.txt`).
- **Host**: Intel Core Ultra 7 270K Plus (24 CPUs, P and E cores), Linux
  7.3.6. The server is confined to CPUs `0..cores-1`, every thread of it,
  and the harness and the sampler to CPUs 16-23 (FN-R7's placement,
  `placement=apart` in each `shape.txt`; `archive/fz/cell.sh`).
- **Device**: `/dev/mapper/fedora-root`, xfs; data file and log share it,
  one fresh directory a cell under `~/bench-runs/fz/s2/`. Nothing ran under
  `/tmp`.
- **Cell**: eqbench scenario 5 (`--seed 1`, 50 alone operations a kind,
  10 s warm-up, 30 s mix), `buffer_pool_frames = 262144`,
  `ash_interval_ms = 100`. A sample a second of `sys.run_queue_waits`,
  `sys.wait_stats`, `sys.meta` (`load_c*`, `sched_*`) and every server
  thread's `schedstat` (`archive/fz/fzsample.py`). A figure is a delta
  between the first and the last sample inside the mix's window (27 s).
  **One run a cell; the run is the last, so its ASH window is the cell's**
  (`window.json`, `ash`).
- **The locks**: built under `mlock build`, and the grid ran as one hold of
  `mlock measure`, **lock wait 0 s** for both. The hold did not keep the
  host quiet: another session's `cmake --build` (12 jobs) was running at
  05:58:20 UTC, the end of `c4-t8` and the start of `c4-t16` (their
  `host.txt`, read once at each cell's start and end; how much of either
  cell it overlapped is not recorded); host load average 2.3-5.8 across the
  grid.
- **Budget**: 14 min 12 s of grid (05:55:28-06:09:40 UTC) plus the build,
  inside the stage's 25 minutes.

## What was cut

FZ-Q4 (a) asks for 64 cells, two rounds each (cores 4 and 8; terminals 8,
16, 32, 64; warehouses 32 and 8; `group` and `relaxed`). A cell is about
65 s, so that grid does not fit 25 minutes. Run: **10 cells, one round**.
- The terminals sweep at 4 cores, 8 warehouses, `group`.
- 8 and 32 terminals at 8 cores.
- 8 and 32 terminals at 1 core as the floor.
- One `relaxed` cell (`c4-t32-relaxed`).
- One 32-warehouse cell (`c4-t32-w32`).

Not run:
- the second round;
- `relaxed` at any other shape;
- 32 warehouses at any other shape;
- 16 and 64 terminals at 8 cores.

## 1. The cells (FZ-R3)

| cell | cores | terminals | sessions a core, counted (mean) | warehouses | durability | tps | p50 ms | p95 ms | p99 ms | server CPU µs/op | statements/op | harness share | failed |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-t8 | 1 | 8 | 8 (not counted: no `load_c*` at one core) | 8 | group | 1,861 | 2.11 | 14.73 | 21.79 | 218 | 28.7 | 2.0 % | 0 |
| c1-t32 | 1 | 32 | 32 (not counted) | 8 | group | 2,444 | 7.85 | 22.00 | 42.56 | 211 | 29.1 | 2.5 % | 0 |
| c4-t8 | 4 | 8 | 1.9 / 3.0 / 4.2 / 1.9 | 8 | group | 2,209 | 1.11 | 14.67 | 27.82 | 380 | 28.8 | 2.4 % | 0 |
| c4-t16 | 4 | 16 | 5.2 / 4.1 / 3.9 / 5.8 | 8 | group | 2,974 | 1.78 | 16.27 | 27.86 | 342 | 28.0 | 3.1 % | 0 |
| c4-t32 | 4 | 32 | 8.5 / 8.6 / 8.6 / 9.3 | 8 | group | 2,185 | 6.27 | 33.81 | 115.72 | 544 | 30.2 | 2.5 % | 0 |
| c4-t64 | 4 | 64 | 16.5 / 16.8 / 16.1 / 17.6 | 8 | group | 2,792 | 11.32 | 51.65 | 320.70 | 355 | 26.3 | 3.0 % | 0 |
| c4-t32-relaxed | 4 | 32 | 8 / 10 / 10 / 7 | 8 | relaxed | 4,508 | 2.88 | 9.16 | 14.41 | 370 | 30.9 | 4.9 % | 0 |
| c4-t32-w32 | 4 | 32 | 7.0 / 12.1 / 8.0 / 7.9 | 32 | group | 1,368 | 7.73 | 68.81 | 319.43 | 369 | 30.4 | 1.6 % | 0 |
| c8-t8 | 8 | 8 | 0.9-3.0 | 8 | group | 1,434 | 1.31 | 16.50 | 36.58 | 452 | 28.0 | 1.6 % | 0 |
| c8-t32 | 8 | 32 | 3.4-6.3 | 8 | group | 2,174 | 6.10 | 31.28 | 96.75 | 554 | 28.2 | 2.4 % | 0 |

Every cell passed its 5 checks. The sessions a core are the placer's
`load_c<n>_sessions` read at every sample, not terminals divided by cores.

## 2. The queue's wait beside what binds the cell (FZ-R4)

µs an operation, and as a share of the operation's mean latency:

| cell | `sched.run_queue` | `commit.wal_flush` | `app.lock_wait` | submitted µs a statement | yielded: n/s, µs each | resumed: n/s, µs each |
|---|---|---|---|---|---|---|
| c1-t8 | 197 (5 %) | 3,387 (79 %) | 0 (0 %) | 6.9 | 20, 17.9 | 1,860, 7.8 |
| c1-t32 | 1,124 (9 %) | 9,957 (76 %) | 347 (3 %) | 38.6 | 28, 101.0 | 3,055, 47.1 |
| c4-t8 | 18 (0 %) | 2,767 (76 %) | 0 (0 %) | 0.6 | 29, 6.4 | 2,133, 2.3 |
| c4-t16 | 225 (4 %) | 4,035 (75 %) | 72 (1 %) | 8.0 | 39, 23.2 | 3,128, 4.3 |
| c4-t32 | 826 (6 %) | 10,421 (71 %) | 833 (6 %) | 27.2 | 30, 289.3 | 3,160, 11.3 |
| c4-t64 | 1,123 (5 %) | 18,078 (79 %) | 1,862 (8 %) | 42.5 | 41, 119.6 | 5,131, 23.8 |
| c4-t32-relaxed | 2,041 (29 %) | 0 (0 %) | 1,610 (23 %) | 66.0 | 23, 79.6 | 2,592, 1.8 |
| c4-t32-w32 | 779 (3 %) | 20,997 (90 %) | 0 (0 %) | 25.5 | 57, 70.9 | 1,479, 19.5 |
| c8-t8 | 3 (0 %) | 4,803 (86 %) | 0 (0 %) | 0.1 | 21, 2.0 | 1,360, 0.6 |
| c8-t32 | 286 (2 %) | 12,620 (86 %) | 376 (3 %) | 10.1 | 31, 30.3 | 2,856, 7.5 |

**At `group` the commit's sync binds every cell** (71-90 % of the
latency). The queue's wait is 0-9 %. At `relaxed` the queue's wait is
29 % and the largest wait an operation; §4 says why.

`resumed` is measured from the round's start, not from the wake
(`sys-views.md` §6.6b). Its count a second is the `commit.wal_flush` waits
plus the `app.lock_wait` waits a second, those two 1-6 % below it in
every cell
(`c4-t32`: 2,201 + 903 against 3,160; `c4-t64`: 2,440 + 2,622 against
5,131; `c4-t32-relaxed`: 0 + 2,555 against 2,592): a park on a commit's
sync or on a lock is what resumes.

## 3. By core

`archive/fz/s2/summary.md`'s third table has every core of every cell.
Excerpt, a statement's `submitted` wait in µs (sessions, mean):

| cell | core 0 | core 1 | core 2 | core 3 | `poll.foreground` busy, each core |
|---|---|---|---|---|---|
| c4-t16 | 8.6 (5.2) | 9.4 (4.1) | 7.6 (3.9) | 6.5 (5.8) | 24.6-25.6 % |
| c4-t32 | 24.7 (8.5) | 26.6 (8.6) | 30.4 (8.6) | 26.8 (9.3) | 20.6-21.6 % |
| c4-t64 | 40.5 (16.5) | 42.3 (16.8) | 42.2 (16.1) | 45.1 (17.6) | 23.0-23.9 % |
| c4-t32-relaxed | 75.1 (8) | 47.8 (10) | 85.6 (10) | 55.3 (7) | 92.8-93.3 % |
| c4-t32-w32 | 23.8 (7.0) | 32.2 (12.1) | 23.8 (8.0) | 21.2 (7.9) | 12.5-14.4 % |

At 8 cores, 32 terminals: core 0 waits 11.6 µs (6.3 sessions); cores 1-7
wait 7.2-12.5 µs (3.4-5.3 sessions).

**The placer moved sessions in every `group` cell** above one core:
- 12-32 moves out a core over the window at 4 cores;
- 23-30 at 8 cores, 32 terminals;
- at most 1 at 8 cores, 8 terminals.

**It moved none at `relaxed`**: every core was 93 % busy, so no gap
reached its 200,000 ppm margin.

## 4. `relaxed`: polls that wait off the CPU on the log's roll

**In `c4-t32-relaxed`, statement polls fill 93 % of each core's wall time,
but the reactor threads are on CPU only 43-49 % of it.**
- Thread on-CPU: 427-490 ms/s (schedstat, §6).
- OS run delay: 1.1-3.6 ms/s.

So about half of every poll is spent off CPU, inside the poll, and not
waiting for a CPU.

The per-core latch waits close the account. Over the window, summed across
the four cores (`load_c<n>_*`):

| ms/s, summed over the cores | c4-t32 (`group`) | c4-t32-relaxed | c4-t64 (`group`) |
|---|---|---|---|
| `waited_wal_stream_us` | 9.2 | **1,265.6** | 14.2 |
| `wal_roll_blocked_wait_us` | 6.8 | **1,262.7** | 11.9 |
| `waited_wal_sync_gate_us` | 2.8 | 446.1 | 6.9 |
| `waited_frame_table_us` | 75.3 | 255.8 | 100.5 |
| `waited_window_us` | 55.6 | 185.5 | 56.1 |

How the account closes at `relaxed`:
- The latches are `std::mutex` (`include/kds/base/latch.hpp`), so a wait
  sleeps off CPU.
- The stream and sync-gate waits add to about 430 ms/s a core: stream 316
  plus sync gate 112. Slot 0 of the per-core tallies also carries the
  threads that declared no core, the WAL writer among them
  (`src/server/command_dispatcher.cpp:3148-3151`), so core 0's
  share may hold some of the writer's.
- Statement polls: 929 ms/s a core.
- 929 - 430 = 499 ms/s; with the frame-table and window waits too (about
  110 ms/s a core), 389 ms/s. The reactor threads' measured on-CPU time,
  427-490 ms/s, lies between: the account closes to within about 60 ms/s,
  not exactly.

**Nearly all of the stream latch's wait is a segment roll's hold.** A roll
syncs the segment it leaves while holding the latch, after waiting out any
device sync in flight, the writer's included (`wal.md` §6 step 1). At
`relaxed` no commit syncs the segment; only the loss-window sync of
`relaxed_flush_interval_us` does (`wal.md` §6 step 2), so the roll's
`fdatasync` carries everything written since that sync, and every append on
every core waits it out inside its poll.

**This is KG-040** (`docs/inflight/known-gaps.md`): at `relaxed`, a roll's
hold runs hundreds of milliseconds to seconds. In this cell it also
lengthens every statement's service:
- a mean `foreground` poll of 16 µs on the sampled core (929 ms over
  58,113 polls a second), against 3.7 µs on `c4-t32`'s core 0 at `group`
  (214 ms over 57,360);
- so the next session's queue wait at 66 µs a statement.

`app.lock_wait`'s 1,610 µs/op is the same hold reached through a tuple
lock: a row's `U` holder is stuck in its append (`lock tuple U fault_net`
357 µs/op in the client's events).

ASH (§7) shows the cell's sessions queued (`RUNNABLE`) or in
`app.lock_wait`, with `sysio.wal_write` behind them. The task blocked in
the roll is inside its poll, so the phase 3.9 sampler does not see it.
Only the sessions queued behind it show.

This cell does not answer H4 (§5).

## 5. The hypotheses (FZ-R2)

Each verdict names the figure that could have refuted it.

- **H1 - a queue a core: not refuted.**
  - At 4 cores and 8 warehouses, per-core busy stayed at 19-26 % across 8
    to 64 terminals. Over that sweep a statement's `submitted` wait grew
    with the sessions a core:

    | sessions a core | 2.75 | 4.75 | 8.75 | 16.75 |
    |---|---|---|---|---|
    | wait, µs | 0.6 | 8.0 | 27.2 | 42.5 |

  - At 8 cores and 32 terminals (4.4 sessions a core, 15-16 % busy) the wait is
    10.1 µs, beside `c4-t16`'s 8.0.
  - Had the wait not fallen with fewer sessions a core at the same busy
    fraction, H1 would be refuted. It fell.
  - Limits on this verdict:
    - It does not separate H1 from H4. More sessions a core also means more
      commits released together by one sync.
    - One core at 32 sessions (49 % busy) waits 38.6 µs, less than 4 cores
      at 16.75 sessions (42.5 µs). Sessions a core alone does not order
      the cells.
- **H2 - uneven sessions: refuted at 4 cores and 8 warehouses; not refuted
  at 32 warehouses or at 8 cores.**
  - `c4-t16`, `c4-t32` and `c4-t64`: per-core waits within ±20 % of the
    cell's mean (`c4-t16` -19 % to +17 %), session means within 1.9 of
    each other (`c4-t32` 0.8, `c4-t64` 1.5, `c4-t16` 1.9), busy within 1
    point - far inside the placer's 20-point margin. That is H2's refuting
    condition.
  - `c8-t32` does not meet it: waits 7.2-12.5 µs around a mean of 10.1
    (-29 % to +24 %), session means 3.4-6.3, busy 14.9-16.3 %. Nor do its
    waits follow its sessions (core 0, 6.3 sessions, 11.6 µs; core 5, 4.0
    sessions, 12.5 µs; core 3, 3.7 sessions, 7.2 µs).
  - `c4-t32-w32`: core 1 held 12.1 sessions against 7.0-8.0, and waited
    32.2 µs against 21.2-23.8.
    - Its busy, 14.4 % against 12.5-12.9 %, is inside the placer's 20 %
      margin, so nothing moved it.
    - One cell, one round.
- **H3 - core 0: refuted.** At the same session count, core 0 waits no
  longer than the others:
  - `c4-t32`: 24.7 µs, the lowest of four;
  - `c4-t64`: 40.5, the lowest;
  - `c4-t16`: 8.6, inside 6.5-9.4;
  - `c8-t32`: core 0's 11.6 µs is inside 7.2-12.5, and it held the most
    sessions (6.3).

  The sampled `c4-t32` core 0 also spent 169 ms/s of its wall outside
  every poll and outside idle (H5). Its queue was still the shortest.
- **H4 - bursts: not determined.**
  - Its first refuting condition is `relaxed` at the same rate and session
    count. The `relaxed` cell ran at 2.06 times the rate, with 93 % busy
    cores and the roll's hold of §4, so the condition is not met.
  - Its second condition, queued statements clustered after a sync's
    completion, needs a time series of submissions against sync
    completions. No counter of S1 gives one.
  - `resumed` (0.6-47 µs a resume; 2-24 µs at 4 cores and `group`) is one
    bound: a released commit or lock waiter waits that long behind its
    round's earlier polls.
- **H5 - work that is not a statement, or one long poll: refuted on the
  sampled cores of `c4-t64` and `c1-t32`; not refuted on `c4-t32`'s core 0
  or at `relaxed`.**
  - The `sched_*` fields are the sampling session's core's, and the placer
    moves that session too: in `c4-t32` it was on core 3 for the window's
    first 2 samples and core 0 after, in `c4-t32-w32` core 2 then 3, in
    `c8-t32` cores 0, 1, 6. A delta across a move mixes two cores' counters,
    so every figure below is taken over the samples on one core
    (`c4-t32` core 0: 25 s of the window). `c4-t32-w32` and `c8-t32` are
    not in the table.
  - Long polls (`sched_foreground_polls_over_10ms` and `_over_100ms`
    deltas, and `sched_foreground_longest_poll_us` at the window's ends;
    their time is bounded by the count times 10 ms below and the count
    times the longest above):
    - `c4-t32` core 0: 8 over 10 ms, longest 30.5 ms (17.2 ms at the
      window's start): 3.2-9.8 ms/s.
    - `c4-t64` core 3: 3 over 10 ms, longest 50.3 ms (2.4 ms at the
      start): 1.1-5.6 ms/s.
    - `c1-t32`: 1 over 10 ms; the longest, 89.3 ms, was before the window:
      0.4-3.3 ms/s.
    - `c4-t32-relaxed` core 1: 14 over 10 ms, 12 of them over 100 ms; the
      longest rose from 1.10 s to 1.96 s inside the window (cores 2 and 3
      the same; core 0's 2.48 s was before it): at least 114 ms/s.
  - Time charged to nobody: wall minus statement polls, system polls and
    idle.

    | sampled core | charged to nobody, ms/s | long polls, ms/s | the core's queued time, ms/s | share |
    |---|---|---|---|---|
    | `c4-t32` core 0 | 169 | 3.2-9.8 | 406 | 42-44 % |
    | `c4-t64` core 3 | 42 | 1.1-5.6 | 852 | 5-6 % |
    | `c1-t32` | 127 | 0.4-3.3 | 2,748 | 4.6-4.7 % |
    | `c4-t32-relaxed` core 1 | 59 | at least 114 | 1,666 | at least 10.4 % |

    - H5's refuting condition (under a tenth) holds on `c4-t64` core 3 and
      `c1-t32`, and fails on `c4-t32` core 0, which nonetheless had the
      cell's shortest queue (H3). Its loop ran 9,038 iterations a second,
      inside the other sampled cores' 7,147-12,768: nothing in the loop's
      counts marks it out.
    - The sampler reads one core at a time. The other cores' figures are
      not known.
  - At `relaxed`, the reactor is busy with what is not a statement's work:
    polls that wait off CPU on the log's roll (§4). That is H5's mechanism
    with a named cause, KG-040.
- **H6 - outside the engine: FZ-S3.**
  - S2's figure is in §6: the server's OS run delay is 10-71 ms/s summed
    over its `kds_server` threads, against queued time of 0.004-9.2 s/s.
    At 8 terminals it is not negligible beside the queue: `c4-t8` 57
    against 40 ms/s, `c8-t8` 23 against 4 ms/s.
  - The harness on the server's cores is S3's.
- **H7 - two waits under one name: settled by booking them apart. The
  yield's part is under 0.5 % of the event in every cell but `c8-t8`
  (1.05 %, of 3.9 ms/s).**
  - Yields are 20-57 a second.
  - `c4-t32`: 30/s × 289 µs = 8.7 ms/s yielded, against 1,800 ms/s
    submitted (66,000 statements/s × 27.2 µs).
  - `sched.run_queue` is, by its figures, the submission's wait.

## 6. Threads (schedstat over the window)

| cell | `kds_server` threads: on-CPU, OS run delay, ms/s summed | `kds-wal-writer`: on-CPU, run delay |
|---|---|---|
| c1-t8 | x8: 399, 18.8 | 6, 405.2 |
| c1-t32 | x8: 520, 70.7 | 3, 513.4 |
| c4-t8 | x11: 825, 56.9 | 15, 18.0 |
| c4-t16 | x11: 983, 52.6 | 13, 29.8 |
| c4-t32 | x11: 1,266, 37.0 | 9, 20.9 |
| c4-t64 | x11: 916, 42.1 | 6, 16.5 |
| c4-t32-relaxed | x11: 1,803, 10.2 | 1, 0.9 |
| c4-t32-w32 | x11: 532, 48.0 | 4, 9.4 |
| c8-t8 | x15: 626, 22.8 | 8, 4.1 |
| c8-t32 | x15: 1,184, 25.7 | 7, 5.2 |

At one core the WAL writer shares CPU 0 with the reactor and waits
405-513 ms/s for it. That is GC-S2's one-core finding: there the commit's
sync waits for the reactor's CPU.

## 7. ASH, the last run of each cell

From `window.json`'s `ash.groups`. Samples a core in the window,
100 ms interval:

| cell | `commit.wal_flush` | `cpu.on_cpu` | `app.lock_wait` | `sysio.wal_write` |
|---|---|---|---|---|
| c4-t32 | 1,480-1,655 | 438-515 | 116-157 | 13-41 |
| c4-t64 | 3,372-3,636 | 491-547 | 375-410 | 17-43 |
| c4-t32-relaxed | - | 646-1,106 | 313-343 | 60-63 (cores 1, 3) |
| c1-t32 | 6,902 | 1,648 | 253 | 100 |

**The `cpu.on_cpu` column is the run queue, not CPU time.**
- Its rows are state `RUNNABLE`.
- A task waiting in the queue is `kRunnable` with event `cpu.on_cpu`: a
  submitted one by its wait state's defaults
  (`include/kds/sched/wait_state.hpp:199-200`), a yielded one at its poll's
  exit (`src/sched/wait_state.cpp:422-425`).
- The sampler runs in the loop's phase 3.9, before the polls, over the
  ready queues only (`src/sched/scheduler.cpp:471-481`), so it never sees
  a task on CPU; a parked task is sampled because it stays on its queue.

**ASH reads the queue larger than the event does.**
- In `c4-t32`, `RUNNABLE` is 0.31 of the `commit.wal_flush` samples, but
  `sched.run_queue` is 0.08 of `commit.wal_flush`'s time (§2).
- A likely cause: phase 3.9 samples after phase 1 has submitted the
  round's arrivals and before phase 4 polls them, when the queue is
  fullest. This is a reading of the loop's order and is not measured
  apart.
- **The view's figures in §2, not ASH's, measure the queue.**

## 8. What this file does not establish

- Two rounds a cell; the run-to-run spread is not measured.
- Bursts after a sync (H4's second condition).
- Every core's time outside polls: one core at a time is sampled for
  `sched_*`, and the placer may move the sampling session between cores
  (§5, H5).
- The harness's effect on the server's cores (FN-R7's comparison): FZ-S3.
- The statistics' own cost: measured at FZ's close.
