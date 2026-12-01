# Work order FZ - the run queue's wait: what a statement waits behind on its core while other cores idle, counted by cause, and each lever priced (exploratory)

Status: **WRITTEN 2026-12-01, not opened** (`raft-marks-2026-12-01.md` §10),
on the operator's words *"The share of waiting in KDS's internal run queue
is high as well, about 20 %. What is the cause?"* - CLA's answer: the
figures the tree holds point at sessions bound to their cores with no work
moved between them, and name four other candidates, none of them measured
apart - and then *"Write it as an exploratory milestone that deals with the
run queue wait"* (both given in Korean, rendered here). Written by CLA in a
Claude Code session on worktree `fz-run-queue-wait` from `cccb421ad`
(`v3.5.3-188-gcccb421ad`, `origin/dev`), documents only. **Nothing was
built, run or measured.** §1 is read in the tree at `cccb421ad`; every
figure is FN's, quoted with its file. **The operator's 20 % is the
operator's reading of a TPC scenario run in progress**; CLA read no results
file for it. **No item of §4 is marked.**

**Exploratory.** FZ measures and names; it builds no remedy (FZ-R1).

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `cccb421ad`; `[measured]` quoted, with its results file;
`[design]` CLA's, unbuilt; `[assumed]` unverified.

Related:
`bench/v3.5.3/results-fn-s2-floor-cores4-v3.5.3-154-g0868f4032.md` and
`bench/v3.5.3/results-fn-s3-floor-cores8-v3.5.3-154-g0868f4032.md` (the
figures of §0); `bench/v3.5.1/results-core-scaling-v3.5.1-120-g4ca8ec4ea.md`;
FS (`workorder-fs-hot-row-hold.md`, written, not opened), which reads the
run queue as one part of a hot row's hold; FN
(`workorder-fn-scenario-5-above-one-core.md`, paused), whose harness and
measurement conditions (FN-R7) FZ reuses; FQ
(`workorder-fq-templated-transaction.md`), a lever FZ-S4 prices;
`instructions/v3.0.0/workorder-bl-session-balancer-priority-affinity.md`
(the placer); `docs/spec/sched.md` §2, §4, §7;
`docs/spec/wait-events.md`, `sched.run_queue`.

## 0. What FZ is

`[measured]` Scenario 5, KDS at `0868f4032`, waits in µs an operation,
round 1 and round 2 where two were run (FN-S2 and FN-S3's "Every cell"
tables):

| cores | warehouses | terminals | `sched.run_queue` | `cpu.on_cpu` | `commit.wal_flush` | server CPU µs/op |
|---|---|---|---|---|---|---|
| 4 | 8 | 8 | 24 | 236 | 1,156 | 438 |
| 4 | 32 | 8 | 16 | 254 | 934 | 345 |
| 4 | 8 | 32 | 887, 770 | 294, 298 | 3,643, 3,894 | 500 |
| 4 | 32 | 32 | 1,093, 1,079 | 326, 324 | 3,133, 3,281 | 377 |
| 8 | 8 | 8 | 2 | 370 | 1,456 | 454 |
| 8 | 32 | 8 | 2 | 345 | 2,161 | 473 |
| 8 | 8 | 32 | 451, 401 | 637, 602 | 4,941, 8,998 | - |
| 8 | 32 | 32 | 725, 676 | 781, 739 | 5,076, 5,686 | 733 |

- **The wait follows sessions a core, not CPU.** At 8 terminals it is 2 to
  24 µs; at 32 terminals it is 0.4 to 1.1 ms on the same cores.
- **It is paid while CPUs idle.** FN-S2's reading: 345 to 500 µs of server
  CPU an operation at 3,868 to 5,068 a second is 1.6 to 2.0 of the 4 CPUs,
  "so the reactors are queueing work while half the CPUs idle".
- **At 4 cores and 32 terminals it is three times the time the statements
  run**: 1,093 µs queued against 326 µs on a CPU.
