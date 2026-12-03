# Work order EC - a multi-core instance crashed and mounted under a seed: the simulator given cores

Status: **CLOSED NARROW 2026-11-30** (opened the same day under the auto gate, §7's Marks): EC-S0, S1 and S2 built; EC-S3 a determination that built nothing; EC-S4 the close. What is left is in §7's close and `docs/inflight/known-gaps.md`.
Written 2026-11-26 on worktree
`known-gaps-milestone-orders` (branch
`worktree-known-gaps-milestone-orders`) from `8274c951`
(`v3.4.17-148-g8274c951e`) on the operator's word of 2026-11-26
(`instructions/v3.5.0/raft-marks-2026-11-26.md` §3). No stage is started; EC-S0 waits for the
operator's word and for the marks on §4's items. A `[source-read]` claim
with a `path:line` was read at `8274c951`; a claim taken from
`known-gaps.md` carries that entry's own verification commit and is not
re-verified here.

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in DT's order.

Related: `sim/`, `scripts/sim.sh`, `scripts/bs/`; `docs/spec/sched.md`;
`docs/spec/crosscore.md`; `docs/spec/wal.md` §11;
`docs/inflight/known-gaps.md`, "Testing", "Power cuts (BS-S4)", "Wait
events and ASH (CJ)"; `instructions/v3.4.0/workorder-bs-test-hardening.md`
(BS, closed narrow 2026-11-23);
`instructions/v3.0.0/workorder-av-two-core-rig.md` (AV, closed on
paper).

## 0. What EC is

`[source-read]` The simulator is one `CommandDispatcher` and one
`Session` on crashable in-memory devices (`sim/instance.hpp:11`,
`:123`). The engine it tests runs every statement on its session's core,
checkpoints each core in turn, and shares one pool, one log, one lock
table and one registry between them. **No cell crashes a multi-core
instance and mounts it** (KG-014): "it needs a multi-core
crash harness that does not exist."

`[design]` EC builds that harness: N cores of one instance, driven on
one thread by a seeded schedule, crashed at a seed-chosen point, mounted
- at the same `cores` or another - and reconciled against the oracle.
It changes no engine behaviour.

## 1. The tree as read

`[source-read]` from `docs/inflight/known-gaps.md` at `8274c951`:

- **The rotated checkpoint gate is pinned in pieces and by no cell end
  to end** (`:152`): the simulator is one core, the two-core rig's gate
  is not rotated, and `SetRotation` is reached only by a running server.
  DH's "a crash between every pair of runs with a live transaction on
  each core" was not built.
- **`sim/` drives no core runtime** (`:2539`), so CJ's I2 is checked
  over unit cells.
- **The sim's constraint stream cannot kill a mutant that ignores held
  assertion contributions** (`:188`): it writes from one session in
  autocommit, so two admissions are never in flight at once.
- **A split page created after the split's first write is guarded by
  one unit cell, not the sim** (`:202`).
- **No cell drives a stale writeback against a re-faulted frame**
  (`:793`).
- **The simulated cuts are narrower than a disk's** (`:3436`): the log
  is cut as a suffix, never scattered; one pending image a page.
- **Cells that failed once or more under `-j8` load and did not
  reproduce** (`:174`-`:283`, `:2282`): a group-commit kick, a reclaim
  while serving, a spin-turn counter, an increment race, an id sequence,
  an expeditor's start, a release kick, a `strict` park. Each is a
  multi-core cell timed by a wall clock.
- **The sim's restore with `skip_recovery` runs no advisory discard**
  (`:2169`); **the sim harness has no Transition op, and generates one
  hidden-Keystone relation in autocommit** (`:1758`, `:1764`).

`[source-read]` in the code at `8274c951`: `SimInstance`
(`sim/instance.hpp:123`) holds one dispatcher (`:328`); the run's
configuration is `SimConfig` (`sim/loop.hpp:129`).

## 2. The mechanism `[design]`

1. **Cores without threads.** A simulated instance owns N per-core
   dispatchers over the instance's shared structures, as a server does.
   One OS thread runs them: a seeded scheduler picks which core's next
   task step runs, at the boundaries the engine already has - a task's
   yield, a park, a wake, a statement's end. Between two boundaries a
   core runs alone, which is the engine's own rule for a reactor.
2. **A virtual clock.** Every deadline, tick and cadence the harness
   drives - the fault net, the checkpoint interval, core 0's tick - is
   read from a clock the schedule advances. No cell waits on a wall
   clock, so a loaded host changes no outcome.
3. **Crash points.** The seed chooses an op and a boundary; the devices
   are cut as today (BS-S4's torn and reordered writes). The mount runs
   at a seed-chosen `cores`, since nothing on disk names a core.
4. **The oracle.** The reconciliation is the one-core oracle's, plus
   the list-append history checker over the interleaved sessions'
   commits.
5. **What it reaches that nothing does**: a crash between two cores'
   checkpoint runs with a transaction open on each; two admissions into
   one assertion group; a writer on one core against a DDL on another; a
   stale writeback against a re-faulted frame.

## 3. Rules

- **EC-R1. A seed is a run**: the same seed, binary and configuration
  give the same schedule, the same crash and the same verdict, on any
  host at any load.
- **EC-R2. The harness drives the engine's own code**: the dispatcher,
  the transaction manager, the lock table, the pool, the log and the
  checkpoint gate are the server's, not doubles. Where a seam is needed
  to drive one from a schedule, it is a seam in how a core is turned,
  never in what the engine decides.
- **EC-R3. A release server executes no instruction EC adds.** A seam
  that cannot be made free is compiled out of release, and the close
  measures a point statement to show it.
- **EC-R4. Every mutant the harness is built to kill is in
  `scripts/bs/mutants.sh` and dies**: `holds-ignored` first (`:188`), a
  checkpoint begin that omits a core's open transaction, a fold that
  moves past an unrun core.
- **EC-R5. The harness's own cost is bounded**: its corpus is planned
  inside the standing 20 minutes a stage, and what does not fit is cut
  and named.
- **EC-R6. What the schedule cannot produce is stated**: an interleaving
  inside one boundary - two threads in one latch's critical section - is
  `tsan`'s and the rigs', not EC's.
- The standing rules, as DT's order lists them.

## 4. Items for the operator (EC-Q), CLA's proposals

| | item | options | CLA proposes |
|---|---|---|---|
| EC-Q0 | Is EC opened, and with what scope? | (a) §2 whole; (b) two cores only; (c) the virtual clock for the existing rigs only | (a), S1 at two cores and S2 at N |
| EC-Q1 | Does EC-S0 gate? | (a) S0 is the census of what a core's turn reads outside its dispatcher - threads, clocks, descriptors, thread-locals; if a core cannot be turned from a schedule without changing what it decides, EC stops and reports the seam. (b) built regardless | (a) |
| EC-Q2 | The push gate | (a) outside it, under the `bs-nightly` label, run by `scripts/bs/nightly.sh`, with a short smoke corpus inside `scripts/sim.sh`; (b) all inside the gate | (a) |
| EC-Q3 | Threads that are real in a server (the WAL writer, the data-sync thread, the page reader) | (a) each run as a scheduled task of the harness, its completion a boundary; (b) left real, with EC-R1 weakened to "same verdict" | (a) |
| EC-Q4 | The flaky wall-clock cells | (a) each re-expressed on the harness where S0 shows it can be, the original kept until its replacement kills the same mutant; (b) outside EC | (a) |
| EC-Q5 | The scattered log cut and a second pending image a page (`:3436`) | (a) a last stage; (b) outside EC | (a) |
| EC-Q6 | The sim's missing ops (Transition, more than one heap, explicit transactions on heaps) | (a) outside EC; (b) inside | (a) |

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **EC-S0** | The census of a core's turn and of every real thread; the boundaries listed from `sched.md` and the code; a spike that turns two dispatchers from one loop on the work branch | the census in §7; EC-Q1 read |
| **EC-S1** | Two cores, the virtual clock, the seeded schedule, crash and mount; the oracle over two sessions | EC-R1 shown over 1,000 seeds run twice; `holds-ignored` dies |
| **EC-S2** | N cores, the rotated gate, a mount at another `cores` | `:152`'s cell: a crash between every pair of runs with a live transaction on each core; the two checkpoint mutants die |
| **EC-S3** | The cells EC-Q4 marks; the cuts EC-Q5 marks | each replacement kills its original's mutant |
| **EC-S4** | The close: EC-R3 measured, the corpus's runtime, `sim/`'s README, `known-gaps.md` | the operator's word on landing |

## 6. What EC does not do

- No engine behaviour, format or setting changes.
- No replacement for `tsan`, the two-core rigs or the unit cells.
- No distributed or multi-instance simulation: one instance.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-11-26

On `known-gaps-milestone-orders` from `8274c951`, on the operator's word.
No stage is opened and no code is written. **Not reviewed**: the
`critics-developer` review was started and stopped before it reported,
so no line reference or reading in this order has a second reader behind
it.

### Marks - EC-Q0 to EC-Q6 (CLA's proposal, adopted under auto gate (runner run 1796026475540; re-confirmed under runs 1796027357266 and 1796027488770))

The operator's standing auto gate was on for this run, so the order's
proposed option stands for each item, recorded as made without the
operator's word and reversible by saying so. The order is opened under it.

| item | adopted |
|---|---|
| EC-Q0 | (a): §2 whole, S1 at two cores and S2 at N |
| EC-Q1 | (a): S0 gates; its census is below and it does not stop EC (the spike turned two cores from one thread without changing what either decides) |
| EC-Q2 | (a): outside the push gate under `bs-nightly`, run by `scripts/bs/nightly.sh`, with a short smoke corpus inside `scripts/sim.sh` |
| EC-Q3 | (a): each real thread run as a scheduled task of the harness, its completion a boundary - see the census's "Threads" |
| EC-Q4 | (a): each flaky cell re-expressed where S0 shows it can be, the original kept until its replacement kills the same mutant |
| EC-Q5 | (a): a last stage |
| EC-Q6 | (a): outside EC |

### EC-S0 - the census of a core's turn (2026-11-30, `wf-ec` at `d1e735717` plus the S0 diff)

`[source-read]` unless tagged. A "turn" is one `Scheduler::RunOnce()` of one
core (`src/sched/scheduler.cpp`); the boundaries EC drives are the turn's
edges, and everything below is what a turn reads that a schedule must own.

**Per-thread words (the one thread that turns every core must re-point
them at each turn).** Each is set by `CoreRuntime::Run` on a server's
reactor thread (`src/server/core_runtime.cpp`, `Run`):

| word | where | what it holds | at a turn's edge |
|---|---|---|---|
| `g_current_core` | `include/kds/base/current_core.hpp:30` | the core the thread is, written into page-latch words and read by the pool | `RunOnce` re-declares it each iteration (its header says so); `Turn()` declares it under a guard and restores the caller's, so a driver's own synchronous `Dispatch` between turns runs as the core the driver declared |
| `t_ctx` (`shared`, `current`, `strict_scopes`, `clock`, `cpu_since`) | `src/sched/wait_state.cpp:17` | the bound core's wait totals; the task being polled (null between polls) | `shared` is re-bound by `Turn()` (`BindWaitContext`); `current` is null between polls; `strict_scopes` is one value for the thread, set by `BeginTurns` |
| `g_audit`, `g_live_spans`, `g_guard_tripped` | `src/sched/coro.cpp:33`, `src/exec/step_vm.cpp:54` | the suspend audit and the count of live page spans | one install serves every core on the thread; the audit's own rule makes the counts zero at every suspension, so a turn's edge sees zero |
| `t_pins_here`, `t_fill`, `t_pool_refused`, `held` | `src/storage/device_page_store.cpp:913-920`, `:3286` | this thread's page pins and fill mode | zero at a turn's edge by the same audit (a page pin held across a suspension aborts a debug build) |
| `held_latches` | `include/kds/base/latch.hpp:150` | latches this thread holds (debug order check) | empty at a turn's edge: no latch is held across a suspension (`sched.md` §3) |
| `g_miss_refusal_*`, `g_structural_refusal`, `g_statistics_record`, `g_checkpoint_sink`, `t_notes` (`stamp_audit`) | `include/kds/storage/miss_refusal.hpp:42-45`, `insert_placement.hpp:60`, `base/statistics_scope.hpp:36`, `sched/checkpoint_census.hpp:132`, `src/wal/stamp_audit.cpp:27` | per-statement flags and sinks, armed and cleared inside one statement's turn or one checkpoint phase | not read across a boundary except `g_parked_read_page` (a park at a page read, armed only where a page reader exists) and the checkpoint sink (installed around a run's phases); the sim gives the dispatcher no page reader unless `read_off_reactor`, and EC-S1 installs the sink per run as the sim's `RunCheckpoint` does |

**Clocks.** The scheduler, the transaction manager, the WAL and the
checkpointer take an injected `sched::Clock` (`CoreRuntime::Open(..., clock,
...)`), so a `ManualClock` is the virtual clock (EC-S1 hands it in). What
reads a wall clock outside it, and what it decides:

- `std::chrono::steady_clock` in `src/wal/stream.cpp:25,136,185,276` and
  `src/wal/file_log_device.cpp` (latency statistics around I/O),
  `include/kds/base/latch.hpp:81-129` (contention statistics),
  `src/stats/plan_stats.cpp:33` - statistics only, no decision. Not
  reproducible numbers, reproducible verdicts.
- `src/wal/checkpointer.cpp:1072`, `src/exec/functions.cpp:108` (`NOW()`),
  `src/base/log.cpp:44`, `src/server/main.cpp:82` - `system_clock`: a
  checkpoint record's wall stamp and `NOW()`. A `NOW()` result depends on
  it: the harness's workload does not generate `NOW()` (the oracle's op set
  has none), so it decides no seed's verdict.
