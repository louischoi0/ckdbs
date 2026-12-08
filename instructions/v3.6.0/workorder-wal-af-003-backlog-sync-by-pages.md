# Work order WAL-AF-003 - a run's backlog sync asked for by pages written, not by step: fewer data syncs beside the log

Status: **CLOSED-NARROW 2026-12-08** (Q0 (a) under auto gate); S0, S1 and S2
landed. The setting is built; its default stayed 64 at the close and is
128 since the operator's word after it (Q2 (b), the last Stage log entry). At C02, 128 and 256
cut a run's data syncs but no arm gained (S2), and the suite carries one red
cell that also fails at the base. **Follows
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
mean of the `[checkpoint] run:` lines stamped inside the window less the
first, 39 of 40; data syncs a run is the window's count over 40. Corrected
at S0: as first written the rows took the log's last 39 lines, two of them
after the window, one a 73-page run with no commits):

| a run | KDS-0025 | KDS-0027 |
|---|---|---|
| wall, s | 7.47; 7.37; 7.47 | 3.90; 3.91; 3.86 |
| steps | 704; 682; 658 | 662; 650; 655 |
| step pages | 41,756; 40,621; 38,833 | 38,502; 37,872; 37,915 |
| data syncs | 587; 562; 553 | 445; 409; 441 |
| pages a data sync (rep 1, the window's checkpoint pages over its data syncs) | 71 (75 as written; corrected at S0) | 86 |
| the run's park on the log, ms | 298; 408; 327 | 837; 897; 727 |
| time with a data sync in flight (syncs times their mean length), s and share of the run | about 2.3, 30 % | about 2.8, about 70 % |

**Inside a run against outside one** `[computed]` (the run lines'
`commits` and `commit_sync_us` against the window's totals; an
approximation, the same 39 lines taken as the window's runs; corrected at
S0 as above):

| | inside: commits a second | inside: `w3 + w4` us a commit | outside: commits a second | outside: `w3 + w4` us a commit |
|---|---|---|---|---|
| KDS-0025 | 4,019; 3,786; 3,716 | 2,001; 2,206; 1,909 | 4,669; 4,565; 4,217 | 1,357; 1,370; 1,340 |
| KDS-0027 | 1,962; 2,101; 2,318 | 6,563; 6,104; 5,255 | 3,975; 3,886; 3,723 | 2,062; 2,222; 2,329 |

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
   30 % of a KDS-0025 run and about 70 % of a KDS-0027 run, and a log sync
   beside one is 1.4 to 3.0 times one that is not.
5. **Nothing but the run writes the data file in volume.** The pool's
   reclaim wrote 113 to 407 dirty pages a KDS-0025 window and 4,341 to
   8,303 a KDS-0027 window (`pool_dirty_drained`) against 1.5 to 1.8
   million checkpoint pages `[computed]`. The archive's `io.writers` row
   "background reclaim" is `pool_reclaimed_background`, frames reclaimed
   and not pages written (`harness/assemble.py:303` at `85c744b`).
6. **Many small syncs and few large ones are both worse than between.**
   KDS-0024's run asked for an `fsync` a step and its data syncs read 23
   to 31 ms each; KDS-0025's read 4 ms each at 71 pages. What a sync of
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
| Q0 | Whether the order opens | (a) now; (b) after S0's question is answered by the measurement host on its own | (a): S0 is this order's first stage and S1 is small | (a), CLA's proposal, adopted under auto gate (runner run 1796696413926), 2026-12-08 |
| Q1 | The unit of the request | (a) pages written since the run's last request, `checkpoint_backlog_pages`; (b) steps, `checkpoint_backlog_steps` | (a): a step cut short by a log park and the last partial step fall under one rule, and the figure is what the device sees. The operator's "every 2 steps" is 128 | (a), CLA's proposal, adopted under auto gate (runner run 1796698418288), at S1 |
| Q2 | The default | (a) 64, today's behaviour, until S2 is read; (b) 128 at S1 | (a): R3. KG-533 already carries three defaults read at no cell | (a) at S1 and the close, CLA's proposal, adopted under auto gate (runner run 1796698418288); **(b) 128 on the operator's word after the close, 2026-12-08 13:22 (KST)** (`raft-marks-2026-12-08.md` §3), S2's reading taken as the host's |
| Q3 | The base S1 is built on | (a) `origin/dev`'s tip, which holds WAL-AF-002; (b) `v3.6.22`'s tree | (a), with S0 read first: if H5 holds, the operator says whether WAL-AF-002 is looked at before this order goes on | (a), CLA's proposal, adopted under auto gate (runner run 1796696413926), at S0; H5 was refuted, so the conditional question does not arise |
| Q4 | S0's and S2's method and cell | (a) the perf archive's C02 on its measuring host, interleaved, three reps an arm, the lone-syncer probe read before each rep; (b) `DEV-GATED`, WAL-AF-001's S4 cell | The operator names it when each stage opens. CLA's proposal is (a): the readings of §1.2 are C02's at the default interval, and scenario 5 at 5,000 ms read WAL-AF-002 as a gain where C02 read a drop | (a) for S0, CLA's proposal, adopted under auto gate (runner run 1796696413926); cut to one pair at a 120 s window by the operator's archive rule (S0's Stage log entry) |
| Q5 | S2's arms | (a) 64, 128, 192, 256; (b) 64 and 128 only | (a) if the budget holds four arms at three reps, else 64, 128 and 256: §1.3 item 6's gap is what is unread | (a) cut to 64, 128 and 256, the 64 arm run twice for a spread, one rep an arm at S0's 120 s window: three reps an arm do not fit the stage's budget. CLA's proposal, adopted under auto gate (runner run 1796699565222), at S2 |
| Q6 | The publish's paced batches | (a) the same count; (b) left a request a batch | (a): R5. Under `needed` the publish writes about 500 to 3,400 pages a run, so either reads much the same | (a), CLA's proposal, adopted under auto gate (runner run 1796698418288), at S1 |
| Q7 | Whether `pages_per_step` becomes a setting here | (a) no; (b) yes, to read 96 and 128 beside | (a): a larger step lengthens a step's hold of its reactor (about 0.7 ms at 64, the run lines' `step_max_us`), which this order's form avoids | (a), CLA's proposal, adopted under auto gate (runner run 1796698418288), at S1 |
| Q8 | The close's verification | (a) the rule: the suite, and the interleaved A/B of the closing commit against the opening one at the default; (b) S2's arms read as the A/B | (b) if Q2 stays (a): at the default the closing commit runs the opening one's path, and the arm at 64 is that reading | (b), CLA's proposal, adopted under auto gate (runner run 1796699565222), at S2; the arm at 64 is a near match to the opening commit, not an exact one (S1's Stage log entry) |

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

### S0 landed 2026-12-08 - the base read: H5 refuted, the drop is the day's

- [opened] Opened 2026-12-08 on `wf-wal-af-003` from `fe5f788ff`. Q0 (a),
  Q3 (a) and Q4 (a) are CLA's proposals, adopted under auto gate (runner
  run 1796696413926).
- [measured] C02 under Q4 (a), cut to the stage's budget (60 s ramp-up,
  120 s window, 40 s idle, the probe before each rep), planned at three
  interleaved pairs; pair 1 ran: `v3.6.22` 87,117 NOPM, `v3.6.23` 106,191,
  at probes of 78,233 and 78,303 syncs in 6 s
  (`bench/v3.6.22/results-wal-af-003-s0-base-v3.6.22-20-gfe5f788ff.md`).
