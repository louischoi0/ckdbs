# PLAN-AE-002-S0 - the census: what a gather can ask to know it is in the way, where it can run, and what it would hold

Stage S0 of `workorder-plan-ae-002-column-statistics-behind-the-workload.md`, on
`wf-plan-ae-002` at `fbe8b5e63` (`v3.7.10-10-gfbe8b5e63`). No engine code was
changed. Tags: `[source-read]` at `fbe8b5e63`; `[measured]` by the kept probe of
§1.3; `[design]` CLA's, unbuilt. The order was opened for this stage by its Q0's mark (§4a there). `R1`, `Q1`, `H1` are the order's.

## 0. The answers

| asked | answer |
|---|---|
| R3's three signals: do they exist? | **All three can be had with no new counter** (§1). The device's backlog directly; runnable statements by two stand-ins, no exact count existing; pool pressure once S1 adds an accessor, its words being read today only under every page stripe |
| May a task move between cores? | **No** (§2). Q6 therefore takes its second arm: one core, chosen at the start. "A batch core where there is one" is core 0 alone below eight cores, which Q6 excludes |
| Can the scan ring carry Q7 (a)? | **Yes, with one addition and one pairing** (§3): a release of the held page, and the miss refusal with a warm read, whose note must be cleared `[quiet-wrong]`. As it stands the ring reads the device on the reactor and keeps its last page latched |
| Do the write and read paths need no change? | **None** (§4) |
| Can Q12 read the row counts without a latch a record takes? | **Yes** (§5): the counts have no latch. The one reader in the tree copies every part, 78 to 126 µs once eight cores have written; a lookup is 1.8 ns |
| CY's marks against §0.1 and §0.2 | Of 42 rules and items, **five are replaced and nine narrowed** (§6) |

**The finding that shapes S1**: a gather must not be one long-lived task, and must not be
a `GatherRun`. A parked one holds back page reclaim for its whole life (§2.2), which R4's
"has no deadline" would make hours.

## 1. The signals (R3)

### 1.1 What exists `[source-read]`

| signal | where | read as | usable? |
|---|---|---|---|
| **Statements' share of a core**, the last 50 ms | `CoreLoad::Slot::foreground_ppm` (`include/kds/sched/core_load.hpp`) | one relaxed load a core | **Yes, above one core.** At `cores = 1` nothing writes it (`src/sched/scheduler.cpp:554`). A core inside a long hold publishes nothing until the hold ends, so a slot whose `window_end_ns` is older than `LoadPlacer::kStaleNs` reads as busy, as the placer reads it |
| The same, on the asking core | `Scheduler::polled_ns_total(kForeground)` (`include/kds/sched/scheduler.hpp:218`) against `run_wall_ns()` | plain words, the reactor's own thread | **Yes, at every core count**; the only one at `cores = 1` |
| `busy_ppm` | the same slot | | **No**: it counts the gather's own slices, so a gather would give way to itself |
| **Statements in progress on a core** | `queued_foreground`, the same slot, written every iteration (`src/sched/scheduler.cpp:557`) | one relaxed load a core | **Yes, above one core**: a `foreground` task is one statement (`src/server/tcp_server.cpp:844`), an idle connection has none. It counts parked statements beside runnable ones, so it bounds R3's "runnable" from above, and sees a workload that waits on locks, which the share does not |
| Runnable statements alone | nowhere | | Does not exist |
| **Reads in flight** | `DiskQueue::submitted() - completed()` (`include/kds/sched/disk_queue.hpp:90`) | two relaxed loads | **Yes**, both backends. It counts reads handed off the reactor; a write's own miss read on its reactor is not in it. Compared as `submitted > completed`: the thread backend queues before it counts, so the difference can be below zero |
| **The log's backlog** | `WalStream::append_lsn() - durable_lsn()` (`include/kds/wal/stream.hpp:298`, `:304`) | two atomic loads | **Yes.** Above zero while any record is unsynced, a waiting commit's or not, so it reads "busy" for the whole of a write load; on an idle instance the drain closes it |
| A checkpoint run in flight | `CheckpointCensus::Of(k).run_edges`, odd inside a run | one relaxed load a core | **Yes** |
| The data file's sync | `DataSyncer`'s `requested_`, `completed_` | private, and the durable class only | **No**; the run's edge above covers the case that matters |
| **Pool pressure** | `batches_inline_`, `refused_`, `misses_` | relaxed atomics behind `pool_counters()`, which takes the whole structure latch, every page stripe (`src/storage/device_page_store.cpp:3772`) | **Not as it stands**: asked once a slice it would hold off every core's fetches. A latch-free accessor of the same words is enough |