- `src/storage/device_page_store.cpp:2676` (`kChunkHandover`, a bounded
  spin for a handover that only another thread can make) - a no-op on the
  one thread, where nothing waits on a latch (a latch is never held across
  a boundary).
- `sched::WaitNow()` with no `SetWaitClock`: wait statistics only.

**Spins and sleeps that need another thread.** `PageLatch::Acquire`
(`storage/page_latch.hpp:155`), `WalStream::WaitOutFlushInFlight`
(`wal/stream.cpp:579`), `DevicePageStore`'s writing-frame wait
(`device_page_store.cpp:2087-2089`) and `PageWriteFence::Arm`
(`storage/page_write_fence.cpp:39`) spin until another thread finishes. On
one thread none is entered while a peer holds what it waits for, because a
latch, a pin and a flush are inside one boundary (EC-R6) - with one
exception the harness must own: `Checkpointer::Abandon`
(`wal/checkpointer.cpp:1028`) and `DevicePageStore`'s staged-claim wait
sleep until the **data-sync thread's writer** finishes a staged batch. A
harness with no such thread must not stage (below).

**Threads that are real in a server, and what each does to a turn.**

| thread | source | reads/writes what a core reads | harness treatment (EC-Q3 (a)) |
|---|---|---|---|
| WAL writer | `src/wal/writer.cpp:11`, `WalManager::StartWriter` | syncs the log and kicks the parked committer's core | not started; `DrainForIdlePolicy` in the core's post-task hook syncs inline - the one-core path (`wal.md` §6) - so a sync is a boundary inside a turn. Where a multi-core wake path is the subject, the harness drives the writer's step as its own scheduled task and its kick goes through `SimWakerTable` |
| data-sync thread and its writer | `src/storage/data_syncer.cpp:11-12` (`Expeditor` only) | the checkpoint's data-file sync and staged `pwrite`s | none; the checkpoint runs as the sim's `RunCheckpoint`/`RunLiveCheckpoint` do, on the driving thread, with no staged batch |
| page reader's four | `src/storage/page_reader.cpp` | answers a read a statement parked on | none by default (the sim gives none, `read_off_reactor` re-runs the refusal inline); where wanted, a scheduled task |
| log segment preparer | `src/wal/file_log_device.cpp:344` | pre-creates the next segment | absent on `MemoryLogDevice`, which the harness uses |
| WAL archiver, backup copier | `src/server/wal_archive.cpp:107`, `src/server/backup.cpp:166` | archive/backup only | out of scope (the sim drives backup on the driving thread already) |

