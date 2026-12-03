# Work order FZ - the run queue's wait: what a statement waits behind on its core while other cores idle, counted by cause, and each lever priced (exploratory)

Status: **CLOSED NARROW 2026-12-02** in workflow mode (§8, FZ-S5): the grid
and PostgreSQL's cells cut to the budget, H4 and H6 not determined, no lever
becoming an order. **Opened 2026-12-02** on worktree `wf-fz` from
`142f66a87` (`v3.5.3-308-g142f66a87`, `origin/dev`), every item of §4 marked
by CLA's proposal under auto gate (§4a). Written 2026-12-01
(`raft-marks-2026-12-01.md` §10),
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
`instructions/v3.4.0/workorder-bl-session-balancer-priority-affinity.md`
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

No item carries the operator's word. That the order is exploratory is
the operator's ("an exploratory milestone"); that it builds statistics and
no remedy (FZ-R1) is CLA's reading of that word.

**Every item below is CLA's proposal, adopted under auto gate (runner run
1796189566298)**, 2026-12-02; each is reversible by the operator's word.

- **FZ-Q0 (a)**, with its condition read as met: FN-S0 to FN-S4 are on
  `dev` (§7), so S1 onward runs with FN's harness as GC left it
  (`bench/v3.5.3/archive/gc/cell.sh`). The whole order runs in this run.
