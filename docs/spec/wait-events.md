# Wait-event dictionary

What each wait event means, what its parameters hold, what usually makes it
long, and what to do about it. The registry is `include/kds/stats/wait_event.hpp`
(`kWaitEvents`); a name in `sys.wait_event_names` is the public contract and
the numeric id is not (CJ WD2). `tests/wait_event_doc_test.cpp` fails when this
file and the registry disagree on an event's name, class, kind, DB-time flag or
parameter names, so an event cannot be added, renamed or re-parameterised
without this page.

Each section's fields, in this order:

- **Class / Kind / In DB time** — the registry's row. `timed` events book a
  count, a total and a maximum; `counter` events book a count only. Only
  `idle.*` is outside DB time.
- **p1, p2, p3** — the parameter's registry name, then what the engine puts
  there. `(unused)` where the registry names none. A parameter the registry
  names but no site fills yet is written `not filled yet`.
- **Meaning**, **Usual causes**, **Remedies**.
- **Sites** — where the engine books it today, or that it has none.

Reading a wait: `sys.wait_stats` (cumulative, per core), `sys.wait_histogram`
(distribution), `sys.session_waits` and `sys.session_state` (per session),
`sys.ash` (samples) and `ANALYZE`'s `DB time` line (one statement).

### cpu.on_cpu

- **Class:** CPU
- **Kind:** timed
- **In DB time:** yes
- **p1:** (unused)
- **p2:** (unused)
- **p3:** (unused)
- **Meaning:** The task is running on its core. It is a state, kept beside the event table: `sys.wait_stats` carries it as a `cpu.on_cpu` row whose `total_us` is the core's ON_CPU time.
- **Usual causes:** Query execution, parsing, compile, index maintenance.
- **Remedies:** Look at `sys.statement_stats` and `ANALYZE` for the statement's examined rows; an index or a narrower predicate.
- **Sites:** Every poll of a task. The ASH sampler runs between polls, so `sys.ash` never shows ON_CPU (CJ-Q12); CPU shows as RUNNABLE there.

### commit.wal_flush

- **Class:** Commit
- **Kind:** timed
- **In DB time:** yes
- **p1:** target_lsn — the LSN the commit waits to see durable.
- **p2:** durability_class — the effective durability rung as a number: 1 `strict`, 2 `group`, 3 `relaxed`.
- **p3:** group_size — not filled yet, and not known while the wait can be observed: the sync that will release a parked commit has not ended. The syncs that released a core's commits are counted beside the commits (`sys.commit_wait_spans`, `releasing_syncs` and `commits`).
- **Meaning:** A committing statement waits for its record to reach the durable point.
- **Usual causes:** A slow log device sync; many commits queued behind one sync; `strict` durability.
- **Remedies:** A faster log device; `SET DURABILITY group` where the application allows; fewer, larger transactions.
- **Sites:** The commit park in the dispatcher; and the `strict` arm of `WalManager::Commit`, around the sync a commit that is not deferred runs on its own stack - every `strict` commit of a one-core instance, a DDL's on any, a caller's with no reactor (EG-S1); **since FE-S2 (KG-038) two more, neither parking**: a DDL's sync on its statement's stack (`CommandDispatcher::AwaitDdlDurability`, at `strict` and `group`, p1 the log's appended LSN), and a `group` commit's drain and wait on a dispatcher that cannot park (`DispatchAndWait`, p2 2). The second site does not park: it books the time to its core's `sys.wait_stats` row and to the session of the task being polled - a thread bound to no core keeps it in totals no view reads - and `sys.ash`, which samples between polls, never shows it.

**The park's wait is cut into five spans** (`stats/commit_span.hpp`,
`sys.commit_wait_spans`, `sys.commit_wait_span_histogram`, `sys.meta`'s
`commit_wait` section; `sys-views.md` §6.6a). They are booked for the
dispatcher's park alone - the sites that sync on their own stack have no
spans - on the core the commit parked on, when it resumes, and they sum to
the time from just before the park to just after the resume. **Every wait
that parks there is booked, and not every one is a commit record's**: a
`group` commit, a deferred `strict` commit, a `COMMIT` that wrote nothing
waiting for the log to be durable up to what its views saw (`txn.md` §1)
and a `WAYSTONE ON`/`OFF` waiting for its record. Each is cut at the
device write and the device sync that covered the LSN it waited on; the
last two staged no commit, so the drain their `w1_drain` ends at may write
nothing. A parked task destroyed before it resumes books nothing and is
counted in no row:

| span | from, to | what it holds |
|---|---|---|
| `w1_drain` | the park; the core's next drain pass begins | the ready tasks that run before the drain. Where a flush other than that drain began to write the record first - another core's, a ring-full appender's, a roll's seal - the span ends at that write's start and the commit is counted `written_before_drain` |
| `w2_flush` | to the end of the device write that carried the record | the drain's wait on the stream latch, its wait for another thread's write in flight (`wal_flush_wait_outs`, `wal_flush_wait_out_us` in the `contention` tallies), and the write itself (`flush_write`) |
| `w3_sync_wait` | to the start of the device sync whose published durable point covers the record | a sync in flight, the ask and the writer thread's wake. 0 where the drain syncs on its own stack |
| `w4_sync` | that sync, from the syncing thread's call to its return | the device, and the sync gate's wait where two threads sync |
| `w5_resume` | the sync's return; the parked task resumed | the writer's kick, the reactor's block or its queue |

A record already written when its commit parks has `w1_drain` and
`w2_flush` at 0, and one already durable has only `w5_resume`. **A span is
a statistic and decides nothing**: the events are stamped in memory by the
thread that makes each, with no latch, fetch or wait; a commit whose
events were written over before it resumed, or whose wait ended on the
log's stop, books no span and is counted `unattributed` with its whole
wait.

**The data file's syncs are on the same clock** (GE-S1,
`sys.commit_wait_spans`' `data_sync` and `device_sync_beside_data`,
`sys-views.md` §6.6a): a served instance's data syncer stamps each of its
syncs' begin and end on the clock the spans' events are stamped on, and a
log sync whose device call begins while one is in flight, or within
16.384 ms after one ended, is totalled a second time. The share of long
log syncs so begun, against the share of short ones, is what says whether
the data file's syncs lengthen the log's - `w4_sync` and with it
`w3_sync_wait`. The histogram view's `bytes` says what the syncs of each
length covered. Neither decides anything, and neither adds a latch, a
fetch or a wait: a clock read and two loads a log sync, two clock reads a
data-file sync.

### commit.ceiling_wait

- **Class:** Commit
- **Kind:** timed
- **In DB time:** yes
- **p1:** target_lsn — the commit the snapshot ceiling must cover: the session's last acknowledged commit, an advisory key's earlier holders' (`txn.md` §5a), or a busy row's writer's.
- **p2:** (unused)
- **p3:** (unused)
- **Meaning:** A statement waits for the instance's snapshot ceiling to cover a commit. At its head, before its snapshot is minted, the commit is its own session's last acknowledged one, so it sees its own row, and it holds nothing while it waits; or, after an advisory lock's grant, it is the key's earlier holders', and the transaction's locks are held; under `REPEATABLE READ` the granting `LOCK ADVISORY` itself waits for it, before it takes the transaction's view. Mid-statement, the commit is that of a row's writer which a check found busy and which has already released (`WaitForRowWriter`, `foreign-keys.md` §3a, `index.md` §10.2), and the statement holds what it has taken so far.
- **Usual causes:** Another commit's marker held below that commit, typically for a whole `strict` sync; on the mid-statement site the marker can be on the waiter's own core.
- **Remedies:** Look at `commit.wal_flush` on the other cores; the cause is usually there.
- **Sites:** The ceiling park at the head of the dispatcher's statement run, an advisory grant's (`AwaitGrantView`), and its write-block wait when the block names a commit rather than a slot.

### io.page_read