**Descriptors.** A core's `Scheduler` owns an epoll fd and a `Waker` fd
(`sched/epoll_io_backend.hpp`). With `scheduler.max_idle_block_ms = 0` a
turn never blocks in `PollReady`; the fds exist and are never waited on.
The harness adds no socket: a statement enters as a task
(`DispatchAsync`), as `ddl_fence_rig_test.cpp`'s do.

**Boundaries (from `sched.md` §3, §5, §7 and the code).** A turn's edges
are: a task's yield (a walk's slice, a DDL build's slice, `AwaitWalkPause`),
a park under a `WaitScope` (a lock wait, a durability wait, an `io.page_read`
park, a paced gather's `resume_when`), a wake (the lock table's slot flip
and kick, the WAL writer's kick, a visibility-marker lift, `Kick`), and the
statement's end. Every one is a suspension the engine's own audit proves
holds no latch, no pin and no no-refuse window.

**What was built for the spike (`[measured]`, `wf-ec` at the S0 diff,
`build/` Debug).** A seam in how a core is turned and nothing in what it
decides (EC-R2): `CoreRuntime::Run` split into `BeginTurns()` (the cadence
registrations, the suspend audit, the wait binding - moved verbatim),
`Turn()` (declares the core under a guard, binds its wait context, one `RunOnce`) and
`EndTurns()` (the tail); `Run` is the three in order, so a server's path is
the same instructions with two calls between them. The cell
`EcTurnSpikeTest.OneThreadTurnsTwoCoresThroughAParkAndACrossCoreWake`
(`tests/ec_turn_spike_test.cpp`) opens `TwoCoreRig` without starting it
(`max_idle_block_ms = 0`), `BeginTurns` on both, and turns `core(0)` then
`core(1)` from the test's thread: an `INSERT` on core 1 parks on the
relation `X` a `CREATE INDEX` holds on core 0 (`WaiterCount == 1`), stays
parked across 200 further turn pairs, and runs to `INSERTED` after core 0's
`COMMIT`, the wake crossing through the lock table. It passed on its first
build.

**EC-Q1 read: EC proceeds.** A core is turned from a schedule without a
change to what it decides. What the spike did not use and EC-S1 must: a
`ManualClock` in place of `SystemClock` (`TwoCoreRig` builds with
`SystemClock`; the harness builds its own instance from `SimInstance`'s
devices), `MemoryLogDevice` in place of `FileLogDevice`, the writer's step
as a scheduled task, and the crash/mount path across N dispatchers. **EC-R3
for the seam**: `Run()` gained one call frame to `BeginTurns`/`EndTurns`;
the loop and the per-iteration path are untouched, and `Turn()` is reached
by no server path. Not measured at S0 (the close measures it, EC-S4).

### Marks - EC-Q7, raised by EC-S1 (CLA's proposal, adopted under auto gate (runner run 1796027488770))

| item | options | adopted |
|---|---|---|
| EC-Q7 | **`holds-ignored` cannot die on this harness**, so EC-R4's "`holds-ignored` first" and EC-S1's "`holds-ignored` dies" cannot be met as written. `[source-read]` an `INSERT`'s admission (`command_dispatcher.cpp:9346`, `AdmitInsert`) and its reservation (`:9711`, `ReserveInsert`) are in one plain function with no suspension between them, and the hold is that function's local: it exists only inside one boundary, and two holds overlap only when two threads are inside it - EC-R6's case. `[measured]` the mutant survived 300 of 300 seeds twice. Options: (a) EC-S1's mutant bar is the two CL mutants the harness does reach - `pending-unlisted` and `loser-not-given-back` (`scripts/bs/mutants.sh`) - and `holds-ignored` stays the two `AssertionRaceTest` cells' and `tsan`'s, stated in `known-gaps.md` at the close; (b) a yield seam inside the `INSERT` between admission and reservation, which changes what the engine does and is outside EC-R2 | (a) |

### EC-S1 - two cores, the virtual clock, the seeded schedule, crash and mount (2026-11-30)

On `wf-ec` over `15ae22d65`. **Built**:

- **The WAL writer with no thread** (EC-Q3 (a)): `WalWriter::Threading::kManual`
  (`wal/writer.hpp`). The thread's loop body is `Pass(wait)`; the thread
  calls `Pass(true)` in a loop, a driver calls `StepManual()` for one pass,
  and a manual writer's `EnsureDurable` makes its own passes instead of
  waiting. `WalManager::StartWriter(threading)` defaults to the thread.
- **`CoreRuntime::Config::assertion_snapshot_source`**: a core-0
  `CoreRuntime`'s checkpoints name the instance's assertions, as
  `Expeditor`'s do; null by default (every server's peer).
