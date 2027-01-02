# KDS Scheduling Specification

The reactor: how work is scheduled on a core. Consistent with `docs/rules/rules.md` (thread-per-core, no exceptions, deterministic testability) and `docs/spec/heap-and-tuple.md`.

---

## 1. Model

KDS does **not** schedule OS threads. At startup the engine spawns exactly one worker thread per core, pins each with CPU affinity, and never creates threads afterward. Each worker runs a **reactor**: a cooperative, run-to-completion event loop that owns the engine state assigned to that core. "The scheduler" is the policy inside each reactor that decides which ready task runs next. All **scheduler** data structures are core-local and lock-free by construction, with one documented exception: the reactor's idle word and its `Waker`, which other cores' threads - and the WAL writer's and the page reader's - read and write to end an idle block (§7).

**Core-local is the default; shared state is declared** (AR0-2): state may be shared where a subsystem's spec says it is and says what serializes it. `rules.md` §3 indexes what is declared — among them the WAL stream, this section's wake flag, the data file's capacity, the visibility window (AN-S1), the page frame's latch word (AM-S1) and M2's lock table; §9-2 below states the boundary for the reactor thread.

Reference architectures: Seastar (ScyllaDB), glommio.

## 2. Reactor Loop

Each iteration executes fixed phases:

```
loop:
  1. drain I/O completions        // poll completion queue; wake waiting tasks
  2. expire timers                // timing wheel against injected clock
  3. (empty)                      // a kick arrives in phase 1 as the
                                  //   waker's fd
  4. run ready tasks              // pick by group policy (§4), up to loop budget
  5. submit pending I/O           // batch submission
  6. idle policy if nothing ran   // §7 - the block is phase 1's, and
                                  //   what ends it is a timer, an fd,
                                  //   or a peer's wake
```

Rules:

- Phases always run in this order; a phase may be empty but never skipped. Fixed ordering is required for deterministic replay.
- Phase 4 has a **loop budget** (max tasks or time slice per iteration) so completion draining and I/O submission latency stay bounded under load.
- The loop body performs no allocation in steady state; all queues are preallocated at startup.
- Phase 3 is empty and its number is not reused: the numbering is cited across the tree, and renumbering would make a citation name the wrong phase.
- **The I/O phases and the disk seam** (IO-AA-001-S2, S3). Phase 1 drains readiness through `IoBackend` (`sched/io_backend.hpp`): sockets, wake descriptors and, under B-ring, the core's kernel completion queue. Phase 5 is `Scheduler::SetSubmitHook`'s one call an iteration, after the post-task hook: unset, an empty test; set, it hands the disk requests this iteration's tasks queued to the kernel in one submission, and answers whether any is still queued (a partial submission keeps the next iteration from blocking). A disk request goes through its own seam, `sched::DiskQueue` (`sched/disk_queue.hpp`; IO-AA-001-Q1 (a)): a task submits a page's warm read and parks on the ticket's atomic, which its reactor polls with the parked task's predicate, so a completion is read on the submitting core (IO-AA-001-R2). Three backends: B-thread (`storage/thread_disk_queue.hpp`, the server's by default: a thread reads and wakes the submitter's core through the wake registry, §5; uses neither phase); B-ring (`storage/ring_disk_queue.hpp`, the server's under `disk_queue = ring` where the kernel creates the queue: one `io_uring` a core, reached by raw system calls, its descriptor in the core's readiness set - the request is queued at the ask, submitted at phase 5, marked done at phase 1 by the core that asked, with no thread and no kick; its buffers are its own and a slot is free only once its completion is drained, R3; a full queue makes the read at the ask; a queue the kernel refuses at `Start` is said at `info` and B-thread is built, R4); and B-sim (`storage/sim_disk_queue.hpp`, the simulator's and the tests': inline, the read made at the request, or deferred, completed in an order the seed chooses; uses neither phase). `sys.meta`'s `disk_queue` section names the backend in force.

## 3. Tasks