- **Class:** User I/O
- **Kind:** timed
- **In DB time:** yes
- **p1:** page_id — the page being read.
- **p2:** page_class — not filled yet.
- **p3:** core — not filled yet.
- **Meaning:** A foreground page fault read the page from the data file. **Two shapes, one event, one count a read** (DE-R9). Where the read is a blocking `pread` on the reactor, the whole core stalls for its duration (CJ-Q8) and the scope never suspends. Where the read left the reactor (`page.md` §12: a top-level `SELECT`'s descent, a `SELECT`'s walk awaited on a reactor), the event is the statement's park until the page reader has read the page, and the core runs its other sessions meanwhile; the copy into the pool that follows is not counted again, and a refused attempt is not counted at all. Either way the time is booked to the event, not to ON_CPU. A parked read is `io.page_read` whatever its page turns out to be: the park does not know the page's kind.
- **Usual causes:** A buffer pool smaller than the working set; a cold start; a scan over a cold relation.
- **Remedies:** Raise `buffer_pool_frames`; an index that touches fewer pages.
- **Sites:** The device page store's read; the dispatcher's park for a discarded head (`AwaitPageRead`) and its synchronous twin; the walk's park at a leaf; a `WARM` task's park, one for all the pages of a pass and no statement's wait (`page.md` §12.3; `sys.meta`'s `warm_parks` counts them).

### io.var_heap_read

- **Class:** User I/O
- **Kind:** timed
- **In DB time:** yes
- **p1:** page_id
- **p2:** rel_oid — the owning relation, from the page header.
- **p3:** (unused)
- **Meaning:** A page fault whose page turned out to be a var-heap page (a spilled value). Booked as `io.page_read` until the header is read, then renamed. A spilled value's read that left its reactor (`page.md` §12) stays `io.page_read`: the park is booked before any byte is read, and the copy after it books nothing. But a search's park for the vectors of rows it set aside (§12.2 there) is this event, whose pages are known: one event a round, `page_id` the page parked for, and one more for each other page of the round copied into the pool, short once the kernel has read it.
- **Usual causes:** Wide values read through a cold pool.
- **Remedies:** As `io.page_read`; keep hot values inline with a larger `varchar(N)` width.
- **Sites:** The device page store's read, by reclassification; a search's park for the rows it set aside (`ChainRunner::ReadSetAside`).

### io.scan_ring_read

- **Class:** User I/O
- **Kind:** timed
- **In DB time:** yes
- **p1:** page_id
- **p2:** rel_oid — not filled yet.
- **p3:** (unused)
- **Meaning:** A page fault through the scan ring (`FetchHeat::kRing`), the small cyclic frame set that keeps a bulk read from displacing the working set. Its one user is the Cabin controller's build walk; a `SELECT` walk faults as `io.page_read`.
- **Usual causes:** A Cabin build over a relation that is not resident.
- **Remedies:** Usually none: the ring is what keeps the build off the working set. `SET CABIN_OPTIMIZER` stops the builds.
- **Sites:** The device page store's read.

### sysio.writeback

- **Class:** System I/O
- **Kind:** timed
- **In DB time:** yes
- **p1:** page_id
- **p2:** bytes
- **p3:** (unused)
- **Meaning:** A background page writeback.
- **Usual causes:** A device that cannot keep up with the dirty rate.
- **Remedies:** A faster data device.
- **Sites:** None yet: registered, never booked.

### sysio.checkpoint

- **Class:** System I/O
- **Kind:** timed
- **In DB time:** yes
- **p1:** lsn — not filled yet.
- **p2:** bytes — not filled yet.
- **p3:** (unused)
- **Meaning:** A checkpoint run's publish parked on the instance's data-file sync (a step parks on none, `wal.md` §8 item 2). Booked to the checkpoint task, which is a background task with no session.
- **Usual causes:** A large dirty set; a slow data device sync.
- **Remedies:** `checkpoint_interval_ms`; a faster device.
- **Sites:** The checkpointer.

### sysio.wal_write