- [discarded] Pairs 2 and 3 were stopped 2 min into rep 2, on the
  operator's word in the session to read the revised `CLAUDE.md` and avoid
  re-measuring: its rule "The perf archive is read before anything is
  measured again" (`origin/dev` `1dee0bc69`) keeps a re-measure of a case
  the archive holds to the least the question needs, and the archive holds
  a same-day interleaved pair with the probe (rep 4 of `KDS-0025` and
  `KDS-0027`, at `56b3792`). That pair stands in for the cut ones.
- [refuted] H5: the two same-day pairs disagree in sign (`v3.6.23` -9.9 %
  in the archive's rep 4 at 600 s, +21.9 % in pair 1 at 120 s), and the
  same-day ranges overlap. The 18.8 % between the cases' rep-1-to-3 medians
  reads as the device's and the day's (confidence: low; one rep an arm a
  pair, two window lengths). Q3's conditional question does not arise; S1
  is built on `origin/dev`'s tip.
- [measured] What follows the binary in all ten reps: a `v3.6.23` run
  lasts 3.76 to 4.00 s against 7.37 to 7.47 s, so its data syncs stand
  beside the log for 0.60 to 0.75 of it against 0.30 to 0.47 - WAL-AF-002's
  run ending at half its spread. That is what H1's second clause reads.
- [verified] §1.2's `[computed]` rows were re-derived by the kept
  `bench/v3.6.22/archive/wal-af-003-s0/derive.py`. Correction: KDS-0025's
  pages a data sync is 71, not 75. The review found that the last 39 run
  lines included two after the window. The run rows and the inside/outside
  rows of §1.2 now read the window's own runs, and no direction moved.
- Review: `critics-developer` fixed the run-line selection, the H5 text's
  over-reach (a device-against-binary attribution inside one mixed pair),
  the 18.8 % basis and a stop time; its smaller findings were applied but
  one: the 10 % lock-wait charge stays, since it is the operator's run
  instruction of 2026-12-01, not an invented rule. Suite: not executed; S0
  changes no build input (`bench/`, `instructions/` only). Overhead: not
  applicable, measurement only.

### S1 landed 2026-12-08 - `checkpoint_backlog_pages`: a backlog sync asked for by pages written

- [implemented] `checkpoint_backlog_pages` (Q1 (a)), 1 to 65,536, default 64
  (Q2 (a)), carried by `Expeditor::Config::CadenceCheckpointer` to
  `CheckpointerConfig::backlog_pages`. The run task counts the pages its
  steps and its paced publish batches (Q6 (a)) wrote since its last request
  and asks when the count reaches the setting; what the steps leave below
  it is asked for once when they end (R4); the publish's last batch asks
  nothing, as before. `pages_per_step` is no setting (Q7 (a)). Q1, Q2, Q6
  and Q7 are CLA's proposals, adopted under auto gate (runner run
  1796698418288). Rows in `kds.conf.sample`, `client-manual.md`,
  `manual/server/server.md`; `wal.md` §11 item 2.
