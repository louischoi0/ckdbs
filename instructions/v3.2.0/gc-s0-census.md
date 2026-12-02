# GC-S0 - the census: the commit path as read, and what existing results say of the commit's wait

Census by CLA in workflow mode on worktree `wf-gc` at `e6205c898`
(`v3.5.3-280-ge6205c898`, `origin/dev`), 2026-12-02, for
`workorder-gc-commit-wait-outside-the-sync.md` §6's GC-S0. **Nothing was
measured**: Part 1 is the source as read at `e6205c898`, Part 2 is
arithmetic over results files and archived raw files already in the tree.
Every `path:line` below is at `e6205c898` unless it says otherwise.

Tags: `[source-read]` read in the tree; `[measured]` a figure quoted from
a results file; `[computed]` CLA's arithmetic over archived raw files
(`bench/v3.5.3/archive/gc/s0/s0-census-calc.py`, `-calc2.py`, `-calc3.py`,
each run as `python3 -I <script> bench/v3.5.3/archive/fn`); `[design]`
CLA's, unbuilt; `[assumed]` unverified.

## Part 1. The commit path as read `[source-read]`

### 1.1 The order's §0 and §1 at the opening commit

The order's citations were written at `b423f5463`; `e6205c898` is five
commits later (GB's stages). **Every line the order's §0 table and §1 cite
under `src/wal/`, `src/sched/`, `include/kds/sched/` and
`src/server/expeditor.cpp` reads as cited**; the commit's park is
`src/server/command_dispatcher.cpp:1349-1366` as cited. One correction of
a figure, not of a line: §0 says "KDS at `0868f4032`"; the engine measured
in FN-S2 and FN-S3 is `a25bdd434`'s and `0868f4032` adds the harness
(`bench/v3.5.3/results-fn-s2-floor-cores4-v3.5.3-154-g0868f4032.md:3-6`).

### 1.2 Who flushes, who waits a flush out, who asks the writer

| function | call site | reached from | thread | what it holds at the call |
|---|---|---|---|---|
| `WalStream::Flush` (`src/wal/stream.cpp:510`), blocking | `src/wal/manager.cpp:123` (`FlushMaybeTried`, no `busy`) | `WalManager::Flush` (`:114`, tests only); **`AppendThrough`'s ring-full drain (`:432`)**, for every append: a data mutation's, and a commit's, an abort's and a staged `strict` commit's (`:494`, `:542`, `:551`) | the appending statement's reactor, any core | **what the appender holds**: a data mutation's page latches (an insert logs under the holds that placed it); nothing for a commit or an abort record. No stream latch |
| | `src/wal/manager.cpp:198` | `WalManager::Sync`, attached | an attached core's reactor | nothing of the log's |
| | `src/wal/manager.cpp:282` (`RequestSyncNowMaybeTried`, no `busy`) | `DrainOnce` (`:663`, `:665`, `:687`); the checkpoint's blocking ask (`src/wal/checkpointer.cpp:988`); `AwaitSeenDurable` (`src/server/command_dispatcher.cpp:17813`); the Waystone opt-in's park (`:19528`) | a core's reactor: the post-task hook, the 1 ms drain timer, or a statement's own stack | nothing |
| | `src/wal/stream.cpp:617` (`WalStream::Sync`) | every owner-arm `WalManager::Sync` (`manager.cpp:235`): at one core the inline `group` sync and the `strict` commit (`:517`); **at any core count core 0's `EnsureDurable`** (the writeback gate, a synchronous checkpoint's end) **and `SyncAll`** (a DDL, backup); `DrainOnce` on a manager with no writer (`:664`) | core 0's reactor, or a test's thread | whatever its caller holds; the sync itself passes the stream's sync gate, the writer's too |
| `WalStream::TryFlush` (`:523`) | `manager.cpp:123`, `:282` with `busy` | the cadence checkpoint alone: its log park (`src/wal/checkpointer.cpp:984`, `TryRequestSyncNow`) and its tried appends' ring-full drain (`checkpointer.cpp:49`, `:434`, then `manager.cpp:432`) | the checkpointing core's reactor | nothing; busy, the park asks the writer for `flushed_lsn()` as it stands, and after 16 busy answers a run (`kLatchTries`) it asks with the blocking form (`:988`) |
| `WalStream::WaitOutFlushInFlight` (`:578`), the `std::this_thread::yield` loop (`:579`) | `:519` | `Flush`, after an attempt that found the claim taken | every thread of the rows above | **no latch** |
| | `:346` | `DetachBelow` (the recycle), reached only by an untried `RecycleBelow` (`manager.cpp:155`) | the thread running a checkpoint's publish: an untried checkpoint (the mount's completion, a synchronous one), or the cadence checkpoint's after 16 skipped tried recycles in a row (`src/server/superblock_checkpoint_anchor.cpp:199`, `kRecycleSkipBound`). The writer thread's reclaim does not come here (`writer.cpp:191-195`) | **the stream latch**: every appender waits behind it |
| | `:585` | `FlushLocked`, from `SealLocked` (`:384`, `:403`) and `Roll` (`:277`) | an appender that rolls; `AppendAndSeal` (backup's `STOP`, `src/server/backup.cpp:332`) | **the stream latch** |
| `WalWriter::RequestSync` (`src/wal/writer.cpp:16`) | `manager.cpp:294` | `RequestSyncNowMaybeTried`: every row above that reaches `:282` | a core's reactor | nothing; the writer's mutex is taken empty to wake (`writer.cpp:29-32`) |
| | `writer.cpp:37` | `WalWriter::EnsureDurable`, whose one caller is the attached `WalManager::Sync` (`manager.cpp:204`): a peer core's `EnsureDurable` (the writeback gate, the deferred-`strict` flush at `src/server/command_dispatcher.cpp:1839`) and `SyncAll` (a DDL) | that core's reactor, **blocked on the writer's condition variable** (`writer.cpp:49`) | whatever its caller holds |

Three facts the table carries and the order's §1 does not:

- **A ring-full appender flushes under its page latches and asks the
  writer for nothing** (`manager.cpp:432`). Its write may carry another
  core's commit record; the ask that covers that record is still the
  parked commit's own core's (`:282`, `:294`).
- **Every drain pass with a commit pending takes the stream latch and
  waits out a flush in flight, even where the ring is empty**
  (`manager.cpp:278-282`: "The stream's flush, never `Flush()`'s
  empty-ring early-out"; `stream.cpp:548-552` tests the claim before the
  ring). So W2's spin is paid by a core whose record another core's write
  is carrying, not only by a core with bytes to write.
- **A flush under the latch waits a flush out too** (`:346`, `:585`): a
  roll or a detach that meets a write in flight spins holding the latch
  every appender needs.
- **Core 0's reactor makes device syncs above one core** (`:617`'s row),
  through the gate the writer's pass takes: a sync of core 0's can stand
  ahead of the writer's at the gate.

### 1.3 What a clock, a threshold or a yield decides on the commit path today (GC-R3 (a), GC-Q9)