### 1.2 How S1 uses them `[design]`

- **What says "busy"**, asked before each slice: the asking core's `foreground` share since the last look; any core's `queued_foreground` or `foreground_ppm`, a stale slot read as busy; a read in flight; the log's gap; a run in
  flight; an inline reclaim or a refusal since the last look. Any one of them, and no slice runs.
- **The other cores are asked too.** CY-Q31's 48 % at p99 was read on *another* core than the
  gather's (`workorder-cy-managed-statistics.md`, CY-Q31).
- **On a loaded instance this may never let a gather run.** That is R4 as written, and §0.1's
  rank: the statistic is what is dropped. Thresholds are S1's to fix before its first cell.
- **The gather's own polls must not count as `foreground`**: it is a `maintenance` task, a
  group nothing in the tree submits to today.

### 1.3 What a look costs `[measured]`

`bench/v3.7.10/archive/plan-ae-002-s0/read_cost.cpp`, built by hand (`-O3`), on CPUs 0 and 4,
three runs under `mlock measure` with no wait for the lock; output beside it. The ranges are the three runs' medians:

| look | cost |
|---|---|
| one core's load slot, four fields, the line already held | 0.4 ns |
| a clock read | 9.8 ns |
| one relation in one core's part of the write counts (`CounterTable::Peek`) | 1.8 ns |
| every relation, `RelationStats::Snapshot()`: 1, 4, 8 cores having written 20 relations | 3.2, 14.8 to 16.0, 78 µs |
| the same, 8 cores and 1,000 relations | 123 to 126 µs |
| an 8 KiB page copied out, from pages the cache holds; from 1 GiB | 89 to 95 ns; 314 to 324 ns |

**A word another core has just written is not priced.** The probe's row for it reads 1.5 to 9 ns above the same
loop with no writer, but the load can overlap the loop's pause, so that is a lower bound and no more.
**Read from source and not timed**: `polled_ns_total` (a plain word), the disk queue's pair, the log's two words
and `run_edges` (one or two atomic loads each), and `pool_counters()`, whose cost is what it holds and not what it reads.

## 2. Where the task runs (Q6)

### 2.1 No task moves `[source-read]`

"A task created on a core runs and completes on that core", and what crosses cores is a write
and a kick, never work (`docs/spec/sched.md` §3, §5, invariant 7). What moves today is a session,
at a transaction's head. So Q6 (a)'s condition fails and its second arm holds: **one core, chosen at the start.**

- **Which.** `LoadPlacer::IsBatchCore` (`include/kds/server/load_placer.hpp:90`) names core 0
  first and then the highest-numbered, `max(1, cores / 4)` in all: **at two to seven cores the
  one batch core is core 0**, which Q6 rules out. Proposed: a batch core other than 0 where one exists (eight cores and
  up); else the core other than 0 with the least `foreground_ppm`, stale read as busy, the highest-numbered on a
  tie; core 0 where it is the only one.
- **A core that stays busy starves its gather**, which then ends unpublished (R4). The next
  request chooses again.
- **How it gets there.** No timer can be armed on another core's reactor. Every core already
  runs its log-drain tick (1 ms by default; `src/server/core_runtime.cpp:443`,
  `src/server/expeditor.cpp:2937`): one relaxed load there of "a gather is assigned to
  this core" adds no tick, no task and no memory under `manual` (R7). With
  `wal_drain_interval_us = 0` the tick does not exist and no gather would start; S1 says so
  or refuses the pair.

### 2.2 A gather that waits must hold nothing `[source-read]`

