# Work order WAL-AF-003 - a run's backlog sync asked for by pages written, not by step: fewer data syncs beside the log

Status: **WRITTEN 2026-12-08**, not opened (Q0 unmarked). **Follows
WAL-AF-001 and WAL-AF-002**
(`workorder-wal-af-001-data-file-sync-beside-the-log.md`,
`workorder-wal-af-002-a-creation-record-stamps-its-page.md`), whose closes
left this: the three checkpoint defaults were read at no cell that judges
them (KG-533), and the first C02 readings of `v3.6.22` and `v3.6.23` show
a run's data syncs, one a step, standing beside the log's syncs for a
third to two thirds of a run's length.

Written by CLA in a claude.ai session, in a clone's checkout on
`wal-af-003-backlog-sync-by-pages` from `409cea1a1` (`origin/dev`,
`v3.6.22-19-g409cea1a1`), documents only, on the operator's words of
2026-12-08, given in Korean and rendered here: *"Changing the time-based
pacing to one based on the outstanding writes has to be studied"*, then
*"Keeping the step at 64 and asking for the sync only every 2 steps looks
fine"*, then, to CLA's question whether to write this order and push it to
`dev`, *"Yes"* (`raft-marks-2026-12-08.md` §1). **Nothing was built, run or
measured for this order, and no `critics-developer` review was made of
it.** Inside this file `S0`, `R1`, `Q1` are `WAL-AF-003-S0`, `-R1`, `-Q1`.

**Source**: the perf archive's published C02 cases
(`louischoi0/df-perf-archive` at `85c744b`: `cases/DBC02-KDS-0024` to
`-0027`, `cases/DBC02-PGS-0004`, and
`reports/ckdbs-v3.6.23/2026-12-08-c02-kds0027-kds0028/`), read in the
session from each rep's `case.json`, `raw/<n>/collect.json` and
`raw/<n>/engine.log`; and the tree at `409cea1a1`.

Tags: `[source-read]` at `409cea1a1` with `path:line`; `[measured]` a
figure of a published case, with the case; `[computed]` a figure CLA
derived in the session from a case's raw files by a script that was not
kept - each says from what, and S0 re-derives the ones the order rests on;
`[design]` CLA's proposal, unbuilt; `[assumed]` unverified; `[operator]`
the operator's word.

## 0. What WAL-AF-003 is

A cadence run asks the data file for a backlog sync after every step of 64
pages (`src/wal/checkpointer.cpp:684-693`). This order makes the request a
matter of **pages written since the run's last request** - a setting,
`checkpoint_backlog_pages` - so that a run can ask once every two or more
steps while its steps, their size and their pacing stay as they are. It
then reads, at C02, whether fewer and larger data syncs cost the log's
syncs less than many small ones.

1. **The request is counted in pages.** The run task keeps the pages it
   wrote since its last backlog request and asks when that reaches the
   setting; at 64, the default, it asks after every full step as today.
2. **Nothing else of the run moves.** `pages_per_step` stays 64, so a
   step's hold of its reactor is unchanged; the steps' and the publish's
   pacing lines are unchanged; the publish's parked sync, which is what the
   anchor rests on, is unchanged (R1).
3. **The base is read first.** `v3.6.23` reads 18.8 % below `v3.6.22` at
   C02 on different days; S0 tells the binary from the device before any
   arm of this order is ranked against either.

It adds one setting and moves no default until S2's reading (Q2). No
record kind, no superblock version, no change to recovery.

## 1. Survey

### 1.1 What the code holds `[source-read]`

- **A request a step.** The run task's step loop writes a batch of
  `std::min(config_.pages_per_step, ...)` pages off the reactor and, where
  it wrote any, calls `target_.RequestBacklogSync()`
  (`src/wal/checkpointer.cpp:668-693`). `pages_per_step` is 64 and is a
  `CheckpointerConfig` member with no setting
  (`include/kds/wal/checkpointer.hpp:495-502`).
- **The publish's batches ask the same way** when the publish is paced and
  a batch is not the last (`src/wal/checkpointer.cpp:820-836`).
