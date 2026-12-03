# FZ-S3: outside the engine - the harness on the server's CPUs, and PostgreSQL's wait for a CPU

Measured 2026-12-02 15:21 to 15:28 (KST) on `wf-fz` at `ed6e4f231`
(`v3.5.3-313-ged6e4f231`, FZ-S2's commit). That commit changed no build
input since `ce67483ff`, so the binaries are FZ-S2's. This is for
`instructions/v3.6.0/workorder-fz-run-queue-wait.md` FZ-S3 (H6, FZ-Q5).
Raw data: `archive/fz/s3/`; tables: `archive/fz/fzsumm.py` over S2's
`apart` cells and these (`archive/fz/s3/summary.md`).

## Stamp

- **Binaries**: FZ-S2's `kds_server` `27ababc4...` and eqbench
  `4085d53b...`, built `Release` at `ce67483ff`.
- **PostgreSQL**: 18.7 (Debian `pgdg13+5`), podman `eq-pg`, at its
  defaults (`tools/eqbench/servers.sh pg-up`, no profile):
  `synchronous_commit = on`, `commit_delay = 0`. Its cgroup is pinned to
  the server's CPUs 0-3.
- **Host**: FZ-S2's - Intel Core Ultra 7 270K Plus, Linux 7.3.6, governor
  `performance`.
  - `apart`: the harness and the sampler on CPUs 16-23.
  - `shared`: on CPUs 0-3 with the server (`archive/fz/cell.sh`).
  - No build or test process was seen at any cell's start (`host.txt`).
    Load average 1.7-5.7.
- **Device**: `/dev/mapper/fedora-root`, xfs, one fresh directory a cell
  under `~/bench-runs/fz/s3/`.
- **Cell**: FZ-S2's - scenario 5, `--seed 1`, 8 warehouses, `group` (KDS),
  10 s warm-up, 30 s mix, a sample a second.
  - KDS: S2's views and every thread's `schedstat`.
  - PostgreSQL: every process of the container's cgroup tree, its
    `/proc/<pid>/schedstat`. A backend is single-threaded.
  - One run a cell, the last, so its ASH window is the cell's
    (`window.json`: `ash` for KDS, `pg_activity` for PostgreSQL).
- **The locks**: two holds of `mlock measure`, **lock wait 0 s** each.
  - The grid: 15:21:43-15:26:15 (KST).
  - The PostgreSQL re-run: 15:26:40-15:28:40 (KST).
- **Budget**: about 7 minutes of cells, no build. Inside the stage's 25
  minutes.

**The first PostgreSQL pair recorded no process**, and was re-run.
- `fzsample.py` read only the container scope's own `cgroup.procs`, which
  podman leaves empty. The processes are in its `container/` child.
- The sampler now walks the cgroup tree.
- The first pair, kept out of the archive, ran at 2,310 and 3,074 tps
  against the re-run's 3,364 and 4,115. Run-to-run spread on PostgreSQL is
  therefore large and not characterised here.

## What was cut

FZ-Q5 (a) asks for PostgreSQL on the same cells as the grid. Run:
- 4 cores at 8 and 32 terminals;
- KDS's `shared` arm at the same two shapes.

Not run:
- 8 cores, 16 and 64 terminals, 32 warehouses, `relaxed`;
- PostgreSQL in the `shared` arm;
- a second round.

## 1. The cells

| cell | engine | placement | tps | p50 ms | p95 ms | p99 ms | mean ms | server CPU µs/op | harness share |
|---|---|---|---|---|---|---|---|---|---|
| c4-t8 (S2) | kds | apart | 2,209 | 1.11 | 14.67 | 27.82 | 3.62 | 380 | 2.4 % |
| c4-t8-shared | kds | shared | 776 | 1.41 | 32.32 | 105.52 | 10.30 | 362 | 1.0 % |
| c4-t32 (S2) | kds | apart | 2,185 | 6.27 | 33.81 | 115.72 | 14.64 | 544 | 2.5 % |
| c4-t32-shared | kds | shared | 1,451 | 11.96 | 53.47 | 201.90 | 22.05 | 360 | 2.1 % |
| pg-c4-t8 | pg | apart | 3,364 | 0.89 | 14.04 | 16.38 | 2.38 | 319 | 6.0 % |
| pg-c4-t32 | pg | apart | 4,115 | 1.91 | 22.77 | 76.64 | 7.78 | 337 | 8.0 % |

Every cell passed its 5 checks, with 0 transactions failed.

## 2. Waiting for a CPU, on one scale (FZ-Q5)

KDS's wait for a CPU has two parts:
- the engine's queue (`sched.run_queue`, a statement queued behind its
  core's other statements);
- the reactor threads' operating-system run delay (`schedstat` field 2,
  summed over the server's threads).

PostgreSQL has no queue of its own: a backend is a process, and its wait
for a CPU is its OS run delay alone, summed over the cgroup's processes.

µs an operation, and as a share of the mean latency:

| cell | engine queue | OS run delay | wait for a CPU, total | on CPU | `commit.wal_flush` (KDS) |
|---|---|---|---|---|---|
| c4-t8 | 18 | 34 | **51 (1.4 %)** | 380 | 2,761 (76 %) |
| c4-t8-shared | 31 | 138 | 169 (1.6 %) | 305 | 9,352 (91 %) |
| c4-t32 | 768 | 27 | **795 (5.4 %)** | 584 | 10,375 (71 %) |
| c4-t32-shared | 206 | 132 | 338 (1.5 %) | 364 | 18,855 (86 %) |
| pg-c4-t8 | - | 92 | **92 (3.9 %)** | 317 | - |
| pg-c4-t32 | - | 1,332 | **1,332 (17 %)** | 346 | - |

Notes:
- The on-CPU and OS run delay columns are summed `schedstat` time over the
  window: every server thread for KDS (the eleven `kds_server` threads and
  the WAL writer), every process of the cgroup for PostgreSQL (the
  terminals' backends, the server's own processes and the sampler's
  `psql`; the processes that are not a terminal's carry 0.6 % and 1.5 % of
  its run delay at 8 and 32 terminals).
- KDS's queue is the client's own `sched.run_queue` event an operation, so
  it differs from S2's view figures (`summary.md`'s 826 and 218 µs at
  `c4-t32` and `c4-t32-shared`) by the client's window.
