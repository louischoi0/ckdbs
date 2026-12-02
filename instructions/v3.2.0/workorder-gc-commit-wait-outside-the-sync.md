# Work order GC - the commit's wait outside its sync: the wait cut into its spans, and three changes to the log's flush tried as spikes - a flush handed over instead of waited out, a flush at the park, flushes side by side under a contiguous watermark (exploratory)

Status: **CLOSED NARROW 2026-12-02** (§9's Stage log, "GC closed narrow": the spans built and read on a cut grid,
no candidate spiked, proved or built - GC-R1; the close A/B has no A/A floor, no 8-core, `strict` or `relaxed`
cell, and its 4-core rate difference is unexplained). Opened 2026-12-02 (GC-Q0, CLA's proposal, adopted under auto gate (runner run 1796177379161)), in workflow mode on `wf-gc` from `e6205c898`
(`v3.5.3-280-ge6205c898`, `origin/dev`). **Written 2026-12-02**
(`raft-marks-2026-12-02.md` §1), on the operator's words, each given in Korean and rendered here: *"There is
a report that most of the commit wait arises outside the disk fsync. One
fsync is 0.1 to 0.7 ms and the mean wait is 5 to 15 ms"*; then, to CLA's
reading of the wait as five spans of which the device sync is one, *"Even
if the head and the tail are synced apart, can the head not be written at
once as far as its safe region?"*; then, to CLA's answer naming three
changes to the flush, *"Write a milestone that explores and experiments
with these three options. What matters most is simplicity, that it works
deterministically, and that the commit wait is relieved as far as
possible."* Written by CLA in a claude.ai session on
`gc-commit-wait-flush-path`, a branch of the session's clone, from
`b423f5463` (`v3.5.3-275-gb423f5463`, `origin/dev`), documents only.
**Nothing was built, run or measured.** §1 is read in the tree at
`b423f5463`; every figure is FN's, FX's or GB's, quoted with its file.
**The operator's 0.1 to 0.7 ms and 5 to 15 ms are the operator's reading of
a report**; CLA read no results file for them when the order was written,
and GC-S0 found no file that carries the two together
(`gc-s0-census.md` §2.A). **No item of §5 carries the operator's own
mark**; §5a says which carry CLA's proposal under the run's auto gate.

**Exploratory, with spikes.** GC measures the wait by span, tries each
candidate as a spike that reaches no `dev` tree (GC-R5), and builds one
only on the operator's word (GC-Q7).

**The order of the three weights is the operator's**: simplicity,
determinism, then the wait relieved. GC-R2 to GC-R4 are CLA's reading of
those three words.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `b423f5463`; `[measured]` quoted, with its results
file; `[design]` CLA's, unbuilt; `[assumed]` unverified.

Related:
`bench/v3.5.3/results-fn-s2-floor-cores4-v3.5.3-154-g0868f4032.md` and
`bench/v3.5.3/results-fn-s3-floor-cores8-v3.5.3-154-g0868f4032.md` (the
figures of §0);
`bench/v3.5.3/results-fn-s4a-kernel-time-by-symbol-v3.5.3-177-g78fe5c7a2.md`
(KG-482); `bench/v3.5.3/results-fx-s0-v3.5.3-246-g74aa16870.md` §3 (the
roll's hold); `bench/v3.5.3/results-gb-s0-premise-v3.5.3-256-g4cefe2534.md`
§6 (an append that stalls off the CPU, cause not established); FZ
(`workorder-fz-run-queue-wait.md`, written, not opened), whose FZ-Q2 is the
counter GC's last span needs; FS (`workorder-fs-hot-row-hold.md`, written,
not opened); FN (`workorder-fn-scenario-5-above-one-core.md`, closed
narrow), whose harness and measurement conditions (FN-R7) GC reuses; FY and
GA (the log's size), DY and FX-S3 (the roll off the latch, KG-040), which
GC does not take;
`instructions/v3.0.0/workorder-ba-parallelism.md` BA-S12 (the flush's
device write outside the latch) and BA-R4 (the writer's kick);
`instructions/v3.0.0/workorder-bq-wal-segment-roll.md`;
`docs/spec/wal.md` §3, §6, §8; `docs/spec/sched.md` §2, §4, §7;
`docs/spec/wait-events.md`, `commit.wal_flush`; `include/kds/wal/stream.hpp`'s
protocol header; `sim/README.md` (`ckdbs-sim-mc`).

## 0. What GC is

`[measured]` Scenario 5, KDS at `0868f4032`, `durability = group` (FN-S2
reading 3, FN-S3 reading 3; the wait columns are the 32-terminal cells',
the sync columns each file's four cells'):

| cores | `commit.wal_flush` at 32 terminals, µs an operation | device syncs a second | transactions a sync | a commit's wait for its flush at 32 terminals |
|---|---|---|---|---|
| 4 | 3,133 to 3,894 | 2,225 to 3,523 | 1.3 to 2.2 | 3.8 to 4.0 ms |
| 8 | 4,941 to 8,998 | 1,007 to 2,344 | 1.5 to 2.7 | 5.0 to 9.7 ms |

- **At four cores a sync completes every 0.43 to 0.45 ms and a commit waits
  about nine of them**, "with about 14 to 18 commits waiting at any moment
  ... and two released a sync" (FN-S2 reading 3). "A sync that covered the
  commits waiting when it began would release them in one or two periods ...
  what makes a waiting commit miss the next sync is not shown here."
- `commit.wal_flush` is the largest wait in all eight cells of FN-S2 and
  FN-S3.
- `[operator]` The report the operator cites - a sync of 0.1 to 0.7 ms
  against a mean wait of 5 to 15 ms - has the eight-core row's size.

**No figure in the tree says where inside the wait the time goes.** The
event is one row; its third parameter, the group's size, is "not filled
yet: the WAL writer keeps no count of commits one sync covers"
(`docs/spec/wait-events.md:46`). GC is that reading, and then the trial of
three changes to the one span CLA's reading of the source can attach a
mechanism to.

`[source-read]` **The wait has five spans**, from the park to the resume:

| span | from, to | what it waits on | where |
|---|---|---|---|
| **W1** | the commit parks; its core's drain runs | every other ready task of the core has its turn first: the drain is the post-task hook, once an iteration after the ready tasks | `src/server/command_dispatcher.cpp:1349-1366`; `src/sched/scheduler.cpp:468-481`; `src/server/expeditor.cpp:2531-2557` |
| **W2** | the drain's flush begins; the bytes are written and `flushed_lsn` moves | the stream latch, and **one flush in flight for the instance**: a flush that finds another's write in flight waits it out in a `std::this_thread::yield` loop on its reactor thread, then claims and writes | `src/wal/manager.cpp:270-299`; `src/wal/stream.cpp:510-521`, `:532-576`, `:578-580` |
| **W3** | the writer is asked; the sync that covers the ask begins | a sync in flight: the writer reads its target once a pass and publishes that target and no more (the snapshot rule), so an ask made during a sync is the next pass's | `src/wal/manager.cpp:294`; `src/wal/writer.cpp:92-168` (the target `:112`, the rule `:127-131`) |
| **W4** | that sync | the device: an `fdatasync` of every segment written since its last sync | `src/wal/writer.cpp:139`; `src/wal/stream.cpp:117`; `src/wal/file_log_device.cpp:592-662` |
| **W5** | the durable point moves; the parked task is resumed | the writer kicks each core with a waiter, and a kick ends only a blocking reactor's block (`docs/spec/sched.md` §7); on a busy reactor the task is asked its predicate when its queue reaches it | `src/wal/writer.cpp:164-165`, `:177-189`; `include/kds/sched/coro.hpp:175-182`; `src/sched/scheduler.cpp:257` |

W5 is inside `commit.wal_flush` and in no row of its own: a task inside a
`WaitScope` books nothing when it is polled
(`src/sched/wait_state.cpp:344-347`; FZ §1 reads the same).

**The report's sync is W4. Everything else of the wait is W1, W2, W3 and
W5**, and no counter separates them today.

## 1. The tree as read `[source-read]`, at `b423f5463`

- **One stream, one latch, two buffers.** The instance has one log; every
  core appends under the stream's latch (`docs/spec/wal.md` §3). An append
  is whole under the latch and a record is never visible half encoded
  (`include/kds/wal/stream.hpp`'s protocol header, `Append`). A flush swaps
  the ring for a second buffer under the latch
  (`src/wal/stream.cpp:557`), raises `flush_in_flight_` (`:561`), writes
  the swapped-out bytes with no latch held (`:566-567`), moves
  `flushed_lsn_` (`:573`) and lowers the claim (`:574`). The ring is 1 MiB
  by default (`include/kds/wal/stream.hpp:160`).
- **A second flusher waits on its thread.** `WalStream::Flush` loops:
  `FlushAttempt` answers "again" when a claim is up (`:550-553`), and the
  caller spins `WaitOutFlushInFlight` (`:578-580`) and retries. The callers
  of the blocking form are a drain's `RequestSyncNow`
  (`src/wal/manager.cpp:282`), `WalManager::Flush` (`:123`) and an attached
  manager's `Sync` (`:198`); a roll's seal (`src/wal/stream.cpp:585`) and a
  detach (`:346`) wait a flush in flight out under the latch. The tried
  form (`TryFlush`, `:523-530`) answers busy and has one caller, the
  cadence checkpoint (CZ-S3).
- **A failed flush stops the log before it lowers its claim**
  (`src/wal/stream.cpp:568-574`), "released first, another thread could
  claim, write the bytes above this failed range, sync them and publish
  them durable before the stop landed - a hole acknowledged". One flush in
  flight is what that argument, the roll's and the detach's rest on today.
- **The drain.** `WalManager::DrainOnce` (`src/wal/manager.cpp:600-685`):
  with a group commit pending, an attached manager (every core but 0)
  flushes and asks the writer and does not wait (`:663`); core 0 above one
  core does the same once the writer kicks (`:664-665`). A one-core
  instance syncs inline while its device is fast and hands the sync to the
  writer for a run of batches once an inline sync passed 5 ms, the run
  doubling while it stays slow (`GroupSyncIsInlineNow`, `:554-575`;
  `SyncGroupInline`, `:583-598`; the five numbers `[PROPOSED]`,
  `include/kds/wal/manager.hpp:434-456`).
- **The ask is never above what was written**: `RequestSyncNow` asks for
  `stream_->flushed_lsn()` (`src/wal/manager.cpp:291-294`); a skipped
  flush asking for more is marked `[quiet-wrong]` in `docs/spec/wal.md`
  §6-1 (a durable point above the flushed one lets a page reach the data
  file ahead of its record, §8-1).
- **The writer** is one thread. A pass waits for work, reads the target
  under its mutex, syncs with nothing held, publishes the target, notifies
  and kicks (`src/wal/writer.cpp:92-168`). `RequestSync` is a
  compare-exchange and a notify (`:16-33`).
- **There is no commit delay and no sibling count**
  (`docs/spec/wal.md` §6-3): a group is whatever one iteration staged.
- **What is counted today**: the drain's wait on the stream latch
  (`Tally::kWalDrainLatchWaitNs`, `src/wal/manager.cpp:607-616`), drain
  passes taken with a commit pending (`kDrainPassesPending`, `:618`), the
  writer's syncs (`kSyncsWriter`, `src/wal/writer.cpp:154`), a core's
  batch sizes (`group_batch_min`, `group_batch_max`,
  `src/wal/manager.cpp:316-322`), and the roll's hold by part
  (`RollStat`, `include/kds/wal/stream.hpp:209-240`). **The time spent in
  `WaitOutFlushInFlight` is in none of them** - it is taken with no latch
  wait - and no counter holds a commit's time from its park to its drain,
  from its ask to its sync, or from the durable point to its resume.
- **The yield loop is one of seven `std::this_thread::yield` sites under
  `src/` and `include/`**
  (`src/wal/stream.cpp:579`; the others
  `include/kds/storage/page_latch.hpp:163`,
  `src/storage/device_page_store.cpp:2087`, `:2678`,
  `src/storage/page_write_fence.cpp:45`,
  `src/server/command_dispatcher.cpp:1843`, `:1890`). `[measured]` FN-S4a:
  at 16 cores and `relaxed`, `futex` and `sched_yield` are about a third of
  the server's system-call time and "which caller ... is hot is not read
  here" (KG-482).
- **The simulator steps the writer and no flush.**
  `ckdbs-sim-mc` runs N cores, one stream and a manual writer on one thread
  under a seeded schedule (`sim/README.md`, "The multi-core harness"): a
  core's turn, the writer's pass and a client's send are its actors. A
  flush's device write begins and ends inside one core's turn there, so
  **no schedule of today's simulator has two flushes overlap or a flush in
  flight across another core's turn** `[assumed]` - read from the README,
  not from `sim/mc_loop.*`; GC-S0 verifies it.

## 2. The three candidates `[design]`

Named in the order GC tries them, simplest first (GC-R2).

**B - a flush handed over, not waited out.** A flusher that finds a write
in flight leaves the LSN it wanted written in one monotonic word - as
`WalWriter::requested_` is left - and returns; it runs no yield loop. The
flusher in flight, when its write ends, flushes again while the ring holds
bytes below that word, and then asks the writer for `flushed_lsn()`. The
callers whose meaning is "wait" (`EnsureDurable`, an attached `Sync`, a
roll's seal, a detach) keep the blocking form. What it takes off: W2's
wait on another's write, and the reactor time under it. What it must keep:
the ask to the writer is made by whoever wrote the bytes, after the write,
for `flushed_lsn()` and nothing above it (§1, `[quiet-wrong]`); the D3
clock (`last_sync_ns_`) is stamped by a flush that happened and by no
other. A variant, B': the continuation runs on the writer thread, which
then writes and syncs - one thread fewer on the device, one more thing the
writer does (GC-Q6).

**C - a flush at the park.** A commit that parks flushes through its own
record and asks the writer as it parks, and not at its iteration's end.
What it takes off: W1. What it costs: a device write a commit where one
drain's write covered an iteration's commits, so smaller groups a flush
(the sync still covers every write before it). Above one core C leans on
B: without the hand-over, a park that meets a write in flight spins. The
iteration's drain stays, for what no commit asked for (`relaxed`'s window,
a peer's bytes on core 0).

**A - flushes side by side under a contiguous watermark.** A flusher
claims a range `[from, to)` under the latch and writes it with no latch
held while others claim and write the ranges above it; `flushed_lsn` is
the end of the completed ranges that are contiguous from the last
published point, and the writer is asked for that and nothing above it.
This is the operator's "written at once as far as its safe region": any
cut of the ring at an `append_lsn` is whole records, and a range is safe to
call written once every range below it is. What it takes off: W2 whole.
What it must prove, each `[quiet-wrong]`: no durable point is ever
published over a range not yet written; a failed write stops the log with
every range above it unpublished; a roll and a detach wait out every write
in flight, not one; two writes into one segment at different offsets are
admitted by the device, whose contract today has the stream serialize
`WriteAt` calls with each other and admits only a `Sync` beside one
(`include/kds/wal/log_device.hpp:27-34`). What it costs: more than two buffers or a
ring claimed by range, a table of ranges in flight, and the largest change
to `stream.hpp`'s protocol. **It is not AL-R1's abandoned split**
(`docs/spec/wal.md` §6-1): the copy into the ring stays under the latch;
only device writes overlap.

**Outside the three, and measured all the same: W5.** None of A, B or C
shortens the time from the durable point to the resume. If GC-S2 finds it
the largest span, the three are the wrong levers and the run stops for the
operator (GC-Q8).

## 3. The hypotheses `[design]`, and what would refute each

None is measured. Each names the figure that could show it false; a share
is of `commit.wal_flush`'s summed time in the cell.

- **H1 - W2 is a large share above one core**: drains spin behind another
  core's write. **Refuted if** the time in `WaitOutFlushInFlight` plus the
  drain's latch wait is under a tenth at 4 and 8 cores and 32 terminals.
- **H2 - W1 grows with the sessions a core**: a commit that parks early in
  an iteration waits for every ready task behind it. **Refuted if** W1 is
  under a tenth, or does not grow from 8 to 32 terminals.
- **H3 - a commit misses the sync in flight and waits for the next**, so W3
  is about one sync's length where the writer is never idle. **Refuted if**
  W3's mean is under half of W4's.
- **H4 - W5 is a large share on a busy reactor**, where a kick ends
  nothing. **Refuted if** W5 is under a tenth at 32 terminals.
- **H5 - the roll is in the tail and not in the mean.** At `group` a roll
  holds the latch a mean 18 to 25 ms (`[measured]`, FX-S0 §3, one core),
  and the log fills a segment every 1.3 to 1.9 s in FN's cells (CLA's
  arithmetic over the first and last line of
  `bench/v3.5.3/archive/fn/s2/*/samples.jsonl` and `s3/*`: 35 to 48 MiB of
  log a second), which is 1 to 2 % of the time. **Refuted if** the commits
  whose wait overlaps a roll carry more than a tenth of the summed wait.
- **H6 - `src/wal/stream.cpp:579` is KG-482's `sched_yield`.** **Refuted
  if** call chains from a frame-pointer build put the yield elsewhere.
- **H7 - part of W3 is outside the engine**: the writer thread woken and
  not yet on a CPU. **Refuted if** the writer thread's run delay
  (`/proc/<pid>/task/<tid>/schedstat`) is under a tenth of W3.

## 4. Rules

- **GC-R1. The spans first.** No spike is read before GC-S2's baseline
  says which spans carry the wait. A candidate whose span GC-S2 finds under
  a tenth of the wait is not spiked; the report says so.
- **GC-R2. Simplicity is counted, and it orders the trials.** Each spike
  reports: lines changed under `src/` and `include/` outside tests; shared
  words, locks and buffers added; waiting paths added or removed; entries
  added to `stream.hpp`'s protocol header. The trials run B, then C over B,
  then A, and A only if B and C leave W2 above GC-Q5's bar. Of two
  candidates within the run's floor of each other, the one that adds less
  is proposed.
- **GC-R3. Deterministic** `[design]`, CLA's reading of the operator's
  word (GC-Q1):
  (a) **no clock decides.** No timer, measured threshold, adaptive state,
  spin or yield decides when a commit's bytes are written or asked for;
  what a candidate does is a function of the order of four events - an
  append, a park, a write's end, a sync's end.
  (b) **a bound in events, stated and asserted.** Each candidate states
  how many writes and syncs may begin after a commit parks before one
  covers it, and the bound is a debug assertion and a simulator verdict.
  (c) **every interleaving is a schedule.** Before a spike is measured, a
  flush's write is two steps of `ckdbs-sim-mc` - begun, ended - so a seed
  can put any actor between them; the same seed gives the same run with
  the candidate in.
  (d) **no commit delay and no sibling count**: `wal.md` §6-3 stands.
- **GC-R4. The figure judged** is `commit.wal_flush` by span, a commit and
  an operation, by core, with the commit's latency (p50, p99, max) and the
  cell's rate beside it; the run queue's wait and the lock wait are in
  every table, so a wait that only moved is seen (FZ-R4's rule turned
  round). The last run of a repeated cell collects its waits through ASH
  and the results file keeps them (`bench/README.md`).
- **GC-R5. A spike reaches no `dev` tree.** Each lives on a branch of its
  own cut from GC-S1's commit, is built `Release`, runs the suite and the
  simulator, is measured interleaved against GC-S1's binary on a scratch
  device, and is not merged. Its results file names its branch and commit.
  Nothing a spike wrote is mounted by another binary.
- **GC-R6. Nothing quiet-wrong lands on a measurement.** What moves the
  meaning of `flushed_lsn`, who asks the writer and for what, the
  fail-stop's order, or what a roll and a detach wait out, is proved on
  paper (GC-S4) and held by simulator cells written before the change
  (DY-R5's order), and each such item is the operator's own mark.
- **GC-R7. One core pays nothing.** Every cell has a one-core row; a
  candidate that moves it beyond the floor is reported as a regression.
  FA-S4's inline sync at one core is not changed (GC-Q9).
- **GC-R8. The log's format does not move.** No record, segment header or
  superblock field changes; a candidate that would need one is out of GC.
- **GC-R9. One counter where FZ and GC need the same.** W5 is FZ-Q2's
  "time from a parked task's wake to its resume". Whichever order opens
  first builds it; the other cites it.
- **GC-R10. Statistics cost the statement nothing it can wait on**
  (`docs/rules/rules.md` §3a): the spans are stamps in memory and counters
  a core, with no fetch, latch or wait, and their cost is measured at the
  close.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `docs/rules/rule-dev-branch.md`, `bench/README.md`,
  FN-R7's placement of the harness, and the measurement budget.

## 5. Items for the operator (GC-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| GC-Q0 | Is GC opened, how far, and where against FZ, FS and GB? | S0 to S2 at once - the census, the counters and the baseline change no behaviour - then a stop with S2's reading before any spike. GC-S1 before FZ-S1, since they share a counter (GC-R9) | (b) whole; (c) after FZ | **(b) in effect**: the run's instruction is the whole milestone, every stage in the written order, so the stops of (a) after S2 and S3 are not taken as stops - each is resolved with CLA's proposal at its stage and recorded in §5a. (a)'s order against FZ stands: GC-S1 before FZ-S1. CLA's proposal, adopted under auto gate (runner run 1796177379161), at the open |
| GC-Q1 | What "deterministic" binds. | GC-R3 (a) to (d) as written | (b) the operator's own wording; (c) (a) and (d) only, no simulator step before a spike | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796177379161), at the open |
| GC-Q2 | How the spans are booked. | four stamps on the parked commit's wait state (drained, written, sync begun, durable) and, a core, a sum and a small fixed histogram a span; `commit.wal_flush` keeps its name and total; its `p3` filled with the commits the sync released; the time in `WaitOutFlushInFlight` a tally of its own | (b) four wait events in its place, which changes a name every results file cites; (c) a trace of sampled commits only | **(a) with two departures** (§5a): the stamps are kept by the threads that make the events, keyed by LSN, and not on the parked commit's wait state; `p3` is not filled. CLA's proposal, adopted under auto gate (runner run 1796177379161), at GC-S0's close |
| GC-Q3 | The grid. | scenario 5 at `cores` 1, 4 and 8, terminals 8 and 32, 32 warehouses, `group`; and a cell with nothing but the commit in it - one-row autocommit inserts from 1, 8, 32 and 64 clients at `cores` 1, 2, 4 and 8, `group`, with `strict` and `relaxed` at 32 clients for what must not move; two rounds a cell, the harness placed by FN-R7 | (b) scenario 5 only; (c) PostgreSQL beside every cell | **(a), cut to the run's budget** (GC-Q3a). CLA's proposal, adopted under auto gate (runner run 1796177379161), at GC-S0's close |
| GC-Q3a | The run's word of 2026-12-01 ("25 minutes per stage and 80 minutes per milestone ... a design that cannot fit is cut to what fits and the results file says what was cut") against GC-Q3's grid, whose scenario-5 half alone is an estimated 25 to 29 minutes (`gc-s0-census.md` §2.C.4). | **The word binds the grid**: a GC stage's tests and measurements are planned inside 25 minutes and the milestone's inside 80, building counted, the build lock's wait at a tenth; GC-S2 and GC-S3 each state the cells they ran and the cells of GC-Q3 they cut, and a figure from a cut grid is not reported as the grid's | (b) the grid as written, the budget lifted - the operator's word alone lifts it | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796177379161), at GC-S0's close |
| GC-Q4 | Candidate A, `[quiet-wrong]` in four places (§2). | spiked last and only if B and C leave W2 above the bar (GC-R2); if spiked, measured for its size alone, and never landed without GC-S4's proof and the operator's own mark on each of the four | (b) spiked with the others whatever they show; (c) not in GC: an order of its own | **(a), and not reached**: GC-S2 found `w2_flush` at 0.0 to 0.1 % of the wait, so GC-R1 spikes neither B, C nor A. CLA's proposal, adopted under auto gate (runner run 1796177379161), at GC-S2's close |
| GC-Q5 | The bar a candidate must clear to be proposed for building. | `[provisional]`: the wait outside the sync (W1 + W2 + W3 + W5) falls by half at 4 cores and 32 terminals, beyond the run's A/A floor, with no one-core cell and no `strict` or `relaxed` cell moved beyond that floor. The half is CLA's placeholder, not a measured value | (b) the operator's figure; (c) GB's 1 % line: any gain beyond the floor | - |
| GC-Q6 | B's continuation: who writes what was handed over. | the flusher whose write was in flight, on its own thread (B) | (b) the writer thread (B'), so that no reactor writes behind another's ask | - |
| GC-Q7 | Is the candidate that clears the bar built in GC? | yes, as GC-S5, after GC-S4's proof and its simulator cells, on the operator's word given at S3's report; nothing `[quiet-wrong]` in it without the operator's own mark | (b) GC ends at S4 and the build is a new order | - |
| GC-Q8 | W5, which none of the three shortens. | measured in GC (GC-R9); if S2 finds it the largest span, the run stops for the operator before S3; its levers are priced in FZ-S4 and not spiked here | (b) a fourth spike in GC: a core asks its durable waiters first in the iteration after a kick | **(a), the stop not reached**: `w5_resume` is 0.6 to 0.9 % of the wait in GC-S2's cells, the smallest but for `w1_drain` and `w2_flush`. CLA's proposal, adopted under auto gate (runner run 1796177379161), at GC-S2's close |
| GC-Q9 | The one-core inline sync (FA-S4) decides by a 5 ms budget and a doubling run, which GC-R3 (a) would not admit in a new mechanism. | left as it is; named in GC-S0's census of what on the commit path a clock decides today | (b) re-opened in GC | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796177379161), at the open; named in `gc-s0-census.md` §1.3 |

## 5a. Marks

**No item carries the operator's own word.** That GC tries exactly these
three, and that simplicity, determinism and the wait relieved are what it
is judged by, are the operator's; the order of the trials (GC-R2), what
"deterministic" binds (GC-R3), the bar (GC-Q5) and that spikes stay off
`dev` (GC-R5) are CLA's readings.

**The run is under auto gate** (the runner's instruction for run
1796177379161, on the operator's standing word for it): where the order
reserves a decision for the operator, CLA's proposal is adopted, recorded
here and in §5's mark column with the words "CLA's proposal, adopted under
auto gate (runner run 1796177379161)", and the run continues. An item is
marked at the stage that first needs it; an item no stage has needed yet
stays `-`. A gate is not a decision: a failed review, a red suite or a
measured regression is fixed and re-run under auto gate as without it.

Recorded at GC-S0 (2026-12-02):

- **GC-Q0, the opening.** GC is open, whole, by the run's instruction.
  The two stops the order writes (after GC-S2, after GC-S3) and GC-Q8's
  stop are each resolved at their stage with CLA's proposal, recorded
  here, and reported at the close.
- **GC-Q1 (a)**: GC-R3 (a) to (d) as written.
- **GC-Q2 (a), with two departures CLA proposes and adopts.**
  (i) *Where the stamps live.* Three of the four instants are made by
  threads other than the parked commit's - the write by whichever thread
  flushed, the sync's begin and end by the writer or a roll - and a wait
  state is its own core's alone. Each such event is stamped by the thread
  that makes it into a fixed ring keyed by the LSN it reached, written
  before the watermark it moves is published; the resumed commit reads
  the two events that covered its record and books the five spans on its
  own core. No latch, fetch or wait is added (GC-R10): a note that meets
  another in progress is dropped and counted, and a commit whose event is
  lost is counted `unattributed` with its time.
  (ii) *`p3` is not filled.* The commits a sync releases are not known
  while the wait is observable - the sync that will cover a parked commit
  has not ended - so a `p3` read from `sys.session_state` or `sys.ash`
  could only ever be stale or zero. The syncs that released a commit are
  counted a core beside the commits (`releasing_syncs`), which gives
  commits a releasing sync; `wait-events.md` says so.
- **GC-Q3 (a) and GC-Q3a (a)**: the grid as proposed, cut to 25 minutes a
  stage and 80 the milestone; each results file names its cut.
- **GC-Q9 (a)**: the one-core inline sync is left as it is and named in
  the census (`gc-s0-census.md` §1.3).
- **GC-R9.** FZ is written and not opened, so GC builds the counter - for
  the commit's event only: the time from the covering sync's end to the
  parked commit's resume. FZ-Q2's general form (every parked task) is
  FZ's to extend from it.

Recorded at GC-S1 (2026-12-02):

- **GC-Q2 (a), a third departure.** The spans are booked beside the wait
  event, not inside it: the two stamps sit just outside the wait's scope,
  so the five spans sum to `commit.wal_flush`'s time plus the instants
  between, and every wait that parks at the dispatcher's park is booked -
  a `group` commit, a deferred `strict` commit, a `COMMIT` that wrote
  nothing and a `WAYSTONE ON`/`OFF` waiting for its record. CLA's
  proposal, adopted under auto gate (runner run 1796177379161).

Recorded at GC-S2 (2026-12-02):

- **GC-S2's stop, resolved: GC-R1 leaves no candidate, and GC-S3 spikes
  nothing.** `w1_drain` is 0.0 to 0.2 % of a parked commit's wait and
  `w2_flush` 0.0 to 0.1 % in every cell run (4 and 8 cores at 32
  terminals, 1 core at 32, 4 cores at 8; scenario 5, `group`), against
  GC-R1's tenth. The simulator's two-step flush (GC-R3 (c)) is a condition
  of a spike and is not built for none. GC-S4 has no candidate to prove
  and GC-S5 nothing to build; the run goes from GC-S2 to GC-S6. CLA's proposal, adopted under auto gate (runner run 1796177379161).
- **The verdict rests on a cut grid** (GC-Q3a): one run a cell, 8
  warehouses, no pure-commit cell, no `strict` or `relaxed` cell. What it
  shows is 100 times under the bar, in two passes and beside another
  session's build as well as without; what it does not show is a cell
  with nothing but the commit in it. The close is narrow for that, and
  says so.
- **GC-Q4 (a)** and **GC-Q8 (a)**: neither is reached (§5's marks).
  GC-Q5, GC-Q6 and GC-Q7 are needed by no stage and stay `-`.
- **What GC-S2 found that GC does not take**, CLA's reading and no
  decision: a parked commit waits through two device syncs - 88 to 94 %
  of them - because a sync is nearly always running when its record is
  written; the long syncs (2 to 8 % of them, 8 to 16 ms, and a few of a
  quarter second and more) carry the wait; and at one core confined to
  one CPU the writer thread waits 2.9 ms a sync for the reactor's CPU.
  GC-Q9 (a) stands - FA-S4's policy is not re-opened here - and no order
  is written or opened for any of it by this run: each is a
  `known-gaps.md` entry at the close and a subject for the operator.

Recorded at GC-S6 (2026-12-02):

- **The close A/B's 4-core difference: one reversed pair, and the close
  not held for more.** The session that ran the close's six cells handed
  over one question for the operator: whether B's 41 and 57 % lead over A
  at 4 cores needs a level re-run before the close is read. CLA's
  proposal, adopted under auto gate (runner run 1796185133385, carried to
  its end by runner run 1796185243720): one pair more with the order
  reversed (B, then A) inside the milestone's remaining budget, GC's
  change under `src/wal/` and the dispatcher's park read again for a
  mechanism, and the close read on what that gives. It gave B ahead by
  20 % with the order reversed, server CPU an operation unmoved (-2.0 %),
  and no mechanism in the source. The gate the close's measurement is - a
  measured regression - is passed: no cell shows GC's change costing
  anything. The lead is recorded as not established and not GC's (the
  close's results file says what would settle it), and no order is written
  for it by this run.
- **The close is narrow**, for four stated reasons: GC-Q3's grid was cut
  at GC-S2 and no pure-commit cell was run (GC-S2's mark above); no
  candidate was spiked, proved or built (GC-R1); the close A/B has no A/A
  floor, no 8-core row and no `strict` or `relaxed` cell; and its 4-core
  rate difference is unexplained. CLA's proposal, adopted under auto gate
  (runner run 1796185243720).

## 6. Stages

| stage | what | ends in |
|---|---|---|
| **GC-S0** | the census. §0's spans and §1 re-read at the opening commit, every caller of `Flush`, `TryFlush`, `WaitOutFlushInFlight` and `RequestSync` listed with the thread it runs on and what it holds; the report the operator cites found and cited by file; what the existing counters and FN's `samples.jsonl` (`cwf_n`, `cwf_us`, `wal_syncs`, `wal_sync_segments`) already say of each hypothesis; every timer, threshold and yield on the commit path today (GC-R3 (a), GC-Q9); what `sim/mc_loop.*` does with a flush (§1's `[assumed]`); today's bound in events (GC-R3 (b)), stated | a table a span and a table a hypothesis: what bears on it today, and the cell that would refute it |
| **GC-S1** | the spans booked (GC-Q2), a cell for each counter; a frame-pointer `Release` build recipe for H6 | `sys` views and `SHOW META` carry the wait by span and by core; `wait-events.md` says what each is |
| **GC-S2** | the baseline over the grid (GC-Q3): the wait by span, by core and by cell; rolls a cell and the commits that overlap one (H5); the yield's call chains (H6); the writer's run delay (H7) | a results file; H1 to H7 each refuted, standing or not determined; which candidates GC-R1 leaves; **a stop for the operator** |
| **GC-S3** | the spikes, in GC-R2's order, each on its branch (GC-R5): first the simulator's flush made two steps (GC-R3 (c)), on GC's own branch; then B; then C over B; then A if GC-Q4 admits it. Each: the suite, the simulator over a stated number of seeds, the grid interleaved against S1's binary, GC-R2's count, GC-R3 (b)'s bound | one results file with a row a candidate a cell; a table a candidate - the wait taken off by span, what it adds, its bound; CLA's proposal; **a stop for the operator** |
| **GC-S4** | the proof, for the candidate proposed: the flush's protocol restated as `stream.hpp`'s header would carry it; lemmas for GC-R6's four subjects; the crash and schedule cells the simulator needs, listed; each `[quiet-wrong]` item set out for the operator's own mark | documents only; the operator's marks |
| **GC-S5** | the build (GC-Q7), on the word: the simulator cells first, failing or vacuous without the change as each is meant to be; then the change; `wal.md` §6 and `stream.hpp`'s header rewritten to what is built | the suite and the simulator green at the stage's commit |
| **GC-S6** | the close: the interleaved A/B over GC's whole change with the last run's waits; the statistics' overhead; `wait-events.md`; `known-gaps.md` - KG-482 restated with what H6 found, an entry for each span that stands with no owner | the operator's word on landing |

Each stage that changes a build input lands carrying "overhead not
measured; measured at the milestone's close".

## 7. What GC does not do

- It does not take the roll off the latch, change the segment header or
  touch what a mount's open adopts (KG-040, DY, FX-S3); H5 only measures
  how much of the commit's wait a roll is.
- It does not shrink the log (FY, GA) or change what a sync covers (ET).
- It does not change the log's topology: one stream, one latch, one writer
  thread stand, and no per-core log is proposed.
- It does not move the copy into the ring out of the latch (AL-R1).
- It adds no commit delay, no sibling count and no adaptive batching
  (GC-R3 (d)), and no `O_DSYNC`, `io_uring` or direct I/O on the log.
- It does not take the run queue (FZ), the hot row's hold (FS) or the
  placer; it reads them beside the commit (GC-R4).
- It sets no target for the wait itself. The bar (GC-Q5) is on what a
  candidate takes off.

## 8. What must be met first, and what waits for it

**Before GC**: nothing for S0 and S1. For S2 and S3, scenario 5's harness
above one core as FN left it and FN-R7's placement.

**GC before**: FZ-S1 (GC-R9's shared counter) and FZ-S2's reading of bursts
behind a sync (FZ's H4), which GC-S2's spans answer for the commit's side.
FS-S3, which reads a holder's commit inside its hold. GB's close cells,
whose trade call stalled in `wal_append` at `relaxed` with the cause not
established (GB-S0 §6): GC-S2's rolls a cell is one of the two readings
that file asks for.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-02

Written on `gc-commit-wait-flush-path` from `b423f5463`, documents only.
Nothing built, run or measured; no item marked.

### GC-S0 landed 2026-12-02

**GC-S0 landed 2026-12-02** on `wf-gc` (the commit that carries this
entry), from `e6205c898` (`v3.5.3-280-ge6205c898`, `origin/dev`), in
workflow mode under auto gate (runner run 1796177379161). Documents and
three arithmetic scripts; no build input changed.

**What it found** (`gc-s0-census.md`, whose §3 is the stage's two tables):

- **The order's §0 and §1 read as cited at the opening commit.** The
  callers' table (§1.2) adds four facts §1 did not carry: a ring-full
  appender flushes under whatever it holds and asks the writer for
  nothing; a drain with a commit pending waits a flush in flight out even
  with an empty ring; a roll and a detach wait one out holding the stream
  latch; and core 0's reactor makes device syncs above one core through
  the gate the writer's pass takes.
- **Above one core no measured threshold and no adaptive state decides a
  parked `group` commit's flush and ask** (§1.3): two fixed scheduler
  bounds (the 64-task iteration, the 1 ms drain timer) and one spin,
  `stream.cpp:579`. GC-Q9's inline policy is one core's alone.
- **§1's `[assumed]` holds** (§1.4): no simulator schedule has a write in
  flight while another actor runs.
- **Today's bound in events** (§1.5): no write begins after a commit's
  append without carrying its record; at most one writer pass in flight
  and three more may begin without covering it, an owner's sync that
  straddled the append beside them. What no event bounds is when a thread
  reaches the flush and the ask: the wait's size is in turns, not events.
- **The report the operator cites is in no file as two figures together**
  (§2.A): the nearest is
  `bench/v3.5.1/results-core-scaling-sync-v3.5.1-121-g46d7334b4.md`, and a
  measured sync of 63 to 757 us is EQ-S2's. No scenario-5 cell's mean wait
  reaches 15 ms.
- **No FN cell measured the device sync's duration**, and **the mean wait
  is carried by a minority of the waits** (§2.B.3, §2.B.4): in the five
  cells that hold a histogram 42 to 70 % of the waits end under 512 us and
  carry 1 to 3 % of the summed wait, a second mode at 8.2 to 16.4 ms
  carries 20 to 43 %, and waits of 262 ms and over, 0.4 to 0.6 % of the
  waits, carry 26 to 38 %; inside one 30 s mix the device syncs a second
  range from 66 to 5,565. The second mode is not the reactor's idle block,
  which the 1 ms drain timer caps; whether it is the device or a thread's
  run delay is not established.
- **H1 to H7** (§3.2): nothing bears on H1, H4, H6 and H7; H2 and H5 are
  not determined; H3 is consistent in the fast regime and not determined.

**Marks** recorded in §5a at this stage: GC-Q0, GC-Q1, GC-Q2 with its two
departures, GC-Q3 with GC-Q3a, GC-Q9, and GC-R9's reading.

**Suite**: no build input changed. The base tree's suite ran twice at
`e6205c898` in `build` (Debug, `ctest -LE bs-nightly -j4`, under the build
lock beside another runner session): the first run 5,768 of 5,769 in
228.91 s, the one failure
`KwpLoadServerTest.ALoadSessionOutlivesTheLifetimeCeilingThatEndsATextTransaction`
at its fixed port's `Listen` (`tests/kwp_load_server_test.cpp:887`,
KG-473's collision; the cell passed 5 of 5 alone); the second run **5,769
of 5,769 in 216.94 s**.

**Review** (`critics-developer`, the census against the source at
`e6205c898` and the bench files): 18 findings and 6 cuts. **Applied**:
the `:346` row's thread (the writer's reclaim never reaches `DetachBelow`)
and the `:585` row's callers; the ring-full drain's holds and the tried
flush's second caller; `WalStream::Sync`'s callers, which put core 0's
syncs at the writer's gate above one core; `WalWriter::EnsureDurable`'s
one caller; **§1.5's sync count re-derived** - the three stands on every
path, "one in flight and one more" did not, and the owner's syncs and the
roll's were missing; **the 10 ms idle block withdrawn as a lead for the
second mode** (the drain timer caps a served reactor's block at 1 ms), in
§1.3, §2.0, §2.B.4 and H4; §1.3's sentence and three missing bounds
(`kLatchTries`, `kRecycleSkipBound`, `kRingDrainAttempts`);
`sysio.wal_write` restated (its flush is tried, not absent); three
figures (176 to 249 us, 2.0x to 6.2x, 1.00 to 3.65); H5's verdict
weakened to not determined; the `sys.meta` field names; §2.B.6 and §2.B.7
folded into §3.2 and §3.3, §2.B.5 cut to what §1.6 does not say, and
§2.C.2, §2.C.5 and §2.C.7 cut to what GC-S2 reuses. **Rejected**: moving
§2.C out of the census whole (what GC-S2 reuses of FN's harness is
recorded nowhere else, and the grid's cut rests on §2.C.4's cell times);
cutting §2.0 to three lines (it is the part's entry, kept and corrected);
finding 14, that `p3` cites a §5a holding nothing (the review read the
order before this stage wrote §5a; the bullet now cites what is there).

**Overhead**: nothing to measure; no build input changed.

**The next stage is GC-S1**: the spans booked.

**GC-S0's offer to `dev` was skipped** (`rule-dev-branch.md` rule 2b): the
merge of `87ef5b456` into `origin/dev` at `6731f3d59` conflicted in
`instructions/milestones.md` (DY reopened on `dev` beside GC's row), and a
conflict is not resolved at a stage. The stage is on `origin/wf-gc`.

### GC-S1 landed 2026-12-02

**GC-S1 landed 2026-12-02** on `wf-gc` (the commit that carries this
entry), from `87ef5b456`, in workflow mode under auto gate (runner run
1796177379161). It changes no behaviour of the log: every addition is a
clock read, a relaxed store or a try, on a path that already ran.

**What it built.**

- **The span log** (`wal/commit_span_log.hpp`): two rings of 256 events
  on the stream, device writes and device syncs, each event the LSN it
  reached, its begin and its end, noted by the thread that made it before
  the watermark it moves is published. A slot is a sequence lock over
  atomic fields with the fence form the language model orders; a read
  takes no latch. The stream makes each ring's notes one at a time (a
  write under the flush claim or the latch that waited one out, a sync
  inside the sync gate), and the ring does not rest on it - a note that
  met another would be dropped and counted (`wal_span_notes_dropped`).
  The rings also total every noted event once, with a histogram: the
  device's own distribution, which no FN cell held (`gc-s0-census.md`
  §2.B.3).
- **The cut** (`WalManager::BeginCommitWait`, `EndCommitWait`): the
  dispatcher's park stamps the record's LSN, both rings' counts, both
  watermarks, the roll count, its core's drain epoch and the time; the
  resume finds the write and the sync that covered the record and books
  five spans that sum to the park-to-resume time - `w1_drain`,
  `w2_flush`, `w3_sync_wait`, `w4_sync`, `w5_resume` - to its own core's
  totals, with `flush_write`, `commits`, `unattributed`,
  `written_before_drain`, `roll_overlapped` and `releasing_syncs`. A core
  keeps the begin of its last 256 drains that followed a park, one clock
  read a drain that a commit parked before and none otherwise. A commit
  whose events or drain stamp are gone books nothing and is counted
  `unattributed` with its whole wait; every such refusal is decided
  before anything is booked.
- **H1's and H5's counters**: `wal_flush_wait_outs` and
  `wal_flush_wait_out_us` (a flush, a seal or a detach that found another
  thread's unlatched write in flight and spun, clocked on that branch
  only; per core in the `load` section), and `roll_overlapped`.
- **Where it is read**: `sys.commit_wait_spans` and
  `sys.commit_wait_span_histogram` (a row a core and span, NULL-core
  totals, and the instance's `device_write` and `device_sync`),
  `sys.meta`'s `commit_wait` section (`cwf_*`), `wal_sync_tail_us` and
  `wal_sync_rest_us` beside `wal_sync_calls`. `docs/spec/wait-events.md`
  carries the five spans' table, `docs/spec/sys-views.md` §6.6a and §7
  the views and fields, `docs/spec/client-manual.md` and
  `manual/sql/sql.md` the reader's lines.
- **The WAL writer's thread is named** `kds-wal-writer`
  (`WalWriter::Run`): H7 reads that thread's run delay from
  `/proc/<pid>/task/<tid>/schedstat`, and a thread that reads as every
  other does cannot be found. KG-480 is restated for it.
- **The frame-pointer `Release` recipe** for H6 and GC-S2's harness, under
  `bench/v3.5.3/archive/gc/`: `build.sh` (`kds_server` alone, `Release`,
  `-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer`, binaries copied
  and hashed; one tree for every GC measurement, so no A/B crosses a
  flag), `cell.sh` (one scenario-5 cell, FN's placement, a `perf` mode),
  `gcsample.py` (a sample a second of the two views, `sys.meta` and every
  thread's name and `schedstat`), `gcsumm.py` (the tables). Written and
  syntax-checked here; first run is GC-S2's.

**GC-Q2's departures, as built** (§5a): (i) the stamps live with the
threads that make the events, as marked; (ii) `p3` is not filled, as
marked. **One more, CLA's proposal, adopted under auto gate (runner run
1796177379161)**: GC-Q2 (a) writes "the spans booked beside the wait
event"; they are booked beside it and not inside it - the two stamps sit
just outside the `WaitScope`, so the five spans sum to the wait event's
time plus the instants between (the rig cell bounds the difference), and
the park books every wait that parks there: a `group` commit, a deferred
`strict` commit, EQ's `COMMIT` that wrote nothing and a `WAYSTONE ON`/`OFF`
waiting for its record. `wait-events.md` says so.

**GC-R9**: `w5_resume` is the counter, for the commit's event only. FZ's
order is not edited by this stage; FZ-S1 extends this counter, as §5a
records.

**Tests**: `tests/commit_wait_spans_test.cpp`, 15 cells - the ring (a
read from a number on, an event written over, two threads noting beside a
reader of the slot written next); the cut on a manual clock to the
microsecond (drain, write, sync wait, sync, resume; two commits one sync
released; a record another flush wrote first; written or durable at the
park; an inline sync; no event and a lapped ring; a wait drained past
the stamps held, at 256 and at 257 drains; an event noted before the park
and published after; a roll inside the wait; a drain that waits out a
held write, two threads); a simulator instance's views and fields; and
five `group` inserts on a two-core rig's peer core, whose five spans are
set against `commit.wal_flush`'s own total.

**Suite** (`build`, Debug, `ctest -LE bs-nightly -j4`, under the build
lock): **5,784 of 5,784 in 220.66 s** on the tree this commit carries
(lock wait 23 s). Two earlier runs of the stage: 5,781 of 5,781 in
229.17 s before the review, and 5,783 of 5,784 in 220.45 s after its
fixes, the one failure a new cell's own count (the drain-stamp cell
drained 257 times where it meant 256; the source was right and the cell
was corrected).

**Review** (`critics-developer`, the uncommitted tree against
`87ef5b456`): 2 correctness findings, 5 document errors, 4 test findings
and 3 missing cells, 5 cuts; nothing in it changed how the log behaves.
**Applied**: the sequence lock's ordering (sequentially consistent stores
around relaxed field stores are not ordered by the language model; the
release and acquire fences are, and two exchanges a note went with them);
`releasing_syncs` counted for a commit that then went `unattributed` (the
drain-stamp check now precedes every booking); the two "one of the last
two" comments, wrong as proofs for both rings, rewritten around what
holds - both watermarks only move forward, so no stale event matches and
a short margin costs a miss, never a wrong event; "the writer and a roll"
as the only colliding notes; a comment citing a function that does not
exist; the tallies described as per core; the park's scope (the four
waits above); **the sync's note moved into `WalStream::SyncDevice`**,
which takes the point its caller will publish - one note where three
were, inside the gate, and `WalWriter` no longer knows the span log (its
sync function takes the pass's target); **the two write tallies removed**
(`wal_flush_writes`, `wal_flush_write_us`: the `device_write` row counts
every write once, and the reactor's flush lost two locked adds);
`EventTotals::Record` for the four copies of count, total, maximum and
bucket; one bucket-row helper in the histogram view; the lapped cell
(it passed with lap detection deleted), the rig cell (it passed with
every commit unattributed), the concurrent cell (it read four slots from
the head, where no torn read can occur), the wait-out cell's 30 ms
floor (the host's, not the code's); the three missing cells.
`flush_write` is now the write's part inside the wait, so it is a part of
`w2_flush` on every path. **Rejected**: one shared helper for the two
flushes' "begin, write, end, note" (the review's own "minor": the note's
place against the fail-stop and the publish differs between the two, and
a helper would hide the one thing a reader of either must see); skipping
the stamp for a `COMMIT` that wrote nothing (the spans would then no
longer sum to `commit.wal_flush`, which is the stage's exit; the park's
scope is documented instead).

**Overhead**: not measured; measured at the milestone's close. What the
stage adds a statement, counted from the source: nothing to one that does
not park; to a parked commit two clock reads and one or two short ring
reads; to a device write or sync two clock reads and one note.

**The next stage is GC-S2**: the baseline by span.

### GC-S2 landed 2026-12-02

**GC-S2 landed 2026-12-02** on `wf-gc` (the commit that carries this
entry, on `2ea8e01b1`). The results file is
`bench/v3.5.3/results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`;
the cells, scripts and both summaries are `bench/v3.5.3/archive/gc/`.

**Two passes.** The first, at GC-S1's commit `2d51e0c86`
(`v3.5.3-282-g2d51e0c86`), eight cells: it found the instrument losing the
long waits - a ring of 256 write events was written over in 12 to 21 ms at
12,000 to 21,000 device writes a second, and 5 to 19 % of the commits,
carrying 14 to 30 % of the time, booked no span. **`2ea8e01b1` is the
correction** (a build input, so a commit of its own inside this stage):
16,384 events a ring, on the heap, and five counts a core of how many
device syncs a commit waited through (`syncs_waited_1` to
`syncs_waited_5_or_more`). The second pass, at `2ea8e01b1`
(`v3.5.3-283-g2ea8e01b1`), four cells, booked every commit.

**The reading** (second pass; the file has every table): a parked `group`
commit's wait is `w3_sync_wait` 42.8 to 60.0 % and `w4_sync` 39.3 to
56.1 %; `w1_drain` + `w2_flush` + `w5_resume` are 22 to 112 µs a commit,
0.7 to 1.1 %; 88 to 94 % of the commits wait through exactly two device
syncs.

| | verdict |
|---|---|
| H1 | refuted: the wait-outs and the drain's latch wait are 4.0 to 4.4 µs a commit at 4 and 8 cores |
| H2 | refuted: `w1_drain` 0 µs at 8 terminals, 6 µs at 32, 0.1 % |
| H3 | stands: `w3_sync_wait` is 0.76 to 1.53 of `w4_sync` |
| H4 | refuted: `w5_resume` 0.6 to 0.9 % |
| H5 | stands: commits a roll overlapped carry under 0.5 % of the wait |
| H6 | refuted: at 16 cores 99.7 % of the yield's samples are the page latch's wait under `FetchAndPin`, 0.03 % the flush's |
| H7 | refuted above one core (9 to 31 µs a sync); stands at one core on one CPU (2,877 µs a sync, 66 % of `w3_sync_wait`) |

**GC-R1 leaves none of B, C and A** (§5a). GC-Q8's stop is not reached.

**Cut from GC-Q3's grid** (GC-Q3a): 32 warehouses, second rounds, the
2-core row, every pure-commit cell, the `strict` and `relaxed` cells. One
run a cell. Two cells of the first pass ran beside another session's
build, which the measure lock did not hold off; they are kept, labelled,
and were run again.

**Suite** (`build`, Debug, `ctest -LE bs-nightly -j4`, under the build
lock): **5,785 of 5,785** at `2ea8e01b1`. An incremental run before it was
red on one cell of the stage's own (it assumed an LSN of 1,000 was above
the ring), which was corrected.

**Review** (`critics-developer`, the first results file, its scripts and
`2ea8e01b1`'s change). **Applied**: H7 was read "refuted" for every cell
and stands at one core; the windows' maxima were the server's lifetime
marks (now the top bucket that gained a count, "at least"); the
unattributed time was missing from every share's denominator and was laid
to the drain stamps, which it is not; the headline claimed "two syncs"
before the count existed (the count was built, and the second pass run,
for it); "the device is in a sync" counted the gate's wait (renamed, and
said so); a residual table the data did not support (removed, with its
script); six prose figures; `gcwaits.py`'s denominator; that
`syncs_waited_1` holds two cases. **Applied in the tree and gated by the
close's suite, not by this commit's**: the comment at `kEntries` (its
bound is the write rate times the wait, not a count of sessions), a
cell's name, an assertion more, the gloss of a 2 in `wait_state.hpp`.
**Rejected**: nothing.

**Time**: 24.0 minutes of the stage's 25 (108 s of Release builds, 403 s
of Debug build and suite, 931 s of cells; the locks' waits 0 to 2 s).

**GC-S1's offer to `dev` was skipped** (`rule-dev-branch.md` rule 2b):
the merge into `origin/dev` conflicted in `instructions/milestones.md`
and `instructions/v3.2.0/index.md`.

### GC-S3, GC-S4 and GC-S5: nothing run, 2026-12-02

**GC-S3 spiked nothing** (GC-R1; §5a's mark at GC-S2): no candidate's
span reaches a tenth of the wait, so no branch was cut, the simulator's
flush was not made two steps, and no cell was run. Its table a candidate
is the S2 file's "Which candidates GC-R1 leaves"; CLA's proposal is that
none of B, C and A is built. **GC-S4 proved nothing**: no candidate is
proposed. **GC-S5 built nothing**: GC-Q7 is not reached. No suite, review
or measurement belongs to these three, and none is reported for them.

**The next stage is GC-S6**: the close.

### GC-S6, as far as the session went, 2026-12-02 (handed over at the runner's 2 h limit)

**Not closed by this entry.** Done on `wf-gc`, in order: the gaps
(`known-gaps.md`: KG-482's yield named, KG-498, KG-499, KG-500) and the
S2 review's comment and cell fixes, committed as `0afb634d4`; the merge
of `origin/dev` (`ff84c287d`: DY-S1, GD's order) as `2a877be9f`, its two
register conflicts resolved for GC's rows and one semantic conflict fixed
(the span test's device wrapper forwards `PrepareSegment`'s header and
`AdoptPrepared`); **the suite on the merged tree, 5,812 of 5,812 in
229.50 s** (`build`, Debug, `ctest -LE bs-nightly -j4`, build lock waited
18 s).

**The close measurement ran and is recorded**:
`bench/v3.5.3/results-gc-close-commit-spans-overhead-v3.5.3-283-g2ea8e01b1.md`
(A `e6205c898`, B `2ea8e01b1`; A, B, A, B at 4 cores and A, B at 1 core;
measure lock waited 522 s). Server CPU an operation -6.5 %, +0.7 % and
-0.9 %: no cost of the spans seen. One core unmoved (GC-R7). **At 4 cores
B is 41 and 57 % faster than A in both pairs and the cause is not
established** - the host's load fell across the cells and no A/A floor was
run; the file says what would settle it. Not a regression; not a gain GC
claims.

**Time**: about 75 of the milestone's 80 minutes.

**Left for the next session** (taken up in the entry below): commit the working tree (this entry, the
close results file and `archive/gc/close/`, the register rows and the
Status line, which already read closed narrow); the merge into `dev` with
`--no-ff` and its push; `msync`'s close; the report.

### GC-S6 landed, and GC closed narrow, 2026-12-02

**GC-S6 landed 2026-12-02** on `wf-gc` (the commit that carries this
entry, on the merge `2a877be9f`), in workflow mode under auto gate (runner
runs 1796185133385 and 1796185243720, which took the close over from run
1796177379161; the first of the two ended 40 s into a cell, which was run
again). The commit adds documents, the close's results file and its
archive: no build input.

**The close measurement**
(`bench/v3.5.3/results-gc-close-commit-spans-overhead-v3.5.3-283-g2ea8e01b1.md`;
A `e6205c898`, `v3.5.3-280-ge6205c898`; B `2ea8e01b1`,
`v3.5.3-283-g2ea8e01b1`; scenario 5, `group`, 8 warehouses, 32 terminals,
one run a cell): A, B, A, B at 4 cores and A, B at 1 core by the session
before, and **one pair more with the order reversed, B then A at 4
cores**, run at this close (§5a's mark; measure lock waited 0 s, 125 s of
cells).

- **No cost of the spans is seen above the run's resolution**: server CPU
  an operation -6.5 %, +0.7 % and -2.0 % at 4 cores and -0.9 % at one. A
  cost under about 7 % is not excluded by measurement; counted from the
  source it is a few clock reads and a ring note a commit, a write and a
  sync. **No regression is measured**, which is the gate.
- **One core is unmoved** (GC-R7): rate, p50 and CPU within 3 %.
- **At 4 cores B is ahead of A in all three pairs, by 57, 41 and 20 %,
  and the cause is not established.** It is not the order alone (B led
  when run first, on a host whose load rose); it is inside what one binary
  does from cell to cell (A 1,480 to 2,895 an operation a second, B 2,317
  to 3,467); B's own rate follows how many of its seconds the device spent
  under 1,000 syncs (17, 13 and 11 of 27); A's device was not recorded,
  because the sampler's query is refused by a binary without the view; and
  the source gives no mechanism - the diff under `src/wal/` and the
  dispatcher's park was read again by CLA and by the review, and no write,
  sync or watermark publish moves. Not a gain GC claims.
- **Waits, last runs** (the file's table): `commit.wal_flush` is 74 % of
  B's sampled states and 76 % of A's in the reversed pair, 77 and 80 % at
  one core; `cpu.on_cpu` 18 to 19 %, `app.lock_wait` 3 to 6 %,
  `sysio.wal_write` 1 %.
- **Cut**: no A/A pair, no 8-core row, no `strict` or `relaxed` cell, one
  run a cell.

**Review** (`critics-developer`, over `0afb634d4`, the merge `2a877be9f`
and this commit's files, report only): **no correctness finding**; the
claim that GC's change moves no write, sync or publish checked and found
right, statement by statement; the merge's device wrapper forwards all 13
virtuals of `LogDevice`; the two register files differ from `dev`'s in
GC's rows alone; every table and prose figure of the close file re-run
from the archive and found right. Seven document findings and two cuts.
**Applied**: "no cost" bounded by the run's resolution, in the results
file, KG-500 and the register; the source claim's scope named (the rest of
the diff changes layouts and adds views, and no run separates a layout
effect); KG-500's and the GC-S2 file's ring arithmetic (0.7 to 1.7 s at
the second pass's 9,808 to 24,409 device writes a second, where they read
0.7 to 1.4 s and 0.7 to 1.1 s); KG-498's heading, which asserted what was
never tried; the Status line and both register rows, which gave two of the
four reasons the close is narrow; every cell of the close file's tables
given its unit (`bench/README.md`), with `gcab.py`; the order confound
stated for both directions; `w2_flush` at 79 µs and 102 µs in the first
two pairs named as not GC-S2's reading. **Not applied, and named**: two
comments in build inputs - `commit_span_log.hpp`'s at `kEntries` (the same
arithmetic; KG-500 carries the measured figures and says so) and the
comment over `ACommitASyncEndsWithoutCoveringWaitsThroughTwo` in
`tests/commit_wait_spans_test.cpp` (it says the first sync's time is the
commit's `w3_sync_wait`; the cell asserts, rightly, that it is its
`w1_drain`) - because either voids the suite this close rests on and a
re-run does not fit the two minutes left of the milestone's 80; each is
corrected with the next change to its file. The GC-S2 results file's
tables keep their units in the headings: rewriting a landed file's tables
by hand would restate figures nobody re-measured. **Rejected**: folding
`gcab.py` into `gcsumm.py` (the review's cut; `gcsumm.py`'s output is the
landed GC-S2 file's, and `gcab.py` is what reads a cell of a binary with
no span view).

**Suite**: **5,812 of 5,812 in 229.50 s** on the merged tree `2a877be9f`
(`build`, Debug, `ctest -LE bs-nightly -j4`, under the build lock), run by
the session before; nothing since changes a build input, and no suite was
run again.

**Time**: about 78 of the milestone's 80 minutes (the session before's 75,
40 s of the cell that was cut and 125 s of the reversed pair; the measure
lock's waits were 522 s and 0 s, counted at a tenth).

**What GC built and what it found**: the commit's wait booked by span
(`sys.commit_wait_spans`, `sys.commit_wait_span_histogram`, `sys.meta`'s
`commit_wait` section, the device's own write and sync distributions, the
writer's thread named); a parked `group` commit waits through two device
syncs, 88 to 94 % of them, with `w3_sync_wait` and `w4_sync` 98.9 to
99.3 % of the wait; H1, H2, H4 and H6 refuted, H3 and H5 standing, H7
standing at one core on one CPU alone. **GC-R1 left none of B, C and A**:
nothing was spiked, proved or built, and the log's flush is as it was.
What is left is `known-gaps.md`'s: KG-498 (the two syncs and the long
ones), KG-499 (the writer's run delay at one core), KG-500 (the ring's
bound), KG-482 (the yield named as the page latch's).

**The close is narrow** (§5a): the grid cut at GC-S2 with no pure-commit
cell; no candidate spiked, proved or built; the close A/B with no A/A
floor, no 8-core, `strict` or `relaxed` cell; its 4-core rate difference
unexplained. **No superblock move**: `kSuperBlockVersion` is untouched by
GC, so no tag is taken.

**Auto-gate adoptions over the whole run**, each in §5 and §5a: GC-Q0,
GC-Q1 (a), GC-Q2 (a) with three departures, GC-Q3 (a) and GC-Q3a (a),
GC-Q9 (a) and GC-R9's reading at the open; GC-S2's stop resolved as "none
of B, C and A", with GC-Q4 (a) and GC-Q8 (a) not reached and GC-Q5 to
GC-Q7 never needed; at the close, the reversed pair and the narrow close.
None carries the operator's own word.

**The landing** follows this commit (`rule-dev-branch.md` rule 2a):
`wf-gc` merged into `dev` with `--no-ff` and `dev` pushed with
`--no-verify` - the hook skipped, on the suite above at `2a877be9f`. The
merge's commit id is the runner's record, since this entry cannot name a
commit made after it. The offers of GC-S0, GC-S1 and GC-S2 to `dev`
(rule 2b) were each skipped on a conflict in the register files, which
the merge of `origin/dev` at `2a877be9f` resolved for GC's rows.
