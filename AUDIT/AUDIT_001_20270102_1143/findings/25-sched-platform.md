# 25-sched-platform

All claims are of worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`), by reading and grep only.
Nothing was built, run or measured.

## Coverage

Every row of `slices/25-sched-platform.txt` was read in full (33 files: `include/kds/sched/*`, `src/sched/*`,
`include/kds/platform/inspect/*`, `src/platform/inspect/*`). `docs/spec/sched.md`, `crosscore.md` and
`wait-events.md` in full. Not read: nothing of the slice.

Outside the slice, in part, as far as a claim needed: `src/server/{core_runtime,expeditor,tcp_server,load_placer,
command_dispatcher,kwp_load_server}.cpp`, `src/storage/thread_disk_queue.cpp`, `src/wal/{writer,manager,checkpointer}.cpp`,
`src/txn/{lock_table,instance_visibility,manager}.cpp`, `include/kds/server/cancel_registry.hpp`.

No quiet-wrong finding in this slice: every defect below costs latency, CPU or isolation between groups.

## Findings

### 25-1. The client listeners and the epoll descriptors are opened without close-on-exec, so an archive command that outlives the server keeps the port and takes connections nobody will serve

Lens: risk (availability)
Severity: medium
Confidence: high for the inheritance, read in code; the kernel's spread over a `SO_REUSEPORT` group is from its documented behaviour, not run here
Where: `src/server/tcp_server.cpp:114` (`::socket(AF_INET, SOCK_STREAM, 0)` in `OpenListenSocket`, no flag and no later `F_SETFD`), `src/server/kwp_load_server.cpp:159`, `src/sched/epoll_io_backend.cpp:28` (`epoll_create1(0)`); inherited at `src/server/wal_archive.cpp:229` (`posix_spawn` of `/bin/sh`, no file actions)
Scenario:
- Initial state: `cores = 4`, `archive_command` set to a slow upload. Each core has its own listener on the port under `SO_REUSEPORT`. The command's process holds a copy of all four, and of the epoll descriptors.
- The server dies while the upload runs: a fail-stop, an out-of-memory abort, `kill -9`. The child lives on. An unbounded command (`command_timeout_s` 0) can do the same across a clean stop, since only `/bin/sh` is signalled then and not what it started.
- The server is restarted. Its binds succeed, because every socket on the port has `SO_REUSEPORT` and one user. The kernel spreads new connections over eight listeners, four of which belong to the child.
- Outcome: about half of the connections complete their TCP handshake and then hang, with nothing in the server's log, until the upload ends. At one core without `SO_REUSEPORT` the restart fails at `bind` with "address in use" instead.
Checked:
- No `close_range`, `F_SETFD` or spawn file action covers these descriptors; the standby endpoint does set `FD_CLOEXEC` on its listener (`standby_endpoint.cpp:470`), and accepted client sockets use `SOCK_CLOEXEC`.
- H86 records the load server's accepted connections only. KG-055 is a test rig's port clash. No entry names the listeners.
Proposal: `SOCK_CLOEXEC` at both `socket` calls and `EPOLL_CLOEXEC`. Trade-off: none. A cell can spawn `sleep` through the archiver and read `/proc/<pid>/fd`.

### 25-2. Core 0's 50 ms and 1 s maintenance timers are all armed in phase and run back to back inside one reactor turn

Lens: risk (stall), scaling (pinned to core 0)
Severity: medium
Confidence: high for the coincidence; the length of the combined hold is not measured
Where: `src/sched/scheduler.cpp:136-180` (`ExpireTimers` runs every due callback before phase 4); `src/server/expeditor.cpp:2849` (reclaim), `:2865` (dead heap keys and heap slot release), `:2880` (tombstone retire and unlinked-leaf free), `:2908` (index purge step, where built), `:2984` (delete-mark sweep, free reserve, dirty-queue drain, burn, id lead), all 50 ms; `:2907`, `:2921`, `:2948`, `:2952`, all 1 s
Scenario:
- `Start` arms the 50 ms timers within microseconds of each other. `SubmitEvery` re-arms from the deadline and a missed period skips by whole periods (the coalescing arm of `ExpireTimers`), so their phases never separate for the life of the process.
- One turn of core 0 every 50 ms therefore runs all of them consecutively: a slice of heap pages or leaves, a slice of btree leaves, where the driver is built a slice of index leaves, then the writeback drain. Once a second the steward, the plan persister and the backup tick join the same turn.
- Every statement on core 0 waits the sum, not the largest. The time is charged to no group (phase 2 is outside every poll), so 25-3's shares could not see it either.
Checked:
- `scheduler.hpp`'s timer note and `sched.md` §6 both say a callback should submit its work as a task; BI-R1 converted the checkpoint for this reason. The comments at these sites call them "core 0's `system` group", which they are not.
- `sched_longest_unpolled_us` exists and would show it. KG-416 records one slice's cost for the index purge alone; KG-054 the Cabin build. The coincidence is not recorded. Finding 06-6 of this audit covers the same callbacks' synchronous I/O; this one is their alignment and is additive to it.
Proposal: offset each timer's first deadline by a fraction of its period (for example 10 ms steps over the 50 ms ones), a few lines at `Start` or a `first` argument to `SubmitEvery`. Trade-off: more turns with a small hold instead of one long one, and up to five wake-ups a period on an idle core 0, hidden today by the 1 ms drain timer (25-4). The fuller fix is a `system` task per slice, which needs 25-3 to mean anything.

### 25-3. Group shares do nothing until more than 64 tasks are queued on a core, so background tasks are not throttled at all in the ordinary case

Lens: risk (a spec the code contradicts), dead (the share law's arithmetic)
Severity: low today, because each background producer read here paces itself; it becomes medium with the first that does not
Confidence: high for the mechanism; the size of the effect is not measured
Where: `src/sched/scheduler.cpp:283-286` (the round's population), `:329-340` (the floor, then the pick), `include/kds/sched/scheduler.hpp` `max_tasks_per_iteration = 64`; the contract is `docs/spec/sched.md` §4 and §9 invariants 5 and 6 ("Background work is throttled only via group shares")
Scenario:
- A round polls each queued task at most once (`remaining` is counted at its start) and stops at 64 polls. With 64 or fewer tasks over the three queues, the `while` loop always runs until `remaining` is empty. Every task is polled once whatever `consumed_ns_` and the shares 1000/100/50 say; `PickNextGroup` decides only the order inside the round.
- Initial state: one core, one foreground walk yielding every 2 ms slice, one `system` or `maintenance` task that is ready every round and whose polls are also about 2 ms.
- Each iteration is one foreground poll and one background poll, so the background group gets about half of the polled time. The shares say 1/20 or 1/10.
- Outcome: a background poll's whole length is added to every iteration in which one is queued. Nothing bounds it but the task's own pacing, which is what the producers do by hand: `StepColumnGather` rests `took * kGatherRest` (`command_dispatcher.cpp`, `run.next_ns`), the checkpointer paces with parks. Invariant 6 forbids "ad-hoc sleeps" for exactly this purpose.
Checked:
- No production site sets `max_tasks_per_iteration` or `group_shares`. §4 states the two floors and says "the share law governs everything past one poll per group"; it does not say that nothing is past it below 65 tasks.
- Above 64 the law does bind, but then mostly over parked tasks, and H24 applies.
- FZ-S4 priced levers inside `foreground` only. Not in `known-gaps.md`, `bugs/` or `docs/pending/`.
Proposal: let a background group's poll be skipped in a round while its share-normalised consumption is ahead of foreground's and foreground has an advancing task, with a floor in time (one poll every N ms) in place of one poll a round. Trade-off: a checkpoint run or a gather lengthens under load, and `checkpoint_interval_ms` must tolerate it. The cheap alternative is to state in §4 and invariant 6 that pacing is the producer's, and drop `PickNextGroup`, `consumed_ns_` and the decay for a plain round-robin.

### 25-4. An idle core pays two turns for every tick that does nothing, because progress made before the polls of a turn is counted as if the polls had missed it; a peer's 1 ms drain timer has almost no work of its own

Lens: perf (idle-spin cost); extends KG-479
Severity: low
Confidence: high for the mechanism; high that it accounts for the 0 ms timeouts KG-479 saw, by arithmetic and not by measurement
Where: `src/sched/scheduler.cpp:439`, `:466`, `:475` (`advanced = true` for the pending bit, an io event and a fired timer, all before phase 4); `:191` `IdleTimeoutMs`; `src/server/core_runtime.cpp:443-459` (two 1 ms timers on every peer)
Scenario:
- Idle peer above one core: its queue always holds the parked `RunHost` task (`tcp_server.cpp`, `TcpServer::Host`), so `HasReadyTask()` is always true.
- A 1 ms timer fires in phase 2 and finds nothing. `ExpireTimers` answers true, `advanced` is set, and the next turn uses timeout 0: a second `epoll_wait`, a second poll of every parked task, a second drain. That is two turns a millisecond, which fits KG-479's 1,850 `epoll_wait` calls a second with "1 ms or 0 ms" timeouts. KG-479 does not say where the 0 ms half comes from.
- The second turn cannot learn anything. Phases 1 and 2 and the word's exchange all precede phase 4, and phase 4 polls every parked task (up to the budget) after them. Only progress made in or after phase 4 can satisfy a predicate that was already asked this turn.
- The same extra turn follows a kick that satisfies no parked task. A kick that resumes one is followed by a second turn anyway, rightly, since the resumed task advanced.
- The peer's drain timer: `DrainOnce` on an attached manager returns after `ResolveBatches` when no group commit is pending (`src/wal/manager.cpp`, the `attached()` arm), and the post-task hook already runs the same function every turn. The second 1 ms timer holds the idle burn, a carve check and the gather tick; core 0 does the first two at 50 ms.
Checked:
- Tasks submitted in phases 1 and 2 are in the same round's `remaining`. A partly read socket is level-triggered and ends the next block at once. Lock flips made by an io handler or a sweep also precede phase 4.
- **KG-527 is a warning against treating this as free**: removing the writer's useless kicks lowered C02's throughput by about 5 % for a cause not read. Fewer non-blocking turns may do the same, so this needs an A/B under load, not only an idle CPU reading.
- The 1 ms timer hides other things, and they must be settled first: H24 (a runnable task behind 64 parked ones waits one block, about 1 ms today and 10 ms without the timer), and every park on a clock (the gather's pace, the checkpointer's 1 ms and pace parks, the lock fault net) reads its deadline at that grain.
Proposal: (a) set `advanced` only from phase 4 on, plus "the round left tasks unpolled", which also closes H24 if the block is then allowed only after the whole population has been asked once; (b) on a peer, drop the drain timer and give burn and gather their own periods. Trade-off: as above; (a) touches the rule `sched.md` §7 calls its one hazard, so it needs the scheduler suite's parked-block cells extended.

### 25-5. Kicks that arrive while a wake is already on its way each pay their own `eventfd` write

Lens: perf
Severity: low
Confidence: high for the mechanism; frequency not measured
Where: `include/kds/sched/waker_table.hpp`, `WakerTable::Kick` (tests only `kIdleSleeping` in the replaced value)
Scenario: core 1 sleeps. Core 0's lock release kicks it: the replaced value is `kIdleSleeping`, one `write(2)`. Until core 1's thread is scheduled and clears the word, a second kick (the WAL writer's round, another core's commit lift, a cancel's loop over every core) replaces `kIdleSleeping | kIdlePending` and writes again. One wake is enough: the eventfd is already readable, or its first kicker is about to write it, or the reactor itself found the pending bit and is not blocking.
Checked:
- All three cases of `was == (sleeping | pending)` were traced against `RunOnce`'s `fetch_or` / `PollReady` / `exchange`; none needs the second write. The publication still reaches the reactor, since the exchange reads the end of the read-modify-write chain.
- `lock_table.cpp` `FlipSlot` already dedupes by core inside one release, and its comment names this gap ("the registry's skip does not fire between two writes to a flag that stays raised").
- `sched_wakes_sent` still equals the sum of `sched_wakes_received`.
Proposal: write only when the replaced value is exactly `kIdleSleeping`. Trade-off: if the first kicker's thread is descheduled between its `fetch_or` and its `write`, the second kicker's event waits for it or for the block's cap; today the second write covers that. KG-527 applies here too: measure under load.

### 25-6. `WakeRegistry::Wake`, the unconditional wake, has lost its reason and still costs the page reader a write for every read

Lens: dead, perf
Severity: low
Confidence: high
Where: `include/kds/sched/waker_table.hpp` (`WakeRegistry::Wake`, `WakerTable::Wake`); its one production caller `src/storage/thread_disk_queue.cpp:98`; `include/kds/storage/sim_disk_queue.hpp:74`
Scenario: per page read off the reactor, B-thread writes the eventfd even when the submitter's core is busy. The busy core then pays an epoll event and a `read(2)` to drain it. `Kick` would have left a pending bit and written nothing.
Checked: both headers and `sched.md` §7 say the call was chosen while a kick could be lost for one idle block and that EN-S1 closed that window ("the write stays"). No document gives another reason to keep it. `done` is stored with release before the wake, so `Kick`'s guarantee covers it.
Proposal: call `Kick` and delete the virtual. Trade-off: none found in the protocol; one A/B on a pool-read cell, for KG-527's reason.

### 25-7. The loop reads the clock twice at each boundary it crosses

Lens: perf
Severity: low
Confidence: high for the count; the cost is not measured
Where: `src/sched/scheduler.cpp` `poll_one` (`start`, `spent`), `ExpireTimers`, `WaitOnRoundBegin`, `RecordIterationHold`; `src/sched/wait_state.cpp` `WaitOnPollEnter`, `WaitOnPollExit`
Scenario: a turn that runs one statement and did not sleep makes eight reads: iteration start, timers, round begin, poll start, poll enter, poll exit, poll end, iteration end. Two pairs are adjacent with no work between them (timers and round begin when nothing fired; poll start and poll enter), and a third where the poll parks or yields (poll exit and poll end; a completing poll sends its reply between them). A round over n parked tasks reads it 2n times where n + 1 would do, since one poll's end is the next one's start; 64 parked tasks are 128 reads, and each is a virtual call.
Checked: FZ's close already recommends folding the round-begin read (`workorder-fz-run-queue-wait.md`, near `:649`), not built. H34 (the discarded read for a scoped task) is fixed in this tree.
Proposal: carry one `now` through the round (the previous poll's end as the next one's start) and hand it to the hooks. Trade-off: the few instructions between two polls are charged to the next task, and the scheduler's clock and the wait clock must be the same source, which FZ also notes.

### 25-8. Every kick in the instance writes one shared cache line that every kick also reads

Lens: scaling
Severity: low
Confidence: high for the layout, medium for its weight
Where: `include/kds/sched/waker_table.hpp`, `WakerTable`'s members: `entries_`, then `kicks_` and `skipped_`
Scenario: `Kick` reads `entries_`' begin and end, then adds to `kicks_` or `skipped_`, which sit beside them in the same object (vtable pointer, 24-byte vector, two counters: 48 bytes). So each kick from any core invalidates the line the next kicker must read, on top of the destination's idle word. Paid per cross-core kick: a lock release with a remote waiter, a commit lift with waiters, the writer's round over the waiting cores. Not paid by a statement that kicks nobody.
Checked: no `alignas` on the table or the counters. The counters are diagnostics (`sys.meta`; `kicks_skipped` is read by tests only).
Proposal: count skips in the destination's own line or drop `skipped_`, and put `kicks_` on a line of its own. Trade-off: 64 bytes.

### 25-9. Small dead surface in the coroutine layer

Lens: dead
Severity: low
Confidence: high (grep over `src`, `include`, `tools`, `sim`)
Where: `include/kds/sched/coro.hpp`, `include/kds/sched/checkpoint_census.hpp`
- `sched::WaitFor` and `promise_type::wait_flag`: test-only. Every production park is a `WaitUntil`. Cost carried: one load and branch in each `ConsumeWaitIfSatisfied` and `ParkedOnAWait`, and two protocols to reason about.
- `Coro::Resume()`: no caller at all, tests included. It also bypasses the wait check that `TryResumeDeepest` exists to make.
- `CheckpointPhase::kMapWrite`: no site times it since BI-S2; its `SHOW META` and log fields can only print 0. Kept on purpose so an A/B reads alike; that A/B is long closed.
Proposal: delete the three; move the tests to `WaitUntil`. Trade-off: dropping `kMapWrite` removes a printed field a script may parse.

### 25-10. `wait-events.md` says two things about `res.eviction_retry`

Lens: risk (misleading document)
Severity: low
Confidence: high
Where: `docs/spec/wait-events.md`, the `res.eviction_retry` section against "What the events do not cover"
Scenario: the section names a site, which exists (`src/server/command_dispatcher.cpp:1696`); the closing list says the event has no booking site. `tests/wait_event_doc_test.cpp` compares names, classes and parameters only, so it does not catch it.
Proposal: take the event out of the closing list.

## Recorded and still open

- H24: the reactor may block with a runnable task unpolled when a queue is longer than the 64-poll budget. Code unchanged; the header's and §7's "phase 4 polls every parked task this turn" is false for the same reason.
- H19: a peer's idle burn exists only while `wal_drain_interval_us` is above 0 (`core_runtime.cpp:452`).
- H32: at one core the listener still writes load words, gated on `wake_armed()` (`tcp_server.cpp:502`, `:748`).
- H57: every transaction head reads each core's load slot, on the line that core writes each turn (`load_placer.cpp:61-66`).
- H103: `SimWakerTable` is compiled into the engine library (`CMakeLists.txt:257`) and used only by tests.
- KG-479 (1 ms idle wake; see 25-4), KG-501, KG-502, KG-515, KG-527, KG-530: as recorded.
- Closed since: H114 (`maintenance` now has tasks: `RunWarm`, the column gather) and H34.

## Checked and sound

- Write-then-kick: both halves are acq_rel read-modify-writes of one word; no interleaving of publish, kick, raise, block and clear loses an event. A stop's relaxed flag is ordered by the kick after it.
- Same-core lock flips take no kick and need none: they happen in phases 1, 2 or 4 and the turn counts as advanced.
- Teardown: kicker threads are stopped before any `~Scheduler`, and a peer's tasks are discarded while what their frames borrow still stands.
- Coroutine chain: a child frame is owned by the awaiter in its parent's frame, so destroying a parked parent destroys the chain once; a `WaitScope` destroyed off its poll books nothing.
- Frame cache: a foreign or late free goes to the global allocator; the size class at free comes from the sized delete; the idle bound holds.
- Timer heap: a callback that arms or cancels, itself included, is safe; every production cancel names a live periodic timer, so tombstones do not pile up.
- Io handlers that close their own descriptor destroy their closure while it runs, and nothing reads it afterwards.
- Unit stamps: no production task is handed a page id by a task that read it under an older stamp at the submit sites read (statement, `WARM`, gather step). Ids kept between timer ticks by core 0's maintenance jobs were not traced.
- The session registry's free list is tagged against ABA, and a snapshot drops a slot that changed hands.
- `inspect`: the statx offsets and bits match the kernel's layout; `CMakeLists.txt` builds it as a library of its own.
