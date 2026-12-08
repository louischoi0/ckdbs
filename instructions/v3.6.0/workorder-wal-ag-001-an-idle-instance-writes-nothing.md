# Work order WAL-AG-001 - an idle instance writes nothing: a cadence checkpoint is not taken while the log written since the last one is 20 % of a segment or under

Status: **CLOSED NARROW 2026-12-08** (S2; the suite's one pre-existing red cell, and the loaded rows/s unresolved); opened on the operator's invocation of
`/go-ahead-achieving-milestone WAL-AG-001` (Q0 (a); `raft-marks-2026-12-08.md`
§7), on `wal-ag-001-idle-checkpoint-skip` from `61a0993ec` (`origin/dev`).
Every other item is CLA's proposal adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone), not the operator's own
per-item mark: Q2 (a') per core, **Q3 (b') - a
moved log forced after four periods**, Q5 (a), Q6 (a), Q7 (a), Q8 (b),
Q9 (c), Q10 (a). **S0 landed** (`wal-ag-001-s0-idle-census.md`): the
checkpoint is every write an idle instance makes (H2), 16.3 syncs a minute
at 1 and 8 cores; C02 appends 23.4 MiB a period at the least (H5).

Written 2026-12-08: **WRITTEN, not opened.** Written by CLA in a claude.ai
session in a clone's checkout of `dev` at `6b9d4383`, documents only, on
the operator's words of 2026-12-08, given in Korean and rendered here
(`raft-marks-2026-12-08.md` §6):

1. *"The checkpoint runs every period; make it skip the checkpoint at
   20 % or under"*, then *"Write a milestone"*;
2. *"When no data is being inserted or read, the writes at idle have to be
   the least possible"*;
3. *"Apart from C02: several databases stand idle on the server, and the
   writes nobody needs are too many."*
4. To the order's Q1, what the 20 % is of: *"20 % against one WAL
   segment."*

**Nothing was built, run or measured, and no `critics-developer` review was
made.** Inside this file `S0`, `R1`, `Q1` are `WAL-AG-001-S0`, `-R1`,
`-Q1`.

**The aim is the idle instance, not a benchmark cell** (words 2 and 3):
an instance that serves nothing should write nothing, because several of
them share one host and one device. C02 is named by the operator as beside
the point; no throughput figure is this order's bar.

**Q1 is marked by word 4: the 20 % is of one log segment.** A segment is
64 MiB, a constant of the volume (`docs/spec/wal.md` §4, `kDefaultSegmentSize`),
so the threshold is 12.8 MiB of log. This draft is re-written on that
word: the earlier one read the 20 % as a share of the pool's frames, and
its two rules (A, nothing logged; B, a dirty share) are now one.

**A new milestone, not a follow-up to WAL-AF**, which shaped a run that is
taken. This order is about a run that should not be taken
(`docs/rules/rule-document-ids.md` §3).

**Sources**: `src/wal/checkpointer.cpp`, `include/kds/wal/checkpointer.hpp`,
`src/server/expeditor.cpp`, `docs/spec/wal.md` §6, §10, §11 and
`docs/spec/sys-views.md` §6 at `6b9d4383`; the perf archive,
`louischoi0/df-perf-archive` at `59ae64e`.

Tags: `[source-read]` at the commit named above; `[measured]` another
file's figure, cited; `[design]` CLA's reading, unverified; `[quiet-wrong]`
a point where a wrong build answers without an error.

## 0. What WAL-AG-001 is

`[source-read]` An instance takes a cadence checkpoint every
`checkpoint_interval_ms` (15 s by default) whether or not anything changed.
The tick submits a run unconditionally (`src/server/expeditor.cpp:2594-2595`,
`Checkpointer::SubmitRun`, `src/wal/checkpointer.cpp:563-572`); the run
appends a `CHECKPOINT_BEGIN` (`BeginWith`, `:280-300`), appends a
`CHECKPOINT_END`, waits for the log to be durable past it and publishes an
anchor (`Complete`, `:462-476`; `PublishAnchor`, `:485-500`). No test of
"nothing happened" stands anywhere on that path.

`[design]` So an instance with no client writes, every period: two log
records, a sync of the log, the anchor's write and a sync of the data
file. With several idle instances on one device, each of those syncs is a
flush of the device's cache that every other instance's commit stands
behind. **None of it changes what a mount would recover.**

The order adds one test at the period's tick: **where the log appended
since the last published cadence run is at or under 20 % of a segment, the
period's run is not taken.** Three things follow from the base the
operator chose, and they are why this draft is shorter than the last:

- **The idle instance is the case of zero.** Nothing appended is under any
  threshold, so an instance with no writer takes no run for as long as it
  stays so. No separate rule is needed for it.
- **The threshold is its own bound.** A trickle is skipped until its log
  adds up to 12.8 MiB, and then a run is taken. The redo a crash replays
  grows by at most that much over today's, and the log held from
  recycling by at most that much. No count of periods and no time limit
  is needed to keep the redo finite.
- **The test is two numbers the checkpointer already has**: the log's
  append point (`WalManager::appended_lsn`, `include/kds/wal/manager.hpp:268`)
  and the point the last published run left it at. No dirty count, no
  walk, no latch.

And one thing it finds out before building: **what else an idle instance
writes** (S0). The checkpoint is the writer the code shows; the timers
beside it are read, not assumed quiet.

## 1. Survey

### 1.1 What the code holds `[source-read]` at `6b9d4383`

1. **The tick and the gate read the clock only.** `SubmitEvery(
   checkpoint_interval_ns, ...)` (`expeditor.cpp:2594-2595`);
   `CheckpointGate::TryEnter` refuses on a run in progress, another core's
   turn or an entry inside half a period of the last
   (`include/kds/wal/checkpointer.hpp:436-459`).
2. **A run with an empty dirty table is a whole run**: begin record, end
   record, the durability wait, the anchor (item §0). The begin record
   carries the active transactions and the dirty table whatever their
   sizes.
3. **One cadence run a period for the instance, the cores in turn**
   (`wal.md` §11, DH-Q10 (a)); what the rotation does with a period not
   taken is Q5.
4. **The log's append point is free to read** (`appended_lsn`,
   `manager.hpp:268`) and a segment's size is the stream's constant
   (`segment_size`, `manager.hpp:231`).