- **`sim/mc_instance.*`** - `McInstance`: N `CoreRuntime`s over one store,
  stream, lock table, visibility, assertion registry, wake registry and
  checkpoint gate, on `MemoryPageDevice`, `MemoryLogDevice` and a
  `ManualClock`, one thread, no thread started by anything. The mount is
  `Expeditor::Open`'s order: recovery, the advisory discard, the registry's
  resume, each core's completion checkpoint. A crash takes the devices'
  power first, tears the stack down, and cuts the devices last, so nothing
  a dying frame does reaches the image. **Left out, as on the two-core rig**:
  core 0's tick (reclaim and its mount-time collection, slot release,
  unasked purge, plan capture, the transaction-id lead).
- **`sim/mc_loop.*`, `ckdbs-sim-mc`** - a seed's run. Actors the schedule
  picks among, a step: a core's turn, the writer's pass, **a client sending
  its next statement** (without it a transaction ran whole inside one turn
  of its core: the first corpus crashed 0 of 6 seeds mid-transaction). The
  clock moves a seeded amount a step. Workload: 4 sessions over the cores,
  explicit transactions of list appends, reads, locked read-modify-writes
  over `kv` and inserts into `acct` under `SUM(amt) <= 100` a group, 20 ms
  cadence checkpoints. The cut is one of three: both devices to their last
  sync; the log cut inside its unsynced run; that and a seed-chosen subset
  of unsynced page writes kept (none torn - EC-Q5's are EC-S3's). Verdict:
  `tests/bs/history.hpp` over both phases' transactions, `acct` rows by
  outcome, an in-flight `COMMIT` all there or all gone across both tables,
  no group over its bound, and the registry against the table (each group
  takes exactly the room left and not one unit more).
