# SCHED-AA-001-S0 - the census: every kick, every wait a kick ends, R3's argument for P5's slot, and the readings

By CLA on worktree `wf-sched-aa-001` at `694c0c395`
(`v3.6.16-6-g694c0c395`), workflow mode, auto gate (runner run
1796517073521), 2026-12-06. Work order:
`workorder-sched-aa-001-what-a-woken-task-waits-for.md`; inside this file
`S0`, `R3`, `Q1`, `H1`, `P1` are `SCHED-AA-001-S0`, `-R3`, `-Q1`, `-H1`
and the order's candidate P1. This stage lands documents, a results file
and the spike's rig; **no engine code is landed** (R1, R5): the spike was
applied to a copy of the tree and built there.

Tags: `[source-read]` read at `694c0c395` by CLA or by the census agent
(an `Explore` subagent whose table CLA spot-checked; §1 says which lines
CLA read itself); `[measured]` the results file
`bench/v3.6.16/results-sched-aa-001-s0-v3.6.16-6-g694c0c395.md`;
`[design]` CLA's, unbuilt; `[assumed]` unverified.

## 0. What S0 found

One C02 rep of the spike binary under `DEV-GATED` (120 s + 480 s, eight
cores, `KDS-0019`'s settings; one rep, no arm, no spread), and the census
of §1 to §4. In the order the order asks:

1. **H1 is refuted: a sleeping reactor is not where a woken task waits.**
   From the kick to the task's resume a reactor that was blocking takes
   13.37 µs on the mean for the WAL writer's kick and 6.34 µs for a lock
   release's, against H1's 20 µs. The wake itself, the part a spin would
   remove, is 6.9 µs a parked commit: 5.9 % of `w5_resume` (116.5 µs),
   0.16 % of the commit's wait. **P1, P1h and P2 are dropped** (§7).
2. **The time is at a busy destination.** A kick that finds the reactor
   running takes 288.04 µs (durable) and 245.38 µs (lock) to the resume;
   35.1 % of durable resumes and 33.7 % of lock resumes follow a turn with
   no block. Estimate: about 260 µs and 210 µs of it pass before the round
   that polls the task begins (basis: the busy kick-to-resume less the
   all-resume mean from the round's start; confidence: medium). A running
   foreground poll is the likely holder (`poll.foreground` is 1,240.0 s of
   the 1,315.3 s the reactors were not blocking), which would make it the
   quantity P4 (1) is about; S0 did not read whose poll it was, and the
   busy timings carry biases the sleeping ones do not (the results file's
   §7).
3. **A resumed task has nothing fresh in front of it in its round.** A new
   statement or a yielded body stands before it in under half a percent of
   resumes (0.76 µs and 0.65 µs on the mean); what it waits for inside the
   round is other resumed tasks (26.90 µs and 32.90 µs). **P3 has nothing
   to pass at this cell**, which runs 20 sessions on 8 cores (16 terminals
   and 4 delivery workers, 2.5 a core).
4. **H5 holds.** 32.3 % of the writer's kicks (659,722 of 2,041,275) reach
   a core none of whose waits became durable at that pass; 339,739 blocks
   were ended by a kick after which the round resumed and ran nothing, all
   but 13 of them the writer's, and 98.0 % of those were followed by a
   block. **P5 stays**; what a kick for nothing costs beyond its core's CPU
   is S2's question: in the rounds counted nothing ran, by the counter's
   definition, and the 301,807 such kicks that reached a busy reactor and
   the writer's own thread are not priced.
5. **Every idle block asks for 1 ms** (the drain timer), and 0.30 % of
   resumes follow a block the timeout ended: a ceiling under a millisecond
   has that population to reach and no more.
6. The census (§2, §3): eight kick sites, three of which kick cores for
   which nothing changed (K1, K3, K8); fifteen parks, five of them ended by
   no kick. Two facts the order did not state (§1): a lock waiter on the
   releaser's core gets no kick, and `w5_resume` starts before the kick.
7. R3's argument for P5's slot is §4: the slot is one word, the lowest
   waited LSN, and the fence's argument carries over with "above 0" read as
   "at or below `L`".

## 1. The order's citations, re-read at `694c0c395`

The order was written at `1cd7b5dac`; `dev` moved 21 commits to
`694c0c395` before this stage (BTREE-AB-001's S4 and S5, TXN-AA-003's S0
and S1), and `src/sched/scheduler.cpp` gained the unit stamps
(`include/kds/sched/unit_stamps.hpp`). Every claim stands; the lines moved.

| the order's citation | at `694c0c395` | read by |
|---|---|---|
| `IdleTimeoutMs` returns 0 only while a ready task and an advanced iteration stand (`scheduler.cpp:210`) | `src/sched/scheduler.cpp:211` | CLA |
| else `max_idle_block_ms` capped by the next timer, rounded up to a millisecond (`:212`, `:229-234`) | `:213-236`; the round-up `:232`; the ASH batch caps it as a timer does `:220-225` | CLA |
| the handshake on the reactor's side (`:388-424`) | `:397-413` (raise, and no block on a pending bit), `:438-440` (clear) | CLA |
| `epoll_wait`'s timeout is whole milliseconds (`epoll_io_backend.cpp:88`) | `src/sched/epoll_io_backend.cpp:88`, the `int timeout_ms` of `PollReady` at `:84` | agent |
| every core carries the drain timer (`core_runtime.cpp:433-434`) | `src/server/core_runtime.cpp:436-438`; core 0's `src/server/expeditor.cpp:2715-2716`; the period's default 1 ms `include/kds/server/expeditor.hpp:565`, key `wal_drain_interval_us` | CLA (`core_runtime.cpp`), agent |
| a kick `fetch_or`s pending and writes only where sleeping stood (`waker_table.hpp:136`) | `include/kds/sched/waker_table.hpp:136-147` | CLA |
| the round: once an iteration, a suspended task to the back, a submitted one next round (`RunReadyTasks`' head) | `src/sched/scheduler.cpp:266-343` | CLA |
| the writer kicks after every pass (`writer.cpp:172`), every core with a count above 0 (`:184-196`) | `src/wal/writer.cpp:172`, `:184-196`; the pass that finds nothing to sync returns before it (`:129-132`) | CLA |
| the count is one a parked durability wait and carries no LSN (`writer.hpp:176-181`, `:231-232`; `manager.hpp:500-510`) | `include/kds/wal/writer.hpp:176-182`, `:231-232`; `include/kds/wal/manager.hpp:502-517` | CLA |
| `[record]` a release flips every waiter's slot and kicks each waiter's core once (`lock_table.cpp:407-445`) | `src/txn/lock_table.cpp:407-445`: every waiter flipped `:420`, cores de-duplicated `:439`, **the releasing core itself not kicked** `:438`, the kicks after the partition latch `:426` | CLA |
| `[record]` a `CALL` body runs every statement in one poll (`command_dispatcher.cpp:4812-4893`) | `src/server/command_dispatcher.cpp:4821-4900` in `HandleCall` (from `:4669`): one synchronous dispatch a statement (`:4877-4881`); the body leaves between statements only by returning on a walk pause, a park or a refusal (`:4886`), and the `CALL` is then dispatched again from the statement it stopped at; **no plain yield between statements** | agent; `:4874-4890` CLA |

Two facts the order did not state, both `[source-read]`:

- **A lock waiter on the releaser's own core gets no kick** (`lock_table.cpp:432-438`): the flip is found by that reactor's next round. So a lock hand-off inside one core has no kick-to-poll latency at all; its wait is the rest of the releasing poll and the next round.
- **`w5_resume` starts at the covering sync's return, not at the kick** (`src/wal/manager.cpp:326`, `:393-397`; the sync's end stamped at `src/wal/stream.cpp:155`): between that instant and the kick lie the writer's mutex, the watermark's publish, `done_.notify_all()` and the kick round's own latch (`src/wal/writer.cpp:148-172`, `:187`). `w5_resume` is therefore an upper bound of a commit's kick-to-poll, and FZ-S1's `resumed` (round start to resume, `src/sched/wait_state.cpp:346-355`) is a part of it.

## 2. Every site that kicks a core `[source-read]`

Eight sites reach `WakeRegistry::Kick` or `Wake`; a search for `Kick(` and
`Wake(` under `src/` and `include/` finds no ninth (`WalArchiver::Kick`,
`src/server/wal_archive.cpp:125`, takes no core and is not the registry's).

| | site | thread | published before the kick | cores kicked | a kick for nothing? |
|---|---|---|---|---|---|
| K1 | `CancelRegistry::Cancel`, `include/kds/server/cancel_registry.hpp:57-71` | the reactor that owns the cancel connection | the session's cancel flag, `store(true, release)` `:66`, after the lookup's latch | **every core**, `:68` | yes: one session's flag moved and seven cores are kicked |
| K2 | `ConnectionHandoff::Offer`, `src/server/connection_handoff.cpp:38-48` | the accepting or the source reactor | the inbox push and `pending` under the inbox latch `:40-44` | the one named core | no |
| K3 | `InstanceVisibility::EndCommit`, `src/txn/instance_visibility.cpp:102-123` | the committing core | `pending_commit_bound`, a `seq_cst` store `:111-112` | every core with `ceiling_waiters != 0`, `:119-121` | yes: a waiter another open marker still caps only re-tests (`:116-118`); no waiter's own LSN is read |
| K4 | `LockTable::KickAll`, `src/txn/lock_table.cpp:442-445`, from `WakeWaiters` `:407-427` | the releasing transaction's core | every waiter's slot flipped under the partition latch `:416-421` | each distinct core of a waiter but the releaser's | the predicate turns true for every kicked waiter; **the wake is not a grant** (`:408-414`): of N woken waiters of one unit at most one is granted and the rest re-register |
| K5 | `ThreadDiskQueue::Run`, `src/storage/thread_disk_queue.cpp:58-74` (B-sim: `include/kds/storage/sim_disk_queue.hpp:68-83`) | a page-reader thread | the ticket's `done`, `store(true, release)` `:71` | the asker's core, by `Wake` (the eventfd written whatever the idle word says) | only where the asker left at its deadline or a cancel |
| K6 | `Expeditor::BroadcastShutdown`, `src/server/expeditor.cpp:1799-1815` | the shutdown tail | each scheduler's stop flag | every core | ends blocks, not waits |
| K7 | the peer's stop handler, `src/server/expeditor.cpp:2265-2273` | a peer's reactor | `stop_named_` and core 0's stop flag | core 0 | as K6 |
| K8 | `WalWriter::KickDurableWaiters`, `src/wal/writer.cpp:184-196` | the WAL writer's thread | the watermark, a release CAS under the writer's mutex `:148-159` (or the failure `:163-169`), then a `seq_cst` fence `:192` under the round's latch | **every core whose count is above 0**, `:193-194` | yes: the count carries no LSN, so a core whose every wait is above the new watermark is kicked; and every counted core is kicked after a failed sync, which is owed (the predicate reads `stopped()`) |

C02 under `KDS-0019` runs `disk_queue = ring`, where a page read is
completed on the asking core with no thread and no kick (`sched.md` §2), so
K5 does not fire in the cell.

## 3. Every wait, and what ends it `[source-read]`

Every park is a `co_await sched::WaitUntil{...}` (`include/kds/sched/coro.hpp:578-589`);
the tree has no `WaitFor` site. "No kick" means the wait ends at another
event on its core or at the idle block's ceiling, which a server's drain
timer holds at 1 ms (§1).

| | park | predicate | satisfied by | kicked by | registers |
|---|---|---|---|---|---|
| W1 | group commit's durable wait, `src/server/command_dispatcher.cpp:1383-1399` | `IsDurable(lsn)` or `stopped()` | the WAL writer's sync | K8 | `DurableWait` `:1388` |
| W2 | checkpoint's log park, `src/wal/checkpointer.cpp:1024-1032` | as W1 | the writer | K8 | `DurableWait` `:1028` |
| W3 | checkpoint's busy park, `src/wal/checkpointer.cpp:959-971` | stopped, a deadline (1 ms, or 1 s on a roll), `IsDurable`, the roll's end | the writer, the clock, the roll | K8 at the flush site only (`:1015`); the roll's end and the deadline by nothing | `DurableWait` `:1015`, the flush site only |
| W4 | a row's write-block wait, `src/server/command_dispatcher.cpp:616-631` | on a slot: the slot's flip; with no slot: the holder no longer in flight; on the ceiling: `CeilingCovers`; each or a fault-net deadline | the releasing core; the holder's decide; `EndCommit` | K4 on a slot, K3 on the ceiling; **with no slot nothing kicks** (`:612-614`), nor at the deadline | the lock table's wake slot; `CeilingWait` `:627` |
| W5 | a relation lock's wait, `src/server/command_dispatcher.cpp:1080-1096` | the slot's flip, or the holder's no-progress deadline | the releasing core | K4 | the wake slot |
| W6 | an index build's drain of writers, `src/server/command_dispatcher.cpp:5596-5602` | the slot's flip, a deadline, a cancel | the releasing core | K4; K1 for the cancel | the wake slot |
| W7 | the claim-first re-run's ceiling wait, `src/server/command_dispatcher.cpp:539-544` | `CeilingCovers` or the fault net | another core's `EndCommit` | K3 | `CeilingWait` `:539` |
| W8 | a session's own acknowledged-commit ceiling wait, `src/server/command_dispatcher.cpp:1190-1192` | `CeilingCovers`, no deadline | another core's `EndCommit` | K3 | `CeilingWait` `:1189` |
| W9 | a page read's park: the statement re-run `src/server/command_dispatcher.cpp:875-883`, the forward walk `src/exec/step_vm.cpp:2801`, the reverse walk `:2956` | the ticket's `done`, a deadline, a cancel | a page-reader thread (B-thread) or the core's own ring completion (B-ring) | K5 under B-thread; an fd under B-ring; K1 for the cancel | the ticket carries the core |
| W10 | the handoff host, `src/server/tcp_server.cpp:526-535` | the inbox pending, or the server gone | `Offer` | K2 | none needed |
| W11 | a walk's backpressure park, `src/exec/step_vm.cpp:2868` (`src/server/tcp_server.cpp:808-841`) | the outbox drained, the client gone, a cancel, the transaction ceiling | the core's own socket becoming writable | the fd itself; K1 for the cancel | none |
| W12 | the transaction head's in-flight slot wait, `src/server/command_dispatcher.cpp:1250-1255` | a slot free, or a deadline | a decide on the same core | none needed | none |
| W13 | `purge_wait`'s horizon wait, `src/server/command_dispatcher.cpp:1327-1336` | the epochs or the deleter resolved, or a deadline | other cores' epochs and decides | **nothing** (`:1315-1316`) | none |
| W14 | a paced build's slice interval, `src/server/command_dispatcher.cpp:5394-5401` | the clock, a cancel | the clock | nothing (the spec's row); K1 for the cancel | none |
| W15 | checkpoint: a staged write's completion `src/wal/checkpointer.cpp:867-870`, the data-file sync ticket `:920-926`, the map-busy 1 ms park `:908-911` | the store's writer, the data syncer, the clock | their threads; the clock | **nothing** | none |

What the table says of the order's candidates:

- **The waits a sub-millisecond ceiling (P2) could shorten are the ones nothing kicks**: W3's deadline and roll, W4 with no slot, W13, W14, W15. Each ends today at the next event on its core or at the 1 ms the drain timer leaves. W15 is the checkpoint's, a `system` task; W4 with no slot is a writer waiting on a row whose holder registered no unit (`known-gaps.md`, Locks).
- **`docs/spec/sched.md` §7's table carries three parks and says two more are owed to it.** This table is the census a change to the idle policy must be checked against; S4 restates §7 from it if anything is built (the order's S4 row).
- K1, K3 and K8 kick cores for which nothing changed. K8's count is §6's; K3 fired 32 kicks in the window. K1's count is not read: the spike's `other` (11,011 kicks) is K1, K2, K6 and K7 together.

## 4. R3's argument for a slot that carries an LSN (P5) `[design]`

Written before any spike of P5 runs, as R3 asks. Nothing here is built.

**Today** (`include/kds/wal/writer.hpp:146-152`): a waiter adds itself to
its core's count, crosses a `seq_cst` fence and reads the watermark; the
writer moves the watermark, crosses a `seq_cst` fence and reads the counts.
Of the two, at least one sees the other: the waiter sees the new watermark
and does not park, or the writer sees the count and kicks. The kick is then
not lost to the reactor's block (EN-S1).

**P5's slot.** Each core's slot holds one word: the lowest LSN among the
durability waits parked on that core, or "none". The core's reactor is the
slot's only writer. The writer kicks a core where the slot is not "none"
and the durable mark is above the slot's LSN, the same strict comparison
`IsDurable` makes (`include/kds/wal/durability.hpp:71`) **against the same
mark `IsDurable` reads: the higher of the stream's and the writer's, read
after the writer's fence** (item 7), not the watermark the pass just
published alone.

1. **One word, not a count and an LSN.** A count read above 0 beside an LSN
   written by an earlier or a later registration is a torn pair: the writer
   would read "a waiter" and another wait's LSN and skip a kick it owes. The
   slot is therefore the LSN alone, "none" where no wait is parked; the
   count goes.
2. **The invariant.** While a wait for LSN `L` is registered, the slot's
   value is at or below `L`. A registration lowers the slot or leaves it (a
   store of `min(slot, L)`), and a wait's end stores the minimum over the
   waits that remain; both are single stores by the one thread that owns
   the core's waits, so at every instant the slot is the minimum before the
   store or after it, each at or below every remaining wait's LSN.
3. **The fence, unchanged in form.** A waiter stores the slot, crosses the
   fence, then reads the watermark, at its registration; a later poll of
   its predicate reads the watermark alone, as today
   (`include/kds/wal/writer.hpp:176-179`). The writer stores the watermark, crosses the
   fence, then reads the slot. Take a wait for `L` whose last read of the
   watermark answered "not durable" and a pass that publishes a watermark
   above `L`. The waiter's read missed the publish, so by the two fences
   the writer's read of the slot comes after the waiter's store; by the
   invariant it reads a value at or below `L`, below the watermark, and it
   kicks. The argument is the count's with "above 0" replaced by "at or
   below `L`".
4. **A raise is the one new motion, and it is safe.** When the lowest wait
   ends, the slot rises to the next one's LSN. A writer that reads the old
   value kicks where it need not (a kick for nothing, today's cost); one
   that reads the new value kicks exactly where the next wait is covered.
   Neither skips a kick a registered wait is owed, by the invariant.
5. **A failed sync kicks every core whose slot is not "none"**, whatever
   its LSN: the waiters' predicate reads `stopped()`, and the stream's
   fail-stop is published before the pass returns (`src/wal/writer.cpp:143-146`).
6. **What a later registration reads.** A wait registered after the writer
   read its core's slot reads the watermark itself, after its own fence,
   and sees the publish: R3's sentence, unchanged.
7. **The watermark has two sources, and the writer must compare against
   both.** `WalManager::durable_lsn()` is the higher of the stream's and
   the writer's (`include/kds/wal/manager.hpp:276-280`), and the stream's
   mark moves alone: a roll's `PublishDurable`
   (`src/wal/stream.cpp:180`) and a sync on a caller's stack (`:691`),
   neither with a kick. Today that is covered by accident: the count
   carries no LSN, so the next writer pass to end kicks the core whatever
   its own watermark, and the waiter reads the higher mark. **A slot
   compared against the pass's own watermark would lose that kick** (found
   by the review): a wait for `L` is parked; a pass with target `T0 <= L`
   is in flight; a roll publishes the stream's mark above `L`; the pass
   publishes `T0`, reads the slot, finds `T0 <= L` and does not kick; the
   wait ends at the next pass above `L` or at the block's 1 ms. So P5's
   writer reads, after its fence, the higher of the two marks and compares
   the slot against that. With it, the pass above kicks, as today. What
   stays as today: a stream publish with no writer pass after it kicks
   nobody, and the wait is found at its core's next turn. The window held
   305 `sysio.wal_roll` waits and 1,066 roll-overlapped commits, so the
   case occurs at C02; S2's spike counts it.
8. **Three sites register** (`src/server/command_dispatcher.cpp:1388`,
   `src/wal/checkpointer.cpp:1015`, `:1028`), each with its LSN in scope.
   The checkpoint's two are parks of a `system` task whose LSN may be below
   a commit's parked on the same core; the minimum covers it.
9. **Teardown.** The slot's one-writer rule needs a wait's end to run on
   its core's thread. A frame destroyed at teardown runs it on the teardown
   thread, after the reactors are joined and after `StopKicking` returned
   (`sched.md` §5), so no writer reads the slot then.
10. **What a missed kick would be**: a commit that waits out its core's
    block, at most the drain timer's 1 ms, never a wrong answer (the
    predicate is re-asked at every turn). It is still a defect (R3), and
    EN's two-core cells and a seeded kick-delay cell would be S4's gate for
    it.