5. **What a skipped run leaves unwritten is replayable or rebuilt.** A
   dirty page with a recLSN is covered by the last anchor's redo start,
   which a skip does not move. The publish already leaves such pages
   dirty on purpose under `checkpoint_publish = needed` (`wal.md` §11
   item 3). A dirty page of an unlogged class - the free map, Waystone -
   is rebuilt or renewed at mount (`wal.md` §10).
6. **A `CHECKPOINT_END` carries the wall time**, read so that "a time
   resolve[s] to the begin" (`checkpointer.cpp:443-449`, ED-S0, B14a):
   PITR to a time leans on the runs' end records. Fewer runs are fewer
   such points; what that does to a time's resolution is S0's (R4).
7. **The other periodic work on an idle instance**
   (`expeditor.cpp:2654-2703`): a reclaim tick and two heap-release ticks
   every 50 ms, an index purge offer every second, and the log's drain
   timer every `wal_drain_interval_us` (1 ms, `expeditor.hpp:634`;
   `wal.md` §6 item 2). **Whether any of them writes or syncs with nothing
   to do is not read here.**
8. **The synchronous runs** - mount, shutdown, `SYNC`, a backup's - go
   through `RunGated` (`checkpointer.cpp:543`) and are not the cadence's.
9. **No setting bounds the log's length or a redo's**; the recycle bound
   moves only with an anchor (`wal.md` §11 item 4).

### 1.2 What is measured: nothing, of an idle instance

No file in the tree or the perf archive reads what an idle instance writes
a minute. The archive's cases are all under load. S0's first act is that
reading; the order's premise - "too many writes nobody needs" - is the
operator's observation on the host and is confirmed in figures there
before anything is built (`CLAUDE.md`: re-measure a premise before
building the fix).

How much log a loaded instance appends a period is not read here either;
S0 reads it from the archive's cases so that H5 - the rule leaves a loaded
instance alone - rests on a figure. If a loaded cell appends under
12.8 MiB a period, the rule skips there too, and the operator sees that
before S1.

## 2. The hypotheses `[design]`

- **H1**: an idle instance - mounted, no session, or sessions that only
  read - writes zero bytes to the log and the data file and makes zero
  sync calls from its first quiet period on, where today it writes and
  syncs every period. Refuted by any write the census cannot name.
- **H2**: the checkpoint is most of an idle instance's writes. Refuted by
  S0: then the other writer is named and Q9 says whose it is.
- **H3**: under a trickle (one small write a second) runs fall from one a
  period to one every time 12.8 MiB of log has gathered, pages written
  fall, and no statement's latency rises.