- **Cells and hooks** (EC-Q2 (a)): `tests/sim_mc_test.cpp` (3 cells, in the
  suite); `scripts/sim.sh` runs 20 seeds twice; `scripts/bs/nightly.sh`'s
  `mc-sim` step runs 1,000 twice; `scripts/bs/mutants.sh` runs 300 seeds a
  round beside the one-core sim.

**Measured** (Debug `build/`, `ckdbs-sim-mc --seed 1 --seeds 1000`, two
separate processes, their outputs compared with `cmp`): **identical**, 0
failed of 1,000, 106 s a pass; 586 seeds crashed mid-run, 568 with a
transaction open, **457 with one open on every core**, 395 after at least
one cadence checkpoint had published. In one process, `--twice` over 150
seeds: 0 disagreements. **Mutants** (applied by hand to the Debug tree, 300
seeds each, the tree restored and rebuilt after): `holds-ignored` survived
300 of 300 (EC-Q7); `pending-unlisted` died in 2 seeds (58, 150);
`loser-not-given-back` died in 49. Each death is "group g at s refused the
room it has" - the registry holding a crash loser's reservation the table
does not. `scripts/bs/mutants.sh` itself (the `noassert` tree) was not run.
**Not measured**: that a kept log tail reaches the mount's recovery for the
two cut kinds that keep one is the device's contract
(`MemoryLogDevice::Crash(keep)`), not separately counted here.