Three things a parked task or run holds, each harmless for a statement's length and not for hours:

| held | by | what it stops |
|---|---|---|
| the statement epoch | `SuspensionHold`, which every handed-on `BuildRun` takes (`GatherRun` among them) | the free of every dropped relation's pages, instance-wide (`include/kds/server/statement_epoch.hpp`) |
| a unit's start stamp | every submitted task until it is destroyed, but one submitted with `set_unit(false)` (`include/kds/sched/unit_stamps.hpp`, gate 1) | the free of every unlinked btree leaf |
| a pin on the catalog memo | the same `SuspensionHold` | the memo's retired generations |

So S1's shape `[design]`: **the gather is data, and each slice is a task of its own** that
begins and ends between two looks. In order:

1. enter the core's epoch, revalidate the catalog, publish the word (`StatementEpochScope`'s order: revalidating first
   would let a reclaim see the core idle while it binds from a stale memo);
2. **try** the relation's `IS`; refused, a DDL is there and the slice ends (`ReadBorrow` would read on without it);
3. only under it resolve the relation by oid and the columns by oid and generation (R11);
4. descend from the root to one leaf, copy it, let go of it, and only then read its values;
5. give back the `IS`, leave the epoch.

Nothing but the counted values crosses from one slice to the next, so no page id is held and a leaf that
split, moved or was freed between two is of no interest.

**On a peer core the epoch is not optional**: the ticks that go without one are core 0's, safe
because the reclaim runs on that same reactor (`statement_epoch.hpp`, BF-Q16 (a)).

### 2.3 A slice is small `[design]`

Today's 16 leaves a slice would decode some 1,800 rows of S1's narrow relation in one hold. One leaf a
slice, cut by a clock, and the sample's final sort or fold cut the same way: a sort of 22,200
values in one piece would be the longest hold of all.

## 3. The scan ring (Q7) `[source-read]`

What `DevicePageStore::ScanRing` (`src/storage/device_page_store.cpp:1365`) gives as built: no
usage bump, a page found resident used in place and left, its own frames dropped as it turns.

What it does not give, and what carries it:

| gap | why it matters | what carries it |
|---|---|---|
| **A miss is a blocking `pread` on the reactor** (`:1276`) | the core's every session waits it out | **a pairing**: with the miss refusal armed the ring's fetch asks without waiting and answers `NotResident` (`:1251`); the slice then ends with a `DiskQueue::SubmitWarm` ticket and the next look finds it done. One read in flight at most, of the thread backend's four. Each half is built; no caller pairs them, the ring's one user arming nothing |
| **The last page stays pinned and latched shared until the next `Fetch`** | R5: a writer of that leaf waits out the gather's pause | **one addition**: a release on `ScanFetcher`, called once the leaf is copied (0.1 to 0.3 µs, §1.3). Destroying the ring does it today |
| **A fault in a full pool sweeps a whole batch**, to 64 frames, and lowers other frames' counts on its way (`:1053`) | those are the workload's pages | the reserve: core 0's tick keeps 1/16 to 1/8 of the pool free, and a fault there evicts nothing. An inline sweep since the last look means the reserve is gone, and the gather waits (§1.2) |
| 32 frames | more than one descent needs | a ring of a few frames, kept for the gather or opened a slice; residency grows by its size and one. One frame alone would drop a cold relation's root and inner pages between two descents |

**The refusal leaves a note on the thread, and the next statement obeys it** `[quiet-wrong]`. An armed miss sets
it (`NoteMissRefusal`), a statement's head drops the arm and not the note (`src/server/command_dispatcher.cpp:1639`), and
its end, finding a note, throws the outcome away and has the statement run again (`:1689`): an `INSERT` that had
written would write twice. So a slice clears the note, arms, fetches, disarms, reads the note and clears it on
**every** way out, as the walk does (`src/exec/step_vm.cpp:2946`), in one scoped object and with a cell that runs a
write after a refused slice.

**What the ring and the refusal still cost**, for S1 to count:

- the frame is reserved before the device is asked, so in a full pool a refused fetch has swept already, and its retry may again;
- above one core every miss, and every frame the ring drops, takes the whole structure latch - the one §1.1 will not have
  a look take. It is a cost a fault and not a slice;