- **H4** `[quiet-wrong]`: a crash at any point of a skipped stretch mounts
  to the same state as today, replaying at most 20 % of a segment more.
- **H5**: a loaded instance appends more than the threshold a period, so
  the rule skips nothing there and costs nothing measurable.

## 3. Rules

- **R1 - the test**: a cadence run is not taken where `appended_lsn` minus
  the mark of the last published cadence run is at or under `segment_size
  x threshold / 100`. The mark is set when a run's anchor is published,
  never when a run is submitted: a run that failed or was abandoned moved
  no anchor and sets no mark. Before the first published run of a mount
  there is no mark and every period is taken.
- **R2 `[quiet-wrong]` - a skip is the absence of a run and nothing else**:
  no record, no anchor, no fold moved, no frame read as clean. Recovery
  after any number of skips is recovery from the last published anchor,
  which stays valid (`wal.md` §11 item 4).
- **R3 - the bound is the threshold.** The log a skip leaves unanchored is
  never more than the threshold plus one period's appends. Whether a time
  limit is wanted as well is Q3.
- **R4 - only the cadence's run is skipped.** Mount, shutdown, `SYNC`, a
  backup's checkpoint and the warm-up's first publishes are taken as
  today. A backup, an archive floor or a PITR time waiting on a run's
  records is not left worse by a skip without the operator's word (S0
  reads what waits; Q8).
- **R5 - the test reads no page and takes no latch.**
- **R6 - one setting, and it can be turned off**: the threshold as a
  percent of a segment, 0 for off, which is today's behaviour (Q6).
- **R7 - a skip is seen**: a count of periods not taken and of the log
  outstanding, in `sys.checkpoints` or beside it, and a log line that does
  not call a skipped period another core's turn.
- **R8 - the rotation stays fair** (Q5).
- **R9 - nothing else is made quieter unasked.** A writer S0 finds beside
  the checkpoint is reported with its figure and put to the operator (Q9).
- **R10 - the spec moves with the build**: `docs/spec/wal.md` §11,
  `docs/spec/sys-views.md` §6, `kds.conf.sample`, `manual/server/server.md`,
  `docs/inflight/known-gaps.md`.

## 4. Items for the operator (WAL-AG-001-Q), CLA's proposals

| | the question | options | CLA proposes |
|---|---|---|---|
| Q0 | Is the order opened | (a) yes (b) no | - **Marked (a) by the operator's invocation, 2026-12-08** |
| Q1 | What the 20 % is of | - | **Marked by the operator, 2026-12-08: one log segment** (64 MiB; 12.8 MiB) |
| Q2 | Where the log is measured from | (a) the append point as the last published run left it, so a run's own records do not count toward the next. (b) that run's begin record. (c) the anchor's redo start | (a): an idle instance then reads exactly zero, and the figure is "what was written since". **Revised at S0 to (a'): the asking core's own last published cadence run**, since the anchor is a fold and an instance-wide mark ages a core's contribution by `cores` thresholds (census §4 item 1); **(a') adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone)** |
| Q3 | Whether time also forces a run | (a) no: the threshold is the bound. (b) a run at least every so many periods whatever the log | (a). (b) only if S0 finds something that waits on a run's records (R4). **S0 found one - a restore to a time (census §3) - so revised to (b'): a run forced where the log moved since the instance's newest cadence publish and four periods passed since it; an unmoved log never forced. (b') adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone); the restore-to-a-time trade is listed first in the close's report** |
| Q4 | (withdrawn: the log's override is the test itself) | - | - |
| Q5 | The rotation under a skip | (a) the skipped turn is not an entry: the same core is due next period. (b) the turn passes | (a). **(a) adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone)** |
| Q6 | The setting's name and default | (a) `checkpoint_skip_log_percent`, default 20. (b) the same, default 0 until read. (c) a constant, no setting | (a): the operator named the figure and what it is for; S3 reads it before the close. **(a) adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone)** |
| Q7 | The measurement | (a) one idle instance for 5 minutes, base against build: bytes written and sync calls to the log and the data file, by source; a trickle cell (one write a second); one loaded cell for H5. (b) (a) and several idle instances beside one loaded one, reading the loaded one's commit wait | (a). (b) is the operator's case in full and a longer run; CLA proposes it only if (a) leaves the gain in doubt. **(a) adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone)** |
| Q8 | PITR to a time across skipped periods | (a) as it falls: a time resolves to the last run before it. (b) Q3 (b), to keep a point at least every so often | S0 reads what resolves a time first; (a) unless that reading says a restore gets worse. **S0: it does (census §3); (b), through Q3 (b'), adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone)** |
| Q9 | An idle writer S0 finds beside the checkpoint | (a) built in this order where it is a test of "nothing to do" at a timer. (b) a follow-up order. (c) reported only | (b) unless it is one line; the operator sees S0's list first. **S0 found no other writer: (c), nothing to carry, adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone)** |
| Q10 | The crash reading (H4) | (a) the simulation harness, seeds crashing inside skipped stretches. (b) unit cells only | (a). **(a) adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone)** |
| Q11 | (S1's review, L1) A write followed by idleness at two cores and above: Q3 (b') forces one run, after which the other cores' marks - so the fold's `D`, the reclaim and the recycler - stay below the write for as long as the instance is idle | (a) a data floor: an entry that finds the log moved records its append point, and a core in turn whose mark is below it is forced on the four-period clock. (b) leave it: one forced run | (a): the idle instance stays at zero after each core has run past the write, `cores` runs more, and `D` passes it. **(a) adopted on the operator's standing go-ahead of 2026-12-08 (go-ahead-achieving-milestone)** |