**Review** (`critics-developer`, read-only, on the first staged tree):
**failed**, four defects, all fixed and the gates re-run. (1) Two of the
three cuts lost their log half: a second plain cut after the teardown
erased the kept tail - now power off, teardown, one cut. (2) The teardown
ran against already-cut devices - same fix. (3) A phase that hit its step
cap left parked frames naming freed sessions - the phase discards them.
(4) `--twice` did not re-run a failing seed - it does. Also applied:
`commit_sent` set when the `COMMIT` is sent, not before the client's
pause; the writer loop's comments restored (the first rewrite had dropped
them); a dead counter removed. Found sound: `Pass(true)` against the old
loop, the mount's order against `Expeditor::Open`, the oracle (no false
positive found), determinism of the harness's own code. Rejected: none.
Left as the review left it, unverified: engine hash containers keyed by
address (no disagreement in 1,000 seeds across two processes).

**Suite** (the hook's range, `-j4`, Debug) on the fixed tree `c59aaed7`:
**0 failed of 5,533 run** (5,535 listed; the 2 not run are
`StrictMarkerSnapshotRigTest`'s disabled cells, as at the base), 189 s.
**Overhead**: not measured; measured at the milestone's close. **The `dev`
offer** (`rule-dev-branch.md` 2b): skipped for EC-S0 and EC-S1 - this
session's pushes are refused by its harness; `wf-ec` is kept local.

### EC-S2 - N cores, the rotated gate, a mount at another `cores` (2026-11-30)

On `wf-ec` over `b67f83017`. EC-S1's instance and loop took N cores as
built; this stage adds what its bar needs.

- **A run counted where it lands**: `RunCountingAnchor` (`sim/mc_instance.hpp`)
  wraps the instance's `SuperBlockCheckpointAnchor` and records the core of
  each run at its successful `Publish` or its `Commit`. The fold's own LSN
  cannot count runs: it is held at the mount's anchor until every core has
  published once.
- **`McConfig::crash_after_runs = k`**: the cut is taken at the first step
  where exactly k cadence runs have completed in the phase and every core
  has a transaction that has run a statement; a seed that never gets there
  runs clean. **`McConfig::holder_think`**: one session a core lets that
  many of its turns to send pass after its transaction's first write, so a
  transaction stays open and idle across several runs.
  `ckdbs-sim-mc --after-runs K --checkpoint-us N --holder-think N --mount-cores 0`
  (0: a seed-chosen count in `[1, cores + 2]`).
- **`known-gaps.md`'s cell** ("No cell crashes a multi-core instance under
  the rotated checkpoint gate and mounts it"):
  `SimMcTest.ACrashBetweenEveryPairOfCheckpointRunsWithATransactionOpenOnEveryCore`
  - three cores, the cut after exactly 1, 2 and 3 runs with a transaction
  open on each core, 30 seeds each, mounted at 1 to 4 cores, the whole
  verdict on every seed that reaches its cut, and the cut seen after a run
  of each of the three cores. And
  `SimMcTest.AnInstanceCrashedAtTwoCoresMountsAtOneAndAtFour`.

**Measured** (Debug `build/`). `--cores 4 --sessions 8 --mount-cores 0
--seeds 300`, two processes: outputs **identical**, 0 failed, 44 s a pass;
216 crashed, 131 with a transaction open on all four cores; mounted at 1,
2, 3, 4, 5, 6 cores in 43, 49, 52, 56, 48, 52 seeds. Three cores,
`--after-runs k`, 60 seeds: k = 1, 2, 3 reached in 13, 17, 21 seeds, 0
failed. **Mutants** (by hand on the Debug tree, restored and rebuilt
after; both are in `scripts/bs/mutants.sh` with their corpora, and that
script was not run):

| mutant | corpus (3 cores, 6 sessions, 8 transactions) | result |
|---|---|---|
| `begin-omits-open-txn` (`TransactionManager::Snapshot` lists nothing) | `--after-runs 8 --checkpoint-us 3000 --holder-think 40`, 150 seeds | **dies in 21** (`history G1a`: an aborted transaction's append in the final list) |
| the same | `--after-runs 2`, 120 seeds; `--after-runs 6 --checkpoint-us 3000`, 150 seeds (no holder) | survives both: a transaction must stay open and idle across several runs for its records to lie below the scan start, which is what `holder_think` is for |
| `fold-past-unrun-core` (the fold takes the highest redo start, the newest runner's, where it takes the lowest) | `--after-runs 2`, 120 seeds | **dies in 11** (the mounted instance cannot enforce its assertion) |
| `fold-warmup-off` (the fold does not wait for every core's first publish) | `--after-runs 2`, 120 seeds | survives, and is not in `mutants.sh`: every core publishes its completion checkpoint at the mount, before any transaction, so no core is unrun while one is open. Not reachable here; `tests/` pins the warm-up by unit cell |

**What the stage found about the gate** `[measured]`: a core does run twice
within `cores` consecutive runs where the schedule starves another of
turns for two periods - 5 of 103 crashed seeds at the 20 ms interval, 36
of 41 at 3 ms with 10 ms clock jumps. That is the gate's contract
(`CheckpointGate::kRecentAskPeriods`), so `McResult::runs_rotated` is
reported and is no verdict.

**Review** (`critics-developer`, read-only): **one harness defect**, fixed
and the gates re-run - a run was counted at `Encode`, before its page-0
write, sync and `Commit`, so a cut "after k runs" could land inside run k;
it is counted at `Commit`. Applied too: the cell searches all 30 seeds a
k. Rejected: weakening the cell's "after a run of each core" to two cores
- it is a claim about this corpus's reach and says so in the cell. Found
sound: teardown order, the holder's pause (it cannot outlive a phase or
stall one), the script edits.

**Suite** (the hook's range, `-j4`, Debug) on the fixed tree `1f0e13b2`:
**0 failed of 5,535 run** (2 disabled, as at the base), 188 s.
**Overhead**: not measured; measured at the milestone's close. **The `dev`
offer**: skipped, as for EC-S0 and EC-S1 (pushes refused in this session).

### Marks - EC-Q8, raised by EC-S3 (CLA's proposal, adopted under auto gate (runner run 1796027488770))

| item | options | adopted |
|---|---|---|
| EC-Q8 | EC-S3 as written needs two things the harness does not have: an **idle block** (below) for EC-Q4's cells, and new device modes for EC-Q5's cuts. (a) EC-S3 is a determination: nothing is re-expressed, no original cell is touched, both needs are named in `known-gaps.md` as what a later order builds, and EC closes narrow; (b) both are built inside EC before it closes | (a) |

### EC-S3 - the cells EC-Q4 marks, the cuts EC-Q5 marks: a determination, nothing built (2026-11-30)

On `wf-ec` at `183c85129`; no source changed.

**EC-Q4: no wall-clock cell can be re-expressed on this harness so that
its replacement kills the original's mutant.** `[measured]` two mutants,
by hand on the Debug tree (restored after), default corpus, 150 seeds
each: the lock table's release kicking no core (`lock_table.cpp:444`) and
the WAL writer kicking no parked committer (`writer.cpp:187`) **both
survived 150 of 150**. `[source-read]` why: every core here runs with
`max_idle_block_ms = 0`, so a reactor never blocks and every turn polls
each parked task's predicate; a kick is what ends an idle block
(`sched.md` §7), and with no block to end a lost kick costs nothing and
shows nowhere. `sched.md` §8 says the same of the one-core sim. The cells
`known-gaps.md` lists, each against that:

| cell | what it times | on this harness |
|---|---|---|
| a group-commit kick (`DurableKick...`), AX-S2b's release kick (`RowWaitWakeRigTest`), a `strict` park (`StrictParkRigTest`) | a kick ending an idle block | not expressible: no idle block |
| `ContentionCountersTest.APageLatchWaitCountsItsSpinTurns` | two threads at one page latch | EC-R6: inside one boundary |
| `DropTableReclaimServingTest.ATwoCoreMountReclaims...` | core 0's reclaim tick while serving | core 0's tick is not driven here (EC-S1) |
| an expeditor's `Start()` | a loopback port clash | not an engine schedule |

The two-core cells the EN order closed as defects (the increment race, the
id sequence) are not flaky cells any more and are not EC's.

**What would make the first row expressible** `[design]`, not built: a
core that would block - its scheduler's idle timeout not 0 and no kick
pending - is given no turn until a kick lands on it or its next timer is
due on the virtual clock. A lost kick is then a phase that does not end.
It needs the scheduler's would-block decision readable by a driver, or an
`IoBackend` the harness supplies in place of the epoll one `CoreRuntime`
builds for itself.

**EC-Q5: not built.** A log cut that scatters within the unsynced run, and
a second pending image a page, are new modes of `MemoryLogDevice` and
`MemoryPageDevice`. The harness's cuts are the devices' existing ones less
the torn page: both devices to their last sync; the log's unsynced run cut
at a byte; that with a subset of unsynced page writes kept. A torn page
(`CrashPersisting(tear = true)`) is not taken either: a mount may refuse
one of an unimaged class (DB-Q6), which the verdict does not yet read.

**Gates**: no build input changed, so no suite run; the stage's text is
read by the close's review.

### EC-S4 - the close (2026-11-30): CLOSED NARROW

On `wf-ec` at `2ab3052f7` plus the close's documents.

**EC-R3, measured** (`bench/v3.5.2/results-ec-close-v3.5.2-35-g2ab3052f7.md`;
`ck-tester`, Release, the server pinned to CPUs 0-7, interleaved, A =
`v3.5.2-31-gd1e735717`, B = `v3.5.2-35-g2ab3052f7`, A2 = a second copy of
A's binary as the noise control):

| cell | A | B | B/A | A2/A |
|---|---|---|---|---|
| point `SELECT` by key, one core, server CPU a statement, 3 key ranges, 6 rounds | 5.37 / 5.45 / 5.41 us | 5.43 / 5.45 / 5.45 us | 1.011 / 1.000 / 1.007 | 0.989 / 1.006 / 0.994 |
| one-row `INSERT`, `group`, two cores, fast-mode QPS, 16 rounds | 6,312 | 6,261 | 0.992 | 0.985 |

**No regression measurable**: every B/A is inside the same-binary spread.
**One reading is unresolved and is not a pass**: the `INSERT` cell is
bimodal on every binary, the control included (about 6,200 and about 2,300
QPS), and in the slow mode B/A is 0.90 on 6 rounds of B against 4 of A with
overlapping ranges (A2/A 1.00); the sample cannot separate that from the
mode mix. Not measured: four cores, `strict`, `UPDATE` and `DELETE`, the
wait split. The seams themselves: `CoreRuntime::Run` gained two calls at a
reactor's start and stop; the WAL writer's thread runs its old loop body as
`Pass(true)`, once a sync pass; no server path reaches `Turn`,
`StepManual` or the manual branch of `EnsureDurable`. "A release server
executes no instruction EC adds" is therefore not literally met - the
writer's loop is a call and a constant branch a sync - and is stated as
that.

**EC-R5, the corpus's runtime** (Debug): two cores, 1,000 seeds, 106 s a
pass; four cores, 300 seeds, 44 s; the suite's five cells, 13 s; the
smoke in `scripts/sim.sh`, 20 seeds twice, about 4 s.

**The rules at the close.** EC-R1 shown (1,000 seeds at two cores and 300
at four, each in two processes, outputs identical). EC-R2 held: three
seams, each in how a core, a writer or a checkpoint source is driven.
EC-R3 as above. **EC-R4 met in part**: of its three named mutants,
`holds-ignored` cannot die here (EC-Q7) and the two checkpoint mutants
die; `pending-unlisted` and `loser-not-given-back` die too; all are in
`scripts/bs/mutants.sh`, **which was not run** - every kill was by hand on
the Debug tree. EC-R5 held. EC-R6 stated (`sim/README.md`, `known-gaps.md`).

**Why narrow.** EC-S3 built nothing (EC-Q8): no wall-clock cell is
re-expressed, and EC-Q5's cuts are not built. §2 item 5 is reached in two
of four: a crash between two cores' checkpoint runs with a transaction
open on each (EC-S2) is; two admissions into one group in flight at once
is not reachable (EC-Q7); **a writer on one core against a DDL on another
and a stale writeback against a re-faulted frame were not built** - the
workload has no DDL and no eviction pressure cell. The `bs-nightly` steps
and `mutants.sh` were not run. `scripts/sim.sh` was not run end to end
with its new smoke line (the binary and the arguments were).

**Review** (`critics-developer`, read-only, the close's documents and
EC-S3's text against the code): one false claim, fixed - the index's ED
row had taken EC's close text; one missing flag in `sim/README.md`, added;
one full stop in `CLAUDE.md`'s row. `sched.md`'s paragraph, the
`known-gaps.md` entry and EC-S3's citations were found true.

**Suites.** The code of the close is EC-S2's: **0 failed of 5,535**
(the hook's range, `-j4`, Debug) on tree `1f0e13b2`; nothing after it is a
build input (`instructions/`, `docs/`, `bench/`, `sim/README.md`,
`CLAUDE.md`).

**Documents.** `sim/README.md` (new); `docs/spec/sched.md` §8;
`docs/inflight/known-gaps.md` (the rotated-gate entry replaced by the
harness's limits; the I2 entry); `CLAUDE.md`'s simulation row;
`instructions/milestones.md`; `instructions/v3.2.0/index.md`.

**Landing.** Every push from this session was refused by its harness, so
no stage was offered to `dev` (`rule-dev-branch.md` 2b) and the close's
merge is recorded below as it went.

**How the land step went (2026-11-30 10:12 UTC).** `wf-ec` was synced
with `origin/dev` at `92c3b296d`: 7 files, all under `instructions/`, no
conflict and no build input, so EC-S2's suite stands for the synced tree.
The `--no-ff` merge of `wf-ec` over `origin/dev` was made without a
checkout and **its push to `dev` was refused by the session's harness**,
as every push of this run was. The fallback - a merge into the local
`dev` - **was not made**: the local `dev` holds 6 commits `origin/dev`
does not (another run's close, EK, also unpushed) and lacks 15 it does,
and the merge conflicts in `instructions/milestones.md`; resolving it here
would have put a tree nobody built or ran, EC's code beside EK's, on a ref
another run owns. So **EC is committed on `wf-ec` and nowhere else**: the
worktree and the branch are left in place, the clean merge over
`origin/dev` is kept at the local ref `wf-ec-dev-merge` for the push to be
retried, and `instructions/milestones.md`'s `landed` column stays `-`.