- [verified] At the default the behaviour is today's for a step that wrote
  all its 64 pages. A step that wrote fewer - another writer cleaned some,
  or a deferred page cut it short - now carries its count into the next
  instead of asking at once; the order's form (§6) and the review's
  finding 1, kept. The arm at 64 in S2 is therefore a near match to
  `v3.6.23`, not an exact one (Q8 (b)).
- [verified] Cells: `BacklogByPagesTest` on a manual clock counts requests
  at 64 (320 pages: 5), at 128 (320: 3; 256: 2), and a partial last step
  (300 at 64: 5; 300 at 128: 3; 44 at 128: 1);
  `ExpeditorConfigTest.TheCheckpointBacklogIsAskedEveryStepByDefaultAndBounded`
  the bounds. The paced cells and `TheRunParksWhileItsDataSyncIsHeld` set
  `backlog_pages` to their step so they keep reading a request a step.
- Review: `critics-developer` fixed `TheRunParksWhileItsDataSyncIsHeld`
  (at 10 pages below 64 it no longer showed a step writing past a held
  backlog sync) and a wrong section in the new `client-manual.md` row.
  Applied: the "every full step" wording made exact (finding 1), one
  `ask_backlog` for the two request sites (3), and the R4 and publish
  comments no longer claiming a bound the unwaited request does not give
  (5). Rejected: one shared counting target in `ScriptedTarget` (2) - it
  would change what every scripted cell reports written; finding 4 needs
  no change. Left: the older `client-manual.md` rows' section citations.