| what | value | where | what it decides | which cores |
|---|---|---|---|---|
| the wait-out's yield | no bound | `src/wal/stream.cpp:579` | when a flush that found another's write in flight claims | all |
| the inline sync's budget | `kInlineSyncBudgetNs` 5 ms | `include/kds/wal/manager.hpp:454`, `src/wal/manager.cpp:554-599` | whether a `group` drain syncs on core 0 or asks the writer | **one core only** (FA-S4; GC-Q9 leaves it) |
| the hand-off run and its doubling | `kGroupHandoffSyncs` 64, to `kMaxGroupHandoffSyncs` 16,384; `kInlineForgiveRun` 1,024; `kProbeWaits` 8 | `manager.hpp:455-458` | how many syncs the writer keeps after a slow inline one | one core only |
| the drain's timer | `wal_drain_interval_ns` 1 ms | `include/kds/server/expeditor.hpp:536`, `src/server/core_runtime.cpp:433-442` (`SubmitEvery`) | a drain pass on a core that runs no task | all |
| `relaxed`'s flush interval | `relaxed_flush_interval_ns` 10 ms | `include/kds/wal/manager.hpp:119` | D3's tick: when a `relaxed` core's bytes are asked for | all, `relaxed` only |
| an iteration's task cap | `max_tasks_per_iteration` 64 | `include/kds/sched/scheduler.hpp:57` | how many ready tasks run before the post-task hook (the drain) and the parked tasks' predicates | all |
| the idle block's cap | `max_idle_block_ms` 10 | `include/kds/sched/scheduler.hpp:78`, `src/sched/scheduler.cpp:204-226` | how long a reactor with nothing ready blocks unless an fd, a timer or a kick ends it. **On a served core the block is at most the drain timer's remaining time, rounded up to 1 ms** (`IdleTimeoutMs` shortens it to the next timer's deadline, and every core arms the 1 ms drain timer); 10 ms only where no timer is armed | all |
| the checkpoint's tries | `kLatchTries` 16 a site a run | `src/wal/checkpointer.cpp:983-988` | when the cadence checkpoint's log park stops trying and asks with the blocking form, which waits a flush out on its reactor | the checkpointing core |
| the recycle's skips | `kRecycleSkipBound` 16 | `include/kds/server/superblock_checkpoint_anchor.hpp:149` | when a detach stops trying and waits a flush out holding the stream latch | the checkpointing core |
| the ring-full drain's attempts | `kRingDrainAttempts` 4 | `src/wal/manager.cpp:25` | when an appender that cannot make room stops the log | all |
| the dispatcher's yields | - | `src/server/command_dispatcher.cpp:1843`, `:1890` | blocking paths of a synchronous dispatcher; no reactor's commit takes them | none on a served commit |

**Above one core no measured threshold and no adaptive state decides a
parked `group` commit's flush and ask.** Two fixed bounds of the scheduler
decide when a core reaches its drain - the 64-task iteration and the 1 ms
drain timer - and one spin decides when a flush that met another's write
claims: `stream.cpp:579`, the "spin or yield" GC-R3 (a) names.

### 1.4 What the simulator does with a flush (§1's `[assumed]`)

**The assumption holds.** `ckdbs-sim-mc` chooses one actor a step - a
core's turn, the writer's pass, a client's send (`sim/mc_loop.cpp:332-349`)
- and a flush's claim, device write and release all run inside the one
core's turn that called it. **No schedule has a write in flight while
another core runs**, so `WaitOutFlushInFlight` never finds a claim and
`FlushAttempt`'s `again` path is never taken under a seed. GC-R3 (c)'s
"a flush's write is two steps" is therefore new simulator surface, and
GC-S3's first task. One actor is wider than its name: an attached `Sync`
runs the manual writer's passes inside the calling core's turn
(`writer.cpp:39-42`), so "the writer's pass" also happens inside a core's
turn, and the two-step flush has to hold there too.

### 1.5 Today's bound in events (GC-R3 (b))

A commit appends its record ending at `L` and parks until
`durable_lsn() > L`. Stated in the four events GC-R3 (a) names:

- **Writes.** A flush that claims after the append swaps the ring whole
  (`stream.cpp:557-561`), so it carries the record. **At most one write
  ends after the append without carrying it - the one in flight at the
  append - and no write begins after the append without carrying it.**
- **Syncs.** Every device sync of the log passes the stream's sync gate
  (`stream.cpp:121`), which the writer's pass, the owner's
  `WalStream::Sync` (core 0 at any core count, §1.2) and a roll's sync
  (`:168`) share. A writer pass reads its target once and publishes that
  target and no more (`writer.cpp:112`, `:127-131`), and syncs only above
  its durable point (`:122`); every ask is a value of `flushed_lsn()`. So
  after the append a target below the record is one of three watermarks,
  each above the one before: the request pending at the append,
  `flushed_lsn` as it stood at the append (any ask whose flush attempt
  took the latch before the append and whose read came after it - a
  drain's on any core, a tried ask), and the end of the write in flight
  at the append (that flusher's ask). **At most one writer pass in flight
  at the append and three more may begin without covering the record, on
  every path.** Beside them an owner's `WalStream::Sync` that straddled
  the append adds at most one sync that does not cover, a thread that
  runs it, and can hold the gate ahead of the covering pass. A roll after
  the append covers and publishes (`stream.cpp:168-169`; `durable_lsn()`
  is the larger of the stream's and the writer's points), so a roll can
  end the wait with no writer pass. A blocking ask whose flush attempt
  takes the latch after the append covers: `Flush` retries until it
  claims or finds no claim (`:510-521`).
- **After the covering ask**, at most one writer pass that does not cover
  is in flight, with at most one owner's sync ahead of it at the gate; the
  next writer pass covers (the order's W3).

**What no event bounds** is when the covering write begins and when the
covering ask is made. Both wait for a thread to reach its flush: the
write for any core's drain, checkpoint or ring-full appender; the ask for
the parked commit's own core's drain where the write was a ring-full
appender's or the cadence checkpoint's. A core reaches its drain after the
ready tasks of its iteration (up to 64) or at the 1 ms timer; a drain
that meets a claim spins (§1.2). So today's bound is small in events and
open in turns: **the wait's size is how long the threads that make those
events take to reach them**, which is W1, W2's spin, W3's wake and W5.
Nothing asserts either half today; GC-S3's candidates state theirs as a
debug assertion and a simulator verdict.

### 1.6 What the engine already counts of each span

| span | counted today | published | missing |
|---|---|---|---|
| W1 | `contention_drain_passes_pending` (a count) | `sys.meta` | the time from a park to the drain |
| W2 | the drain's stream-latch wait (`kWalDrainLatchWaitNs`, `src/wal/manager.cpp:607-616`) | `sys.meta`, `load_c<k>_wal_drain_latch_wait_us` | the wait-out's time; the device write's time |
| W3 | `contention_syncs_writer` (a count) | `sys.meta` | the time from the ask to the sync's start |
| W4 | each device sync's time, summed (`sync_totals_.tail_ns`, `rest_ns`, `src/wal/stream.cpp:137-141`) | **no**: `sys.meta` prints the three counts and not the two times (`src/server/command_dispatcher.cpp:2894-2900`) | a per-sync distribution |
| W5 | nothing (FZ-Q2 unbuilt) | - | all of it |
| whole | `commit.wal_flush` count, total, histogram a core | `sys.wait_stats`, `sys.wait_histogram` | `p3`, the group's size |

## Part 2. What existing results say `[measured]`, `[computed]`

Read-only, by a census run of this session at `e6205c898`; the source
lines it cites were read in the working tree at that commit.

### 2.0 Summary of findings

1. **No file in the tree carries the operator's two figures together.**
   The nearest single file is
   `bench/v3.5.1/results-core-scaling-sync-v3.5.1-121-g46d7334b4.md`
   (a sync of at most 0.49 ms, derived; `commit.wal_flush` 5.2 to 8.4 ms a
   wait at 32 terminals; "mostly a queue behind something that is not the
   sync"). The sync's range matches `EQ-S2`'s traced syncs (63 to 757 us).
   No scenario-5 cell's mean wait reaches 15 ms; the highest is 9.7 to
   9.9 ms.
2. **No FN cell measured the device sync's own duration (W4).** The engine
   accumulates it (`sync_totals_.tail_ns`, `rest_ns`) and does not publish
   it.
3. **The mean hides a distribution with its median under 0.5 ms.** In the
   five FN-S3a KDS cells, the only ones with a wait histogram, 42 to 70 %
   of `commit.wal_flush` waits end under 512 us and carry 1 to 3 % of the
   summed wait; waits of 8.2 ms and over are 12 to 27 % of the waits and
   carry an estimated 85 to 90 % of the time.
4. **A second mode sits at 8.2 to 16.4 ms** (9 to 20 % of waits, 20 to
   43 % of the time). The reactor's idle block is not it: a served core's
   block is capped by its 1 ms drain timer (§1.3). What has that size is a
   device stall of about 10 ms that PostgreSQL's write kinds show too, or
   the run delay of a reactor or the writer on shared CPUs. Nothing
   separates them today.
5. **The cells are not stationary.** Inside one 30 s mix the device syncs
   a second range from 66 to 5,565 (4 cores, 32 warehouses, 32 terminals)
   and from 0 to 6,140 over all twelve cells; the slow seconds (under
   1,000 syncs) hold 1 to 39 % of the commits and 6 to 84 % of the summed
   wait.

### 2.A. The report the operator cites

The operator's words: a sync of 0.1 to 0.7 ms beside a mean wait of 5 to
15 ms, and "most of the commit wait arises outside the disk fsync"
(`instructions/v3.2.0/raft-marks-2026-12-02.md:9`).

**Result: no exact match.** A search of `bench/`, `docs/` and
`instructions/v3.2.0/` for "0.1 to 0.7", "100 to 700 us", "5 to 15 ms"
and their variants returns only the order and its raft mark. Candidates,
nearest first:

| # | file | lines | sync figure | wait figure | closeness |
|---|---|---|---|---|---|
| 1 | `bench/v3.5.1/results-core-scaling-sync-v3.5.1-121-g46d7334b4.md` | 104-113, 117-122, 127-130, 214 | "at most 490 us a sync (derived: 1 s / 2,041; the sync's own duration was not measured)" at gA4; by the same arithmetic 0.59 ms at gB4 (1,689 syncs/s) and 0.90 ms at gB16 (1,111) | `commit.wal_flush` "mean one": 2,111 us (4 cores, 8 terminals), 5,240 us (4 cores, 32), 8,306 us (16 cores, 32), 8,436 us (`strict`, 16 cores, 32) | **Best match for the claim.** It is the one file that states the conclusion: "The 16-core cell's commit wait (8.3 ms a sync) is mostly a queue behind something that is not the sync" (:127-130). Sync 0.49 to 0.90 ms against 0.1 to 0.7; wait 5.2 to 8.4 ms against 5 to 15. The sync figure is a period bound, not a duration |
| 2 | `bench/v3.5.3/results-fn-s3-floor-cores8-v3.5.3-154-g0868f4032.md` | 66-72, 180-190 | 1,007 to 2,344 syncs a second: a period of 0.43 to 0.99 ms | "a commit at 32 terminals waits 5.0 to 9.7 ms for its flush" (:72); per cell 4,978, 5,295, 6,216, 9,723 us | Same size; the order's §0 names it. A period, not a duration |
| 3 | `bench/v3.5.3/results-fn-s2-floor-cores4-v3.5.3-154-g0868f4032.md` | 68-78, 185-195 | "a sync completes every 0.43 to 0.45 ms" (:72-73); 2,225 to 3,523 syncs a second = 0.28 to 0.45 ms | 3.8 to 4.0 ms at 32 terminals (3,863, 3,775, 4,040, 3,844 us); 974 and 1,517 us at 8 | Sync period inside the operator's range; the wait is below 5 ms |
| 4 | `bench/v3.5.1/results-eq-s2-flush-attribution-v3.5.1-86-g7328873d0.md` | 84-90, 108-110 | **A measured sync duration**, under `strace` (inflated): whole sync p0 63 us to p99 757 us (mix 63 / 241 / 248 / 390 / 584 us; `payment` 357 / 370 / 376 / 456 / 757 us); one `fdatasync` call 49 to 236 us; untraced micro-benchmark 120.3 us for one dirty file | none (one terminal, `strict`, one core: 358.5 us a commit) | **Best match for "0.1 to 0.7 ms"** (0.06 to 0.76 ms). Carries no 5 to 15 ms wait. Measured before ET narrowed the sync to one `fdatasync` |
| 5 | `bench/v3.5.2/results-fa-s4-commit-and-carve-v3.5.2-10-ged0ffce03.md` | 28-29, 65-76 | "Its log sync ran from 0.14 ms to tens of milliseconds between adjacent passes"; `strict` one-core mean commit wait (the inline sync) 139 to 141 us and 327 to 365 us by round | `strict-c4` 355 to 1,003 us | A measured sync of 0.14 to 0.37 ms; no wait of 5 ms |
| 6 | `bench/v3.5.3/results-fn-s3a-round-trip-cores4-v3.5.3-174-ga110d5e0c.md` | 105-111, 115-121 | none | `commit.wal_flush` 4,072 to 7,387 us an operation; 4,603 to 7,612 us a wait `[computed]` from `archive/fn/s3a/*/window.json` | The wait's size; the only cells with a wait histogram (§2.B.4) |
| 7 | `bench/v3.5.1/results-pg-core-scaling-v3.5.1-124-g23e092f1b.md` | 83-92, 112-123 | PostgreSQL's `fsync`s a second 1,724 to 3,686: a period of 0.27 to 0.58 ms, "drifted by up to 2.1x between runs of one configuration on one device" | none of KDS's | The device's rate under another engine |
| 8 | `bench/v3.5.1/results-core-scaling-v3.5.1-120-g4ca8ec4ea.md` | 128-137, 149-152 | none | "mean one" 5,403 to 7,569 us at 32 terminals (2 to 16 cores) | The wait's size, the earliest file |
| 9 | `bench/v3.5.3/results-fx-s0-v3.5.3-246-g74aa16870.md` | §3, file lines 74-109 | none | `group`, one core, a bulk writer beside a probe: `commit.wal_flush` 2,734 waits, 163.7 s = 59.9 ms a wait `[computed]` | Above the range; another workload |

- **How close, in one line.** Candidate 1 gives the conclusion and both
  magnitudes, with the sync as a derived upper bound. Candidate 4 gives a
  measured sync in the operator's range and no wait. A reading that takes
  the sync from 4 or 5 and the wait from 1 to 3 reproduces "0.1 to 0.7 ms
  against 5 to 9.7 ms".
- **The upper end, 15 ms, is in no cell's mean.** Sizes near it: per-second
  means of 12 to 45 ms inside slow seconds (§2.B.3), and FN-S3a's mean
  *latency* of 14.94 ms at an added 200 us round trip (:94), which is not
  a wait.
- **Unverified:** whether the operator's report is a file outside the tree
  (a claude.ai session's answer, for one). Check: ask the operator.

### 2.B. What existing figures say of H1 to H7

#### 2.B.1 What FN's `samples.jsonl` holds

Every line of every `samples.jsonl` under `bench/v3.5.3/archive/fn/`
(s2, s3, s3a, s4: 18 files, 0 error lines) has exactly these 12 fields
`[computed]`:

`wal_syncs`, `wal_interval_syncs`, `wal_group_commits`,
`wal_group_batches`, `wal_sync_segments`, `wal_sync_synced`,
`wal_append_lsn`, `wal_durable_lsn`, `wal_rolls`, `cwf_n`, `cwf_us`, `t`.

- Source: `bench/v3.5.3/archive/fn/sampler.py:15-16` (`KEYS`), `:33-36`
  (`cwf_*` is `sys.wait_stats`' NULL-core row of `commit.wal_flush`).
  1 Hz, from a core-0 session, from server start (the load is in the
  file).
- `wal_group_commits` and `wal_group_batches` are **core 0's alone**
  (`src/server/command_dispatcher.cpp:2906-2935`: per core).
- **Absent from every line:** `wal_drain_latch_wait_us`,
  `contention_drain_passes_pending`, `contention_syncs_writer`, every
  `wal_roll_*_us`,
  `wal_group_batch_min` / `_max`, `sched_iterations`,
  `sched_idle_blocks`, `sched_parked_idle_blocks`, `sched_wakes_*`.
- **The engine publishes all of those in `sys.meta` today**
  `[source-read]`: `src/server/command_dispatcher.cpp:2934-2944` (batch
  counters), `:2969-2972` with `include/kds/wal/stream.hpp:233-241` (20
  roll statistics, `wal_roll_hold_us`, `wal_roll_sync_tail_us` among
  them), `:2988-3009` (scheduler), `:3112-3118` with
  `include/kds/base/contention.hpp:159-169`
  (`load_c<k>_wal_drain_latch_wait_us`). FN's sampler did not read them.
- **Not archived:** each cell's `status.cell` (the mix's start time
  `summ.py:38` reads). The census places the mix at
  `started_unix + load_seconds + the alone phases + 0.5 s` and reads the
  mix less 3 s at each end; its figures differ from the results files'
  (which used less 2 s) by up to 15 %.

#### 2.B.2 Per cell, from `samples.jsonl` and `out.json` `[computed]`

KDS at `a25bdd434`, `durability = group`, 30 s mix. `s2` is `cores = 4`,
`s3` is `cores = 8`, `s3a` is `cores = 4` with 32 terminals. "wait" is
`commit.wal_flush`, delta `cwf_us` over delta `cwf_n`.

| cell (cores, warehouses, terminals) | syncs/s | sync period us | waits ended a sync | wait us (samples) | wait us (out.json, whole mix) | parked at an instant | wait / period |
|---|---|---|---|---|---|---|---|
| s2 r1 (4, 32, 32) | 2,432 | 411 | 1.88 | 3,633 | 3,327 | 16.6 | 8.8 |
| s2 r2 (4, 32, 32) | 2,192 | 456 | 1.95 | 4,195 | 3,482 | 17.9 | 9.2 |
| s2 r1 (4, 8, 32) | 2,323 | 431 | 1.69 | 3,769 | 3,861 | 14.8 | 8.8 |
| s2 r2 (4, 8, 32) | 2,253 | 444 | 2.03 | 3,816 | 4,120 | 17.5 | 8.6 |
| s2 r1 (4, 32, 8) | 3,482 | 287 | 1.27 | 989 | 985 | 4.4 | 3.4 |
| s2 r1 (4, 8, 8) | 2,487 | 402 | 1.22 | 1,637 | 1,219 | 5.0 | 4.1 |
| s3 r1 (8, 32, 32) | 2,146 | 466 | 1.80 | 4,617 | 5,413 | 17.8 | 9.9 |
| s3 r2 (8, 32, 32) | 1,619 | 618 | 2.08 | 6,124 | 6,057 | 20.7 | 9.9 |
| s3 r1 (8, 8, 32) | 1,886 | 530 | 2.03 | 5,158 | 5,259 | 19.8 | 9.7 |
| s3 r2 (8, 8, 32) | 979 | 1,022 | 2.53 | 9,911 | 9,575 | 24.5 | 9.7 |
| s3 r1 (8, 32, 8) | 1,782 | 561 | 1.43 | 2,298 | 2,282 | 5.8 | 4.1 |
| s3 r1 (8, 8, 8) | 2,351 | 425 | 1.39 | 1,599 | 1,537 | 5.2 | 3.8 |
| s3a w32 rtt0 (4, 32, 32) | 888 | 1,127 | 3.06 | 8,640 | 7,775 | 23.5 | 7.7 |
| s3a w8 rtt0 (4, 8, 32) | 1,891 | 529 | 2.09 | 5,035 | 4,971 | 19.9 | 9.5 |

More, same cells:

- **`fdatasync`s a sync: 0.993 to 1.000 in every cell** (delta
  `wal_sync_synced` / delta `wal_syncs`), with 14 to 35 live segments a
  sync. ET's narrowing holds under this load.
- **Core 0's commits a drain batch: 1.00 to 3.65** (1.33 to 1.35 at 8
  terminals and 4 cores, exactly 1.00 at 8 terminals and 8 cores, 1.63 to
  3.65 at 32 terminals); core 0's batches a second 142 to 779.
- **Interval sync asks: 0 to 1 a second** in the mix.
- **Log volume in the mix window: 30.7 to 60.2 MiB a second**, a 64 MiB
  segment (`include/kds/wal/log_device.hpp:59`) every 1.05 to 2.09 s, 11
  to 22 rolls in the 23 s window. Over the whole file, load included: 35
  to 48 MiB a second, the order's H5 figure.
- **`sched.run_queue`: 14 to 38 us a wait at 32 terminals** (0.1 to 0.8 us
  at 8), 77 to 146 thousand waits a second (`out.json`, the mix's
  `events`).
- **Durable lag** (`wal_append_lsn - wal_durable_lsn` at the 1 Hz
  instants, 22 to 24 instants a cell): median 52 to 377 KB, maximum 0.29
  to 1.03 MB. Divided by the cell's log rate: a median of 0.8 to 11.7 ms
  and a mean of 1.5 to 11.6 ms; the mean is 0.8x to 1.6x the cell's mean
  wait. **Estimate** (basis: bytes not yet durable over bytes a second,
  the age of a byte and not of a commit record; two fields read
  non-atomically by a task on core 0; confidence: low).

#### 2.B.3 The cells are not stationary `[computed]`

Per second inside the mix window (`s0-census-calc2.py`). A "slow" second
has under 1,000 device syncs.

| cell | syncs/s min / median / max | slow seconds of 23 | their share of commits | their share of summed wait | wait in slow s, us | wait in the others, us | fastest second: syncs, wait us |
|---|---|---|---|---|---|---|---|
| s2 r1 (4, 32, 32) | 66 / 2,108 / 5,565 | 5 | 8 % | 34 % | 16,618 | 2,578 | 5,565, 387 |
| s2 r2 (4, 32, 32) | 78 / 1,798 / 5,360 | 5 | 8 % | 33 % | 16,312 | 3,086 | 5,360, 473 |
| s2 r1 (4, 8, 32) | 289 / 1,872 / 5,321 | 3 | 5 % | 17 % | 13,996 | 3,274 | 5,321, 479 |
| s2 r1 (4, 32, 8) | 230 / 3,689 / 6,140 | 3 | 2 % | 20 % | 8,515 | 807 | 6,140, 283 |
| s2 r1 (4, 8, 8) | 504 / 2,239 / 5,953 | 1 | 1 % | 6 % | 13,591 | 1,544 | 5,953, 354 |
| s3 r1 (8, 32, 32) | 50 / 1,860 / 4,794 | 8 | 16 % | 52 % | 14,837 | 2,661 | 4,794, 895 |
| s3 r2 (8, 32, 32) | 95 / 1,769 / 4,242 | 5 | 9 % | 29 % | 19,532 | 4,790 | 4,242, 1,398 |
| s3 r1 (8, 8, 32) | 214 / 1,919 / 5,690 | 3 of 21 | 5 % | 21 % | 21,219 | 4,307 | 5,690, 2,495 |
| s3 r2 (8, 8, 32) | 0 / 578 / 4,232 | 16 | 39 % | 84 % | 21,063 | 2,671 | 4,232, 1,075 |
| s3 r1 (8, 32, 8) | 36 / 1,634 / 4,020 | 5 | 5 % | 27 % | 11,736 | 1,768 | 4,020, 624 |
| s3 r1 (8, 8, 8) | 348 / 2,312 / 4,809 | 2 | 2 % | 10 % | 7,097 | 1,471 | 4,809, 479 |

- **The device's best second bounds a sync at 163 to 197 us at four cores
  and 176 to 249 us at eight** (1 s over the fastest second's syncs), if
  syncs are serial. In those seconds a commit waits 283 to 570 us at four
  cores: 1.7 to 2.9 sync periods, not nine.
- **Rolls are not what marks a slow second.** Of 22 rolls in s2 r1
  (4, 32, 32), 3 fall in the 5 slow seconds and 19 in the others; rolls
  follow the log's volume, which is highest in the fast seconds.
- **Per second, wait over period has a median of 5.7 to 9.4 at 32
  terminals** (minimum 1.2, maximum 15.5; `s0-census-calc3.py`), so a one-second grain
  does not separate the stalls either: the histogram does (§2.B.4).
- **The worst cell is a stall, not a queue**: s3 r2 (8, 8, 32), the cell
  behind "9.7 ms", has 16 slow seconds of 23, one with 0 syncs and one
  with 13 syncs and a 328 ms mean wait.

#### 2.B.4 The wait's distribution, where it was collected `[computed]`

Only FN-S3a's five KDS cells (`cores = 4`, 32 terminals, `group`,
`ash_interval_ms = 100`) hold `sys.wait_histogram` deltas
(`bench/v3.5.3/archive/fn/s3a/*-kds/window.json`, 28 s window). FN-S2 and
FN-S3 ran without `FN_ASH` and hold none. Time shares are estimates: each
bucket at 1.44 times its lower bound, the sum then within 4 to 8 % of the
exact total.

| cell | waits | mean us | median bucket | under 512 us | 512 us to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|---|---|
| w8 rtt0 (4,229 tps) | 110,478 | 5,056 | 256-512 us | 61.8 % of waits, 3 % of time | 15.8 %, 7 % | 19.6 %, 43 % | 2.3 %, 18 % | 0.4 %, 29 % |
| w32 rtt0 (3,081 tps) | 84,181 | 7,492 | 512-1,024 us | 41.6 %, 2 % | 31.5 %, 9 % | 20.2 %, 30 % | 6.2 %, 33 % | 0.5 %, 26 % |
| w8 rtt200 | 54,438 | 7,612 | 256-512 us | 51.4 %, 1 % | 25.0 %, 13 % | 19.2 %, 28 % | 3.8 %, 21 % | 0.6 %, 37 % |
| w32 rtt200 | 67,212 | 5,957 | 128-256 us | 60.3 %, 2 % | 23.6 %, 13 % | 10.8 %, 20 % | 4.8 %, 33 % | 0.5 %, 32 % |
| w8 rtt600 | 30,775 | 4,603 | 128-256 us | 70.0 %, 2 % | 17.8 %, 13 % | 9.1 %, 22 % | 2.7 %, 26 % | 0.4 %, 38 % |

- **The mode is 128 to 512 us**: 61 % of the waits of w8 rtt0 fall in
  those two buckets. That is one to three of the device's best sync
  periods.
- **A second mode at 8.2 to 16.4 ms**: 21,701 waits in w8 rtt0, 16,968 in
  w32 rtt0, against 3,464 and 4,708 in the bucket below.
- **A tail of 262 ms and over**: 436 and 416 waits in the two rtt0 cells,
  an estimated 26 to 29 % of the summed wait.
- **By core** the mean is level: 4,871 to 5,179 us (w8 rtt0), 6,698 to
  8,246 us (w32 rtt0). Core 0 is not apart.
- **Other events in the same windows** (`sys.wait_stats` deltas, all
  cores):
  - `sysio.wal_write` - the checkpointer's log park: a tried flush that
    never waits a flush out, then an ask and a wait
    (`src/wal/checkpointer.cpp:984`; `docs/spec/wait-events.md:138` says it
    "issues no log write itself", which the tried flush contradicts where
    the latch and the claim are free - a line GC-S1 corrects): 181 to 670 waits, mean
    6.3 to 12.8 ms, the same two modes (w8 rtt0: 49 % at 128 to 512 us,
    21 % at 8.2 to 32.8 ms).
  - `sysio.wal_roll` - the cadence checkpoint's park on the stream latch
    (`wait-events.md:150`), not the roll's hold: 2 to 36 parks, mean 0.5
    to 0.9 ms, none of 2 ms or over.
  - `sysio.checkpoint`: 622 to 1,876 waits, mean 0.5 to 1.1 ms.
- **ASH** (10 Hz): `commit.wal_flush` is 65 % and 72 % of the sampled
  session time in the two rtt0 cells
  (`results-fn-s3a-round-trip-cores4-v3.5.3-174-ga110d5e0c.md:117`, `:120`).

**What has the second mode's size.**

- **Not the reactor's idle block.** `max_idle_block_ms = 10`
  (`include/kds/sched/scheduler.hpp:78`) is shortened to the next timer's
  deadline (`src/sched/scheduler.cpp:204-226`), and every served core arms
  the drain as a 1 ms timer (`src/server/core_runtime.cpp:433-434`,
  `include/kds/server/expeditor.hpp:536`; FN's configs leave it at the
  default). A kick lost on a blocked reactor costs a parked commit about
  1 ms. `sched_parked_idle_blocks` counts blocks taken with parked tasks
  queued and is in `sys.meta`; FN did not sample it.
- **Run delay** of a reactor or of the writer thread: in FN's placement 12
  to 16 threads share 4 to 8 CPUs (H7's row, §3.2). Nothing measures it.
- The device: PostgreSQL's write kinds on the same device show p99 of
  11 to 15 ms in five of their six rows at 8 terminals (payment at 8
  warehouses reads 5.56 ms)
  (`results-fn-s2-floor-cores4-v3.5.3-154-g0868f4032.md`, the kinds
  table: `r1-w32-t8-pg` payment 11.10, new-order 12.37, delivery 13.74;
  `r1-w8-t8-pg` new-order 12.48, delivery 15.49) while its read kinds
  stay under 1 ms. KDS's read kinds at 8 terminals carry it too
  (`r1-w8-t8-kds` order-status p99 10.50 ms, stock-level 10.34 ms).
- **Not established which.** `[assumed]` the device, run delay, or both.
  The span stamps of GC-S1 decide it: a device stall is in W4, a run delay
  in W3 or W5.

#### 2.B.5 Is there any measurement of W4 in the FN cells?

**No.** `[source-read]` FN's files hold sync *counts* only, and `1 s /
syncs` is a period: the sync, the writer's pass around it and any idle
gap. The engine sums each device sync's time and does not print it
(§1.6). Measured sync durations elsewhere in the tree are §2.A's rows 4
and 5 and FN-S1a's
(`bench/v3.5.3/results-fn-s1a-close-driver-placement-v3.5.3-174-ga110d5e0c.md:53-70`:
4 clients' one-row inserts, `group`; "41 thousand [device syncs] in 6 s",
a period of 146 us; "what stalls a sync - the device under the host's
other load, or the engine's writer - is not separated here"). None is
above one core.

### 2.C. The harness GC-S2 reuses

#### 2.C.1 Scenario 5's driver

- **Client:** `tools/eqbench` (Rust; `tools/eqbench/README.md`),
  scenario `s5` in `tools/eqbench/src/scenarios/s5_orderentry.rs`
  (options at `:683-691`: `warehouses`, `customers`, `items`, `orders`,
  `terminals`, `seconds`, `alone`, `warmup`). The mix: new order 45 %,
  payment 43 %, order status 4 %, delivery 4 %, stock level 4 % (`:21-25`).
  `--kds-durability group|strict|relaxed` (`src/main.rs:4`, `:92-97`).
- **Cell driver:** `bench/v3.5.3/archive/fn/cell.sh`
  (`<run-root> <tag> <engine> <cores> <terminals> <warehouses> <durability> <seconds> [mode]`),
  stage driver `run.sh` (`<stage> <run-root> <deadline-epoch>`),
  watchdog `watch.sh` (60 s, by pid file and heartbeat mtime, at most 4
  launches), `sampler.py` (the 1 Hz file), `window.py` (FN-R7's readings
  and the waits), `threads.py`, `summ.py`, `compare.py`, `mkresults.py`,
  `ns.sh`.
- **Caveats for reuse** `[source-read]`:
  - `mkresults.py:8` hard-codes the `wf-fn` worktree's path.
  - `cell.sh:38` defaults the binaries to `$HOME/bench-runs/fn/bin`, which
    no longer exists on the host (`ls` at the census). GC-S2 builds and
    copies its own (`FN_BIN`).
  - `cell.sh:41`: the server's CPUs are `0-(cores-1)`; a `cores = 1` cell
    puts the reactor, the writer and the sync threads on CPU 0.
  - `sampler.py:15-16` keeps 9 `sys.meta` fields (§2.B.1).
  - A mix under 33 s yields one thread snapshot, not two (`cell.sh:101-106`).

#### 2.C.2 FN-R7's placement

`instructions/v3.2.0/workorder-fn-scenario-5-above-one-core.md:138-148`:
the server on P-cores only (CPUs 0 to N-1, N at most 8), the harness on
E-cores only (CPUs 16 to 23 by FN-R1, `:120-125`), never a CPU shared; each
run records the governor and the CPU frequency of the server's CPUs at the
window's start and end and the harness's CPU share of its pinned CPUs; a
run whose harness share is at or above FN-Q7's bar (provisional 85 %,
`:173`; FN's cells read 4.2 to 6.5 %, `:673`) is reported and excluded.
FN-S2 and FN-S3 did not meet the frequency part (`:674`); FN-S3a did,
through `window.py`.

#### 2.C.3 The command lines FN's cells ran

`[source-read]` `cell.sh:76-78`, `:85`, `:50-51`, `:115-116`.

Server config, one file a cell:

```
data_file = <run-root>/<tag>/data/kds.db
cores = <N>
port = 15811
durability = <group|relaxed|strict>
log_dir = <run-root>/<tag>/data
log_file = kds.log
log_level = warn
buffer_pool_frames = 262144
ash_interval_ms = 100        # only where FN_ASH=1
```

Server and client:

```
taskset -c 0-<N-1> nohup $FN_BIN/kds_server --config <cell>/kds.conf
timeout --foreground 900 taskset -c 16-23 $FN_BIN/eqbench --engine kds \
  --kds 127.0.0.1:15811 --kds-durability <dur> \
  --scenario s5 --seed 1 --status <cell>/status.cell --json <cell>/out.json.part \
  --server-cpu pid:<kpid> \
  --set terminals=<t> --set warehouses=<w> --set seconds=<s> --set alone=50 --set warmup=10
```

- **FN-S2** is `run.sh s2` = `floor 4`, **FN-S3** `run.sh s3` = `floor 8`
  (`run.sh:53-63`, `:96-97`): warehouses 8 and 32, terminals 8 and 32,
  `group`, `seconds=30`; round 2 the two 32-terminal cells only.
- **FN-S3a** (`run.sh:86-92`, `:101-102`): `FN_NS=1 FN_ASH=1 FN_RTT_US=<n>`,
  `cores = 4`, 32 terminals, inside `ns.sh`'s network namespace.
- PostgreSQL's port is 15812 (`cell.sh:42`). Every other key is the
  server's default; `checkpoint_interval_ms` defaults to 5,000
  (`include/kds/server/config_file.hpp:18`).

#### 2.C.4 How long a cell took, and where its files went

- **8 warehouses:** 55 to 60 s a KDS cell, the load 23.3 to 27.7 s.
- **32 warehouses:** 125 to 145 s a KDS cell, the load 93.6 to 111.9 s
  (129.3 s in FN-S3a's namespace). Source:
  `archive/fn/s2/status`, `archive/fn/s3/status`, each `out.json`'s
  `meta.load_seconds`.
- A cell = the load, five alone phases (under 0.3 s together), the 30 s
  mix, five checks (about 1 s).
- **A stage:** FN-S2 18 minutes for 12 cells (6 KDS, 6 PostgreSQL),
  FN-S3 19 minutes.
- **Data and WAL:** one directory a cell, `<run-root>/<tag>/data/`, under
  `~/bench-runs/fn/` on `/dev/mapper/fedora-root`, xfs; the data file and
  the log share the device. The directory is deleted at the cell's end
  (`cell.sh:159-161`); the JSON, the samples and the logs are kept.
- **Estimate for GC-Q3's scenario-5 grid** (cores 1, 4, 8 x terminals 8,
  32 x 32 warehouses x 2 rounds = 12 KDS cells at about 2.1 to 2.4 minutes):
  25 to 29 minutes, at or above the run's 25-minute stage budget (the
  order's GC-Q3a) before the
  pure-commit cells (basis: FN's 32-warehouse cell times; confidence:
  medium).

#### 2.C.5 The waits rule's tool

`bench/README.md:25-52` (the five rules) and `:195-228` (the last run of a
repeated cell collects its waits) stand as written. The tool
`[source-read]`: `FN_ASH=1` on `cell.sh` (`:25`, `:78`) writes
`ash_interval_ms = 100` and passes `ash = 1` to `window.py`, which opens
0.5 s after `status.cell`'s "phase mix" (`:98`), closes `secs - 2.0` s
later (`:115`) and reads, through `tools/db_close.py`'s `ash_mark` and
`ash_window` (`db_close.py:101-124`), `sys.ash` past the mark,
`sys.wait_stats`, `sys.wait_histogram`, `sys.lock_waits` and `sys.meta`
(`window.py:65-69`), into `<cell>/window.json`. The grouping is the
client's: "the engine refuses an aggregate over a catalog view"
(`db_close.py:109-110`).

#### 2.C.6 A driver for one-row autocommit inserts from N clients

| candidate | what it runs | arguments | fit |
|---|---|---|---|
| `tools/db_close.py` with `--cells insert:0` | `INSERT INTO i VALUES (k, k, k)`, autocommit, named keys from one shared counter, N closed-loop client threads (`tools/db_s0_premise.py:168-177`); interleaved A/B of two binaries | `--binA --binB --workdir --port --out --cores 1,4 --rounds --secs --warm --clients N --cells insert:0 --pressure "" --no-recovery --server-cpus LIST --client-cpus LIST --ash-last` | **Nearest ready-made.** It was run so in FN-S1a (4 clients, cores 1 and 4, `group`: 11.8k to 15.6k inserts a second at 140 to 289 us of `commit.wal_flush` an insert in the last-round runs that did not stall, 7.0k and 8.5k at 492 and 317 us in the two that did, `results-fn-s1a-...md:182-197`). Limits: `durability = group` is hard-coded (`db_close.py:160`, `:359`); the clients are threads of one CPython process (`:27-32`), so 32 and 64 clients are driver-bound; it reads `sys.wait_stats` and not `sys.wait_histogram`; every key appends to one tail leaf |
| `tools/db_s0_premise.py --cells insert:0` | the same cell, one binary | `--bin --workdir --port --cores N --durability group --clients 4 --secs 25 --warm 4 --cells insert:0 --out` | Takes `--durability`; no placement arguments, no ASH |
| `tools/eg_s0_premise.py` | one client's autocommit insert in three log states | `--engine kds|pg --port --pid --ops 500 --load-rows --json` | One client; no N |
| `tools/fa_s0_census.py`, cells `group`, `strict` | 8 sessions' autocommit statements for 5 s beside a probe, on a 400,000-row volume | `--bin --port --workdir --out --cells --cores 1,4 --server-cpu --server-cpus4 --client-cpus` | Reads reactor holds; fixed at 8 sessions |
| `tools/fx_s0_census.py --cells roll` | a bulk writer and a probe insert every 2 ms, one core | `--bin --workdir --out --port --rounds --roll-seconds` | The roll's cell, not a commit cell |
| `tools/eqbench` | no insert-only scenario (`smoke` is a type check; `s2`'s `booking` phase with `--set bookers=N` is a multi-statement booking) | - | Would need a new scenario: a driver change, its own stage (FN-R2) |
| `tools/fdatasync_probe.cpp` | N threads, one `pwrite` and one `fdatasync` each, a file a thread; not a CMake target | build line in its header | The device's floor beside a cell, not a driver |

**Recommendation:** GC-Q3's pure-commit cell at 32 and 64 clients needs
either an eqbench scenario or `db_close.py` run as several processes.
Basis: FN-S1a item 1 - the CPython driver used 1.46 to 1.74 CPUs for 4
threads and is the bound of a read cell. Trade-off: a driver change is a
stage of its own before the first measured cell (FN-R2,
`bench/README.md:49-52`).

#### 2.C.7 The host

24 CPUs, P-cores 0 to 7 and E-cores 8 to 23, `intel_pstate` `powersave`;
unpinned, three-run spreads of 20 to 80 % are common, and pinned as
§2.C.2 says they fall to about 1 to 8 % (the session's host note, outside
the tree; FN-S1a measured the placement's effect). `/tmp` is tmpfs; data
files go under `$HOME/bench-runs/` (xfs on LVM on NVMe).

### 2.V Verification of Part 2

- **Method:** every quoted figure was read in the named file; every
  `[computed]` figure comes from the three scripts named at the head of this file, over
  `bench/v3.5.3/archive/fn/`.
- **Cross-check:** the scripts' `commit.wal_flush` count for the S3a
  histograms equals `sys.wait_stats`' count in every cell (84,181;
  67,212; 110,478; 54,438; 30,775). The scripts' syncs a second and mean
  wait are within 15 % of the results files' own (2,432 against 2,333 and
  3,633 against 3,863 us for s2 r1 at 32 warehouses and 32 terminals); the
  difference is the window (§2.B.1).
- **Unverified:**
  - the mix's exact start in each cell (`status.cell` is not archived);
  - the histogram's time shares (bucket midpoints, 4 to 8 % off the total);
  - whether the 8.2 to 16.4 ms mode is the device, run delay, or both;
  - whether FN's run root was `~/bench-runs/fn/<stage>` for S2 and S3 (the
    results files name `~/bench-runs/fn/bin` and, for S0,
    `~/bench-runs/fn/s0`);
  - the operator's report as a file outside the tree.

## 3. The two tables the stage ends in

### 3.1 A span

| span | what bears on it today | what GC-S1 books `[design]` | the cell that reads it (GC-S2) |
|---|---|---|---|
| **W1** park to drain | nothing in time; `sched.run_queue` 14 to 38 us a wait at 32 terminals (§2.B.2) is a neighbour, not W1 | a stamp at the park and one at the core's next drain pass; where another flush began to write the record first, the span ends at that write's start and the commit is counted | every cell, by core, 8 against 32 terminals |
| **W2** drain to written | the drain's latch wait is counted (`load_c<k>_wal_drain_latch_wait_us`) and was sampled by no FN cell; the wait-out is uncounted | the write's begin and end stamped by the writing thread; the wait-out's count and time a tally a core; the device write's own time beside the span | 4 and 8 cores, 32 terminals; one core as the row that has no wait-out |
| **W3** written to sync start | nothing; in the fastest seconds the whole wait is 1.7 to 2.9 sync periods (§2.B.3) | the covering sync's begin stamped by the syncing thread | every cell; beside the writer thread's run delay (H7) |
| **W4** the sync | summed in the engine and unpublished (§1.6); a period (1 s over the syncs) in every FN file, which is not a duration | the sync's begin and end, the gate's wait inside; the two unpublished totals printed; every device sync's length bucketed once, whoever waited | every cell, read by bucket: the 8.2 to 16.4 ms mode is the device's if it is here |
| **W5** durable to resume | nothing | the covering sync's end against the resume, the commit's event only (GC-R9: FZ extends it to every parked task) | every cell, beside `sched_parked_idle_blocks` and `sched_wakes_received` |

### 3.2 A hypothesis

A share is of `commit.wal_flush`'s summed time in the cell (the order's §3).

| H | what bears on it today | verdict at the census | the figure that would refute it (GC-S2) |
|---|---|---|---|
| **H1** W2 large above one core | The drain's stream-latch wait has a counter (`kWalDrainLatchWaitNs`, `src/wal/manager.cpp:607-616`) no FN file sampled; the wait-out's time is in no counter. Indirect: the mean wait is level across cores (§2.B.4), and the checkpoint's log park (`sysio.wal_write`), whose flush is tried and never waits one out, shows the same two modes | **nothing bears on it** | W2 less the device write, plus the drain's latch wait, under a tenth at 4 and 8 cores, 32 terminals |
| **H2** W1 grows with sessions a core | The whole wait rises 2.0x to 6.2x from 8 to 32 terminals (989-1,637 us to 3,633-4,195 us at 4 cores, 1,599-2,298 us to 4,617-9,911 us at 8; §2.B.2). `sched.run_queue` is 14 to 38 us a wait at 32 terminals, about 1 % of the wait - an **estimate** that W1's mean is small if W1 is about one iteration (confidence: low; W1 is not `sched.run_queue`) | **not determined** | W1 under a tenth, or level from 8 to 32 terminals |
| **H3** a commit misses the sync in flight | In each 4-core cell's fastest second the wait is 1.7 to 2.9 sync periods (283-570 us against 163-197 us); waits ended a sync 1.2 to 3.1 with 4 to 25 parked at an instant; the histogram's mode, 128 to 512 us, is one to three best periods (§2.B.3, §2.B.4). §1.5's bound allows it: one pass in flight and up to three more | **consistent in the fast regime; not determined** - no file has W3 and W4 apart | W3's mean under half of W4's, read in the cell's fast buckets and whole |
| **H4** W5 large on a busy reactor | No counter (FZ-Q2 unbuilt). A kick lost on a *blocked* reactor costs about one drain-timer period, 1 ms (§1.3), so the 8.2 to 16.4 ms mode is not that. The durable lag's age is 0.8x to 1.6x the mean wait (§2.B.2), which leaves little room for a W5 that is most of the wait - an **estimate**, confidence low | **nothing bears on it directly** | W5 under a tenth at 32 terminals |
| **H5** the roll is in the tail, not the mean | 11 to 22 rolls a 23 s window, a segment every 1.05 to 2.09 s; slow seconds hold no more rolls than fast ones (§2.B.3); the 262 ms tail is 0.4 to 0.6 % of waits, about 15 a second against 0.5 to 1 roll a second. FN sampled no `wal_roll_hold_us`: the 18 to 25 ms hold is FX-S0's, one core, another workload | **not determined**: "not in the mean" is consistent by arithmetic on another workload's hold, and nothing ties the tail to a roll | the commits whose wait overlaps a roll carry more than a tenth of the summed wait |
| **H6** `stream.cpp:579` is KG-482's `sched_yield` | FN-S4 (16 cores, 8 terminals, `relaxed`, under `strace`): 136,834 `sched_yield`, 70,136 `pwrite64`, 8,043 `fdatasync` over 79 s, 1.95 yields a write; FN-S4a: `sched_yield` 6.1 % of E-core cycles and 2.2 % of P-core, no call chains. Both `relaxed`; the build has no frame pointers and names no thread | **nothing decides it** | call chains from a frame-pointer build put the yield elsewhere; the wait-out tally's count against the profile's yields |
| **H7** part of W3 is outside the engine | Nothing. FN-R1 runs the whole process under `taskset -c 0-(N-1)` with no `reactor_cpus` (`bench/v3.5.3/archive/fn/cell.sh:76-85`): the reactors of cores 1 to N-1 are pinned to CPUs 1 to N-1 (`src/server/expeditor.cpp:2267-2271`), core 0's is not (`:2277-2281`), and the writer and the sync threads float over the same CPUs - 12 threads at 4 cores, 16 at 8. The writer has no CPU of its own in any FN cell, and the build does not name its thread (KG-480) | **nothing bears on it** | the writer thread's run delay (`/proc/<pid>/task/<tid>/schedstat`) under a tenth of W3 |

### 3.3 What the census changes in the stages after it `[design]`

- **The figure judged names its regime.** The mean is carried by 12 to
  27 % of the waits (§2.B.4): a candidate that halves the fast mode moves
  1 to 3 % of the summed wait. Every span is a histogram and GC-S2 reads
  it by bucket; GC-Q5's bar is read on the summed wait and on the fast
  mode apart, and the results file says which moved.
- **W4 is booked as a span of the commit's, every device sync's length is
  bucketed once, and the two sync totals the engine already sums are
  printed** (§1.6, §2.B.5). Basis: the second mode is the device's or the
  engine's, and the three candidates act on the engine's part only.
- **`p3` is not filled** (the order's §5a, GC-Q2's second departure): the
  group's size is not known while the wait is observable, so the syncs
  that released a commit are counted beside the commits instead.
- **GC-S2's sampler reads the fields FN's did not**: `wal_roll_*`,
  `load_c<k>_wal_drain_latch_wait_us`, `contention_drain_passes_pending`,
  `contention_syncs_writer`, `sched_iterations`, `sched_idle_blocks`,
  `sched_parked_idle_blocks`, `sched_wakes_sent`, `sched_wakes_received`,
  from a session on every core (`sampler.py:41-50` reconnects for core 0
  only).
- **GC-Q3's grid does not fit the stage budget as written.** The run's
  word is 25 minutes a stage and 80 the milestone, building counted, and a
  tenth of the time spent waiting for the build or measure lock counted
  (the order's GC-Q3a); the grid's scenario-5 half alone is an estimated
  25 to 29 minutes (§2.C.4; confidence: medium). GC-S2 cuts it and its
  file names the cut.
- **The pure-commit cell has no driver that fits**: `tools/db_close.py`'s
  insert cell is `group` only and its CPython threads bound the cell above
  about 4 clients (§2.C.6). GC-S2 says what it ran in its place.
- **Two rounds may not carry an A/B on the mean** on this device: one 30 s
  mix holds 1 to 16 slow seconds (§2.B.3; FN-S1a: "one run in four to five
  stalls"). GC-S3 compares by span and by bucket, interleaved, and states
  the floor it found.