- **The request is not waited on and completes nothing durable.** A
  backlog request has no ticket and no waiter; the data-sync thread makes
  its device call (`fdatasync`, or a writeback start under
  `checkpoint_backlog = writeback`) only with no durable ticket pending,
  one device call at a time, and a durable request absorbs it
  (`include/kds/storage/data_syncer.hpp:33-49`). A request that arrives
  while a call is in flight is served by the next call, so several steps
  can share one sync.
- **The pacing reads the clock alone.** After a step the task parks until
  `paced_from + PacedShare(spread_ns / 2, pages done, pages total)`
  (`src/wal/checkpointer.cpp:717-724`); the device's and the log's state
  are no input.
- **The settings beside it**: `checkpoint_interval_ms`,
  `checkpoint_backlog`, `checkpoint_spread_percent`, `checkpoint_publish`
  (`src/server/expeditor.cpp:74`, `:648-658`;
  `include/kds/server/expeditor.hpp:217-238`; `kds.conf.sample`'s
  checkpoint block).

### 1.2 What the perf archive's C02 cases read

C02 is one warehouse, 16 terminals and 4 delivery workers, a 600 s window,
the server on 8 P-cores, `checkpoint_interval_ms = 15000`, the driver in
`templates mixed`. Each KDS case is three reps.

| | KDS-0024 | KDS-0025 | KDS-0027 | KDS-0028, rep 1 |
|---|---|---|---|---|
| binary | pool branch `577354838`, before WAL-AF-001 | `v3.6.22` | `v3.6.23` | `v3.6.23`, `checkpoint_spread_percent = 90` |
| NOPM `[measured]` | 89,456; 81,682; 89,571 | 125,015; 120,732; 114,050 | 99,078; 97,978; 96,211 | 100,879 |
| log syncs `[measured]` | 1,254,552; 1,099,004; 1,277,045 | 2,022,908; 1,925,069; 1,909,431 | 1,367,962; 1,359,302; 1,337,867 | 1,379,872 |
| a log sync, us `[computed]` | 427; 495; 416 | 255; 264; 269 | 389; 398; 401 | 391 |
| a log sync not beside a data sync, us `[computed]` | 360; 412; 355 | 231; 235; 243 | 318; 328; 336 | 321 |
| log syncs beside a data sync: count, us each `[computed]` | about 14,000 at 5,969 to 7,796 | 483,344 at 331; 434,219 at 365; 457,789 at 351 | 151,398 at 959; 158,266 at 930; 173,716 at 834 | 477,666 at 523 |
| data syncs: count, ms each `[computed]` | 3,673 at 24.82; 3,109 at 31.30; 3,773 at 22.95 | 23,497 at 3.84; 22,484 at 4.16; 22,139 at 4.08 | 17,781 at 6.20; 16,368 at 6.87; 17,630 at 6.03 | 21,520 at 5.77 |
| commits a log sync `[computed]` | 1.49; 1.56; 1.47 | 1.29; 1.31; 1.25 | 1.52; 1.52; 1.51 | 1.53 |

PostgreSQL's `PGS-0004` reads 95,970, 96,681 and 96,681 NOPM `[measured]`.
The `[computed]` rows are window differences of `sys.commit_wait_spans`'
instance rows (`device_sync`, `device_sync_beside_data`, `data_sync`,
`commits`) in each rep's `collect.json`; KDS-0028's are from
`reports/.../raw/kds0028-rep1/collect.json.gz`.