- the no-wait read blocks where the file system does not take `RWF_NOWAIT`, and a full kernel queue reads inline.

**So R5's "none of the workload's pages pushed out" is kept while the reserve holds, not
absolutely**: a gather whose look was clean can still meet a pool filled since.

**The sample itself is the larger protection.** 200 leaves is 1.6 MiB
whatever the relation's size; with the anchor and the inner pages, some 800 fetches on a btree of height 3 and 1,000 on
a heap, growing with the height alone; CY-Q31's loop read 637 leaves 2,000 times a second.

**How 200 evenly spaced leaves are found** `[design]`, since the sibling chain cannot be entered in the middle:

- **a btree**: the k-th descent takes at each internal node the child at the same fraction of
  its fan-out. Even in leaves where fan-outs are; an append-built tree's thin right edge is over-read,
  which `ReadRelationPrior` corrects for a count (`src/stats/plan_stats.cpp:200`) and S1 has to for a share;
- **a heap**: its data pages are a chain in no order, so the same descent is made of its Keystone
  index and the leaf's entry names the page. A page is then drawn in proportion to its entries, dead
  ones among them until their slots are released.

Neither was tried. PLAN-AE-001-S3 drew every k-th leaf of a list, which neither is exactly; S1 reads both against a count.

## 4. The paths that need no change (R2) `[source-read]`

- **Writes**: `INSERT`, `UPDATE` and `DELETE` count their rows once a statement, after it has
  answered, in `CommandDispatcher::FinishWrite` (`src/server/command_dispatcher.cpp:10033`). A
  statement inside a `CALL` goes through the same handlers, and so does an `INSERT ... ON CONFLICT`,
  its updated rows counted as updates.
- **Reads**: nothing is recorded for a column, and nothing would be.
- **A drop** already calls `PlanStats::ForgetRelation`, which tries and never waits (DL-Q19); a column
  object keyed under its relation leaves by the same call.
- **A type change and a dropped column** have no such call, a relation object naming no column. R11 is
  answered at the read, not by a hook: a converted column has another slot's oid and generation; **a
  precision raised in the catalog alone keeps both**, so its object holds values that are still right,
  and S2 decides whether it drops or keeps it.

## 5. The row counts (Q12) `[source-read]`

- `RelationStats` has one part a core, relaxed single-writer words, **no latch**; a reader takes
  nothing a record can wait for (`include/kds/stats/relation_stats.hpp`).
- **`Snapshot()` is the only way to read it**, and walks 8,192 slots of 96 bytes for each core that has written (§1.3).
  Its callers are the view and the index purge driver, once a second and only where that is switched on. `auto`'s check should
  ask for the relations it watches by `Peek`, through one function added to the store, or up to 126 µs is a
  hold of the reactor every period for a default nobody chose.
- **What the counts hold**: rows of statements that succeeded, whether or not their transaction then
  rolled back; zero at each start; a relation past the 4,096th on a core is not counted at all, and would
  never read as stale.
- **They count rows, not columns.** An `UPDATE` of an unindexed column makes the relation stale. A
  relation a transaction load updates all day passes 10 % again and again. Q12 (a) has no floor on how often;
  S1 needs one `[design]`: a least gap between two gathers of one relation. It limits, and triggers nothing, so Q12 (b) stays refused.
- **A relation with no object** has no last gather to count from. H6 speaks of a "first pass": read as, a
  relation above the floor of rows with no object is due once. After a crash that is every one of them, at 200 leaves each.

## 6. CY's rules and marks against §0.1 and §0.2

"Replaced" gives way to this order; "narrowed" stands for what the order leaves it. **Only R3's rests on the
operator's mark (Q5)**; every other rests on an item adopted under auto gate (§4a of the order), and falls back to CY's if
the operator marks it otherwise.