- Suite (Debug, `ctest -j4 -LE bs-nightly`): 6,133 of 6,134 passed, 5 not
  run (3 disabled, 2 skipped). **Not green**: one cell red,
  `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
  (68 against 40), the open bug
  `docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`,
  which fails the same at this stage's base `60f47bf65` (run twice from a
  copy of that tree, recorded in the bug file). The stage lands narrow on
  it. The subsystem cells (checkpoint task, data sync, data syncer,
  checkpointer, config): 103 of 103.
- Budget: 10.6 min of 25 - build 2.1, suite 5.4, the base's reproduction
  2.1, and 0.5 charged for 5.1 min waiting for the build lock behind
  another session's measurement. Overhead not measured; measured at the
  milestone's close (Q8 (b), S2's arms).
- Dev: not offered. The suite is not green, so the stage is not confirmed
  (`rule-dev-branch.md` rule 2b, the red cell being the base's); the
  close's merge (rule 2a) carries it. `3ad09cb22` is pushed to
  `origin/wf-wal-af-003` as a backup.

### S2 landed 2026-12-08 - the arms read: fewer data syncs, no gain; the default stays 64; the close

- [opened] Opened on `wf-wal-af-003` at `288e3b364`. Q5 is (a) cut to 64,
  128 and 256, with the 64 arm run twice. Q8 is (b). Both are CLA's
  proposals, adopted under auto gate (runner run 1796699565222).
- [measured] C02 under S0's method: the 120 s cut, the probe before each
  rep, one rep an arm, interleaved 64, 128, 256, 64, on a `build-release`
  of `288e3b364`.
  - NOPM: 89,727 and 100,942 at 64, 84,959 at 128, 92,787 at 256.
  - Data syncs in the window: 2,536 and 3,160 at 64, 1,511 at 128, 905 at
    256.
  - The source is
    `bench/v3.6.22/results-wal-af-003-s2-backlog-pages-v3.6.22-25-g288e3b364.md`.
  - The lock was granted at once, so there was no wait.
  - Budget: 18.2 min of 25.
- [verified] H1 holds at 128, narrowly.
  - Data syncs fell to 48 to 60 % of the count at 64.
  - The share of a run with one in flight was 0.53, against 0.65 and 0.55.
  - At 256 the count fell but the share did not (0.61).
- [refuted] H2.
  - Commits a second inside a run at 128 were 2,379, inside the 64 arm's
    1,806 to 2,494.
  - Log syncs of 8 ms and over fell by 6 to 9 % at 128 and rose at 256.
  - The log's sync was 437 to 460 us, against 397 to 460.
- [refuted] H3 at 256: 284 data syncs of 16 ms and over, against 138 and
  84. 256 is rejected. H3 holds at 128 (137, inside the 64 pair's range).
- [refuted] H4.
  - 128 read below both reps at 64, and its delivery p99 was 161 ms
    against 51 to 58.
  - 256 read inside the spread, with new_order's p99 up 32 % or more.
  - The 64 arm's own reps were 12.5 % apart, so nothing below that is
    resolved.
- [discarded] A larger backlog request as C02's lever: fewer and larger
  data syncs stood beside the log for as much of a run as many small ones.
  Q2 (a) stands, so the default stays 64. The order's §7 question reads
  toward the log's own latency, not pages; that is a reading, not a
  decision.
- [verified] Q8 (b): no regression is resolvable.
  - The 64 arm's two reps read 4.9 and 15.5 % below S0's same-method
    `v3.6.23` rep (106,191), whose path the opening commit's matches; S0
    read its pair's 21.9 % as the day's, so one rep a side resolves
    nothing inside about 22 %.
  - No interleaved rep of the opening commit was run (budget).
  - Confidence: low.
- Review: `critics-developer` over S2's diff (the results file, `read.py`,
  the close's documents). It verified every figure against `read.jsonl`
  and fixed: the wait share (61 to 65 %, not 66), an H2 sentence that
  over-claimed the 8 ms row against the 64 pair, the §1.3 item 3 evidence
  (now from the `data_sync` histogram), and the Q8 (b) range, which leaned
  on `v3.6.22`'s reading (both 64 reps sit 4.9 and 15.5 % below
  `v3.6.23`'s 106,191; no regression is excluded and none resolvable).
  Applied from its flags: the publish's parked data sync (§6), now a
  `read.py` field and a results row (median 10.5 ms at 128 and 13.2 at
  256 against 2.2 to 2.3 at 64), and the `read.py` trim. Its tag flag is
  applied: §5 puts the `z` tag on the operator's word for the push to
  `main`, so no tag is cut at this close (WAL-AF-002's precedent).
- Suite: not run again. Since S1's run, `3ad09cb22..` changes no build input
  (`instructions/`, `bench/`, `docs/`, the register only). S1's reading
  stands: 6,133 of 6,134, not green, with the one red cell
  `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
  also failing at the base. The close is narrow on it.