**The run, by its own lines** `[computed]` (each rep's `engine.log`, the
mean of its last 39 `[checkpoint] run:` lines; data syncs a run is the
window's count over 40):

| a run | KDS-0025 | KDS-0027 |
|---|---|---|
| wall, s | 7.36; 7.18; 7.28 | 3.83; 3.94; 3.86 |
| steps | 688; 668; 644 | 647; 636; 642 |
| step pages | 40,889; 39,802; 38,058 | 37,736; 37,090; 37,236 |
| data syncs | 587; 562; 553 | 445; 409; 441 |
| pages a data sync (rep 1, the window's checkpoint pages over its data syncs) | 75 | 86 |
| the run's park on the log, ms | 267; 396; 323 | 829; 874; 689 |
| time with a data sync in flight (syncs times their mean length), s and share of the run | about 2.3, 31 % | about 2.7, about 70 % |

**Inside a run against outside one** `[computed]` (the run lines'
`commits` and `commit_sync_us` against the window's totals; an
approximation, the last 39 lines taken as the window's runs):

| | inside: commits a second | inside: `w3 + w4` us a commit | outside: commits a second | outside: `w3 + w4` us a commit |
|---|---|---|---|---|
| KDS-0025 | 3,855; 3,717; 3,560 | 2,031; 2,175; 1,980 | 4,811; 4,607; 4,345 | 1,362; 1,418; 1,317 |
| KDS-0027 | 1,897; 1,997; 2,194 | 6,600; 6,113; 5,313 | 3,985; 3,927; 3,764 | 2,093; 2,250; 2,350 |

**A data sync's length against what it pushed** `[computed]`
(`sys.commit_wait_span_histogram`'s `data_sync` rows with their `bytes`,
rep 1, the bucket's lower bound in us: syncs, mean pages a sync):

| | 256 | 8,192 | 16,384 | 32,768 | 65,536 | 131,072 |
|---|---|---|---|---|---|---|
| KDS-0025 | 10,147, 66 | 3,083, 76 | 168, 217 | 100, 559 | 55, 984 | 25, 2,009 |
| KDS-0027 | 5,098, 65 | 4,122, 74 | 297, 275 | 141, 729 | 72, 1,381 | 28, 2,076 |

### 1.3 What the readings say `[design]`

1. **The log's sync is the cycle the mix turns on.** The log's device
   syncs sum to 515 s of KDS-0025 rep 1's 600 s and 533 s of KDS-0027
   rep 1's `[computed]`, so throughput follows commits a sync over a
   sync's length.
2. **Spreading the steps further did not bring the sync back.** KDS-0028's
   run is 6.81 s long (`sys.checkpoints`) against KDS-0027's 3.9 s, and
   its log sync is 391 us against 389 to 401. The step line's length is
   not what `v3.6.23`'s reading is short of (WAL-AF-002's Q5 (b) would
   lengthen the same line).
3. **Up to about 80 pages a data sync's length does not follow what it
   pushes.** A sync of 66 pages ends inside 512 us and one of 76 pages
   takes 8 to 16 ms; 13 % of KDS-0025's data syncs and 23 % of KDS-0027's
   are in the 8 ms bucket. Above 16 ms the length does follow the pages
   (217 and up), and those are a few hundred syncs a window. So in the
   range a step asks in, the cost is by the sync and not by the page.
4. **A run's data syncs stand beside the log for much of its length**:
   31 % of a KDS-0025 run and about 70 % of a KDS-0027 run, and a log sync
   beside one is 1.4 to 3.0 times one that is not.
5. **Nothing but the run writes the data file in volume.** The pool's
   reclaim wrote 113 to 407 dirty pages a KDS-0025 window and 4,341 to
   8,303 a KDS-0027 window (`pool_dirty_drained`) against 1.5 to 1.8
   million checkpoint pages `[computed]`. The archive's `io.writers` row
   "background reclaim" is `pool_reclaimed_background`, frames reclaimed
   and not pages written (`harness/assemble.py:303` at `85c744b`).
6. **Many small syncs and few large ones are both worse than between.**
   KDS-0024's run asked for an `fsync` a step and its data syncs read 23
   to 31 ms each; KDS-0025's read 4 ms each at 75 pages. What a sync of
   128 to 256 pages costs is read by no case.

**Not established**: whether `v3.6.23`'s drop is the binary's or the
device's. KDS-0025 ran 2026-12-07 18:04 to 18:44 (KST) and KDS-0027
2026-12-08 08:13 to 08:53 (KST), the second five minutes after a
100-warehouse load was stopped (the archive's report, finding 3), and a
data sync of the same 72 to 86 pages reads 5.8 to 6.9 ms on the second
day against 3.8 to 4.2 ms on the first. The archive's report proposes the
interleaved run that tells them apart; S0 is that run.

## 2. The hypotheses `[design]`

Read at S2 under the method the operator names (Q4), each arm against the
arm at 64 on the same binary.

- **H1**: at 128 pages a request, a run's data syncs fall to at most 60 %
  of the count at 64, and the share of the run with a data sync in flight
  falls. Refuted if the count does not fall (requests were already
  absorbed) or the share does not.
- **H2**: commits a second inside a run rise, and the window's log syncs
  of 8 ms and over fall. Refuted by an arm inside the spread of the arm
  at 64.
- **H3**: data syncs of 16 ms and over do not rise by count. Refuted by a
  rise: that size is then rejected, and the largest size that holds H3 is
  the candidate.
- **H4**: NOPM's median rises, and no transaction type's p99 rises by more
  than 10 %. The operator's figure for this work is 130,000 NOPM and over
  at C02 (`raft-marks-2026-12-08.md` §1); it is what the work aims at and
  not a bar the stage must pass.
- **H5** (S0): `v3.6.22` and `v3.6.23`, interleaved on one day with the
  probe read before each rep, read apart by more than both spreads.
  Refuted by overlapping ranges, which reads the 18.8 % as the device's.

## 3. Rules

- **R1.** A backlog request completes no durable ticket and nothing
  durable rests on when it is made (WAL-AF-001-R1,
  `include/kds/storage/data_syncer.hpp:37-44`). The publish's parked sync
  and every other durable request are untouched; no test or path may come
  to rest on a backlog request having been made.
- **R2.** `pages_per_step`, the steps' and the publish's pacing lines and
  the run's gates are unchanged. An arm that needs a different step size
  is a different order.
- **R3.** The default keeps today's behaviour, a request after every full
  step, until the operator marks Q2 on S2's reading.
- **R4.** What a run wrote and has not asked about is asked about once
  when its steps end, so the publish's own batches and its parked sync
  find at most one setting's worth of unsynced step pages.
- **R5.** The same count governs the publish's paced batches (Q6): one
  setting, one meaning.
- **R6.** Statistics only where a counter is added: nothing waits on one
  and no decision reads one (`docs/rules/rules.md` §3a). The readings this
  order needs are already collected (§1.2's sources).
- **R7.** A measurement names its method and is compared only inside it
  (`CLAUDE.md`, "A measurement names its method"). No figure of S2 is set
  beside §1.2's: those are other days' and other sessions'.
- **R8.** The setting is no second name for an existing quantity: no
  setting today says how often a run asks (`CLAUDE.md`, Working Rules).

## 4. Items (WAL-AF-003-Q), CLA's proposals

A proposal is CLA's and decides nothing until marked.

| item | question | options | CLA's proposal and reason | mark |
|---|---|---|---|---|
| Q0 | Whether the order opens | (a) now; (b) after S0's question is answered by the measurement host on its own | (a): S0 is this order's first stage and S1 is small | |
| Q1 | The unit of the request | (a) pages written since the run's last request, `checkpoint_backlog_pages`; (b) steps, `checkpoint_backlog_steps` | (a): a step cut short by a log park and the last partial step fall under one rule, and the figure is what the device sees. The operator's "every 2 steps" is 128 | |
| Q2 | The default | (a) 64, today's behaviour, until S2 is read; (b) 128 at S1 | (a): R3. KG-533 already carries three defaults read at no cell | |
| Q3 | The base S1 is built on | (a) `origin/dev`'s tip, which holds WAL-AF-002; (b) `v3.6.22`'s tree | (a), with S0 read first: if H5 holds, the operator says whether WAL-AF-002 is looked at before this order goes on | |
| Q4 | S0's and S2's method and cell | (a) the perf archive's C02 on its measuring host, interleaved, three reps an arm, the lone-syncer probe read before each rep; (b) `DEV-GATED`, WAL-AF-001's S4 cell | The operator names it when each stage opens. CLA's proposal is (a): the readings of §1.2 are C02's at the default interval, and scenario 5 at 5,000 ms read WAL-AF-002 as a gain where C02 read a drop | |
| Q5 | S2's arms | (a) 64, 128, 192, 256; (b) 64 and 128 only | (a) if the budget holds four arms at three reps, else 64, 128 and 256: §1.3 item 6's gap is what is unread | |
| Q6 | The publish's paced batches | (a) the same count; (b) left a request a batch | (a): R5. Under `needed` the publish writes about 500 to 3,400 pages a run, so either reads much the same | |
| Q7 | Whether `pages_per_step` becomes a setting here | (a) no; (b) yes, to read 96 and 128 beside | (a): a larger step lengthens a step's hold of its reactor (about 0.7 ms at 64, the run lines' `step_max_us`), which this order's form avoids | |
| Q8 | The close's verification | (a) the rule: the suite, and the interleaved A/B of the closing commit against the opening one at the default; (b) S2's arms read as the A/B | (b) if Q2 stays (a): at the default the closing commit runs the opening one's path, and the arm at 64 is that reading | |

## 5. Stages

| stage | what | gate |
|---|---|---|
| **S0** | The base, measurement only: `v3.6.22` against `v3.6.23` at C02 under Q4's method, the probe before each rep; §1.2's `[computed]` rows re-derived by a kept script (`bench/<version>/archive/wal-af-003-s0/`) | H5 read; the results file; the operator's word on Q3 if H5 holds |
| **S1** | `checkpoint_backlog_pages` (Q1): the setting, its bounds and its row in `kds.conf.sample`; the run task's count for the steps (R4) and the publish's batches (Q6); the task's cells on a manual clock counting requests at 64, 128 and a partial last step; `wal.md` §11 item 2, `client-manual.md` if it lists the setting | review; the subsystem's suites; the full suite |
| **S2** | The reading of H1 to H4 over Q5's arms under Q4's method, and the close: `known-gaps.md` (KG-533's sentence), the register, the default if the operator marks Q2 | review; suite; the measurement |

Three stages: one `z` tag at the close, on the operator's word for the
push to `main`.

## 6. The design `[design]`

**The count.** The run task holds `backlog_owed_pages_`, zeroed when a run
starts. After a step that wrote `wrote` pages it adds `wrote`; where the
sum is at or above `config_.backlog_pages` it calls
`target_.RequestBacklogSync()` and zeroes it. At 64 with full steps that
is a request a step, as today; a step cut short by a deferred page adds
what it wrote and asks when the sum arrives. When the step loop ends with
a sum above zero it asks once (R4). The publish's paced batches add to the
same count and ask by the same test (Q6); the publish's parked sync is
made as today and covers whatever was not asked about.

**The setting.** `checkpoint_backlog_pages`, an unsigned count of pages,
default 64. CLA's proposed bounds are 1 to 65,536: a value at or below the
step size is a request a step, and a value above a run's pages is no
request before the steps end. `Expeditor::Config` carries it to
`CheckpointerConfig::backlog_pages` beside `spread_ns`; a synchronous run
(mount's, shutdown's, `RunGated`) reads it as it reads the backlog request
today.

**What it does not change.** The data-sync thread's one line and its two
classes; `checkpoint_backlog`'s two values, each made at the new cadence;
the absorption of a request that arrives while a call is in flight, so at
128 a slow sync can still carry 256 pages - H3 is where that is read.

**What it costs.** Up to one setting's worth more of unsynced step pages
stands in the kernel at any moment, and the publish's parked sync can
inherit that much; a synchronous durable sync landing mid-run (a carve's
page 0, the reclaimer's maps) inherits it too, which BI-Q13's comment
(`src/wal/checkpointer.cpp:685-688`) names as what the step's request is
for. S2 reads the publish's sync time and `data_park_us` beside the arms.

## 7. What WAL-AF-003 does not do

- It does not change `pages_per_step` or expose it (Q7).
- It does not build WAL-AF-002's Q5 (b), the steps taking the whole
  spread; KDS-0028 read the longer line as no gain (§1.3 item 2).
- It builds no feedback from the log's sync length to the run's pace, and
  no cap on outstanding writes that a step waits on. Those are the wider
  study the operator's first word names; this order is its first, smallest
  form, and what S2 reads says whether the next is by pages or by the
  log's own latency.
- It does not open the data file direct (WAL-AF-001-Q12 (c)), change the
  log's group commit, or touch the pool's reclaim.
- It does not decide what the 8 to 16 ms data sync is - the device's cache
  flush, the filesystem's log force or another thing; S0's probe readings
  are evidence toward it and no stage is given to it.
- It moves no superblock version and adds no record kind.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-08

Written from `409cea1a1` on the operator's word, documents only, and
pushed to `dev` on the word. Not opened: Q0 is unmarked. The premises of
§1.1 were read in the tree at that commit and those of §1.2 in the perf
archive at `85c744b`; nothing was built, no test and no measurement was
run, and no review was made of the order.