- A task is a unit of work executed run-to-completion until it finishes or **yields**.
- **Cooperative yielding is mandatory:** every task must yield within its budget (work-item count or injected-clock time). Any loop that cannot statically prove boundedness must contain an explicit yield check. Blocking syscalls inside tasks are forbidden; all waiting is expressed as suspension on I/O, timer, or message events. **A buffer-pool miss is the standing exception** - a blocking `pread` on the reactor's thread - but for the five callers `page.md` §12 names, whose read leaves the reactor.
- **A statement's walk yields** (BA-S15): a `SELECT`'s outermost walk gives its core back every `exec::SlicePolicy::pages_per_slice` pages - 64, or 16 for a session that declared `analytic` (BL-S4, `server/priority.hpp`'s `PagesPerSlice`; a build's walk below keeps 64) - at the bottom of its page loop, so a long scan no longer holds every other session on its core until it ends; `DispatchAsync` awaits it after the statement's head returns (`server::SelectRun`). What it holds across a yield - its read view, its read borrow, its core's statement epoch at the word it revalidated against, and a pin on the catalog memo - is statement-scoped and holds no page. **The outermost index step yields too** (FA-S1): it collects the entries of its range whole (a step that stops collects a pass at a time, IX8d, and an `INDEX (SKIP)` step, IX8f, and an index union, §8b, yield inside their collections too, `index.md`), then resolves each row by a descent and gives its core back every `SlicePolicy::descents_per_slice()` of them - 1,024, or 256 for `analytic` (16 a page of the walk's slice: at 4 a 2,000-row range cost +1.8 % of its CPU at FA's close, gone at 16) - at the top of a descent, holding no pin; the view was minted before the first yield, so what is written while it is away is seen or not as the view says. Under a window (`page.md` §12.1, on by default) it gives its core back once more a window, at the first pages it asks for ahead (a stream's window is a pass's). As an inner step it does not yield. **A slice ends at its time as well as at its count** (FA-S2, `SlicePolicy::kSliceTimeNs`, 2 ms): the walk asks the clock every 8 pages or descents and a slice older than that is spent (`exec::SliceClock`), so a slice is bounded by 2 ms and up to 8 pages from its boundary - a statement's first slice by 8 pages, 2 ms and up to 8 more, since its clock starts at its first ask and a statement under 8 pages reads none; a park at a page read restarts the age. A write's walk and key loops keep the same rule, a slice found spent ending at the walk's next boundary as one that reached its count does. With no clock the count alone ends a slice. **The outermost reverse walk parks at a read of its descent that would wait** (FA-S2, `page.md` §12), as the forward walk does at its leaf. **A search by distance parks at a boundary once a window of its rows wait for their vectors' pages** (PLAN-AF-001-S4, `page.md` §12.2), a window spending the slice, and once more at its end for those left. **An aggregated `SELECT`'s walk yields the same way** (EH, `instructions/v3.5.0/workorder-eh-native-fold-per-row.md`): where the statement may park and its first step is not a tuple key descent, its walk is handed to the same driver, holding the same things, and is cancelled at a boundary as a plain walk is; across a yield it also holds **an aggregator of its own**, taken from the dispatcher's pool, because the dispatcher's one aggregator serves the folds that run in one turn and another fold on the core may start while this one is parked (`aggregate.md` §7). Its rows leave after the walk ends. **A write's walk yields too** (DT, `instructions/v3.5.0/workorder-dt-write-path-yield.md`): a walked `UPDATE` or `DELETE` gives its core back every `PagesPerSlice` leaves of its session's level, between two leaves - the one place it holds no latch, no pin and no no-refuse window - and a write that finds its rows by keys - a list on the tuple key, a unique key named whole, an index its `WHERE` enters, a heap's tuple key window through its Keystone index, an `OR`'s branches (DU, PLAN-AD-001, `index.md` §9a) - every as many descents, between two of them. **A loop that collected its keys through an index takes them across the pause** (`WalkCursor::collected`): the resume goes on from that collection at its key, choosing no arm and reading no index again, where the resume of a row held by an undecided writer collects again; a btree's walk bounded by a tuple key window pauses inside the window and ends at its high key. It is not a coroutine: the walk leaves its place in the session's `WalkCursor` (a btree's the key above the highest key of the last leaf it finished, read under that leaf's hold; a heap's the next page's first slot; a key loop's its next key), the statement's body returns, and its transaction, snapshot and cursor stay on the session (`Session::ParkedWrite`, the park a row held by an undecided writer takes, `txn.md` §5); `DispatchAsync` yields once (`AwaitWalkPause`) and dispatches the statement again, whose handler resumes it, and the synchronous `Dispatch` resumes it where it stands. So what a paused write holds is its transaction's - its lock units, and **the relation's `IX`, asked before every pause** so that no relation-`X` DDL runs between two slices and the resume binds the relation it stopped in - and its snapshot; the read borrow, the statement epoch and the catalog memo are given back and taken again by the resume, which parses and compiles the statement again. A row is written once whatever ran in between: a resume by key skips every row the walk finished wherever a split has since put it, and a resumed statement does not offer its single key again. A pending cancel is taken there (`protocol.md` §10). **A templated call's body gives its core between two statements only under `call_yields_to_durable_commit`** (SCHED-AA-001-S4, `template.md` §4; a boot key, on by default): before a body statement, where a commit of the core is parked on a durability point the durable mark covers, the body returns this pause with no cursor and no parked write - the call's place is `Session::TemplateCallRun::next`, and a body statement parked mid-walk is resumed, never paused over - and `AwaitWalkPause` yields once and dispatches the `CALL` again; at most once a body statement, never after the last. Off, a body is one poll but for its statements' own waits and pauses. **A write walk looks at a leaf before it takes it for writing**: under a shared hold it asks, slot by slot, the function the write judges a row with (`WriteWalk::Qualify`) until one row would be written, and takes the leaf exclusive - a write fetch, which marks it dirty and logs the page image it owes (`wal.md` §10) - only then, judging every row again under that hold; a leaf with no such row is passed over under the shared hold and is neither dirtied nor imaged. So the look decides which leaves are written through and never which rows, and a walk that writes nothing dirties nothing - without it a yielding walk had every leaf it passed written back by the checkpoint between two slices and imaged again at its next pass. It takes no reader-lease slot: an autocommit write's horizon is held by its own transaction. Not sliced: the read pass of a write whose `WHERE` holds a subquery, an `INSERT` of many rows, and every fetch a row makes under its leaf - its undo chain, a spilled cell, its index entries, a parent `DELETE`'s walk of a child relation (`known-gaps.md`, "Statement scheduling"). A locking read (`SELECT ... FOR UPDATE`, whose claim pass is a write's row walk, `txn.md` §5), a write by one key, a tuple key descent, a key set's descents (CU-Q8: a statement driven by one is run inline, as a single descent is; a conjunct's cap of 4,096 conditions bounds the descents and nothing bounds what the rest of the chain does under each but `exec::Budget`), a join's inner walk under one outer page, an index step that is not the outermost and an index step's collection between one pair of bounds (but a skip's, `index.md` IX8f, and a stopping step's between two passes, IX8d) do not yield; `exec::Budget` bounds them. **Every relation-`X` build yields too** (A1 stage 2): a `CREATE INDEX` or `REINDEX INDEX` backfill and a `CREATE ASSERTION` or `CREATE TRANSITION` build give their core back every `pages_per_slice` relation leaves, walked by an `exec::LeafCursor`, handed on after the head in `DispatchOutcome::build_run` (`server::BuildRun`: `IndexBuildRun`, and `AssertionBuildRun` and `TransitionBuildRun` under `DeclarationBuildRun`). **Two passes are runs whose walk holds no transaction**: `PURGE INDEX` (`PurgeIndexRun`, DD), which takes the relation's `IX` a slice and holds nothing across a yield, and `PURGE DROPPED COLUMNS` (`PurgeColumnsRun`, FA-S3), which holds the relation's `IX` under a holder of its own from its head to its decide, since the column set its gate was asked for must not move (`alter.md` AL11), and whose head and tail are each a transaction; each reads 16 leaves a slice. A build is handed on only where the statement may park and its relation is held (the two purge runs above hold what their own paragraphs say) - the `X`, or for an online `CREATE INDEX` (CI, `index.md` §10.3) the `IS`, with a drain of the older writers before its first slice; otherwise it runs whole inside its head. Across a yield it holds the `X` - so no writer or positioned reader moves the leaf it resumes at - or the online build's `IS`, under which writers run but no leaf is freed and no row moves left, its progress registration, its core's statement epoch and a pin on the catalog memo, and no page. An index build holds the `X`, or online the `IS`, through its write scope's transaction; the catalog's DDL undo hook is the dispatcher's, so it is uninstalled before the first yield and installed again for the tail, which logs the tree and writes the row - online, clears the row's building flag instead - and decides in a statement frame of its own. A declaration build holds it through a transaction of the statement's own (`DdlBuildLock`), which the run owns from the ask; each slice reads under a settled view minted for it, after the holder's own view is re-minted so the snapshot bound its core announces advances between slices, and the tail, in a statement frame of its own, publishes, syncs and then releases the `X`. A cancel already pending is taken before the first slice, and one is taken at each boundary (`protocol.md` §10); the holder's progress is reported again at each resume (`txn.md` §5). **The boundary is also where a plain `SELECT`'s rows leave** (CE, `protocol.md` §7): an armed `SlicePolicy::at_boundary` sends the sealed batches, and `resume_when` replaces the yield with a park while bytes the kernel refused wait on a write interest, resumed when they drain, the connection closes or the cancel flag is set. Each suspended walk holds one of its core's `txn::kMaxRegisteredReaders` (4,096; FB-S1) reader-lease slots, and so does each open `READ ONLY` transaction for its whole life (CS, `txn.md` §1), so a 4,097th holder at once on one core - a walk at its head, or a `BEGIN READ ONLY` - is refused `OutOfSpace` rather than read unregistered. A walk inside a `READ ONLY` transaction reads under the transaction's lease and takes no second slot.
- **No preemption.** Signal- or timer-driven preemption is forbidden — it destroys deterministic simulation.
- **Suspension safety.** A coroutine must not be parked while holding a resource that only makes sense within a call — above all a page span (`docs/spec/parser-v2.md` I15's R1). `sched::SetSuspendAudit` is the hook a higher layer installs to answer that, checked in debug builds at every suspension; `exec::InstallSuspendAudit()` is the executor's answer, installed per core on the thread that runs statements: a live page span, a page pin **this thread** holds (`storage::PinsHeldOnThisThread()`, never a store's total, so a peer core's pin on the one pool is not counted), or an open no-refuse window.
- **No work-stealing.** A task created on a core runs and completes on that core. Nothing moves *work* between cores: a core that needs another to act writes shared state and kicks it (§5), and the kicked core's own parked task does the work.
- Task representation: **C++20 stackless coroutines** (`include/kds/sched/coro.hpp`). A wait whose answer arrives later — a lock, a durability wait, another core's decide — is spelled as a coroutine, which is how "wait" is spelled without blocking the reactor or hand-rolling a call chain into a state machine. `Task::Poll()` returning `kSuspended`/`kDone` is a coroutine's resume protocol, so the scheduler needed no change for it. The cost is a heap-allocated frame per coroutine, so this is for *suspendable* work — a statement, a lock or durability wait — and never the per-tuple path.
- **A frame's block is recycled on its thread in a `Release` build** (`sched::CoroFrameCache`, `coro.hpp`; CMake's `KDS_CORO_FRAME_CACHE`, by default on in a `Release` build with no sanitizer and off in every other, where each frame is an allocation of its own and a sanitizer sees a frame used after its destruction; `coro.cpp` refuses the option under ASan or TSan). `Coro::promise_type` alone declares the `operator new` and `operator delete` that reach it; no other type is recycled. Each thread keeps free lists of 16 size classes, 128 bytes apart up to 2,048 bytes, of at most 64 blocks each, with no lock, no atomic and no state another thread reads. A block is one whole allocation of the global allocator's with a 16-byte header naming the cache that made it: a frame above 2,048 bytes, a block past its class's cap, and **a block freed on a thread other than its maker's** go to the global allocator, the last counted, so nothing assumes a frame is freed where it was made (a block that outlived its maker's thread may be kept by a later thread whose cache stands at the dead one's address, which is sound because a block is a whole allocation of its class's size; `coro.hpp`). The count is the freeing thread's: `sys.meta` reads a core's, and a block freed by a thread that is no reactor is counted where nothing reads it. A thread's lists are released at its end. **The bound: a thread keeps at most 1,130,496 bytes idle** (64 blocks of every class, headers included), about 1.1 MiB, a reactor's and any other thread's that frees its own frames. A block the cache does not hold is made by `::operator new` under the same new-handler, so the next bullet's rule is unchanged. The cache holds no clock and no randomness and chooses nothing a statement does: a run with it is the run without it. `sys.meta`'s `sched` section reads the session's core's `sched_coro_frame_recycled`, `sched_coro_frame_global_allocs`, `sched_coro_frame_foreign_frees` and `sched_coro_frame_cached_bytes` (all zero in a build without the cache). The frame is still constructed and destroyed per call; the rule above stands.
- **An allocation failure or an exception that escapes a coroutine stops the process.** Exceptions are not engine logic (`rules.md` §1), but the standard library throws `std::bad_alloc` from every container the engine grows. A server installs a new-handler that aborts at the failed allocation (`kds/base/fail_stop.hpp`), before anything unwinds — `new (std::nothrow)` calls it too, before it would answer null, so a statistics table that cannot be allocated stops a server as any allocation does, and its "goes without" branch serves only a process that installed no handler — an unwind releases latches, and a writeback on another core can then copy a page whose mutation has no log record yet — and `Coro::promise_type::unhandled_exception` names any other exception on stderr and aborts. A coroutine that returned there would complete its statement as `Status::OK()`. What a write leaves behind when interrupted between a page write and its record is not something to continue from, so the rule is one for every statement, and the mount restores from the log what the stop interrupted (`bad_alloc_death_test.cpp`'s mount cell). The held latches protect a path that logs under its holds (`wal.md`, AT-S21); the paths named in `docs/inflight/bugs/records-appended-after-their-page-is-released.md` (closed; `git show d83bd502^:<path>`) release their page before logging, and a stop on one has only the window a crash there already has.

## 4. Scheduling Groups

Purpose: foreground OLTP and background engine work (statistics maintenance, hint-index upkeep) share each core without background work damaging tail latency.

- Every task belongs to exactly one **scheduling group**. Groups: `foreground` (OLTP execution), `maintenance` (stats, hint upkeep), `system` (checkpoint/WAL housekeeping). Groups are engine-defined; adding one is a design change, not a tuning knob.
- Each group has a **share weight**. The scheduler tracks consumed runtime per group (measured via the injected clock) and, past the two floors below, picks the next task from the runnable group with the lowest share-normalized consumed runtime (Seastar-style proportional scheduling). Consumption counters decay periodically so history does not dominate.
- **Two floors under the share law.** Within one reactor iteration a task is polled **at most once** — a task that suspends is not re-polled until the next iteration, and a task submitted by a poll waits for the next iteration — and every group with a task ready when the iteration began is polled **at least once**, whatever its ratio says, in fixed group order (`foreground`, `maintenance`, `system`: a saturated reactor hands the first poll of every iteration to `foreground`, a systematic bias stated rather than hidden). The loop budget is clamped at construction to at least the group count, or the second floor could not hold. The floors exist because a parked coroutine answers `kSuspended` in nanoseconds: without them the loop budget re-polls one parked task up to the budget every iteration, charging every poll to its group, and the group's debt under the share law then starves its own next task. The share law governs everything past one poll per group. **As built that is nothing while a core queues `max_tasks_per_iteration` (64) tasks or fewer**: the loop budget then covers the whole round, every queued task is polled once, and the shares decide only the order inside the round. A background task that is ready every round so takes one poll of every iteration whatever its group's share, and each background producer bounds its own polls and paces itself. **Consequence**: a coroutine chain advances one step per iteration, each iteration paying one `PollReady`.
- **Reactor time spent outside task polls — the WAL drain, the idle block — is charged to no group**, and the gap is readable from outside. `SHOW META` prints `sched_wall_us` (reactor wall clock since its first iteration), `sched_iterations`, and per group `sched_<group>_polled_us`, `sched_<group>_polls` and `sched_<group>_consumed_us`. **Two counters per group, and the distinction is load-bearing**: `consumed_us` is the share law's own input and is *halved periodically* (`MaybeDecayConsumedRuntime`) so history does not dominate the pick, which makes it a scheduling weight and never a total; `polled_us` and `polls` are cumulative and never decay. `SHOW META` also prints `sched_idle_block_us` — wall time inside a `PollReady` this reactor was *allowed* to block in — so `sched_wall_us − Σ sched_*_polled_us − sched_idle_block_us` is the time charged to nobody that was **not** sleep, and a spin is visible as `polls` climbing while `polled_us` does not. An idle block belongs to no group. The counters cost two integer adds per poll, on the poll path. **Since BI-S1 and BI-S5 a reactor also says who held it**: per iteration, the hold - its span less its idle block - with the longest and the counts over 10 ms, 100 ms and 1 s, apart for the iterations a checkpoint run of this core overlapped (`sched_hold_in_run_*`, `sched_hold_out_run_*`); per group the longest single poll and the polls over 10 ms and 100 ms (`sched_<group>_longest_poll_us`, `_polls_over_10ms`, `_polls_over_100ms`); and the longest stretch of one iteration no poll accounts for - timer callbacks, the post-task drain, io handlers (`sched_longest_unpolled_us`, `sched_unpolled_over_100ms`). Two clock reads per iteration and two compares per poll. **Since FZ-S1 each poll's length is a distribution** a group a core (`sys.run_queue_waits`' `poll.<group>` rows and `sys.run_queue_histogram`), and the run queue's wait is cut at its cause - a submission's, a yield's - with a parked task's wait inside the round that resumes it beside them (`sys-views.md` §6.6b): one clock read a round and one for each resume from a park, and four relaxed adds a poll. `sys.meta`'s `sched_*` fields are the reading session's core's, which the placer may move, so a sampler reads the loop's time outside its polls on one core at a time (KG-501); FZ's figures and what they rule out are `wait-events.md`'s `sched.run_queue`.
- **The checkpoint is a `system` task since BI-S2**: the cadence's timer callback submits it and returns, as §6 asks of every timer callback, so a run's time is charged to `system` rather than to no group, and it takes one bounded call per poll. **Every data-file sync a run owes is a park** on the instance's data-sync thread (BI-S4, `storage/data_syncer.hpp`), never a wait on the reactor: the publish's collection sync, the anchor page's, and, when a headerless map changed, the one between the map write's headerless and free halves (`page.md` §5's map write order). **Its stream-latch waits are parks too since CZ-S3** (`wal.md` §11, `instructions/v3.4.0/workorder-cz-checkpoint-roll-wait.md` §8): at its begin record, its end record and its log park's flush the task takes the WAL stream latch with a try, and a busy answer parks it - until a roll's flag clears (a ceiling of 1 s), or for 1 ms on any other holder - by a deadline in the park's predicate, read at the reactor's next turn; after 16 busy answers at a site it takes the blocking entry. Across the park it holds what its existing parks hold: the checkpoint gate's flag and its run report, no page, pin, latch or claim. A sync another caller owes is not the run's: a blocking map flush holds the map write barrier across its own sync, and a run's map half that meets it waits on the reactor until it ends (`known-gaps.md`, Carve and checkpoint stalls).
- **A parked coroutine is not runnable, and the idle policy knows it.** The two floors above are about how a *ready* task is picked; this is about what "ready" means. A task that suspends goes back on its queue, so a queue is not a test of whether there is work; §7 carries the rule and its one hazard.
- **A session's priority is not a group, and the pick inside `foreground` is unchanged** (BL-S4, `server/priority.hpp`): a session declares one of four levels with `SET PRIORITY`, and v0 serves a level by where its transactions run - while a batch-level session (`analytic`, `background`) lives on the instance, the batch levels run on the batch cores and the interactive levels (`transactional`, `normal`) on the rest (§5; `server/load_placer.hpp`) - and by its walk slice (§3). Inside one core every session's statements are `foreground` tasks, picked in FIFO order whatever their levels.
- **Shares are static.** There is no SLO-feedback controller: nothing observes foreground latency and nothing adjusts a group's share at runtime. Relayout code never self-throttles with sleeps (invariant 6).
- Group accounting is core-local. There is no global coordinator.

## 5. Cross-Core Communication

**One mechanism: write-then-kick** (AR0-6-R1). A core that has something
for another writes it into shared state under that state's own latch, then
kicks the destination through the instance's wake registry
(`sched/waker_table.hpp`, §7). The kick carries no payload and no meaning:
a woken reactor learns why from the structure it parks on. **There is no
message and no queue between cores**, and nothing crosses that a kick does
not cover.

Three consumers:

- **The lock table's slot flip** (AU-S2, `txn.md` §5): a decide flips the
  waiter's slot under the partition latch and kicks the waiter's core.
- **The connection handoff** (`include/kds/server/connection_handoff.hpp`),
  built above one core, and its inbox hosted on every core. **D19's
  fallback** (AT-S10c) uses it where `TcpServer::Listen` answers
  `Unsupported` because the platform refuses `SO_REUSEPORT`. There core 0 binds the port alone,
  places each accepted socket on a core round-robin over every core,
  itself included (`NextCore`) - over the interactive cores alone while the
  priority partition is active (BL-S4) - pushes it into that core's inbox under the
  inbox's latch, and kicks it; the destination's reactor runs a parked task
  (`TcpServer::Host`, attached by `CoreRuntime::HostHandedConnections`)
  that takes the inbox and adopts each socket as though it had accepted it.
  The socket travels in the inbox because a kick carries no payload.
  **BL's moves** (BL-S2, BL-S3) use it at every transaction's head: the
  source's reactor stops watching the socket, offers the connection's map
  node - the session, its protocol state and the statement that asked -
  to the destination's inbox and kicks it, and the destination registers
  the socket and runs that statement first (`TcpServer::MoveConnection`,
  `AdoptMoved`). A transaction never crosses: it begins, waits and commits
  on one core. **The placer is `LoadPlacer`** (`server/load_placer.hpp`):
  a session moves to a less-busy core past a margin and a dwell, or from a
  saturated core to one that ran at least two fewer active sessions - one
  whose statement began in an earlier window counted - and,
  while a batch-level session lives on the instance, a session on the
  wrong side of the priority partition - `max(1, cores / 4)` batch cores,
  core 0 first, then the highest-numbered - moves to its side at its next
  head with neither, to the core with the fewest connections of those a
  margin does not tell apart, and a load move never leaves the side. A core whose
  load word is older than `LoadPlacer::kStaleNs` (four 50 ms windows)
  reads as inside a hold and draws no session; that is sound only while an
  idle block stays under three windows, which the build asserts of the
  scheduler's default block (10 ms), the one a server runs (FB-S3).
- **A stop** (AU-S3): the scheduler's stop flag is atomic, and core 0 sets
  a peer's and kicks it; a peer's STOP sets core 0's through the
  instance's hook and kicks it.

**No kick is lost** (EN-S1, `instructions/v3.5.0/workorder-en-two-core-cells.md`).
A kicker sets the destination's idle word pending and writes the eventfd
only when the word it replaced said the destination was blocking; a kick
that lands before the destination blocks - after its last look - leaves the
pending bit, and the destination does not block but re-polls its parked
tasks (§7). Every consumer above is level-triggered - its parked task
re-asks its predicate after every block and after every pending bit - so a
kick that ends no block costs a busy destination nothing but one
non-blocking turn.

**A registry entry leaves with its reactor, and no kicker may be inside
it then.** `~Scheduler` takes its own entry out (`WakeRegistry::Unregister`),
unsynchronised, and its idle word and `Waker` die right after; a
kicker on the teardown thread is ordered by that thread, and the kickers
with a thread of their own - the WAL writer, which kicks parked
committers' cores after each sync and lives until `~WalManager`, and since
DE the page reader's threads, which wake an asker's core after each read
(`storage/thread_disk_queue.hpp`, the disk seam's B-thread) - are stopped first. Every teardown joins the
reactors, then calls `WalManager::StopKicking`, which clears the writer's
registry under the latch each kick round holds (`WalWriter::SetWakeRegistry`,
`wal.md` §3) and so returns only once no kick is in flight and none can
start, then - where the instance built one - `ThreadDiskQueue::Stop`, which
joins the queue's threads, and only
then destroys a runtime: `Expeditor`'s tail and `StopStartedCores` (which
a failed `Start` and the destructor of an instance never run both reach),
and the two-core rig.

## 6. Timers

- Per-core **hierarchical timing wheel** keyed on the injected monotonic clock. No `std::chrono` reads in engine logic (`docs/rules/rules.md` §4); the clock is a scheduler-provided interface.
- **Core 0's periodic maintenance runs out of phase**: each timer `Expeditor` arms for it takes its own offset (`SubmitEvery`'s `phase_ns`), kept by every re-arm, so their callbacks fall due in different turns and a statement waits for one of them, not their sum - unless a stall made several due at once.
- Timer expiry enqueues the waiting task into its scheduling group; expiry order among same-tick timers is FIFO by registration for determinism.

## 7. Idle Policy

When phase 4 finds no runnable task the reactor **blocks**: it raises the
sleeping bit of its idle word and blocks in its I/O backend until an fd, a
timer or a kick ends it (`include/kds/sched/waker.hpp`), unless a kick has
already landed. There is no busy-poll mode.

**The block is accountable.** `SHOW META` prints `sched_idle_blocks`,
`sched_parked_idle_blocks`, `sched_idle_block_us`, `sched_wakes_sent` and
`sched_wakes_received` (§4 for what the duration buys; `command_dispatcher.cpp`
carries each field's reading, the client manual lists none). One of them is a check
rather than a measurement: the instance's `sched_wakes_sent` must equal
the sum of the cores' `sched_wakes_received`.

**The wake, and its one atomic.** One `Waker` (an eventfd) per reactor,
armed by `AttachWakerTable` and registered with that reactor's backend like
any other readable handle. A single-core server attaches one table since
DE, of one entry that only the page reader's threads write to
(`Expeditor`, `publish_load = false`, DE-Q14), so its reactor has a wake
descriptor in its readiness set and writes its idle word around each
block; a single-core build with no page reader - a test, a tool - attaches
no table, arms nothing and pays nothing. The same call registers the reactor
in the instance's one wake registry (`sched/waker_table.hpp`), which is
where every write-then-kick consumer (§5) goes. **The attach point takes an
interface, `WakeRegistry`, and `WakerTable` is its one production
implementation** (AU-S1c, on AV-R1's mark): the seam is the *table*, never
`Waker`, whose `Wake()` stays non-virtual — so the idle word's handshake and
the skip counter have one implementation, and the cost is on the kick path: one
indirect call per cross-core `Kick`. The other implementation is
`SimWakerTable` (`sched/sim_waker_table.hpp`), the two-core rig's: it
wraps a real table, logs `(tick, dst)` per kick and forwards at
`tick + delay(seed, dst, tick)`, where the tick is a counter the rig
advances and never wall time. A kicker wakes **only a destination that is
actually blocking**, because an eventfd write is a syscall on the kicker's
critical path and a busy destination is never asleep. The page reader's
thread ends each read with the same kick.

**The handshake is one word** (EN-S1, `sched/waker_table.hpp`). The
reactor's idle word holds two bits, sleeping and pending. A kick
`fetch_or`s pending and writes the eventfd only if the value it replaced
had sleeping; a reactor about to block `fetch_or`s sleeping and, if the
value it replaced had pending, polls with timeout 0 instead of blocking,
so phase 4 polls every parked task this turn, after the acquiring RMW; once
the poll returns it clears the word, and a pending bit found there counts
the turn as advanced, as a woken reactor's io handler does. Read-modify-writes of one atomic are totally ordered, so of a kick and
a block one comes first and the other sees it: no kick is lost. Before EN
the flag was a relaxed hint, a kick racing the destination into its block
was skipped, and the destination slept the whole block with its event
published (AR0-6-R1's stated price; the census is EN-S0's). The cost: one
RMW on the kicker's path where a load stood, and two on a reactor's path to
a block, which only an iteration about to sleep takes (`timeout_ms != 0`);
a busy reactor and a single core pay nothing new (EN-R2), and a kick to a
busy reactor leaves a pending bit that costs its next block at most two
non-blocking turns.

**A block always has a ceiling.** `max_idle_block_ms` (10 ms) bounds every
idle block, so a wake that is somehow missed costs latency and never
liveness. That is not belt-and-braces; the census below has entries that
depend on it. **`PollReady` is never given a negative timeout** — invariant
7a.

**Parked is not ready.** `IdleTimeoutMs` does not read a non-empty queue as
work to do. A block is permitted only after a full iteration in which
**nothing advanced**: no I/O event, no timer, no task
that completed or executed a line, no task newly submitted, and no work
from the post-task hook. "Executed a line" is `Task::advanced_in_last_poll`
— `CoroTask` answers it from whether the poll resumed the coroutine at all,
and every other task type inherits `true`, so an untracked task keeps the
reactor awake rather than being slept through. The block therefore arrives
one iteration after the last advancing one: the reactor sleeps on evidence
it has collected, never on a prediction.

**The hazard, because it is the one that would make a worse engine.** The
group commit parks on `durable_lsn`, and the only thing that moves it is the
post-task hook running after phase 4 (`expeditor.cpp`). A rule that let the
reactor block between the staging and the hook's sync would put the WAL
drain interval on *every commit* — trading a spin for a durability
regression. That is why `SetPostTaskHook` takes a `std::function<bool()>`
and why both drain sites (`Expeditor`, `CoreRuntime`) answer it through
`WalManager::DrainForIdlePolicy`: a commit was staged and no writer will
kick for it (`StagedCommitIsWork()`, read before the drain clears it - false
once the writer kicks a parked committer instead, BA-R4), or the drain made
the batch's sync itself, as a one-core instance's does while its device is
fast (FA-S4) - the committers that sync covered are parked and no kick is
coming for them.

**The cost of sleeping** falls where the core was idle anyway: a reactor
that spins notices its reply in nanoseconds, and one that sleeps has to be
woken, so a single parked waiter on a host with spare cores pays the wake's
latency; a core with other work does not.

**Every park and what ends it.** This is the table a change to the idle
policy must be checked against: a park with no wake source is
indistinguishable from one that has a wake it never needed.

| Park site | Predicate | What satisfies it | Ends the block? |
|---|---|---|---|
| `CommandDispatcher::DispatchAsync` (**group commit**) | `wal_->IsDurable(lsn) \|\| wal_->stopped()` | the WAL writer's sync, which kicks the parked committer's core (BA-R4, `wal.md` §3), asked for by the post-task hook on **this** core once per iteration (`Expeditor`'s and `CoreRuntime`'s `SetPostTaskHook`), with the drain timer as backstop; **at one core the hook makes the sync itself while the device is fast** and hands it to the writer, who kicks through the table of one entry, once an inline sync ran past 5 ms (FA-S4) | the writer's kick → **wake**; where the hook made the sync itself - no writer kicks (an in-process rig), or a one-core instance's fast device - on-core: nothing to wake, and the hook answers the idle policy that it did work (`WalManager::DrainForIdlePolicy`), or every commit gains a drain interval |
| `tcp_server.cpp` `RunHost` (**D19's handoff**, a peer's hosting task; only where the port cannot be shared) | `handoff->Pending(core)`, or the server gone | core 0's `Offer`, which sets `pending` under the inbox latch and then kicks | the kick → **wake**; an offer racing the reactor into its block leaves the idle word's pending bit, and the reactor re-polls instead of blocking (§5, and above) |
| `BuildRun::Execute` (**a paced gather**, CY-Q31 (a), `plan-stats.md` PS20) | `NowNs() >= resume_at \|\| cancel` | the clock passing `resume_at` (2 ms after the slice began), or the session's cancel flag | nothing wakes it: another event on the core, or the block's ceiling (`max_idle_block_ms`), ends the block, so on an idle core a slice takes up to the ceiling |

Each row is named with what covers it. **Not in the table and owed to it**: the
lock family's three parks (`CommandDispatcher::AwaitWriteBlock`'s `released`,
`AwaitRelationLock`'s `freed` and `AwaitAdvisoryLock`'s `ended` predicates), each
woken by its slot's flip and kick where the refused ask handed one back,
otherwise by a poll. The first two are bounded by the fault net read inside the
predicate; the third by its statement's own deadline, and a cancel ends it.

## 8. Deterministic Simulation

The reactor depends only on injectable interfaces: **I/O backend, clock, RNG, wake registry, idle policy**; a disk request depends on the disk seam (§2), whose simulator backend is B-sim. In simulation:

- All N reactors run **single-threaded**, multiplexed by a simulated scheduler that picks which reactor advances next using a seeded RNG.
- The simulated environment can inject I/O errors and torn writes, delay kicks, and skew per-core clocks.
- A failure reproduces from `(seed, build)` alone. CI runs the simulator across many seeds; any nondeterminism (iteration-order dependence, address-dependent hashing, real-time reads) is a build-rejecting defect.
- Practical consequences: containers used by the scheduler must have deterministic iteration order; hashing must be seed-stable; task IDs are sequential per core, never derived from pointers.

**Where the wake path is covered.** The seed-driven harness under `sim/`
(`scripts/sim.sh`) builds a whole *instance* on crashable in-memory devices
and drives it through `CommandDispatcher`; it constructs **no reactor at
all**, so it has no idle block to interrupt and the wake path has no
representation in it — its role here is a regression gate, not coverage.
The deterministic coverage the wake needs lives in the scheduler suite
(`tests/scheduler_test.cpp`) against the **real** epoll backend, which is
the only place a block exists to be ended — including the composed shape, a
coroutine parked on state only another thread changes and then kicks, on a
reactor that "parked is not ready" has allowed to sleep, with the test
carrying **its own deadline** so a lost wake fails a named assertion rather
than timing out a suite.

**The multi-core harness is a second seed-driven shape, and it has no idle
block either** (`sim/README.md`, `ckdbs-sim-mc`): N `CoreRuntime`s of one
instance turned on one thread - `CoreRuntime::Turn`, one `RunOnce` as that
core, the caller's core restored after it - with the WAL writer's passes
made by the driver (`WalWriter::Threading::kManual`) and every clock one
`ManualClock`. A seed fixes which core turns at every step, so the whole
run reproduces; what it cannot show is a lost wake, because every reactor
runs with `max_idle_block_ms = 0` and polls every parked task each turn.
`CoreRuntime::Run` is `BeginTurns()`, the scheduler's loop and `EndTurns()`;
what `BeginTurns` installs is the thread's, and no server path reaches
`Turn`.

**The two-core rig is the other deterministic shape, and it is deterministic
over less** (`instructions/v3.0.0/workorder-av-two-core-rig.md` AV-R3).
Two real reactors on two threads over one store, one stream and one
`SimWakerTable` (`sched/sim_waker_table.hpp`): what the seed fixes is the
delay each kick draws, as a pure function of `(seed, dst, tick)` with no
stream between draws — so which kicks happen and at which tick is the two
threads' interleaving, which nothing reproduces, and what each of them
costs in ticks is the seed's. A single-threaded driver reproduces the whole
log. A cell that needs a state reached deterministically reaches it by a
barrier, and the rig's tick is advanced by the cell rather than by any
clock, so a held kick ends a real idle block only when the cell says so.

## 9. Invariants

1. One pinned worker thread per core; no thread creation after startup. The threads that are not a core's are started at startup and are the instance's: the WAL writer, the data file's sync thread, and since DE the page reader's four, B-thread's since IO-AA-001-S2 (`storage/thread_disk_queue.hpp`, `ThreadDiskQueue::kPageReadThreads`), at every core count.
2. All scheduler state is core-local but the sleep flag and `Waker` of §7 and, since BL-S1, the core's **load slot** (`sched/core_load.hpp`): above one core the reactor publishes, at its iteration end, the fraction of the last 50 ms window it was busy and spent polling `foreground`, and its queued `foreground` count, for any core to read with relaxed loads; every field has the one writer (beside the slots, since BL-S4, the instance's count of live batch-level sessions has many: `rules.md` §3), a stale value places a transaction on a busier core and never on a wrong one, and at one core nothing is written (`rules.md` §3). `SHOW META` prints each core's slot as `load_c<k>_*`, none at one core, with that core's contention slot beside it as `load_c<k>_waited_<latch>_us` and, since BQ-S1, `load_c<k>_wal_drain_latch_wait_us`, `load_c<k>_wal_roll_blocked_waits` and `load_c<k>_wal_roll_blocked_wait_us`, and since BM-S1 `load_c<k>_visibility_window_lookups`, each absent when 0; slot 0 also carries the threads that declared no core. The scheduler takes no lock. **The reactor is not lock-free, and the exception is named rather than general** (AR0-2): a task appending to the WAL takes the log's latch (`wal.md` §3), a task syncing takes the log device's segment-table lock under it, and a peer's wait on the writer takes the writer's mutex with the latch released. **The enumeration is the invariant** (AO-S8 recounted it against the tree): a lock missing from it is a defect, not a documentation debt. Each carries its order in `rules.md` §3's table and in its own header:

    - the **visibility window latch** (`txn/instance_visibility.hpp`, AN-S1), a leaf;
    - the **page frame's latch word** (`device_page_store.hpp`, `page.md` §6, AM-S1), outer to the WAL stream latch;
    - the **frame-table structure latch** and the **free-map latch** (`device_page_store.hpp`, AM-S2, AM-S3), the second inner to the first and to nothing else;
    - the **data file's growth lock** (`file_page_device.hpp`'s `grow_mu_`, `memory_page_device.hpp`'s `mu_`), inside the device around the allocation;
    - since M2, the **lock table's partition latch** (`txn/lock_table.hpp`, AO-R2) — one `std::mutex` per partition, null at `cores = 1`, taken with no WAL latch and no window latch held and never parked under a page latch (`txn.md` §5), one partition at a time, and released before any park;
    - the lock table's **wait-for latch** (`lock_table.hpp`'s `wait_latch_`), which is deliberately *not* a partition's: the graph spans relations, so an edge is recorded under its own lock and never under the partition the waiter was refused by;
    - since BI-S4 the **data file's sync gate** (`storage/data_syncer.hpp`): `mu_` over its queue state and failure, never held across the device call, and `sync_mu_` around that call, one sync at a time, the innermost lock any caller of it takes; a checkpoint task never holds either across a park - it parks on a ticket, read through atomics - and its thread is the one `sched.md` invariant 1 allows at startup beside the WAL writer;
    - since DE the **disk queue's B-thread lock** (`storage/thread_disk_queue.hpp`): `mu_` over its two queues, statements' and hints', and its run flags (`threaded_` written under it, read without it), taken by a reactor for one push and never held across the device call or the wake; a statement parks on a ticket's atomic, with no lock;
    - and since AT-S5d the **assertion registry's two** (`exec/assertion_check.hpp`, `assertion.md` §6.1): its **directory latch**, which never spans page work and does span the WAL append that describes a header change, and one **chain latch** per assertion, which spans its Bound Cabin's appends. Both null at `cores = 1`; the order is the chain latch, a cabin page's latch, the directory latch, the WAL stream latch.

    `wal/stream.hpp` and `wal/writer.hpp` state the WAL's order. **Three of these orders are stated and not checked** — the page latch's, the lock table's and the assertion registry's — which `rules.md` §3 calls a comment rather than a rule; the free map's is checked in debug by `HoldsLatch`. A subsystem may add another only by stating it in its own spec, with what it serializes and why a core-local alternative was rejected; an unstated lock in the reactor is a defect.
3. Reactor phases execute in the fixed order of §2.
4. Every task yields within its budget; no preemption; no work-stealing.
4a. A queue is not a claim of work: a task parked on a condition is not runnable, and the reactor may sleep while holding one (§7). A task type that cannot tell a park from a yield inherits `advanced_in_last_poll() == true` and keeps the reactor awake — the safe answer, never the accurate-looking one.
5. Every task carries a scheduling-group membership; group pick is share-proportional.
6. Background work is throttled only via group shares, never via ad-hoc sleeps.
7. Cross-core interaction is write-then-kick and nothing else (§5: the lock table's slot flip, D19's connection handoff and a stop): shared state written under its own latch, then the destination kicked. A kick never blocks and cannot fail. **A kick that finds the destination asleep ends its block** (§7); one that races the destination into its block leaves the pending bit, and the destination does not block (§7, EN-S1).
7a. A reactor's idle block is always bounded — `PollReady` is never given a negative timeout — so a missed wake costs latency and never liveness.
8. Engine logic never reads real time, real randomness, or performs direct syscalls; only injected interfaces.

## 10. Open Decisions

The open decisions of this subsystem are unrecorded here.