## 5. Stages

Three stages, one group; the close tags (`CLAUDE.md`, Version Management).

| stage | what | leaves |
|---|---|---|
| **S0** | **The idle census, nothing built.** An instance left idle for 5 minutes: every write and sync to the log, the data file and anything else, named by its source (the cadence run's four acts; the drain timer; the 50 ms and 1 s ticks; statistics; the segment pool). The log a period appends in the archive's C01 to C04 cases (H5). What waits on a run's records: backup, the archive floor, PITR to a time, the warm-up (R4, Q8). The rotation's path under a skip (Q5) | `wal-ag-001-s0-idle-census.md`; H2 read; Q2, Q3, Q5, Q6, Q8, Q9 marked or re-proposed |
| **S1** | **The test, the setting and the counters**; the crash reading (Q10) | unit cells: idle skips for good; at and under the threshold skips; one byte over takes the run; a failed run sets no mark; no mark before the first publish; off at 0; synchronous runs untouched; the seeds green; the spec moved |
| **S2** | **The read and the close.** Q7's cells; the suite; the overhead A/B | `results-wal-ag-001-s2-<describe>.md`; the close's entry; `milestones.md`, `index.md` |

## 6. The design `[design]`

The checkpointer learns at each publish the anchor it wrote (`Published`,
`checkpointer.cpp:502`). It keeps beside it the log's append point at that
moment - the mark. At a tick, before `SubmitRun`: if the setting is on,
a mark exists and `appended_lsn - mark <= segment_size x percent / 100`,
count a skip and return. Otherwise submit as today.

The first record anyone appends moves the append point, but a run is
taken only once the appends since the mark pass the threshold: a commit
behind a skipped period is durable by the log's own sync, as every commit
is, and is replayed from the last anchor after a crash. That is the trade
the operator's figure sets - at most 12.8 MiB of redo for no idle writes.

The test is the instance's, as the cadence run is (DH-Q10 (a)): one
decision a period. On which core it is read and how it meets the gate's
half-period spacing is S1's, after S0.

## 7. What WAL-AG-001 does not do

- It does not change how a taken run is paced, synced or published
  (WAL-AF-001 to -003), nor `checkpoint_interval_ms`.
- It reads no dirty count and sets no threshold on the pool: the earlier
  draft's rule B is withdrawn with Q1's marking.
- It aims at no throughput figure and is not judged at C02.
- It does not start a run early under load.
- It does not stop the instance's timers; whether a tick that finds
  nothing to do should still fire is not this order's (the question is
  what they write, R9).
- It does not shrink or release memory, close files or park cores at idle.
- It moves no superblock version and adds no record kind.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-08, not opened

Written from `6b9d4383`, documents only: this file, its rows in
`instructions/v3.6.0/index.md` and `instructions/milestones.md`, and
`raft-marks-2026-12-08.md` §6. Nothing built, run or measured; no review.
Q1 marked by the operator (one log segment); Q4 withdrawn; the rest open.

### Opened 2026-12-08; S0 landed