- **FZ-Q1 (a)**: `sched.run_queue` kept; two counters a core beside it.
- **FZ-Q2 (a)**: a counter a core of a parked task's wake-to-resume.
- **FZ-Q3 (a)**: S0 found the longest poll a group a core and the polls
  over 10 and 100 ms, and no histogram (S0's log); so the fixed histogram.
- **FZ-Q4 (a), cut to the budget**: the grid's 64 cells do not fit 25
  minutes a stage (a cell is about 65 s); S2 runs the cut its results file
  names.
- **FZ-Q5 (a), cut to the budget**: PostgreSQL's backends read on the cells
  S3's results file names.
- **FZ-Q6 (a)**: priced, none built.

**The `z` tags of this milestone** (`CLAUDE.md`, Version Management: six
stages, a large milestone; the groups fixed here before the first stage
lands, CLA's): group 1 is FZ-S0 and FZ-S1, tagged at FZ-S1's landing on
`dev`; group 2 is FZ-S2 to FZ-S5, whose tag is the close's.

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

### FZ-S0 - what is already known (2026-12-02)

[verified] On `wf-fz` at `142f66a87` (`v3.5.3-308-g142f66a87`), documents
only: nothing built, run or measured. §1 re-read at this commit; every
figure below is a results file's, or CLA's arithmetic over a results
file's archived samples, named with it.

**Where the event is booked and ended** `[source-read]`, at `142f66a87`:

| what | site |
|---|---|
| a task is `RUNNABLE` from its construction | `include/kds/sched/coro.hpp:317` (`since_ns = WaitNow()`), `include/kds/sched/wait_state.hpp:198` |
| a statement's task is made in the io handler and queued | `src/server/tcp_server.cpp:840-847` (`SubmitStatement`, from `DrainFrames` at `:764`); `BEGIN` and `COMMIT` frames dispatch as statements (`src/server/kwp_session.cpp:1202-1207`) |
| the wait ends and is booked, core and session | `src/sched/wait_state.cpp:346-348` (`WaitOnPollEnter`); a scoped task books nothing there (`:344`) |
| a poll that returns unparked and not done re-enters `RUNNABLE` | `src/sched/wait_state.cpp:395-398` |
| the yields that do that | a walking `SELECT`'s slice boundary (`src/exec/step_vm.cpp:2831`); a walked write's pause (`src/server/command_dispatcher.cpp:958`); a refused statement's re-run (`:1271`); an unpaced build run's slice - an online index build, a declaration build, `PURGE INDEX`, `PURGE DROPPED COLUMNS`, a gather whose interval has passed (`BuildRun`, `:5312`); the checkpoint's four (`src/wal/checkpointer.cpp:610`, `:679`, `:745`, `:824`) |
| a system task's queue wait | booked to the core's totals with no session (`wait_state.cpp:253-261`): **`sys.wait_stats`' rows by core carry the checkpoint's queue time beside the statements'** |
| the loop | phase 1's read submits a statement, and phase 4 polls it in the same iteration (`src/sched/scheduler.cpp:275-277` counts the round at its start, after phase 1); a parked task stays in its queue and is re-polled every round (`:306-308`); the budget is 64 polls an iteration (`include/kds/sched/scheduler.hpp:57`) |

Two findings the order did not name:

- **The wait before the read is booked nowhere.** A statement's clock
  starts when the io handler builds its task, so the time its bytes sit in
  the socket while the reactor polls, drains or sleeps is in no row - the
  client sees it and the server does not. It is the same kind of wait as
  H1's and H4's; FZ-S1 cannot timestamp the kernel's arrival without
  `SO_TIMESTAMP`, which is a socket option and not a statistics record
  (FZ-R1), so it is not counted. FZ-S2 reads it as the client's latency
  less the server's booked time.
- **FZ-Q2 is half there for the commit.** GC-S1's `w5_resume`
  (`sys.commit_wait_spans`) is a parked commit's wake to its resume:
  70 µs a commit at 4 cores and 32 terminals, 20 at 8 terminals
  (`bench/v3.5.3/results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`,
  "The wait by span"). A lock wait's and every other park's wake-to-resume
  is in no row. FZ-Q3's figures exist as maxima: `sched_<group>_longest_poll_us`,
  `sched_<group>_polls_over_10ms` and `_over_100ms`,
  `sched_longest_unpolled_us` (`src/server/command_dispatcher.cpp:3024-3082`);
  no distribution.

**The cells the tree holds, by core** - CLA's arithmetic over GC-S2's
second pass, `bench/v3.5.3/archive/gc/s2b/<cell>/gcsamples.jsonl.gz`, the
deltas of `sys.wait_stats` and `sys.meta`'s `load_c*` fields between the
first and last 1 Hz sample inside each cell's 27 s mix window (from its
`window.json`), and the server threads' `schedstat`. Scenario 5, 8
warehouses, `group`, harness on CPUs 16-23, server on `0..cores-1`, one
run a cell, at `2ea8e01b1` with frame pointers:

| cell | tps | statements/s (`heads` + `inside`) | statements an operation | `sched.run_queue` waits/s | a wait, µs | an operation, µs | server threads' CPU, ms/s (of `cores` x 1,000) | server threads' OS run delay, ms/s | `commit.wal_flush` µs/op | commits a releasing sync (a core's) | `w5_resume` µs a commit |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-t32 | 2,390 | 70,439 (the wait count: one core's `sys.meta` has no `load_c*`) | 29.5 | 70,439 | 38.3 | 1,130 | 511 | 72.2 (+ the writer's 496) | 10,383 | 14.23 | 89 |
| c4-t8 | 2,452 | 69,887 | 28.5 | 69,925 | 0.5 | 13 | 797 | 39.6 | 2,525 | 1.20 | 20 |
| c4-t32 | 2,268 | 70,181 | 30.9 | 70,217 | 22.5 | 696 | 829 | 38.8 | 11,505 | 2.12 | 70 |
| c8-t32 | 2,990 | 84,511 | 28.3 | 84,546 | 12.4 | 352 | 1,686 | 33.8 | 8,156 | 1.64 | 55 |

By core, `sched.run_queue` a wait (µs), with the core's sessions at the
window's first and last sample and the placer's moves out of it in the
window (the placer's `load_c*_busy_ppm` is its last 50 ms window at the
sample's instant, not the window's mean, and is not read here):

| cell | core 0 | core 1 | core 2 | core 3 | cores 4-7 |
|---|---|---|---|---|---|
| c4-t8 | 0.4 (3->3; 19) | 0.4 (3->3; 14) | 0.5 (2->2; 17) | 0.6 (3->3; 23) | - |
| c4-t32 | 16.2 (6->8; 32) | **34.7** (10->12; 39) | 21.3 (9->8; 32) | 15.0 (10->7; 30) | - |
| c8-t32 | 13.8 (4->4; 49) | 12.2 (4->3; 41) | 11.0 (4->2; 41) | 12.6 (5->4; 46) | 15.2, 9.6, 12.7, 12.1 (5->7, 5->8, 4->4, 4->3; 47, 32, 48, 38) |

Statements an operation, from the driver `[source-read]`
(`tools/eqbench/src/scenarios/s5_orderentry.rs:487-622`, `BEGIN` and
`COMMIT` counted): new order 6 + 4 a line (5 to 15 lines) + 2, about 48;
payment 9; order status 5; delivery up to 72; stock level 4; the mix's
weights give 28.7, and the cells read 28.3 to 30.9 (the retries of a conflict add statements; the 1 % rollback takes some away).

**What bears on each hypothesis today** (FZ-R2: a hypothesis is closed only
by a figure that could have refuted it):

| | what bears on it | verdict at S0 | the cell that would refute or close it |
|---|---|---|---|
| H1, a queue a core | c4-t8 against c4-t32: the same rate (2,452 and 2,268 tps), the same statements a second (69,887 and 70,181), the same server CPU (797 and 829 ms/s, a fifth of 4 CPUs), sessions a core 2-3 against 7-12 - and a statement's wait 0.5 against 22.5 µs, 45 times. The refuting figure (the wait not falling as sessions a core fall at the same utilisation) was there to be read and did not appear | **not refuted** by one confounded pair, one run a cell: 32 terminals also bring `app.lock_wait` (454 against 0 µs an operation) and more commits a releasing sync (2.12 against 1.20); S2 re-reads it. That the cause is the separation of the queues, rather than the burst H4 names, is not determined | S2: terminals 8, 16, 32 at `cores` 4 against `cores` 1 and 8 at the same terminals, sessions a core sampled every second |
| H2, uneven sessions | c4-t32: core 1 held 10 to 12 sessions and waited 34.7 µs; the others held 6 to 10 and waited 15.0 to 21.3. The placer moved 30 to 39 sessions out of each core in 27 s. At 8 cores the cores held 2 to 8 and waited 9.6 to 15.2 | **not determined**: two samples of a core's sessions a window is not "the counts over the run" | S2: sessions and busy fraction a core every second, the wait a core a second |
| H3, core 0 | core 0's wait is not the longest in any multi-core cell (16.2 against 15.0 to 34.7; 13.8 against 9.6 to 15.2; 0.4 against 0.4 to 0.6) | **not determined**: the refuting figure needs the session counts matched, and they are not sampled | S2's per-second sessions a core |
| H4, bursts | commits a releasing sync, a core: 1.20 at 8 terminals, 2.12 at 32 (4 cores), 14.23 at one core where the wait is longest (38.3 µs). FN-S3a: an added round trip of 200 µs took `sched.run_queue` from 741 to 68 µs an operation (8 warehouses) and from 1,015 to 107 (32), while the server CPU an operation stayed 353 to 363 µs (`bench/v3.5.3/results-fn-s3a-round-trip-cores4-v3.5.3-174-ga110d5e0c.md`); a fixed delay keeps a burst's shape, so that fall is not H4's figure | **not determined**: no cell at `relaxed` exists, and nothing ties a queued statement to a sync's completion | S2: `group` against `relaxed` at the same rate and sessions a core |
| H5, not a statement | the longest poll and unpolled stretch are maxima since the server's start; no cell's are in a results file with the queue beside them | **not determined** | S1's poll histogram, read in S2 |
| H6, outside the engine | the server threads' OS run delay is 33.8 to 39.6 ms a second in every multi-core cell, the same at 8 terminals (39.6) as at 32 (38.8), while the engine's queue is 33 and 1,579 ms a second there: the OS delay does not follow the engine's wait. At one core the writer's thread waits 496 ms a second for the reactor's CPU (GC-S2's H7). FN-S1a: one session on a core, the harness on the server's CPUs, `sched.run_queue` 3.4 to 9.9 µs an operation against 0.1 to 8.4 apart (`bench/v3.5.3/results-fn-s1a-close-driver-placement-v3.5.3-174-ga110d5e0c.md`) | **not determined**: H6's refuting figure is a conjunction, and its second half fails - FN-S1a's wait moves with the harness's placement; the delay is the sum of every `kds_server` thread's, not a reactor's; and a reactor kept off its CPU delays every statement queued behind it, so its share of the booked wait grows with the queue's depth and a flat delay at 8 and 32 terminals does not refute it carrying part of the 32-terminal wait | S3: the run delay a reactor thread, harness apart against on the server's cores |
| H7, two waits under one name | the count of `sched.run_queue` waits exceeds the statements dispatched by 0.05 % at c4-t8 and c4-t32 (69,925 against 69,887, 70,217 against 70,181 a second) and 0.04 % at c8-t32 (84,546 against 84,511), about 35 waits a second a cell; one core's `sys.meta` counts no statements, so c1-t32 has no comparison: in scenario 5 a statement is queued once, at its submission, and a yield is rare. How much of the time the yields carry is not booked apart | **not determined** by its own refuting figure (booking apart); the count says the second wait is at most a few in ten thousand of the waits | S1's two counters |

So the order stands as written; the S0 reading adds that the wait is
almost wholly a statement's submission-to-poll, that it grows 45 times with
four times the sessions a core at the same rate and CPU, and that the
server threads' OS run delay did not grow with it (which leaves H6 open). S1 builds the counters; S2 reads the grid with sessions
sampled a second.

FZ-S0's review (`critics-developer`): five factual errors found and fixed
in this entry - the `:5312` yield is `BuildRun`'s shared slice loop (a
gather parks, it does not yield); the statements a second were the wait
counts in three cells; one core's `sys.meta` has no `load_c*` fields; the
waits exceed the statements by 0.04 to 0.05 %, not "exactly"; H6's
"refuted" claimed more than its figure (the delay summed over every thread,
FN-S1a's placement moving the wait) and is "not determined". Its
recommendation on H1 was applied (one confounded pair, "not refuted"). None
rejected.

### FZ-S1 - the statistics (2026-12-02)

[implemented] On `wf-fz` at `0b38ddfda` and its review's commit after it:
`sched.run_queue` cut at its cause - `submitted` (a submission to its first
poll) and `yielded` (a yield to its resume), which sum to the event's core
row - and `resumed`, a task parked inside a wait event's scope, from the
start of the scheduler round that resumes it to its resume, booked beside
the event it parked on (FZ-Q1 (a), FZ-Q2 (a)); every poll's length a
distribution a group a core (FZ-Q3 (a)); `sched.run_queue`'s p1 (group) and
p2 (tasks queued ahead, parked ones included) set while the task waits.
`sys.run_queue_waits`, `sys.run_queue_histogram`, `sys.meta`'s
`sched_rq_<part>_count`/`_us`; `wait-events.md`, `sys-views.md` §6.6b,
`sched.md` §4, the manual. Cells: `tests/run_queue_parts_test.cpp` (6) and
`command_dispatcher_test`'s meta cell. Overhead not measured; measured at
the milestone's close (FZ-R1).

**What `resumed` is not.** It is measured from the round's start, not from
the wake: a task woken by an earlier poll of the same round reads the time
before its wake too (a cell pins it), and a task woken while its reactor
ran other polls waits for the next round, which no row holds. It is a
reading of "a woken task waits behind its core's statements", not the
wake-to-resume; the commit's whole is `w5_resume`.

S1's review (`critics-developer`): no defect in the counting paths
(`submitted + yielded` equals the event exactly; a synchronous scope books
no `resumed`; a parked task's p1/p2 survive its re-queue; the
instrumentation-off build holds). Applied: "a lower bound of the
wake-to-resume" was false and is reworded in the header and §6.6b (the
first commit's message repeats it; this entry corrects it); a sized
name array would read a fourth group as a null name - the groups' names
are now one unsized table in `sched/task.hpp` with a size assert, read by
`sys.meta` and the view; the `round_start_ns` comment; four missing cells
(a maintenance task's p1, a yield's re-queue parameters, a parked task's
own parameters kept, a wake by an earlier poll of the round). Rejected:
one array for parts and polls (they are indexed by two enums, and the split
is what names them); one helper for the four log2-bucket row loops of
`sys_views.cpp` (three of them predate FZ; out of FZ-R1's scope).

### FZ-S2 - the grid (2026-12-02)

[measured] On `wf-fz` at `ce67483ff` (`v3.5.3-312-gce67483ff`), 10 cells of
scenario 5, one round each, 14 min 12 s, lock wait 0 s:
`bench/v3.5.3/results-fz-s2-run-queue-grid-v3.5.3-312-gce67483ff.md`,
samples in `bench/v3.5.3/archive/fz/s2/`. FZ-Q4 (a) was cut to that grid;
the results file names what was not run.

**What the cells show.**
- At `group` the commit's sync is 71-90 % of an operation's latency in
  every cell. `sched.run_queue` is 0-9 %.
- At `relaxed` (one cell) the queue is 29 % and lock wait 23 %. Both come
  from KG-040, a segment roll's sync under the stream latch: 1,263 ms/s of
  roll-blocked waits summed over four cores. Statement polls fill 93 % of
  a core's wall time with the thread on CPU 43-49 % of it.
- ASH's `RUNNABLE` rows are the queue, sampled between polls, and they
  read it larger than the event does.

**Verdicts (FZ-R2).**
- H1 not refuted: the wait a statement fell with sessions a core at 19-26 %
  busy, 0.6 µs at 2.75 sessions to 42.5 µs at 16.75. Not separated from H4.
- H2 refuted at 4 cores and 8 warehouses; not refuted at 32 warehouses
  (one cell: core 1 held 12.1 sessions against 7-8 and waited 32 µs
  against 21-24, inside the placer's margin) nor at 8 cores, 32 terminals
  (waits -29 % to +24 % of the mean, not ordered by sessions).
- H3 refuted.
- H4 not determined: `relaxed` ran at twice the rate, and no counter
  clusters submissions against syncs.
- H5, time charged to nobody plus long polls against the core's queued
  time, each taken over samples on one core (the placer moves the
  sampling session too):
  - refuted on `c4-t64`'s core 3 (5-6 %) and `c1-t32` (under 5 %);
  - not refuted on `c4-t32`'s core 0: 169 ms/s charged to nobody against
    406 ms/s queued, on the core with the cell's shortest queue;
  - not refuted at `relaxed`, where KG-040 is the cause: 14 polls over
    10 ms on the sampled core, one of 1.96 s, at least 10.4 % with the
    59 ms/s charged to nobody.
- H6 is FZ-S3's; at 8 terminals the server threads' OS run delay is
  already not negligible beside the queue (`c8-t8`: 23 against 4 ms/s).
- H7 settled by S1's booking: the yield's part is under 0.5 % of the event
  but at `c8-t8` (1.05 %).

S2's review (`critics-developer`), applied in full. It recomputed the
figures from the samples, and the first draft's errors are fixed in the
results file and above:
- **The H5 figures mixed two cores' `sched_*` counters**: the placer moved
  the sampling session in three of ten cells. They are now taken over one
  core's samples, which moved `c4-t32`'s charged-to-nobody time from
  288 ms/s to 169 ms/s and its loop from 92,818 to 9,038 iterations a
  second.
- **"No poll over 10 ms in the window" was false**: 1-14 a sampled core.
  H5's verdict changed with it.
- **H2's refuting set wrongly held `c8-t32`.**
- **`resumed` is commit waits plus lock waits**, not commits alone.
- **The `relaxed` roll syncs what was written since the writer's last
  interval sync**, not the whole segment.
- **`fzsumm.py`'s one-core fallback** counts submissions only.
- Smaller ranges corrected; the full list is in the results file.

Not changed:
- §7's "the queue is fullest at phase 3.9", already marked a reading.
- The session counts' surplus of about 3 a cell over the terminals:
  plausibly the sampler's, the window reader's and the harness's own
  sessions, not confirmed.

Recommendation: pin or flag the sampling session's core in `fzsample.py`
for any later per-core `sched_*` reading. Basis: three of ten cells moved.
Trade-off: a pin the placer respects does not exist; reading every core's
`sched_*` needs a view of them.

### FZ-S3 - outside the engine (2026-12-02)

[measured] On `wf-fz` at `ed6e4f231` (`v3.5.3-313-ged6e4f231`, S2's
binaries), four cells, lock wait 0 s:
`bench/v3.5.3/results-fz-s3-outside-the-engine-v3.5.3-313-ged6e4f231.md`,
samples in `bench/v3.5.3/archive/fz/s3/`.
- KDS at 4 cores, 8 and 32 terminals, with the harness on the server's
  CPUs (`shared`), set against S2's `apart` cells.
- PostgreSQL 18.7 at the same two shapes, `apart`.

FZ-Q5 (a) was cut to those cells. The first PostgreSQL pair recorded no
process: `fzsample.py` read the scope's empty `cgroup.procs`, and now walks
the tree. That pair was re-run, and the two runs of each shape differed by
34-46 % in rate.

**Waiting for a CPU, on one scale.** KDS's engine queue plus its threads'
OS run delay, against PostgreSQL's backends' OS run delay:
- 4 cores, 32 terminals: KDS 795 µs an operation (5.4 % of latency),
  PostgreSQL 1,332 (17 %);
- 4 cores, 8 terminals: KDS 51 (1.4 %), PostgreSQL 92 (3.9 %).

PostgreSQL ran 1.9 times KDS's rate at 32 terminals. KDS's commit sync is
71 % of its latency there, so the queue is not what separates the engines.

**H6: not determined.** Its refuting condition is a conjunction, and the
second part did not hold.
- The harness on the server's CPUs raised OS run delay 3.8 times and
  shortened the queue from 27.2 to 7.5 µs a statement. But it also cut the
  rate 34 % and the busy fraction from about 21 % to 12-14 %, so the
  figure is confounded.
- What the figures bound: a reactor's OS run delay delays every session
  queued behind it, so weight it by the sessions on its core. Weighted
  that way, it is at most 21-25 % of the queued time at 4 cores with 32 and
  64 terminals, so the queue there is at least about three quarters the
  engine's own.
- At 8 and 16 terminals the bound separates nothing. At 8 terminals the
  `kds_server` threads' OS run delay (26 µs/op, 34 with the WAL writer)
  exceeds a queue of 18.
- A reactor's wake from `epoll` is outside every queue interval (S0) and
  is not measured apart.

§5 says S3 "ends in H6 closed". It ends with H6 not determined: no cell
here could meet both parts of the refuting condition. Closing it needs the
`shared` arm at the `apart` arm's rate, by the harness's think time or
fewer terminals, so that only the placement moves.

S3's review (`critics-developer`) recomputed every figure.

Applied:
- **H6's first verdict, "refuted at 16 terminals and above", was
  overclaimed.** Part 2 of its condition failed. Part 1, weighted by the
  sessions a delayed reactor holds up, is 14-47 %, which is not
  negligible. The verdict is restated above and in the results file.
- **Two §2 rows took the server-side queue instead of the client's
  event**, which the file names as its source: 826 changed to 768 and 218
  to 206. KDS's total at 32 terminals is 795 µs/op (5.4 %), not 853.
- **The process and thread counts**: 43 PostgreSQL processes, of them 32
  terminals' backends; KDS's twelve threads sum to 58 ms/s.
- **The clock bullet**: the clock varies in every arm.
- **The lock times** are in KST.

Checked:
- `fzsample.py`'s tree walk counts each pid once (cgroup v2).
- PostgreSQL's non-backend processes carry 0.6-1.5 % of its run delay, so
  counting them, as KDS's WAL writer is counted, does not move the
  comparison.

Left:
- `cell.sh`'s `host.txt` fallback line never prints (the pipe takes
  `cut`'s status). The absence of build lines is still the reading.

### FZ-S4 - the levers, priced (2026-12-02)

[hypothesis] On `wf-fz` at `ebc462fe1`. Every lever below is priced from
S2's and S3's figures, and none is built (FZ-R6). "Ceiling" is what the
lever could take off the queue's wait at most, in the cells measured.

**Two readings set the scale.**
- At `group`, `sched.run_queue` is 0-9 % of an operation's latency, by the
  client's event in every cell: at 4 cores and 32 terminals, 768 µs of
  14,641 (5.2 %).
- The commit's sync is 71-90 %. The operator's 20 %, which prompted FZ
  (§6), is not met at `group` in any cell here. It is exceeded at
  `relaxed` (27 % by the client's event, 29 % by the view), where the
  cause is KG-040.

| # | lever | ceiling in the cells measured | cost | rule it changes |
|---|---|---|---|---|
| L1 | a lower margin or a shorter dwell in the placer | **About 0 at 4 cores and 8 warehouses** (H2 refuted there: the cores' waits and busy are even). At 8 cores, 32 terminals the waits spread -29 % to +24 % at even busy, not ordered by sessions, so a session move does not follow them. At 32 warehouses one cell: core 1's 12.1 sessions brought to the mean, 8.75, take about 73 µs/op off core 1 (8.6 µs × 11,667 statements a second / 1,368 tps, to the other cores' 21.2-23.8 µs), but the 3.35 sessions moved wait longer on the cores that take them. Net, on H1's slope (1.9 µs a statement a session): -15 to +26 µs/op (each core's own statements a session, or the cell's), at most 0.1 % of the latency. Estimate, confidence low: one cell, one round. | More moves, each at a transaction's head; moves were already 12-32 a core over a cell's window at 4 cores. | The placer's constants (`load_placer.hpp` `kMarginPpm`, `kDwellNs`); FZ-R6, an order of its own. |
| L2 | placement by queue length instead of busy fraction | At most L1's at 4 cores and 8 warehouses, where busy and queues are both even. Where busy is even and the queues are not (`c4-t32-w32`, `c8-t32`) it would act where the busy signal does not; at `c8-t32` the spread is not ordered by sessions (one round), and evening queues of equal mean removes no wait unless the wait is convex in the queue. Not determined. | The slot already publishes `queued_foreground` (`sched/core_load.hpp`), but it counts parked tasks, commit waiters among them; the cost is a runnable-only count beside it. | The placer's signal (BL-Q3's busy fraction); FZ-R6. |
| L3 | core 0 kept free of interactive sessions | **Negative.** H3 is refuted: core 0 waits no longer, and at 4 cores and 32 terminals its queue was the shortest. Three cores would carry about 11.7 sessions each instead of 8.75. On H1's slope (27.2 to 42.5 µs from 8.75 to 16.75 sessions) that adds about 5.6 µs a statement, about 170 µs/op, at least: the slope is at even busy, and the three cores' busy would rise by a third. Estimate, confidence low. | Not paid. | Placement by core identity. Today only BL's priority partition does it, while a batch-level session lives (`load_placer.hpp` `IsBatchCore`: core 0 first, for the drain's roll waits, which H3 does not bear out); the lever makes it unconditional. FZ-R6. |
| L4 | a statement of a session with no transaction open, taken by an idle core | **Not determined.** The head takes its transaction with it, so the session's other 28 or so statements queue on the idle core too: the lever's take is the gap between the two cores' queues at that instant, which the 1 Hz samples do not hold. On the cells' means it is about 0 at 4 cores and 8 warehouses (H2 refuted). The head's own wait is about 1/29 of the queue, 27 µs/op at 4 cores and 32 terminals. | A connection move a head taken (`MoveConnection`, a statement's 28-39 µs at its p50 by BL-S1); heads are already re-placed by the placer, pushed by the source core. | An idle core taking a task queued on another is work stealing: `sched.md` §9 invariant 4 ("no work-stealing") and §5's one mechanism (no queue between cores; today the source pushes). "A transaction is one core's, whole" is untouched. FZ-R6. |
| L5 | fewer statements an operation (FQ's templated transactions) | **About 0 on the queue's wait an operation at the same utilisation.** A queue's wait scales with the service time ahead of a task (M/M/1: `W = rho / (1 - rho) * S`): one `CALL` doing 29 statements' work waits about 29 times as long behind another, and waits 29 times less often (M/G/1 gives at most equal: the batch's variance a statement is lower). **The lever moves the utilisation, though**: 28 fewer frames, dispatches and replies an operation lower the CPU an operation (that share is not measured here), and 28 fewer round trips shorten a terminal's cycle and raise the rate it offers. The wait follows `rho / (1 - rho)` either way. Not determined. The round trips' own price is outside this event: FZ-S0 found the wait before the read booked nowhere. | FQ's own (built). | None. FQ closed narrow on 2026-12-01 at one client, with no concurrent callers, so no cell holds it; GB's close's multi-caller cells would. |
| L6 | a loop that drains arrivals more often (io between polls) | The queue is FIFO behind the round's other polls, and draining more often reorders nothing ahead. What it could take is the loop's time outside every poll on a core with a queue. On the sampled cores that time was 3.5-4.9 % of the queued time (three cells' sampled cores), but 42 % on `c4-t32`'s core 0 (S2's H5), the core with that cell's shortest queue. Neither is a ceiling: the time outside polls is not known to fall while a statement waits, and a ms of it delays every statement queued then. Not determined; one core sampled a cell. | More `epoll_wait` calls; FN measured kernel time a statement already. | A loop phase: `sched.md` §2's fixed phases, §9 invariant 3; FZ-R6. |
| L7 | a sync that releases its commits to more than one core's queue at a time | `resumed` is 2-24 µs a resume. At 4 cores and 32 terminals that is 11.3 µs × 3,160 a second / 2,185 tps = about 16 µs/op, 0.1 % of the latency. The arrivals the release sends together (H4's bursts) are not measured. | A commit's tail and its reply run on a core that is not its transaction's. | "A transaction is one core's, whole": a parked commit resumes on its core (`sched.md` §5, "A transaction never crosses"). FZ-R6. |
| L8 | the segment roll's I/O outside the stream latch | Outside FZ (§6; KG-040), owned by DY, reopened 2026-12-02 on the operator's re-mark of DY-Q6 (a). At `relaxed`, one cell, at most the queue's 2,041 µs/op (29 %) and the lock wait's 1,610 (23 %), by the view: about half the latency. At `group` its waits are 7-12 ms/s summed over the cores, about 0. | DY-Q6's (`[quiet-wrong]`, marked (a), accepted): a `relaxed` commit acknowledged before the first sync after a roll is lost at a process kill; `group` and `strict` not affected. | `wal.md` §6 step 1, the latched roll. |

**CLA's reading.**
- At `group`, in these cells, no lever with a measured take is above
  about 0.2 % of the latency (L1 at most 0.1 %, L4's head 0.18 %, L7
  0.1 %); L3's is negative. L2, L4 whole, L5 and L6 are not determined:
  an instant's gap between cores, the utilisation a template leaves, and
  every core's loop time are not measured.
- The lever with the largest measured ceiling is L8, at `relaxed`. It is
  DY's (KG-040), not FZ's.
- **Proposal: no lever becomes an order from FZ.** Three items go to the
  close instead:
  - L6's figure, every core's loop time outside its polls, as a
    `known-gaps.md` entry;
  - L5's, the queue's wait an operation under concurrent callers, cited
    to GB's close;
  - S2's `relaxed` cell cited to DY, beside KG-040.

Marked: CLA's proposal, adopted under auto gate (runner run 1796189566298),
reversible by the operator's word.

S4's review (`critics-developer`), applied in full. The table and the
reading above carry the corrections.

- **L1** counted only what core 1 gains. Netted against the sessions'
  added wait on the cores that take them, it is -15 to +26 µs/op, at most
  0.1 %; "about 0" is now said of 4 cores and 8 warehouses only.
- **L2**: a queue-length word exists already (`sched/core_load.hpp`
  `queued_foreground`, parked waiters included), and even busy does not
  give even queues in two cells. Its ceiling is not determined.
- **L3**: its rule is BL's batch-core partition made unconditional, and
  its 170 µs/op is a lower bound.
- **L4** is work stealing: `sched.md` §9 invariant 4 and §5. Its ceiling
  is the instant gap between queues, which 1 Hz samples do not hold, so it
  is not determined.
- **L5**: the M/M/1 argument holds only at the same utilisation, which the
  lever changes. It is not determined, and its figure goes to GB's
  multi-caller cells; FQ closed narrow.
- **L6**: the 5-40 % was not a ceiling. It is not determined, and its rule
  is `sched.md` §2's phases and §9 invariant 3.
- **L7** would carry a commit across cores: "a transaction is one core's,
  whole".
- **L8** is DY's, reopened 2026-12-02.

Left:
- KG-040's "no order owns the stall" is stale since DY's reopening. FZ's
  close re-cites KG-040 with S2's cell and corrects that line.

### FZ-S5 - the close (2026-12-02)

[verified] On `wf-fz`.

**The suite** ran at `fad71348d`: `scripts/test.sh` (`ctest -LE bs-nightly`,
`-j4`) passed 5,825 of 5,825, 0 failed, 212.6 s, under `mlock build`. Later
commits change no build input.

**The statistics' overhead** was measured by `ck-tester` in `Release`:
base `142f66a87` (`v3.5.3-308-g142f66a87`) against `fad71348d`
(`v3.5.3-316-gfad71348d`), interleaved A B B A A B, scenario 5 at 32
terminals (`bench/v3.5.3/results-fz-close-overhead-v3.5.3-316-gfad71348d.md`).
- One core: +3.5 µs of server CPU an operation (+1.65 %; pairs +1.0 to
  +2.1 %). The arms' ranges do not overlap, so it is above noise. That is
  about 0.12 µs a queue record.
- Four cores: +2.7 µs (+0.78 %), about one standard deviation, so within
  noise.
- Not separated: one build an arm, so code layout is not told from the
  statistics' own cost; no A/A pair.
- Lock waits: build 0 s, measure 790 s (outside the budget, per the rule).

**The cost lands as the statistics' stated price, not as a regression:**
FZ-R1 asks that it be measured, `rules.md` §3a's conditions hold (no
fetch, latch or wait), and no bar was set. CLA's proposal, adopted under
auto gate (runner run 1796189566298).

Recommendation: read the round's start from the clock read
`RunReadyTasks` already takes, in place of `WaitOnRoundBegin`'s own.
- Basis: one of the two clock reads a round is that one.
- Trade-off: the hook takes a timestamp argument, and the loop's clock and
  the wait clock must be the same source.

Not built.

**The docs.**
- `wait-events.md`'s `sched.run_queue` gains FZ's causes and limits.
- `sched.md` §4 gains one sentence on reading `sched_*` one core at a
  time.
- `known-gaps.md`: KG-040 is now owned by DY and cites S2's `relaxed` cell;
  a note under KG-255 says ASH's `RUNNABLE` is the queue; two entries are
  added, KG-501 (the loop's time outside its polls is read on one core)
  and KG-502 (the wait before a frame is read is booked nowhere).

**The close's review** (`critics-developer`) found three things:
- **The new entries collided with FN's KG-478 and KG-479.** Those were
  given out with no register row: §4 of `instructions/v3.5.0/known-gaps-coverage.md` stops at
  KG-477, while KG-478 to KG-500 are in use. The entries are KG-501 and
  KG-502. `fad71348d`'s message names the old numbers, and this entry
  corrects it. The missing rows KG-478 to KG-500 belong to the orders that
  gave the numbers out.
- **Four figures in the doc edits were wrong.** Corrected: 3.5-4.9 %, not
  3.5-6 %; the OS run delay is all server threads'; "even across cores"
  holds at 4 cores and 8 warehouses only; KG-040's `group` figures are
  from two cells.
- **Three figures in the overhead file were wrong.** Corrected: about 29
  records an operation, not 27; the rate spread is 20-30 %; the window's
  commit counts.

Left:
- "The yield's part about 1 % or less" is true; S2 gives the detail.

**Where the order ends.**
- H1 not refuted.
- H2 refuted at 4 cores and 8 warehouses.
- H3 refuted.
- H4 not determined.
- H5 mixed.
- H6 not determined, with OS run delay bounded at 21-25 % of the queue at
  32 and 64 terminals.
- H7 settled.

No lever becomes an order (S4). At `group` the queue is 0-9 % of the
latency, beside the commit's sync at 71-90 %. At `relaxed` it is 29 %,
KG-040's, which is DY's.