### Close 2026-12-08 - closed narrow

- **Built and enforcing**: `checkpoint_backlog_pages` (1 to 65,536, default
  64). A run asks for its backlog sync by pages written, its steps and its
  paced publish batches sharing one count, and what the steps leave is
  asked for once when they end (R4).
- **Read**: at C02's 120 s cut, 128 and 256 cut the data syncs to 29 to
  60 % of 64's. Neither moved the log's sync or NOPM upward, and the
  publish's parked data sync grew 4.5 to 5.9 times. The default is
  unchanged.
- **Narrow on**:
  - the suite's one red cell, which is the base's
    (`docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`);
  - one rep an arm at a 120 s window, with 192 unread;
  - the close's A/B, read through S0's same-method pair rather than an
    interleaved opening-commit rep.
- No superblock move and no record kind. KG-533 carries the reading.

### After the close 2026-12-08 - the default is 128, on the operator's word

- [operator] At 13:22 (KST), 04:22 UTC, in a claude.ai session over CLA's
  report of this order, given in Korean and rendered here: *"Read it as a
  host problem, turn the default on and push to `dev`"*
  (`raft-marks-2026-12-08.md` §3). Q2 is marked (b): the default of
  `checkpoint_backlog_pages` is 128, a request every other full step of 64.
  "On" is read by CLA as 128, the operator's "every 2 steps" of the order's
  opening words; 256 stays rejected by H3.
- [implemented] `Expeditor::Config::checkpoint_backlog_pages` 64 -> 128;
  `kds.conf.sample`, `manual/server/server.md`, `docs/spec/client-manual.md`
  and `docs/spec/wal.md` §11 item 2 say 128;
  `ExpeditorConfigTest.TheCheckpointBacklogIsAskedEveryOtherStepByDefaultAndBounded`
  reads the new default. `wal::CheckpointerConfig::backlog_pages` keeps 64
  as a bare config's value, so the task cells that set no count read as
  before.
- [unverified] No measurement was made for the change. S2's reading at 128
  (84,959 NOPM against 89,727 and 100,942 at 64; delivery p99 161 ms
  against 51 to 58) stands as recorded; the operator reads it as the
  host's, not the setting's. What 128 costs at a 600 s window and three
  reps is unread.
- Review: `critics-developer` over the diff found no correctness finding
  and nothing to cut: the one cell reading the server default is updated,
  and the task and data-sync cells set their own count or read the bare
  config's 64. It fixed the Q2 row's time (13:22). Suite: see the commit
  message.
