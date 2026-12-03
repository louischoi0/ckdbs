2026-12-02 14:35 UTC

# Static census of `sched::Coro` coroutine functions

Worktree `wf-gd` at `b838f688d` (working tree as it stands; the four modified
files of the tree do not add or remove a `Coro` function). Read-only, by
grep and reading; nothing built or run. Scope: `src/` and `include/` (not
`tests/`, `sim/`, `bench/`).

Method: every line matching `\bCoro\b` in `src include` was classified;
each definition's body was bounded by brace matching and its `co_await` /
`co_return` lines listed, then the bodies that matter were read.

Facts the table rests on:

- `Coro` is lazily started and suspends at its end
  (`include/kds/sched/coro.hpp:109`, `:116`); its promise declares no
  `operator new` (`coro.hpp:72-124`), so a frame is a global-allocator
  allocation unless the compiler elides it (elision: unverified, nothing
  compiled here).
- Awaitable types in `src include`: `AwaitCoro` (`coro.hpp:240-264`,
  `await_ready` always false, `:247`; reached by `operator co_await(Coro&&)`,
  `:266`), `Yield` (`:435-439`, never ready), `WaitUntil` (`:466-477`, ready
  if `pred == nullptr || pred()`), `WaitFor` (`:479-494`, ready if flag set).
  No other `await_ready` / `await_suspend` / `operator co_await` exists in
  `src include`. **`WaitFor` has no user in `src include`** (no `co_await
  sched::WaitFor` line).
- No macro expands to `co_await` or `co_return` (`grep '#define'` with
  either keyword: no hit).
- No lambda returns `Coro` (`grep -- '-> *(sched::)?Coro'`: no hit).
- `co_await` appears in exactly four `.cpp` files: `src/exec/step_vm.cpp`,
  `src/server/command_dispatcher.cpp`, `src/server/tcp_server.cpp`,
  `src/wal/checkpointer.cpp`.

Legend: `c:` child Coro, `Y` = `sched::Yield`, `WU` = `sched::WaitUntil`.
Line numbers after a name are the `co_await` lines. `transitive_class` is
static: `MAY_SUSPEND` means some path can park, not that every path does.

## 1. Coroutine functions (43)

### `src/exec/step_vm.cpp` (20) — all `ChainRunner` members except `ExecuteChain`

Frames of every row here are made and freed by whichever thread drives the
enclosing chain: (a) under `SelectRun::Execute` awaited inside a
`DispatchAsync` task, the session's reactor thread, in `CoroTask::Poll`;
(b) under a synchronous driver (`RunToCompletionAtWalkBoundary`
`step_vm.cpp:151-161`, or `SelectRun::RunInline`
`command_dispatcher.cpp:9929-9941`), the calling thread, made and freed
inside the one call. A child frame is owned by the `AwaitCoro` in its
parent's frame (`coro.hpp:234-239`) and freed when the `co_await`
expression ends, or with the parent.