| CY | against this order |
|---|---|
| R1 (one reader) | stands; `ADVISE PLAN`'s arm pricing (R10, S4) is the same reader |
| R2, R4, R5, R6 | stand (R8, R9) |
| R3 (only an explicit act changes the model) | **replaced** by §0.2 where the setting is `auto`; stands under `manual` |
| R7 (oid and generation) | stands; R11 adds the type change |
| R8 (a gather is a reader) | **narrowed**: "writes its result in one short transaction" fell with CY-Q25; the `IS` and no `X` stand; admin and autocommit stand for the statement, an engine's gather having no session |
| R9 (bands), Q19 | stand; for a column the band is on each derived estimate |
| R10 (behind OLTP) | stands, the operator's own, and made stricter by §0.1 and R2 to R5 |
| Q14 (its bar) | **replaced** by Q1: no 5 % at one core |
| Q0, Q1, Q15 (the gates) | spent: PLAN-AE-001's Q1 is this order's gate, met |
| Q2, Q3, Q16 (a) | Q16 **narrowed** by Q14: the engine replaces a gathered object when stale, never an imported or locked one; the steward's `observed` prior still replaces neither |
| Q4 (a) (a whole walk by default) | **replaced** by Q2: 200 leaves |
| Q5, Q6 | stand; Q6's list of inline bytes leaves a spilled value uncounted by value, since comparing two means reading the var-heap, which a gather does not |
| Q7 (no one view for the walk) | stands, and with Q26 there is none at all; one held across pauses would hold the purge horizon |
| Q8 (published at once) | stands; what `auto` publishes is never `PENDING` |
| Q9, Q12, Q29 (document, history of 8) | stand; **Q12 narrowed**: the engine's versions take no place in it (Q14) |
| Q10, Q13, Q30 | stand, not in this order |
| Q11, Q22 (ceiling at the write) | **narrowed**: a user's gather past the ceiling is refused; an automatic one has nobody to refuse and is skipped, counted |
| Q17 (out of range is the constant) | stands |
| Q18 (a capture prices the average) | stands (Q9) |
| Q20 (a) (sketches) | **narrowed**: 200 leaves hold at most some 50,000 values of a column, 22,200 of S1's rows, so a sample is held exactly under a byte cap with no sketch; a sketch is needed only by a whole walk |
| Q21 (the `IS` a slice) | stands |
| Q23 (the mount's seed) | stands |
| Q24 (no column surface) | **replaced** by the order itself |
| Q25 (in memory, saved by a clean stop) | stands |
| Q26 (live slots counted) | stands for the relation object. **Narrowed** for a column: a sample's share needs no count of the whole |
| Q27 (the session's core, 16 leaves) | **replaced** for a column gather by R1, Q6 and §2; stands for the relation form (Q3 (a)) |
| Q28 (what a lock stops) | stands; R15 adds the engine. **Narrowed**: `auto` meets a lock silently, with no refusal to answer |
| Q31 (16 leaves in 2 ms) | **narrowed**: a ceiling when idle (R3), no longer the protection |

A relation's object under `auto` (Q10 (a)) is still counted by a whole walk (Q26), which no cap bounds. The
sample gives rows and leaves by estimate, as PS1 does; **an engine-made relation object should be the estimate, not the walk** `[design]`, or
Q2's cap is lost on the first large relation.

## 7. What this changes in the order

1. S1 does not extend `GatherRun`: slices that are tasks of their own (§2.2).
2. Q6 takes its second arm (§2.1).
3. Q7 (a) stands with the release and the miss refusal, its note cleared (§3); its fallback (b) is not needed for want of the ring.
4. S1 needs no sketch unless it builds the whole walk. Proposed: S1 takes the sample alone, and a whole walk stays
   `NotImplemented`, since a bigger one buys accuracy, the second of §0.1's three.
5. Q4's floor and Q2's sample are one number, 200: a gather cut short publishes nothing, and "shrinks its sample"
   (R4) has no room above the floor. A relation of fewer leaves is read whole.
6. Q12 gains a least gap (§5), and an engine-made relation object is estimated (§6).

## 8. Not done

Nothing was built and no server ran. **Not read**: what a look costs under load, and the faults a gather makes in a full pool; the thresholds; how even the two
descents are; a stop or a crash in the middle of a gather. S1 owes each.