- **Class:** System I/O
- **Kind:** timed
- **In DB time:** yes
- **p1:** lsn — the LSN the checkpointer waits to see durable.
- **p2:** bytes — not filled yet.
- **p3:** (unused)
- **Meaning:** The checkpointer parked until the log is durable up to a page's LSN, before it may write that page back (write-ahead). Before the park it flushes what is staged with a tried flush - one that writes only where the stream latch and the flush claim are free, and never waits another thread's write out - then asks for a sync and waits (`Checkpointer`'s log park, `TryRequestSyncNow`).
- **Usual causes:** A slow log device sync; pages dirtied by records not yet synced.
- **Remedies:** A faster log device.
- **Sites:** The checkpointer.

### sysio.wal_roll

- **Class:** System I/O
- **Kind:** timed
- **In DB time:** yes
- **p1:** site — the cadence checkpoint's latch site: 1 its begin record, 2 its end record, 3 its log park's flush.
- **p2:** rolling — 1 when a segment roll held the stream latch as the park began, 0 for another holder.
- **p3:** (unused)
- **Meaning:** The cadence checkpoint task found the WAL stream latch held at one of its latch sites and parked instead of waiting on its reactor thread (`wal.md` §6, `sched.md` §4). A park on a roll ends when the roll's flag clears, the log stops or 1 s passes; on any other holder it ends after 1 ms or at the stop. At the flush site it also ends once the task's LSN is durable. Booked to the checkpoint task, which has no session.
- **Usual causes:** A segment roll waiting out the log writer's sync in flight (`workorder-bq-wal-segment-roll.md`); another core's append, flush or detach.
- **Remedies:** A faster log device. The roll's length is BQ's subject; the park only keeps the core's other sessions running through it.
- **Sites:** The checkpointer (`Checkpointer::RunTask`, `ParkOnLog`).

### xcore.step_response

- **Class:** CrossCore
- **Kind:** timed
- **In DB time:** yes
- **p1:** target_core
- **p2:** step_id
- **p3:** (unused)
- **Meaning:** A statement waits for a step running on another core.
- **Usual causes:** A busy peer core.
- **Remedies:** None today.
- **Sites:** None: every statement runs on its session's core, so no remote step exists. Registered so the name is stable.

### xcore.credit

- **Class:** CrossCore
- **Kind:** timed
- **In DB time:** yes
- **p1:** target_core
- **p2:** credits_left
- **p3:** (unused)
- **Meaning:** A cross-core stream waits for flow-control credit.
- **Usual causes:** A slow consumer.
- **Remedies:** None today.
- **Sites:** None, as `xcore.step_response`.

### sched.run_queue

- **Class:** Scheduler
- **Kind:** timed
- **In DB time:** yes
- **p1:** scheduling_group — the group's index (0 `foreground`, 1 `maintenance`, 2 `system`), set when the task is queued.
- **p2:** queue_length — the tasks queued ahead of it in its group when it was queued, parked ones included.
- **p3:** (unused)
- **Meaning:** A runnable task waited for its turn on the core. Also the RUNNABLE state of the ASH sampler.
- **Usual causes:** More runnable tasks than the core can poll; a long step ahead in the queue. **What FZ measured** (`instructions/v3.6.0/workorder-fz-run-queue-wait.md` §8, scenario 5, 1 to 8 cores):
  - The wait a statement grows with the sessions on its core at a like busy fraction (H1, not refuted). It is even across cores at 4 cores and 8 warehouses, where the sessions are even (H2 refuted there; not at 32 warehouses or 8 cores, where the cores' waits spread -29 % to +24 %), and not longer on core 0 (H3 refuted).
  - At `group` it is 0-9 % of an operation's latency, beside the commit's sync at 71-90 %.
  - At `relaxed` it rose to 29 %, because a segment roll's hold on the stream latch (KG-040) blocks every core's polls off CPU.
  - The yield's part is about 1 % of the event or less.
  - The reactors' operating-system run delay is at most 21-25 % of the queued time at 32 and 64 terminals on 4 cores.
- **Remedies:** More cores; `SET PRIORITY` to place analytic work on batch cores. Fewer sessions a core shortens it. FZ-S4 priced the scheduler's own levers and found none whose measured take passes about 0.2 % of the latency at `group`.
- **Not in it:** a statement's wait before its frame is read (KG-502). ASH's `RUNNABLE` rows are this queue, sampled between polls, and read it larger than the event does (KG-255's note).
- **Sites:** The poll hook: the time from becoming runnable to the next poll. **Cut at its cause since FZ-S1** (`sys.run_queue_waits`, `sys-views.md` §6.6b): `submitted`, a task's submission to its first poll, and `yielded`, a yield to its resume, sum to the event's core row. A parked task's wait from the start of the round that resumes it, `resumed`, is booked beside the event it parked on and is not in this one.

### res.eviction_retry

- **Class:** Resource
- **Kind:** timed
- **In DB time:** yes
- **p1:** retry_count
- **p2:** (unused)
- **p3:** (unused)
- **Meaning:** A statement refused a buffer pool frame, having written
  nothing, writes back the pool's dirty queue before it runs again (DX-S2).
  p1 is the re-run's ordinal within the statement.
- **Usual causes:** A pool at its ceiling whose unpinned frames are dirty.
- **Remedies:** Raise `buffer_pool_frames`.
- **Sites:** `CommandDispatcher::PoolRerunDue`, around
  `PageStore::DrainForPressure` (`eviction.md` §3.3).

### res.txn_slot

- **Class:** Resource
- **Kind:** timed
- **In DB time:** yes
- **p1:** core — the core whose in-flight slots were all held.
- **p2:** (unused)
- **p3:** (unused)
- **Meaning:** A `BEGIN`, or an autocommit write, waits for one of its core's 1,024 in-flight transaction slots (`kInFlightSlotsPerCore`): the core already publishes that many open transactions. It is admitted when one of them ends and refused `RESOURCE_EXHAUSTED` at the lock family's fault net (DJ-S3, `txn.md` §4.1).
- **Usual causes:** More than 1,024 sessions of one core inside a transaction at once - transactions held open across client think time, or a burst of sessions the kernel placed on one core.
- **Remedies:** Shorter transactions; fewer sessions inside one at a time (a client pool's size); more cores.
- **Sites:** The dispatcher's wait before it re-runs a statement `Begin` refused for a slot.

### net.send_backpressure

- **Class:** Network
- **Kind:** timed
- **In DB time:** yes
- **p1:** session — not filled yet.
- **p2:** unsent_bytes — not filled yet.
- **p3:** (unused)
- **Meaning:** A streaming `SELECT` parked because the client stopped reading its sealed batches.
- **Usual causes:** A slow or stalled client.
- **Remedies:** Fix the client; `max_rows` to bound delivery.
- **Sites:** The select walk's slice boundary.

### app.lock_wait

- **Class:** Application
- **Kind:** timed
- **In DB time:** yes
- **p1:** holding_trx — the transaction holding what the statement waits for.
- **p2:** (unused)
- **p3:** (unused)
- **Meaning:** A statement waits for another transaction's lock: a row writer's decide, a relation lock, an advisory key, an index drain.
- **Usual causes:** Long transactions; hot rows; DDL against a busy relation.
- **Remedies:** Shorter transactions; find the holder in `p1`, `sys.lock_waits` and, for an advisory key, `sys.advisory_locks`.
- **Sites:** The dispatcher's write-block, relation-lock, advisory-lock and index-drain waits.

### app.horizon_wait

- **Class:** Application
- **Kind:** timed
- **In DB time:** yes
- **p1:** waited_trx — the undecided writer, or the deleter every reader must pass, that the statement waits out; 0 when it waits for older statements' epochs.
- **p2:** (unused)
- **p3:** (unused)
- **Meaning:** An autocommit `INSERT` naming a declared-Keystone heap's deleted key waits for the read horizon to pass the deleter of the tombstone it would retire; a `PURGE DROPPED COLUMNS` waits for a writer's decide, for the read horizon, and for every statement older than the drop to end. Polled, bounded by the 1 s horizon wait (`exec::kPurgeHorizonWaitNs`).
- **Usual causes:** A long-lived reader or open transaction; an undecided writer of a row the statement must write.
- **Remedies:** End the old transaction; retry the statement.
- **Sites:** The horizon wait in the dispatcher (`DispatchAsync`'s `purge_wait` loop).

### app.lock_conflict

- **Class:** Application
- **Kind:** counter
- **In DB time:** yes
- **p1:** rel_oid — not filled yet.
- **p2:** pk — not filled yet.
- **p3:** holding_trx — not filled yet.
- **Meaning:** A lock ask was refused. A count only: the time of any wait that follows is `app.lock_wait`.
- **Usual causes:** Contention on a row or relation.
- **Remedies:** As `app.lock_wait`.
- **Sites:** The two refusal exits of the lock table.

### app.assertion_reservation

- **Class:** Application
- **Kind:** counter
- **In DB time:** yes
- **p1:** assertion_id — not filled yet.
- **p2:** group_key_hash — not filled yet.
- **p3:** (unused)
- **Meaning:** A write met another transaction's reservation in an assertion's group. A count only.
- **Usual causes:** Concurrent writers in one assertion group.
- **Remedies:** Spread writes across groups; shorten transactions.
- **Sites:** The assertion check.

### idle.client

- **Class:** Idle
- **Kind:** timed
- **In DB time:** no
- **p1:** (unused)
- **p2:** (unused)
- **p3:** (unused)
- **Meaning:** A session between statements, waiting on its client. Outside DB time and never sampled (CJ WD6).
- **Usual causes:** Normal operation.
- **Remedies:** None.
- **Sites:** Published when a session is created and, by the poll hook, when its statement ends; no scope books time to it.

### idle.background

- **Class:** Idle
- **Kind:** timed
- **In DB time:** no
- **p1:** (unused)
- **p2:** (unused)
- **p3:** (unused)
- **Meaning:** A background task waiting for work, or background work giving way. Outside DB time. Four sites book it: the server's host loop, parked until a connection is handed to its core or the server stops; a cadence checkpoint run between two steps or two publish batches, parked for its spread (`wal.md` §8 item 2); a `WARM` the disk queue had no room for, before it asks again (`page.md` §12.3); and a `GATHER STATISTICS` walk between two slices, parked for its pace (CY-Q31 (a), `plan-stats.md` PS20) - so a session running a gather reads as idle for most of its walk.
- **Usual causes:** Normal operation.
- **Remedies:** None.
- **Sites:** The server's host loop; `Checkpointer::ParkPaced` (a cadence run's spread); `BuildRun::Execute`'s paced park (a gather); `CommandDispatcher::RunWarm`'s back-off.

## What the events do not cover

Stated at FE-S2 (`instructions/v3.6.0/workorder-fe-what-the-views-do-not-say.md`);
each is how the engine behaves, not a plan.

- **Fields no site fills** (KG-257): a record's `trx_id`, `step_id`,
  `origin_session` and cross-core flag are always 0, and `sys.ash` does not
  show them; `xcore.*`, `res.eviction_retry` and `sysio.writeback` have no
  booking site; a parameter no site fills reads `not filled yet` above.
- **An unscoped park** (KG-258) on a core whose wait scopes are not strict
  is counted in `sys.meta`'s `unscoped_parks`, booked to no event, and
  leaves its task WAITING on `cpu.on_cpu`. A strict core (a Debug build's
  `CoreRuntime`, the multi-core harness) asserts against one.
- **A reactor's idle block ends at the next ASH batch's due time** (FE-S2,
  KG-259), as at a timer's (`Scheduler::IdleTimeoutMs`), so a quiet core's
  batch is not made late by the block.
- **S4, the Cabin controller's wait signal** (WE13, `[EXPERIMENTAL]`,
  KG-264), is counted and shown in the controller's snapshot and read by
  no decision.