Whether P5 is worth a spike at all is H5's reading (§6, §7).

## 5. The spike `[measured]`

Counters only; no reactor, kicker or waiter does anything it did not do
before. 29 edits in 11 files and one header, applied by a script to a
`git archive` copy of `694c0c395` and built `Release` there
(`bench/v3.6.16/archive/sched-aa-001-s0/rig/apply_spike.py`,
`sched_aa_spike.hpp`); the worktree was not modified. Read through a
`sys.meta` section, every figure the instance's.

- **A kick's stamp.** `WakerTable::Kick` reads the clock before the idle
  word's RMW and stores (time, whether the destination was sleeping) into
  the destination's slot for the kick's cause; the first stamp wins until
  the reactor takes it. Causes: the WAL writer's (K8), a lock release's
  (K4), the page reader's (K5), a ceiling lift's (K3), other.
- **The reactor's take.** After every `PollReady` the reactor takes its
  slots. For a stamp that found it sleeping it books kick to `PollReady`'s
  return (`wake_lat`): the eventfd write, the kernel's wake of the thread
  and the return from `epoll_wait`, which is what a spin before the block
  (P1) would remove.
- **A resume's claim.** When a task parked inside a wait scope is resumed
  (`WaitOnPollEnter`'s scoped branch, where FZ-S1 books `resumed`), the
  first resumed task of a cause claims that cause's stamp and books kick to
  resume (`kick_to_poll`, by slept or busy) and, for a slept one,
  `PollReady`'s return to resume (`wake_to_poll`). A stamp no task claimed
  in the round that saw it is counted `unclaimed`.
- **A lock waiter's own slot.** `FlipSlot` stamps the waiter's slot; the
  waiter's resume at W4 books flip to resume, apart for a flip by its own
  core (no kick) and by another (`lock_flip`). Every waiter, not the first.
- **A resumed task's place.** At each resume: the polls before it in its
  round, and the round's time before it spent in polls of other resumed
  tasks (`before_woken`) and in every other poll that ran
  (`before_fresh`: new statements and yielded bodies, which P3 would put
  behind it).
- **The writer's class of a kick.** A durability wait registers its LSN
  (the three sites of §4 item 8) and its core publishes the lowest; at each
  kick the writer classes the core: its lowest wait not under the new
  watermark (**a kick for nothing, by H5's reading**), made durable by this
  pass, or durable before it.
- **An idle block's end.** Timeout, a kick, another descriptor, or both;
  each with the block's length; and, for a block a kick alone ended, whether
  the round then resumed no parked task and ran no other
  (`kick_wake_nothing`) and whether the reactor blocked again within two
  turns.

Limits, each stated where its figure is read: a stamp is first-wins, so of
several kicks of one cause between two takes only the first is timed; a
resume is matched to a kick by cause, not by task; a round that hit the
loop budget may leave a kicked task unpolled (counted,
`rounds_budget_hit`); a histogram's percentile is its bucket's upper bound
(powers of two).

## 6. The readings `[measured]`

Every table, the stamp, the waits and the limits are the results file's
(`bench/v3.6.16/results-sched-aa-001-s0-v3.6.16-6-g694c0c395.md`: its §2
kick to resume, §3 the place in the round, §4 the writer's kicks, §5 the
idle blocks, §6 the waits, §7 the cuts and limits); §0 above carries the
figures the verdicts stand on and they are not tabled a second time here.
One rep of 480 s, eight cores, 20 sessions, 1,270,511 transactions,
1,195,389 parked commits.

**The kicks, for §3's remark.** 4,125,471 in the window (8,595 a second):
the writer's 2,041,276 (45.0 % to a sleeping reactor), a lock release's
2,073,152 (53.5 %), a ceiling lift's 32, the page reader's 0
(`disk_queue = ring`), every other site's 11,011.

**Beside the order's §0** `[measured]`, `KDS-0015`'s rep 1 on v3.6.12,
cited and not compared (another binary, no spike, another day's device):
`w5_resume` 119 to 125 µs there and 116.5 µs here; `sched_rq_resumed`
35.7 µs there and 32.74 µs here; idle 56.5 % in blocks of 142 µs there and
65.7 % in blocks of 187.88 µs here.

## 7. The hypotheses

| | verdict at S0 | on what |
|---|---|---|
| H1 | **refuted** | a sleeping destination's kick-to-resume is 13.37 µs (durable) and 6.34 µs (lock) on the mean, 8.69 µs over both, under the 20 µs H1 names; its p90 is at most 16.38 µs. The durable p99 is at most 262.14 µs: a tail exists, and the hypothesis and its refuter are stated on the mean. `other` (34.64 µs over 3,555 kicks) and `ceiling` (20.38 µs over 9 kicks) read above 20 µs; neither is a cause H1 names |
| H5 | **holds** | 32.3 % of the writer's kicks reach a core none of whose waits became durable at that pass (the bar is a tenth); 98.0 % of the wakes that found nothing are followed by a block |
| H2, H3 | not read; their candidates are dropped | P1, P1h and P2, below |
| H4 | not read (S3's) | S0's readings bear on it: P3 has nothing to pass; the largest part found is at a busy destination, which P4 (1) would bound if a `CALL` body's poll is what runs there (not read) |
| H6 | not read (the close's) | no engine code is landed; 2,092 durable and lock resumes followed a timeout-ended block, and whether any was owed a kick is not read (the spike's `durable` holds the checkpoint's log park, `sysio.wal_write`, 0.64 % of its resumes, beside the commits) |

**Dropped at S0, as the order's S0 row and H1's refuter say:**

- **P1 and P1h** (a spin before the block, whole or holder-scoped). What a
  spin removes is the wake: 10.88 µs for the writer's kick and 5.33 µs for
  a lock release's, 6.9 µs a parked commit and 3.4 µs a lock wait, against
  the verifier's named cost (server CPU from 2.7 toward 4.3 cores, and the
  unpinned writer's CPU). `sched.md` §7's "There is no busy-poll mode" is
  not touched.
- **P2** (a ceiling under a millisecond). H1 refutes its premise with P1's;
  and the resumes a shorter ceiling could reach are 0.30 % of all, 82 % of
  those of no cause the order's candidates name. The parks no kick ends
  (§3: W3's deadline, W4 with no slot, W13, W14, W15) stay at the 1 ms the
  drain timer leaves; nothing here measured one of them as a cost.

**Kept: P5.** H5's count holds. S2 spikes it; its bar is R1's (throughput
or a type's p50 or p99 outside the A/A spread). What a kick for nothing
costs is not read at S0: in the 339,739 rounds counted nothing ran, by the
counter's definition; the 301,807 such kicks that reached a busy reactor,
the extra non-blocking turn after each wake and the writer's own thread are
not priced. S2's slot compares against the higher of the two durable marks
(§4 item 7).

**Not the order's to drop at S0, and what S0 says of them:**

- **P3** (a woken task polled first). At this cell it would reorder nothing:
  a fresh poll stands before a resumed task in under half a percent of
  resumes. `[design]` CLA's proposal: S3 does not spike P3 alone; it is an
  arm only if S3's cell is changed to one with more sessions a core, which
  is the operator's cell to name.
- **P4** (a `CALL` body's poll bounded; holders first). The one part of a
  woken task's wait S0 found large is at a busy destination: 288.04 µs and
  245.38 µs from the kick to the resume, an estimated 260 µs and 210 µs of
  it before the task's round begins (§0 item 2 carries the basis and the
  biases); 35.1 % and 33.7 % of resumes follow a turn with no block. If the
  poll that runs there is a `CALL` body's, that is P4 (1)'s quantity, and
  it is larger than the verifier's reading of (1) ("alone gains nothing")
  allowed for: the verifier priced a new arrival behind a yielded body, not
  a parked task's resume behind a running one. S0 did not read whose poll
  was running, whether it has a statement boundary to pause at, nor what a
  pause adds to the body's holds; S3's spike must read all three before H4
  can be judged.

## 8. Marks under auto gate, and what is next

The order's S0 stops for Q1 to Q3, and Q0 and Q5 are asked at its opening.
The run's prompt has auto gate adopt CLA's proposal where the order
reserves a decision; each mark below is **CLA's proposal, adopted under
auto gate (runner run 1796517073521)**, 2026-12-06, written into the
order's §4, and each is the operator's to reverse.

| | mark | why |
|---|---|---|
| Q0 | opened; **(b)**, through the spikes, for what S0 left standing | the order's proposal (a) was written so that S0 could end candidates first; it ended P1, P1h and P2, kept P5 and found P4 (1)'s quantity. Q4 still stops the build |
| Q1 | **(c)**: P1 is not spiked | H1 is refuted; `sched.md` §7's sentence stands. The order's proposal was (a) for the spike; S0's figures replace it |
| Q2 | **(a), for the spike only** | TXN-AB-001 is written and not opened, so the order's condition for (b) is not met; nothing lands against `sched.md` §4 without the operator's own mark (R6) |
| Q3 | **(a), for the spike only** | the order's proposal is (b) unless Q2 is (a); and §7 above: (1) is the candidate S0's readings point at |
| Q5 | **(b)**, `DEV-GATED` only | the fixed device's rig needs a privileged command the runner's session refuses |
| Q6 | **(a)**, P5 stays here | its question is what a kick costs a reactor and the writer's kick round |

Q4 stays open and is asked at S3's end.

**What is next.** S1 (P1 and P2 as spikes) has no candidate left: it is
void, and its session records it so with nothing built or measured. S2 is
P5's spike under §4's argument. S3 is P4's, with the three readings §7 names.
Nothing in `docs/` moves at this stage: no contract changed.