- Of the waits and CPU the tables list, it is about 16 to 24 % at 4 cores
  and 32 terminals and 7 to 11 % at 8 cores (CLA's arithmetic over the rows
  above; the tables list each cell's largest events, not all).

`[operator]` The operator reads about 20 % in a TPC scenario run of
2026-12-01, which is the 4-core, 32-terminal cells' size.

**No figure in the tree says what the queued statement waited behind.**
`sched.run_queue`'s two parameters, the scheduling group and the queue
length, are "not filled yet" (`docs/spec/wait-events.md:187-188`), the event
is one row a session with no core in it, and no file reads it by core. FZ is
that reading.

## 1. The tree as read `[source-read]`, at `cccb421ad`

- **What the event books.** A task that `Poll` returned without a park is
  `RUNNABLE` (`src/sched/wait_state.cpp:399`), and the time to its next
  resume is booked as `sched.run_queue` when it is polled
  (`src/sched/wait_state.cpp:351`). A statement's task is submitted with its
  session's wait state, so "its first `sched.run_queue` wait ends before
  `DispatchAsync` runs" (`src/server/tcp_server.cpp:845`). So the event is
  two things under one name: **a statement submitted and not yet polled**,
  and **a statement that yielded at a slice boundary** and waits for its
  next turn.
- **What it does not book.** A task inside a `WaitScope` books nothing at a
  poll (`src/sched/wait_state.cpp:347`): the time between a parked task
  being woken and its resume is inside the event it parked on -
  `commit.wal_flush`, a lock wait - and not in `sched.run_queue`. **The
  queue's wait after a wake is therefore in no row of its own.**
- **The loop** (`docs/spec/sched.md` §2): completions, timers, ready tasks
  up to a loop budget, I/O submission, the idle block. Within one iteration
  a task is polled at most once and "a task submitted by a poll waits for
  the next iteration" (§4). Inside `foreground` every session's statements
  are picked in FIFO order whatever their priority levels (§4).
- **A statement runs on its session's core, and a transaction is one
  core's, whole**; a session's core is decided again only at a transaction's
  head (`CLAUDE.md`, "Cross-core execution"; `include/kds/server/load_placer.hpp`).
- **The placer moves a session only across a wide gap**: the busy fractions
  differ by more than `kMarginPpm = 200'000`, a fifth of a core's time
  (`load_placer.hpp:61`); the session has stayed `kDwellNs`, 500 ms, since
  its last move (`:67`); no session left the core in this 50 ms window; a
  lone session never moves. Both constants are marked `[provisional]`, read
  once at BL-S1.
- **Core 0 is not like the others**: "core 0's reactor runs the log's
  group-commit drain, which waits out every segment roll, and an interactive
  session sharing it waits with it" (`load_placer.hpp:38-40`). The batch
  partition that keeps interactive sessions off it exists only while a
  batch-level session lives on the instance.
- **Reactor time outside task polls is charged to no group and is
  readable**: `sched_wall_us - Σ sched_<group>_polled_us -
  sched_idle_block_us` is the time that was neither a task nor sleep
  (`sched.md` §4), a core at a time, in `SHOW META`.
- **An idle reactor blocks and is woken by a kick** (an eventfd write; a
  kicker wakes only a destination that is blocking); there is no busy-poll
  mode (`sched.md` §7).

## 2. The hypotheses `[design]`, and what would refute each

None is measured apart. Each names the figure that could show it false.

- **H1 - a queue a core, nothing moved between them.** With 32 terminals on
  4 cores about 8 sessions share one FIFO; a statement that arrives behind
  another waits, and an idle core cannot take it. Estimate: at half
  utilisation, four separate queues wait about eleven times as long as one
  queue served by four (basis: M/M/1 against M/M/4; confidence: low - the
  load is closed-loop and the service times are not exponential).
  **Refuted if** the wait a statement does not fall as sessions a core fall
  at the same per-core utilisation.
- **H2 - the sessions are not spread evenly.** A gap under a fifth of a
  core's time moves nobody, and a session that moved stays 500 ms.
  **Refuted if** the wait is the same on every core and the cores' session
  counts and busy fractions stay within the margin of each other.
- **H3 - core 0.** Its reactor runs the log's drain. **Refuted if** core 0's
  sessions wait no longer in the queue than the other cores' at the same
  session count.
- **H4 - arrivals come in bursts.** One sync releases several commits; their
  replies go out together and their sessions' next statements arrive
  together. **Refuted if** the wait at `relaxed`, where no commit waits for
  a sync, equals the wait at `group` at the same rate and session count, or
  if queued statements are not clustered after a sync's completion.
- **H5 - the reactor is busy with what is not a statement, or with one long
  poll.** The drain, completions, a statement that does not yield.
  **Refuted if** the time charged to nobody and the longest polls account
  for under a tenth of the queued time on the cores that queue.
- **H6 - outside the engine.** A reactor thread waiting for its CPU - the
  harness on the server's CPUs, an efficiency core, a low clock - shows as
  the engine's queue. **Refuted if** the reactor threads' operating-system
  run delay is negligible beside the queued time, and the wait does not move
  when the harness is placed on other cores (FN-R7).
- **H7 - the name covers two waits.** Submitted-and-not-yet-polled and
  yielded-and-waiting are one row. **Refuted** only by booking them apart.

## 3. Rules

- **FZ-R1. Exploratory.** FZ changes no scheduling decision, no placement
  constant, no loop phase and no statement path. It may land statistics
  (FZ-Q1, FZ-Q2) and nothing else; a statistics record costs the statement
  no fetch, no latch and no wait (`docs/rules/rules.md` §3a), and its cost
  is measured at the close.
- **FZ-R2. A hypothesis is closed by a figure that could have refuted it.**
  "Consistent with" closes nothing; a hypothesis no cell could refute is
  reported as not determined.
- **FZ-R3. Every cell states its shape**: cores, terminals, sessions a core
  as counted and not as divided, warehouses, the durability class, where
  the harness's threads ran and their load (FN-R7), the statements an
  operation. The wait is reported a statement and an operation, and by
  core. The last run of a repeated cell collects its waits through ASH
  (`bench/README.md`).
- **FZ-R4. Beside the commit.** Every table carries `commit.wal_flush` and
  the lock wait beside the queue's wait, in µs an operation and as shares of
  the operation's latency, so the queue is read against what binds the cell
  (FN-S2: the commit's sync everywhere).
- **FZ-R5. One run where FS and FZ read the same cell.** FS owns the hot
  row's hold, the 19 fault-net waits and the holder's queue time; FZ owns
  the queue's wait of every session, holder or not, and its causes. A cell
  both orders need is run once and cited by the other.
- **FZ-R6. The levers are priced, not built** (FZ-S4). A lever that touches
  "a transaction is one core's, whole", the FIFO inside `foreground`, the
  scheduling groups or a loop phase is named with the rule it would change
  and is a new order on the operator's word.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 4. Items for the operator (FZ-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FZ-Q0 | Is FZ opened, how far, and where against FS and FN? | S0 only at first: the figures the tree already holds and the census; S1 onward once FN's harness above one core is landed or the operator says to run without it. FZ before FS-S3, which reads the same queue for a holder | (b) whole; (c) folded into FS as stages of it | - |
| FZ-Q1 | The event booked by cause and by core (H7). | `sched.run_queue` kept as it is, and two counters beside it a core: the wait from submission to the first poll, and the wait from a yield to the resume; `p2` filled with the queue's length at the enqueue. Statistics only | (b) two wait events in its place, which changes a name every results file cites | - |
| FZ-Q2 | The queue's wait after a wake, which no row holds (§1). | a counter a core: the time from a parked task's wake to its resume, booked beside the event it parked on and never taken out of that event's total | (b) not built: read from ASH samples only | - |
| FZ-Q3 | The poll's length (H5). | S0 says whether an existing counter gives the longest polls; if none does, a small fixed histogram of poll durations a group a core | (b) a perf profile only | - |
| FZ-Q4 | The grid. | scenario 5 at `cores` 4 and 8; terminals 8, 16, 32 and 64; 32 warehouses (no hot row) and 8; `group` and `relaxed`; two rounds a cell. One cell at one core as the floor | (b) the two 32-terminal cells only | - |
| FZ-Q5 | PostgreSQL beside it. | the same cells' backends read by the operating system's run delay (`/proc/<pid>/schedstat`), and KDS's reactor threads by the same file, so "waiting for a CPU" is on one scale for both engines; PostgreSQL has no row for it of its own | (b) KDS only | - |
| FZ-Q6 | The levers of FZ-S4. | priced from S2's and S3's figures, none built (FZ-R6) | (b) one lever chosen by the operator built as a proof of concept in an order of its own | - |

## 4a. Marks

None. No item carries the operator's word. That the order is exploratory is
the operator's ("an exploratory milestone"); that it builds statistics and
no remedy (FZ-R1) is CLA's reading of that word.

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **FZ-S0** | what is already known. §1 re-read at the opening commit with every site that books or ends the event listed; every results file that carries `sched.run_queue` or the reactor's `sched_*` fields re-read, by cell; the statements an operation counted for each kind of the mix; which hypotheses the existing figures already bear on | a table a hypothesis: what bears on it today, and the cell that would refute it |
| **FZ-S1** | the statistics (FZ-Q1 to FZ-Q3), with a cell for each counter and their cost measured | `sys` views and `SHOW META` carry the queue's wait by cause and by core; `wait-events.md` says what each is |
| **FZ-S2** | the grid (FZ-Q4), inside the engine: the wait a statement and an operation by core and by cause; sessions and busy fraction a core over the run and every move the placer made (H1, H2); core 0 against the rest (H3); `group` against `relaxed` and queued statements against sync completions (H4); time charged to nobody and the longest polls (H5) | a results file; H1 to H5 and H7 each refuted, standing, or not determined |
| **FZ-S3** | outside the engine (H6, FZ-Q5): the reactor threads' run delay; the harness on the server's cores against apart (FN-R7); PostgreSQL's backends on the same cells | the same file; H6 closed; both engines' wait for a CPU on one scale |
| **FZ-S4** | the levers, each priced from S2 and S3 and none built: what it would take off the queue's wait in the cells measured, what it costs, and the rule it changes - a lower margin or a shorter dwell in the placer, placement by queue length; core 0 kept free of interactive sessions; a statement of a session with no transaction open taken by an idle core; fewer statements an operation (FQ's templated transactions); a loop that drains arrivals more often; a sync that releases its commits to more than one core's queue at a time | a table a lever; the operator's word on which, if any, becomes an order |
| **FZ-S5** | the close: the suite; the statistics' overhead measured; `wait-events.md` and `sched.md` updated with what was found; a `known-gaps.md` entry for each cause that stands and has no owner | the operator's word on landing |

Each stage that changes a build input lands carrying "overhead not
measured; measured at the milestone's close".

## 6. What FZ does not do

- It builds no work stealing, no statement migration, no change to the
  placer's constants, no priority inside `foreground` and no busy-poll mode
  (FZ-R1, FZ-R6).
- It does not take the hot row's hold or the fault-net waits (FS), the
  commit's sync and what makes a waiting commit miss the next one (FN-S5's
  reading), the log's size (FY) or the segment roll (KG-040; FX-S3).
- It does not re-open "a transaction is one core's, whole" or any scheduler
  invariant of `sched.md` §9; it reports what each costs in the queue.
- It sets no target for the share. The operator's 20 % is what prompted it.

## 7. What must be met first, and what waits for it

**Before FZ**: nothing for S0. For S2 and S3, scenario 5's harness above one
core as FN left it (FN-S0 to FN-S4 are on `dev`; FN is paused), and FN-R7's
placement of the harness.

**FZ before**: FS-S3 and FS-S5, which read the queue as a part of a hot
row's hold and price "a lock holder first on its core's run queue" - FZ-S1's
counters and FZ-S2's by-core figures are what they would read. FQ's close,
which reports what fewer statements an operation take off the queue.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-01

Written on worktree `fz-run-queue-wait` from `cccb421ad`, documents only.
Nothing built, run or measured; no item marked.