| name | file:line | direct_class | transitive_class | awaits | callers | made on / freed on |
|---|---|---|---|---|---|---|
| `ChainRunner::Run` | step_vm.cpp:297 | CHILD_ONLY | MAY_SUSPEND | c:`RunStep` 305 | `co_await` in `ExecuteChain` 3969; sync driver `RunToCompletionAtWalkBoundary` in `EvaluateSubChain` 551 | as the section head; at 551 the calling thread, within the call |
| `ChainRunner::RunStep` | step_vm.cpp:631 | CHILD_ONLY | MAY_SUSPEND | c:`RunPointStep` 648; c:`RunCabinStep` 651; c:`RunIndexStep` 654; c:`BuiltWalk` (forwarder) 657; c:`RunReverseWalkStep` 660; c:`RunWalkStep` 666 | `co_await` in `Run` 305; sync driver `RunToCompletionAtWalkBoundary` in `AcceptTupleAt` 3467 (one frame per outer row on a multi-step chain, comment 3465-3466) | as the section head; at 3467 made and freed inside the visitor call |
| `ChainRunner::RunPointStep` | step_vm.cpp:672 | **NONE** | NEVER_SUSPENDS | none (3 `co_return`, 677-680) | `co_await` in `RunStep` 648 only | as its parent |
| `ChainRunner::ServeAllOrWalk` | step_vm.cpp:897 | CHILD_ONLY | MAY_SUSPEND | c:`RunWalkStep` 901, 913, 918; c:`ServeFromCabin` 926 | `co_await` in `RunCoverStep` 949, `RunCabinSetStep` 973 | as its parent |
| `ChainRunner::RunCoverStep` | step_vm.cpp:932 | CHILD_ONLY | MAY_SUSPEND | c:`RunWalkStep` 938; c:`ServeAllOrWalk` 949 | `co_await` in `RunCabinStep` 1021 | as its parent |
| `ChainRunner::RunCabinSetStep` | step_vm.cpp:959 | CHILD_ONLY | MAY_SUSPEND | c:`RunWalkStep` 964, 970; c:`ServeAllOrWalk` 973 | `co_await` in `RunCabinStep` 1024 | as its parent |
| `ChainRunner::RunCabinStep` | step_vm.cpp:1018 | CHILD_ONLY | MAY_SUSPEND | c:`RunCoverStep` 1021; c:`RunCabinSetStep` 1024; c:`MissWalk` (forwarder) 1043, 1080; c:`ServeFromCabin` 1049; c:`WalkAndRecord` 1081 | `co_await` in `RunStep` 651 | as its parent |
| `ChainRunner::WalkAndRecord` | step_vm.cpp:1090 | CHILD_ONLY | MAY_SUSPEND | c:`MissWalk` (forwarder) 1112, 1126, 1139, 1188; c:`RunWalkStep` 1210 | `co_await` in `RunCabinStep` 1081 | as its parent |
| `ChainRunner::WalkAndBuild` | step_vm.cpp:1299 | CHILD_ONLY | MAY_SUSPEND | c:`RunWalkStep` 1306, 1320; c:`ProbeBuild` 1309 | returned by forwarder `BuiltWalk` 997 (awaited at the forwarder's caller) | as its parent |
| `ChainRunner::WalkPrefixAndProbe` | step_vm.cpp:1372 | CHILD_ONLY | MAY_SUSPEND | c:`ProbeBuild` 1379; c:`RunWalkStep` 1405 | returned by forwarder `BuiltWalk` 996 | as its parent |
| `ChainRunner::ProbeBuild` | step_vm.cpp:1460 | **NONE** | NEVER_SUSPENDS | none (7 `co_return`) | `co_await` in `WalkAndBuild` 1309, `WalkPrefixAndProbe` 1379 | as its parent |
| `ChainRunner::RunIndexStep` | step_vm.cpp:1550 | CHILD_ONLY | MAY_SUSPEND | c:`RunReverseOrderedIndexStep` 1554; c:`RunOrderedIndexStep` 1557; c:`RunWalkStep` 1565, 1607, 1630, 1640, 1654, 1659, 1668; c:`YieldAtSliceBoundary` 1822 | `co_await` in `RunStep` 654 | as its parent |
| `ChainRunner::RunOrderedIndexStep` | step_vm.cpp:1990 | CHILD_ONLY | MAY_SUSPEND | c:`RunOrderedDecline` 1993; c:`YieldAtSliceBoundary` 2078 | `co_await` in `RunIndexStep` 1557 | as its parent |
| `ChainRunner::RunReverseOrderedIndexStep` | step_vm.cpp:2096 | CHILD_ONLY | MAY_SUSPEND | c:`RunOrderedDecline` 2099; c:`YieldAtSliceBoundary` 2160 | `co_await` in `RunIndexStep` 1554 | as its parent |
| `ChainRunner::RunOrderedDecline` | step_vm.cpp:2243 | CHILD_ONLY | MAY_SUSPEND | c:`RunWalkStep` 2247 | `co_await` in `RunOrderedIndexStep` 1993, `RunReverseOrderedIndexStep` 2099 | as its parent |
| `ChainRunner::ServeFromCabin` | step_vm.cpp:2316 | **NONE** | NEVER_SUSPENDS | none (5 `co_return`) | `co_await` in `ServeAllOrWalk` 926, `RunCabinStep` 1049 | as its parent |
| `ChainRunner::RunWalkStep` | step_vm.cpp:2461 | SUSPENDS | MAY_SUSPEND | WU 2762 (page read handed off, `slice_->hand_page`); c:`YieldAtSliceBoundary` 2802 (only when `outermost && slice_ != nullptr && SliceSpent`, 2801) | `co_await` in `RunStep` 666, `ServeAllOrWalk` 901/913/918, `RunCoverStep` 938, `RunCabinSetStep` 964/970, `WalkAndRecord` 1210, `WalkAndBuild` 1306/1320, `WalkPrefixAndProbe` 1405, `RunIndexStep` 1565/1607/1630/1640/1654/1659/1668, `RunOrderedDecline` 2247; returned by forwarders `BuiltWalk` 994, `MissWalk` 1014 | as its parent |
| `ChainRunner::YieldAtSliceBoundary` | step_vm.cpp:2823 | SUSPENDS | MAY_SUSPEND | WU 2829 (`slice_->resume_when`) or Y 2831 — one of the two on every call that passes `TakeCancel` at 2825 | `co_await` in `RunIndexStep` 1822, `RunOrderedIndexStep` 2078, `RunReverseOrderedIndexStep` 2160, `RunWalkStep` 2802, `RunReverseWalkStep` 2956 | as its parent |
| `ChainRunner::RunReverseWalkStep` | step_vm.cpp:2879 | SUSPENDS | MAY_SUSPEND | WU 2917; c:`YieldAtSliceBoundary` 2956 | `co_await` in `RunStep` 660 | as its parent |
| `exec::(anon)::ExecuteChain` | step_vm.cpp:3922 | CHILD_ONLY | MAY_SUSPEND | c:`ChainRunner::Run` 3969 | returned by forwarder `ExecuteAsync` 3981 (awaited in `SelectRun::Execute`); sync driver `RunToCompletionAtWalkBoundary` in `exec::Execute` 3991 | forwarder path: as `SelectRun::Execute`; `exec::Execute`: the calling thread, within the call |

### `src/server/command_dispatcher.cpp` (12)

| name | file:line | direct_class | transitive_class | awaits | callers | made on / freed on |
|---|---|---|---|---|---|---|
| `CommandDispatcher::AwaitWriteBlock` | command_dispatcher.cpp:420 | SUSPENDS | MAY_SUSPEND | WU 539 (`covered`); WU 626 (`released`) | `co_await` in `AwaitStatementWaits` 764 | session's reactor thread, in `Poll`; freed at the end of the `co_await` or with the task |
| `CommandDispatcher::AwaitStatementWaits` | command_dispatcher.cpp:741 | CHILD_ONLY | MAY_SUSPEND | c:`AwaitPageRead` 754; c:`AwaitWalkPause` 760; c:`AwaitWriteBlock` 764; c:`AwaitRelationLock` 768; c:`CompleteSelect` 787; c:`CompleteBuild` 792 — every one conditional | `co_await` in `DispatchAsync` 1208, 1240, 1277, 1319 | same |
| `CommandDispatcher::AwaitPageRead` | command_dispatcher.cpp:834 | SUSPENDS | MAY_SUSPEND | WU 864 (`read`); returns before it if `BeginMissRerun` gives no page (848) | `co_await` in `AwaitStatementWaits` 754 | same |
| `CommandDispatcher::AwaitWalkPause` | command_dispatcher.cpp:937 | SUSPENDS | MAY_SUSPEND | Y 959; returns before it on a cancel (958) | `co_await` in `AwaitStatementWaits` 760 | same |
| `CommandDispatcher::AwaitRelationLock` | command_dispatcher.cpp:978 | SUSPENDS | MAY_SUSPEND | WU 1077 (`freed`) | `co_await` in `AwaitStatementWaits` 768 | same |
| `CommandDispatcher::DispatchAsync` | command_dispatcher.cpp:1126 | SUSPENDS | MAY_SUSPEND | WU 1173 (ceiling, conditional 1170); c:`AwaitStatementWaits` 1208 (unconditional), 1240, 1277, 1319; WU 1234 (slot); Y 1272 (re-run); WU 1309 (purge horizon); WU 1370 (group commit, conditional 1348) | **task root**: `MakeCoroTask(kForeground, ...)` in `TcpServer::SubmitStatement` tcp_server.cpp:840-843, submitted 847. No other caller in `src include` | made on the session's reactor thread (`SubmitStatement` is reached from `DrainFrames` 764, `DrainCommands` 1034, `AdoptMoved` 903 — io handlers and the host task of that reactor); freed by the reactor that polled it to `kDone` (scheduler.cpp:325), or by `DiscardTasks` (see §2) |
| `BuildRun::Drain` (base, virtual) | command_dispatcher.cpp:5266 | **NONE** | NEVER_SUSPENDS | none (`co_return Status::OK()` 5268) | `co_await` in `BuildRun::Execute` 5306 (virtual dispatch) | as `BuildRun::Execute` |
| `BuildRun::Execute` | command_dispatcher.cpp:5302 | SUSPENDS | MAY_SUSPEND | c:`Drain` 5306 (virtual: base or `IndexBuildRun::Drain`); WU 5334 (paced) or Y 5336 per slice | `co_await` in `CompleteBuild` 6348 | session's reactor thread |
| `IndexBuildRun::Drain` | command_dispatcher.cpp:5472 | SUSPENDS | MAY_SUSPEND | WU 5535 (`freed`) | via the virtual call at 5306 | same |
| `CommandDispatcher::CompleteBuild` | command_dispatcher.cpp:6344 | CHILD_ONLY | MAY_SUSPEND | c:`BuildRun::Execute` 6348 | `co_await` in `AwaitStatementWaits` 792 | same |
| `SelectRun::Execute` | command_dispatcher.cpp:9818 | CHILD_ONLY | MAY_SUSPEND | c:`exec::ExecuteAsync` (forwarder to `ExecuteChain`) 9834 (aggregate arm), 9908 (plain arm) | `co_await` in `CompleteSelect` 10023; sync driver `SelectRun::RunInline` 9931-9940 (`TryResumeDeepest` loop), called from `SelectBody` 14011 and `RunToEnd` 14821 | under `CompleteSelect`: reactor thread, in `Poll`; under `RunInline`: the dispatching thread, made at 9931 and freed when `walk` leaves scope at 9941 |
| `CommandDispatcher::CompleteSelect` | command_dispatcher.cpp:10015 | CHILD_ONLY | MAY_SUSPEND | c:`SelectRun::Execute` 10023 | `co_await` in `AwaitStatementWaits` 787 | session's reactor thread |

### `src/server/tcp_server.cpp` (1)

| name | file:line | direct_class | transitive_class | awaits | callers | made on / freed on |
|---|---|---|---|---|---|---|
| `TcpServer::RunHost` (static) | tcp_server.cpp:519 | SUSPENDS | MAY_SUSPEND | WU 531 (`ready`), in a `while (true)` | **task root**: `MakeCoroTask(kSystem, RunHost(...))` in `TcpServer::Host` 514-515 | made on whatever thread calls `Host`: expeditor.cpp:2350 (core 0), core_runtime.cpp:547 and :564 under a `CurrentCoreGuard` "wherever called from" (core_runtime.cpp:543) — **the calling thread is undetermined** from these files (a startup thread is possible; not traced further). Freed at `kDone` on the reactor (the frame returns at 533 when `server == nullptr`) or by `DiscardTasks` |

### `src/wal/checkpointer.cpp` (10)

All ten run inside the one `RunTask` task; frames are made on the reactor
that polls it and freed there, or by `DiscardTasks`.

| name | file:line | direct_class | transitive_class | awaits | callers | made on / freed on |
|---|---|---|---|---|---|---|
| `Checkpointer::RunTask` | checkpointer.cpp:548 | SUSPENDS | MAY_SUSPEND | c:`CollectSliced` 586, 733; c:`ParkOnBusy` 605, 709; Y 610, 679, 745; c:`ParkOnLog` 618, 667, 716; c:`WriteOffReactor` 641; c:`WriteForPublish` 741, 783; c:`TryMapHalf` 753, 763; c:`ParkOnDataSyncTicket` 759; c:`ParkOnDataSync` 773, 787 | **task root**: `MakeCoroTask(kSystem, RunTask(...))` in `Checkpointer::SubmitRun` 544-545 | made in a `SubmitEvery` timer callback of the reactor that runs it (core_runtime.cpp:462-464; expeditor.cpp:2364-2366, core 0); freed at `kDone` on that reactor, or by `DiscardTasks`. An abandoned run is not destroyed: `++task_generation_` (checkpointer.cpp:1064) makes the frame return at its next poll |
| `Checkpointer::CollectSliced` | checkpointer.cpp:814 | SUSPENDS | MAY_SUSPEND | Y 824 | `co_await` in `RunTask` 586, 733 | checkpoint task's reactor |
| `Checkpointer::WriteOffReactor` | checkpointer.cpp:831 | SUSPENDS | MAY_SUSPEND | WU 855 (`done`) | `co_await` in `RunTask` 641, `WriteForPublish` 925 | same |
| `Checkpointer::TryMapHalf` | checkpointer.cpp:871 | CHILD_ONLY | MAY_SUSPEND | c:`ParkBriefly` 886 | `co_await` in `RunTask` 753, 763 | same |
| `Checkpointer::ParkBriefly` | checkpointer.cpp:891 | SUSPENDS | MAY_SUSPEND | WU 896 (`ended`) | `co_await` in `TryMapHalf` 886 | same |
| `Checkpointer::ParkOnDataSync` | checkpointer.cpp:901 | CHILD_ONLY | MAY_SUSPEND | c:`ParkOnDataSyncTicket` 902 (the whole body) | `co_await` in `RunTask` 773, 787 | same |
| `Checkpointer::ParkOnDataSyncTicket` | checkpointer.cpp:905 | SUSPENDS | MAY_SUSPEND | WU 911 (`synced`) | `co_await` in `RunTask` 759, `ParkOnDataSync` 902 | same |
| `Checkpointer::WriteForPublish` | checkpointer.cpp:920 | CHILD_ONLY | MAY_SUSPEND | c:`WriteOffReactor` 925; c:`ParkOnLog` 936 | `co_await` in `RunTask` 741, 783 | same |
| `Checkpointer::ParkOnBusy` | checkpointer.cpp:941 | SUSPENDS | MAY_SUSPEND | WU 956 (`ended`) | `co_await` in `RunTask` 605, 709, `ParkOnLog` 1001 | same |
| `Checkpointer::ParkOnLog` | checkpointer.cpp:964 | SUSPENDS | MAY_SUSPEND | c:`ParkOnBusy` 1001; WU 1017 (`durable`) | `co_await` in `RunTask` 618, 667, 716, `WriteForPublish` 936 | same |

`Checkpointer::RunToCompletion` (checkpointer.cpp:493) is **not** a
coroutine driver: it loops the synchronous `Step()` (505-513). It is called
from `RunGated` 533 and mount_recovery.cpp:374.

### Forwarders returning `Coro` with no frame of their own (3)

| name | file:line | returns | callers |
|---|---|---|---|
| `ChainRunner::BuiltWalk` | step_vm.cpp:991 | `RunWalkStep` 994, `WalkPrefixAndProbe` 996, `WalkAndBuild` 997 | `co_await` in `RunStep` 657; `MissWalk` 1015 |
| `ChainRunner::MissWalk` | step_vm.cpp:1012 | `RunWalkStep` 1014, `BuiltWalk` 1015 | `co_await` in `RunCabinStep` 1043, 1080; `WalkAndRecord` 1112, 1126, 1139, 1188 |
| `exec::ExecuteAsync` | step_vm.cpp:3976 (decl step_vm.hpp:448) | `ExecuteChain` 3981 | `co_await` in `SelectRun::Execute` 9834, 9908 |

### Counts

| class | count |
|---|---|
| direct `NONE` | 4 — `RunPointStep`, `ProbeBuild`, `ServeFromCabin`, `BuildRun::Drain` (base) |
| direct `CHILD_ONLY` | 21 |
| direct `SUSPENDS` | 18 |
| transitive `NEVER_SUSPENDS` | 4 (the `NONE` four; every `CHILD_ONLY` function reaches a suspender statically) |
| transitive `MAY_SUSPEND` | 39 |

Notes on the classes:

- The call graph has no cycle among coroutines through `co_await`: the
  executor's recursion over steps goes through the **synchronous** driver
  at `AcceptTupleAt` (step_vm.cpp:3467), not through a `co_await`. That is
  also why a `NONE` function is not "leaf": `RunPointStep` calls
  `AcceptByKey` (680), and a deeper step under it is a fresh `RunStep`
  frame driven inline. The bodies of `ProbeBuild` and `ServeFromCabin` were
  checked for `co_await` only (none between 1460-1549 and 2316-2460); what
  they call synchronously was not read.
- Statically `MAY_SUSPEND` is path-insensitive. `RunStep` on the
  `kLookup`/`kProbe` arm (636-648) awaits only `RunPointStep` or returns a
  plain call, so that path never parks; `YieldAtSliceBoundary` is reached
  only with a slice policy (`slice_ != nullptr`, e.g. 2801), which
  `exec::Execute` does not pass (3987-3993).

## 2. Task roots, destruction and threads

- **Three task roots**: `DispatchAsync` (tcp_server.cpp:840-847),
  `RunHost` (tcp_server.cpp:514-515), `RunTask` (checkpointer.cpp:544-545).
  `MakeCoroTask` is `std::make_unique<CoroTask>` (coro.hpp:424-427); the
  task takes the frame (`coro.Release()`, coro.hpp:315) and destroys it in
  `~CoroTask` (coro.hpp:324-326).
- **Finished task**: `Scheduler::RunOnce`'s `poll_one` holds the task in a
  local `TaskPtr`; on `kDone` it is not re-queued and the `unique_ptr`
  destructor runs there (scheduler.cpp:290-325) — the reactor's own thread.
  `on_done_` runs just before, inside `Poll` (coro.hpp:387).
- **Dropped task**: `Scheduler::DiscardTasks` clears every ready queue
  (scheduler.hpp:280-282), called from `~CoreRuntime` (core_runtime.cpp:41).
  That destructor's own comment says the Expeditor calls it on a peer **from
  core 0's thread** on the way down (core_runtime.cpp:30-34), so a frame
  suspended at shutdown can be freed on a thread other than the one that
  made it. `scheduler.hpp:279` allows it "the reactor's own thread, or none,
  after `Run` has returned". Who discards core 0's own tasks: not traced
  (unverified).
- **A Scheduler has no cross-core inbox** (scheduler.hpp:25-28) and
  `Submit` is owner-thread only (scheduler.hpp:30-33): a queued task never
  changes scheduler.
- **A connection moves with no live frame**: `DrainFrames` calls
  `MoveConnection` and returns at tcp_server.cpp:760-761, before
  `SubmitStatement` at 764; the destination calls `SubmitStatement` in
  `AdoptMoved` (tcp_server.cpp:903), which is where the `DispatchAsync`
  frame is first made. The comment at 748-751 states no statement of the
  connection runs at that point; the `head` condition above line 745 was
  not read (unverified beyond the comment).
- **Sync-driven frames** never leave their caller: `Coro` by value in
  `RunToCompletionAtWalkBoundary` (step_vm.cpp:151) and the local `walk` in
  `RunInline` (command_dispatcher.cpp:9931) are destroyed by `~Coro`
  (coro.hpp:139) at scope exit.

## A. `CommandDispatcher::AwaitStatementWaits` (command_dispatcher.cpp:741-794)

Arms, in order, exactly as written:

| line | condition | action |
|---|---|---|
| 753 | `out->page_wait.has_value()` | `co_await AwaitPageRead`, `continue` |
| 759 | `out->walk_pause` | `co_await AwaitWalkPause`, `continue` |
| 763 | `out->write_block.has_value()` | `co_await AwaitWriteBlock`, `continue` |
| 767 | `out->lock_wait.has_value()` | `co_await AwaitRelationLock`, `continue` |
| 771 | none of the four | `break` out of the `for (;;)` at 750 |
| 780 | unconditional call `EndStrandedPark(session or autocommit_session_, out)`; it returns at once unless `waiting.parked_write().has_value()` (881-882), else refuses the parked write (883-892) | plain call, no await |
| 787 | `out->select_run != nullptr` | `co_await CompleteSelect` |
| 792 | `out->build_run != nullptr` | `co_await CompleteBuild` |
| 793 | — | `co_return Status::OK()` |

So the tested set is: `page_wait`, `walk_pause`, `write_block`,
`lock_wait`, the session's `parked_write` (inside `EndStrandedPark`),
`select_run`, `build_run`. Nothing else. `slot_wait`, `purge_wait`,
`pending_lsn`, `poison_withheld` and the structural/pool re-run are tested
in `DispatchAsync` (1226, 1296, 1340/1348, 1283, 1268-1269), not here.

Call sites (all in `DispatchAsync`; no other in `src include`):

| line | conditional? |
|---|---|
| 1208 | **unconditional** — every statement |
| 1240 | inside `if (out->slot_wait && ...)` / `while` (1226-1228), after a re-dispatch |
| 1277 | inside the re-run loop, only past `StructuralRerunDue \|\| PoolRerunDue` (1268-1271) |
| 1319 | inside `if (out->purge_wait.has_value() ...)` / `while` (1296-1298) |

Empty outcome: the function awaits nothing and re-dispatches nothing. Its
work is four field tests, the `EndStrandedPark` call (one
`parked_write().has_value()` test), two pointer tests and the `co_return`.
What it still costs is structural, not in its body: the call at 1208 makes a
coroutine frame, `AwaitCoro::await_ready` is always false (coro.hpp:247) so
`DispatchAsync` suspends, and `CoroTask::Poll` takes two more turns of its
loop (resume the child, then resume the parent; coro.hpp:346-375) — inside
the same `Poll`, with nothing parked.

Discrepancy to note: the comment at command_dispatcher.cpp:1201-1202 says
"The frame is allocated only where there is something to wait for", while
the call at 1208 is unconditional. Whether the compiler elides that frame
is unverified.

## B. `RunPointStep` (step_vm.cpp:672-681)

- **No `co_await`.** Three `co_return`s: 677, 678, 680. It is a coroutine
  only by those, so every call makes a frame that runs to its end on its
  first resume.
- **One caller**: `RunStep`, `co_return co_await RunPointStep(...)` at 648,
  on the `kLookup`/`kProbe` arm when the step has no key set (643) and no
  embedded probe (644-645).
- Arms of `RunStep` (631-667):

| line | arm | kind |
|---|---|---|
| 632 | `stopped_` → `co_return OK` | no call |
| 634 | `EmitRow()` | plain `Status` call |
| 643 | `RunKeySetStep` | plain `Status` function (def 692), not a coroutine |
| 645 | `RunEmbeddedProbeStep` | called without `co_await`, so a plain function (definition not read) |
| 648 | `RunPointStep` | **Coro, NONE** |
| 651 | `RunCabinStep` | Coro, CHILD_ONLY |
| 654 | `RunIndexStep` | Coro, CHILD_ONLY |
| 657 | `BuiltWalk` | forwarder → `RunWalkStep` / `WalkPrefixAndProbe` / `WalkAndBuild` |
| 660 | `RunReverseWalkStep` | Coro, SUSPENDS |
| 666 | `RunWalkStep` | Coro, SUSPENDS |

  `RunPointStep` is the only `NONE` Coro `RunStep` awaits directly. The
  other `NONE` Coros in the executor are one level down: `ServeFromCabin`
  (awaited at 926 and 1049) and `ProbeBuild` (1309, 1379).
- `RunStep` itself is `NONE`-like on the paths 632, 634, 643, 645: those
  return without awaiting.

## C. Per-statement heap objects beside the frames (KWP statement path)

Identified by reading; the KWP session code (`conn.kwp`, portals, frame
buffers) was **not** read, so this list is not exhaustive.

| what | file:line | per statement? |
|---|---|---|
| `CoroTask` — `std::make_unique<CoroTask>` via `MakeCoroTask` | coro.hpp:426, called tcp_server.cpp:840 | every statement |
| `DoneFn` `[this, client_fd]` (a pointer and an `int`, 16 bytes with padding) | tcp_server.cpp:843 | every statement; fits a 16-byte small buffer, so no allocation on libstdc++ (which standard library the build uses: unverified) |
| `conn.stream.ship` `[this, client_fd]`, `conn.stream.resume_when` `[this, client_fd]` | tcp_server.cpp:782, 804 | re-assigned for every KWP statement; same 16-byte capture, same remark |
| `std::make_shared<SelectRun>` | command_dispatcher.cpp:13352 (`HandleSelect`) | every `SELECT` reaching `HandleSelect` (that every KWP `SELECT` does: unverified) |
| `std::make_shared<SelectRun>` | command_dispatcher.cpp:15111 (`WalkForLayer`) | query-layer walks |
| `std::make_unique<SelectScratch>` | command_dispatcher.cpp:9679-9680 | only when `select_scratch_pool_` is empty; otherwise pooled (9681-9683), returned in `~SelectRun` (9687) |
| `visit` (`exec::RowSink`, a `std::function`, step_vm.hpp:60) capturing `this`, `&scratch` and `render` by value (`render` captures `this`, 9854) — three pointers, 24 bytes | command_dispatcher.cpp:9864-9865 | every plain `SELECT`; exceeds a 16-byte small buffer, so it allocates on libstdc++ (unverified which library) |
| aggregate `visit` `[&fold]` (8 bytes) | command_dispatcher.cpp:9828-9829 | aggregated `SELECT`; fits |
| `std::make_unique<exec::Aggregator>` | command_dispatcher.cpp:9780 | aggregated run (pooling around it not read) |
| `slice_.at_boundary` `[this]` | command_dispatcher.cpp:9843, 9899 | fits |
| `page_read_` `[this]`, `slice_.hand_page` `[this]` | command_dispatcher.cpp:9720, 9724 (`ParkAtReads`) | only under `CompleteSelect` (10022) with a threaded page reader (9717); fit |
| wait predicates: `covered` `[this, bound]` 1171; `freed` `[this, deadline_ns]` 1229; `durable` `[this, lsn]` 1361 | command_dispatcher.cpp | only on their wait paths; 16 bytes each |
| `read` `[this, &ticket, deadline_ns, cancel]` (32 bytes) | command_dispatcher.cpp:856-859 | only on a page-read park; allocates |
| `cleared` `[this, wait, deadline_ns]` | command_dispatcher.cpp:1302 | only on a `PURGE` horizon wait; allocates |
| other `make_shared<...Run>`: `GatherRun` 6269, `IndexBuildRun` 6398, `AssertionBuildRun` 7635, `TransitionBuildRun` 7722, `PurgeIndexRun` 21202, `PurgeColumnsRun` 21586 | command_dispatcher.cpp | their own statements only |

Frames a point `SELECT` makes, by reading the path: `DispatchAsync`
(tcp_server.cpp:842) and `AwaitStatementWaits` (1208) on the task; then,
because a descent is run inline at the head (`SelectBody`,
command_dispatcher.cpp:14004-14011, `!may_park_ || descends`),
`SelectRun::Execute` (9931), `ExecuteChain` (through the forwarder, 9908),
`ChainRunner::Run` (3969), `RunStep` (305), `RunPointStep` (648) under
`RunInline`'s synchronous driver. **Seven frames, of which none on this
path can park** (the five under `RunInline` would be refused a park at
9935-9938). A single-step chain makes no per-row frame (`AcceptTupleAt`
calls `EmitRow` directly, step_vm.cpp:3460-3464); a multi-step chain makes
one `RunStep` frame per outer row (3465-3467) plus the arm it awaits. A
walk `SELECT` under `may_park_` is handed on (14013-14016) and adds
`CompleteSelect` (787).

## D. Counts per file

| file | coroutine functions | forwarders | `grep -rn 'sched::Coro\b' src include` | what the difference is |
|---|---|---|---|---|
| src/exec/step_vm.cpp | 20 | 3 | 24 | + the `sched::Coro coro` parameter of `RunToCompletionAtWalkBoundary` (151) |
| src/server/command_dispatcher.cpp | 12 | 0 | 16 | + 3 in-class declarations (5242, 5403, 9735) + the local `sched::Coro walk` (9931) |
| src/server/tcp_server.cpp | 1 | 0 | 1 | — |
| src/wal/checkpointer.cpp | 10 | 0 | 10 | — |
| include/kds/exec/step_vm.hpp | 0 | 0 | 1 | declaration of `ExecuteAsync` (448) |
| include/kds/server/command_dispatcher.hpp | 0 | 0 | 8 | declarations (817, 1103, 1122, 1134, 2389, 2394, 3497, 3514) |
| include/kds/server/tcp_server.hpp | 0 | 0 | 1 | declaration of `RunHost` (536) |
| include/kds/wal/checkpointer.hpp | 0 | 0 | 10 | declarations (664-720) |
| **total** | **43** | **3** | **71** | 46 definitions (43 coroutines + 3 forwarders) + 20 header declarations + 3 class-body declarations + 2 non-function uses (a parameter, a local) |

`include/kds/sched/coro.hpp` does not match that grep (inside `namespace
kds::sched` the type is spelled `Coro`); it defines no coroutine function.

## Not verified

- Whether any frame allocation is elided by the compiler (nothing built).
- Which standard library the build links, hence the small-buffer size the
  `std::function` rows assume.
- The thread that calls `TcpServer::Host` on a peer core, and who discards
  core 0's queued tasks at shutdown.
- What `ProbeBuild` and `ServeFromCabin` call synchronously.
- That every KWP `SELECT` reaches `HandleSelect`; the KWP session's own
  allocations.