Opened by the operator's invocation of `/go-ahead-achieving-milestone
WAL-AG-001` (Q0 (a)), on `wal-ag-001-idle-checkpoint-skip` from
`61a0993ec`. **S0** (`wal-ag-001-s0-idle-census.md`, raw files in
`bench/v3.6.24/archive/wal-ag-001-s0-v3.6.24-7-g61a0993ec/`): an idle
instance at `cores` 1 and 8 writes only the cadence run's acts - 2 log
writes and 2 log `fdatasync`s, page 0 and 2 data-file `fsync`s, two engine
log lines a period, 16.3 syncs a minute - and nothing else (H2 held, Q9
(c)); C02 appends at least 23.4 MiB between runs (H5 held at C02). Q2
revised to (a') per core, Q3 to (b') with a four-period bound on a moved
log, Q8 (b); all adopted on the operator's standing go-ahead, not the
operator's marks.

### S1 landed

The test, the setting and the counters (`CheckpointGate`'s idle test,
`checkpoint_skip_log_percent`, `SHOW META`'s `checkpoints_idle_skipped` and
`checkpoint_log_since_mark`), the four-period bound (Q3 (b')) and the data
floor (Q11 (a), from the review's L1), the harness's `--skip-log-percent`
and its crash cell (Q10 (a)); `wal.md` §11, `backup.md` B14a,
`sys-views.md` §6.4, `client-manual.md`, `manual/server/server.md`,
`kds.conf.sample`, KG-538. The review (`critics-developer`): no
correctness bug; L1 applied as Q11 (a); its cuts 2 to 6 applied; its cut 1
(drop the `appended` default, 34 test sites) applied as a sentinel default
that the idle test ignores, which removes the trap without the churn.
The full suite (`ctest -LE bs-nightly -j4`, Debug): 6,158 of 6,159 passed;
the one red cell, `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
fails the same at the opening commit `61a0993ec` (68 against 40), runs no
cadence checkpoint, and is `docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`;
the close is narrow by it. Not offered to `dev` (rule 2b: a red suite is
not offered), S0 with it. Overhead not measured; measured at the
milestone's close.

### S2 landed; closed narrow

**The read** (`bench/v3.6.24/results-wal-ag-001-s2-v3.6.24-9-ge0d4f8a60.md`,
`DEV-ASIS`, raw files in its archive). The first run, of `e0d4f8a60`, held
H1 at one core and not at eight: a forced run every 75 s after warm-up.
**Two gate defects found and fixed in S2:**
- the data floor was read before the gate's `running_` and spacing checks,
  so an ask that met another core's run mid-way read that run's records as a
  write and re-armed the force after every run;
- the review of that fix found the second (its B1): a write landing between a
  run's entry and its mark was absorbed into the mark and carried past no
  other core. Fixed by reading the append point at the entry, after the begin
  call, at the end record and at the mark (`wal.md` §11).

This is Q11 (a) as built, a revision recorded in `raft-marks-2026-12-08.md`
§7, adopted on the operator's standing go-ahead.

On the final binary:
- **H1 holds at one core and at eight**: zero writes and syncs of every class
  from 150 s to shutdown, where the base makes 16.4 syncs a minute.
- **H3 holds**: 10 trickle runs to 20, latency unchanged.
- **H5 holds**: nothing skipped under load.

**Loaded rows/s, unresolved.** The loaded cell's rows/s reads 0.87 build over
base by pooled medians of six pairs across both arm orders, with base's own
spread at 1.82x and no mechanism in the change. Under `DEV-ASIS` this is not
a finding in either direction. It is **unresolved, and named first in the
close's report**; settling it takes `DEV-GATED` or `DEV-FIXED`, which were
not run because the measurement budget was spent.

**H4** (`[quiet-wrong]`) is read by Q10 (a)'s harness cell
`SimMcTest.ACrashInsideSkippedPeriodsMountsToTheOraclesState`: cores 1 to 3,
seeds 1 to 16, green.

**The reviews** (`critics-developer`):
- **Floor fix:** correct for S2's re-arm. Its B1 was applied. A synchronous
  run or a failed run costs one bounded round of forced runs; recorded in
  KG-538, not changed.
- **B1 change:** correct; no forced-run loop is reachable. A segment roll
  inside a run's own append reads as a write once a segment; recorded in
  KG-538. Its test gap was applied: each of the two checks now has a variant
  that fails with that check removed (mutation-read), and the begin-record
  check's own variant was left out as the reviewer's optional item.

**The suite:** recorded in the close's commit message and report. Its one red
cell is the pre-existing `DropTableReclaimTest` bug, so the close is narrow;
not offered to `dev` (rule 2b).

**The overhead A/B:** the loaded cell above, the order's Q7 (a); no
throughput bar is set by this order (§7).

**Not done:**
- Q7 (b), several idle instances beside a loaded one;
- the tag, which waits for the operator's word.