- The OS run delay a run slice is 1.9 µs at `c4-t8` and 2.8 µs at
  `c4-t32` for KDS, against 3.0 and 40.9 µs for PostgreSQL.

**At 32 terminals PostgreSQL waits longer for a CPU than KDS: 1,332 against
795 µs an operation.**
- 43 single-threaded `postgres` processes, 32 of them the terminals'
  backends, share four CPUs. Their run delay sums to 5.5 s/s; KDS's twelve
  threads sum to 58 ms/s, 37 of it the eleven `kds_server` threads.
- KDS's wait is in its own queue, not the kernel's: eight to nine sessions
  a core queue on one reactor instead of on the CPU's run queue.

PostgreSQL still runs 1.9 times KDS's rate there, and its latency is 53 %
of KDS's.
- KDS's commit sync is 71 % of its latency at `c4-t32`.
- **The queue is not what separates the two engines in these cells.**
- PostgreSQL's ASH-like view (`pg_activity`, 280 instants) is led by
  `LWLock:WALWrite` (4,844), then `Lock:transactionid` (2,702), then
  `Lock:tuple` (443). A CPU wait has no wait event in PostgreSQL, so none
  of it appears there.

## 3. H6 - outside the engine

H6's refuting condition (`workorder-fz-run-queue-wait.md` §2) has two
parts:
1. the reactor threads' OS run delay is negligible beside the queued time;
2. the wait does not move when the harness is placed on the server's
   cores.

- **Part 1: not negligible in any cell, once each delay is weighted by the
  sessions it delays.** A reactor kept off its CPU delays every statement
  queued behind it (FZ-S0's objection). So a ms of a reactor's run delay
  can account for up to one ms of queued time for each other session on
  its core. Both columns are ms/s; the bounds weight the delay by the
  core's mean and maximum sessions less one:

  | cell | OS run delay | queued | unweighted share | upper bound, mean / max sessions |
  |---|---|---|---|---|
  | `c4-t32` | 37 | 1,800 | 2 % | 16 % / 21 % |
  | `c4-t64` (S2) | 42 | 3,140 | 1.3 % | 21 % / 25 % |
  | `c8-t32` (S2) | 26 | 620 | 4 % | 14 % / 29 % |
  | `c4-t16` (S2) | 53 | 670 | 8 % | 30 % / 47 % |
  | `c4-t8` | 57 | 40 | 1.4 times the queue | - |

  At 8 terminals the queue is 0.5 % of the latency, and the OS run delay is
  larger than it.
- **Part 2: the wait moved, and against H6's direction.** With the harness
  on CPUs 0-3:
  - the reactors' OS run delay rose 3.8 times (37 to 142 ms/s at 32
    terminals);
  - a statement's queue wait fell from 27.2 to 7.5 µs;
  - the rate fell 34 %.

  The harness takes the server's CPUs and offers fewer statements, so each
  core's queue is shorter. If the queue were OS CPU wait shown as the
  engine's (H6), more OS run delay would lengthen it, and it shortened.
  But the core's busy fraction fell with the rate, from about 21 % to
  12-14 %, so the figure is confounded. The part's condition, "does not
  move", is not met.
- **Verdict: H6 not determined** (FZ-R2). Its refuting condition is a
  conjunction, and part 2 did not hold; FZ-S0 read it the same way.
- **What the figures do bound.** At 4 cores and 32 or 64 terminals, OS run
  delay accounts for at most 21-25 % of the queued time, even counting
  every session on the core as delayed by it. So at least about three
  quarters of the queue there is the engine's own.
- At 8 and 16 terminals the bound separates nothing. At 8 terminals the
  queue is 18 µs an operation and the `kds_server` threads' OS run delay
  is 26 (34 with the WAL writer).
- **What neither part covers.** A reactor woken from `epoll` waits for its
  CPU before it reads a frame. That wait falls before the statement is
  submitted, so it is in no `sched.run_queue` interval: FZ-S0's finding,
  "the socket wait before the read is booked nowhere". The OS run delay
  above includes it. Its share is not measured.
- The server CPUs' clocks are one reading at the window's start and end,
  and vary in every arm: `c4-t32-shared` 2.1-5.4 GHz at the start, S2's
  `apart` `c4-t32` 0.8-4.8 GHz, `pg-c4-t8` 3.6-4.4 GHz, `pg-c4-t32`
  5.4 GHz. This file does not separate the clock from the placement.

## 4. What this file does not establish

- PostgreSQL's spread: two runs of one shape differed by 34-46 % in rate (the re-run faster).
- PostgreSQL with the harness shared, and at 8 cores.
- The OS run delay of a reactor's wake from `epoll` apart from the rest.
- A per-operation split of PostgreSQL's CPU wait across its statements.
