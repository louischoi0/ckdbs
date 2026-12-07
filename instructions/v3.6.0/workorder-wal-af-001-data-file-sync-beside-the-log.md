# Work order WAL-AF-001 - the data file's sync beside the log: a run's backlog synced as data, its writes spread over the interval, and the file's one sync line serving a durable request first

Status: **CLOSED NARROW 2026-12-07** on `wal-af-001-data-sync-pacing`
(section 8's close: four stages landed and reviewed; the suite 6,100 of
6,101 at `f54743391`; no overhead A/B and no C02 reading, by the operator's
words; KG-533 to KG-537). Opened 2026-12-07 (Q0 (a), CLA's proposal, adopted on the
operator's standing go-ahead of 2026-12-07, `go-ahead-achieving-milestone`;
`raft-marks-2026-12-07.md` §4). Written by CLA in a Claude Code session on
worktree `wal-af-001-data-sync-pacing` from `6da719f99` (`origin/dev`;
`git describe --tags` read `v3.6.21-4-g6da719f99` when the order was written
and reads `v3.6.20-5-g6da719f99` since a fetch brought a tag `v3.6.20`
made on 2026-12-07 at `722bc4c3d`, not this session's), on the
operator's words of 2026-12-07, given in Korean and rendered here: *"Work
with code review and reasoning plus the critics-developer review only, with
no A/B, and land it on dev; work from a base synced to dev again. Deal with
the points that raise load and contention against PostgreSQL; make the
backlog control an fdatasync and then add a pacing feature. Apply the
recommended value for the interval too. Implement number 4 as well, the one
sync line per file, optimized."* and, while the order was being written:
*"For now give each stage a 10-minute spike test budget and proceed."*;
*"It need not follow PostgreSQL's style: if the improvement is larger,
consider applying a new algorithm."*; *"This milestone's first goal is a
better C02 score. Running C02 directly in this work session is not allowed
(use the spike budget given)."*; and *"Add the statistics below too"*, with
the three counters of §6 quoted from CLA's earlier answer (a commit's wait
attributed to a log sync beside a data sync; what one data sync pushed; a
run's share). Inside this file `S0`, `R1`, `Q1` are `WAL-AF-001-S0`, `-R1`, `-Q1`.

**Source**: `IMP/IMP-006-commit-wait-beside-data/proposal.md` (taken up
by this order's S1, on the operator's word) and this session's reading of db-perf-archive's C02 cases beside PostgreSQL (§1).
`001` names no order it follows.

Tags: `[source-read]` at `6da719f99` with `path:line`; `[measured]` with
the file; `[design]` CLA's proposal; `[assumed]` unverified; `[operator]`
the operator's word.

## 0. What WAL-AF-001 is

A cadence checkpoint run writes its snapshot as fast as its polls go and
asks for an `fsync` of the whole data file after every step. Beside
PostgreSQL on the same cell that is ten times the data-file syncs and a
write rate seven times as dense, and a log sync that begins beside a
data-file sync lasts 7 to 10 times a log sync that does not (§1). This
order's first goal is db-perf-archive's C02 score `[operator]`; C02 is not
run in this session `[operator]`, so every reading here is a spike's on
another cell (Q8) and the score is the next C02 run's to read. It changes
four things in the engine, adds counters and decides one default:

0. **The counters** `[operator]`: a commit's `w3`/`w4` booked a second
   time when its sync began beside a data sync, the pages one data sync
   pushed, and a run's share of both.
1. **The backlog sync is a data sync** (`fdatasync`), asked for and not
   waited on as before; nothing durable rests on it (R1).
2. **A cadence run's page writes are spread** over a share of
   `checkpoint_interval_ms`, behind a setting.
3. **The data file's one sync line serves a durable request first**: a
   request somebody waits on is never queued behind a backlog request, and
   absorbs it.
4. **The publish writes what its anchor needs** (Q10): a page whose
   every unwritten change is above the run's `CHECKPOINT_BEGIN` is left to
   the next run. This is the order's one change that is not PostgreSQL's
   shape, taken for the larger cut (§6, Q12).
5. **The interval's default** is decided (Q6).

It is engine work verified by reading, reasoning and review, with one spike
of at most 10 minutes a stage (`[operator]`); the close's overhead A/B is
not executed, on the operator's word.

## 1. Survey

Every figure is `[measured]` from db-perf-archive
`cases/DBC02-<id>/<rev>/raw/1/collect.json` and `engine.log` (scenario C02:
one warehouse, 16 terminals, 8 reactors on P cores, a 600 s window), read
in this session: `KDS-0015` r2 (`v3.6.12`, interval 5,000 ms), `KDS-0021`
r1 (`694c0c395`, 5,000 ms), `PGS-0004` r1 (PostgreSQL 17.12, 1 GB shared
buffers). One rep each; the method of those runs is not named in their
files, so nothing below is a bar.

| | KDS-0015 | PGS-0004 |
|---|---|---|
| data-file syncs in the window | 14,071, 95.4 s | 1,303, 5.1 s |
| checkpoint pages written | 2,336,937 (19.1 GB) in 112.7 s of run wall | 1,657,121 (13.6 GB) over 540.0 s of write phase |
| checkpoints | 120 (5 s timer) | 35 (WAL volume, about 17 s) |
| device: bytes written | 66.7 GB | 51.0 GB |
| device: write requests, mean time a request | 4.75 M, 3.27 ms | 4.19 M, 0.53 ms |
| device: mean requests in flight | 26.5 | 4.3 |
| log syncs, mean | 1,522,497, 317 µs (261 µs away from a data sync) | 1,801,801, 226 µs |
| log syncs begun beside a data sync | 54,484 (3.6 %), 1,819 µs, 20.5 % of log-sync time | - |

Where the engine differs, each `[source-read]`:

1. **The backlog is bounded with `fsync`.** A step asks for a sync of the
   data file and does not wait (`src/wal/checkpointer.cpp:669`, BI-Q13);
   the device call is `fsync` (`src/storage/file_page_device.cpp:291`).
   PostgreSQL bounds its backlog with `sync_file_range` every 256 kB and
   `fsync`s each file once at the end.
2. **A run is not paced in time.** One step a poll, a yield between
   (`checkpointer.cpp:648-710`); `docs/spec/wal.md` §8 item 2: "not
   SLO-throttled: no controller exists". PostgreSQL spreads its writes
   over `checkpoint_completion_target` of the gap to the next checkpoint.
3. **The interval.** The runs above set 5,000 ms; the default has been
   15,000 ms since `5f77d9980` (WAL-AD-002-Q5, `[operator]`).
4. **One file, one sync line.** Every sync of the data file is serialized
   by `DataSyncer::sync_mu_` and covers the whole file; a synchronous
   caller - a carve's page 0 (`src/storage/device_page_store.cpp:510`), the
   map flush holding the map write barrier (`:702`), `PersistMaps`
   (`:774`), `PersistPage` (`:2796`) - waits out the sync in flight, a
   step's among them, and then its own.
5. **The run and the log wait on each other.** A step parks until the log
   is durable past a page's LSN (`ParkOnLog`): 8,940 parks and 67.4 s of
   the 112.7 s of run wall in `KDS-0015`. Not changed by this order; it
   is why a run's length is not its write rate.

Two more facts the design rests on:

- `[source-read]` **The publish writes every page dirty at its
  collection** (`checkpointer.cpp:737-760`, BI-Q5 (a)), not the snapshot's
  alone: 359,196 of `KDS-0015`'s 2,336,937 pages. Its set grows with the
  run's length, so a run stretched by pacing writes more at its publish
  (Q5, §6).
- `[source-read]` **A cadence entry is refused inside half a period of the
  last one admitted, and a tick during a run submits nothing**
  (`include/kds/wal/checkpointer.hpp`, `CheckpointGate`,
  `Checkpointer::SubmitRun`): a run that outlasts its period costs the
  next tick.

`[assumed]`, not verified here: on XFS an `fsync` after a buffered write
forces the file system's log for the inode's timestamps, which an
`fdatasync` skips; both end with a device cache flush. Which of the write
burst, the cache flush and the journal force lengthens a log sync beside a
data sync is not determined (GE's H1 stands "not determined as written",
`bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`).

## 2. The hypotheses `[design]`

Each is read by its stage's spike (§5, R6): one rep an arm, so a reading
and never a bar.

- **H1** (S2): with the backlog sync a data sync, `data_sync`'s mean and
  `device_sync_beside_data`'s mean fall. Refuted if both stand within 10 %.
- **H3** (S4): with the publish narrowed, the checkpoint's pages written a
  window and the log's bytes a commit fall. Refuted if neither falls.
- **H2** (S3): with the writes spread, the device's mean requests in
  flight and the share of log-sync time begun beside a data sync fall, and
  `w3_sync_wait + w4_sync` a commit does not rise. Refuted if the share
  does not fall or the commit wait rises by more than 10 %.

## 3. Rules

- **R1. Nothing durable rests on a backlog sync.** A backlog sync
  completes no ticket and answers no waiter; every durability point - the
  publish's parked syncs, a carve's, the maps', `SYNC`'s, shutdown's -
  stays a ticketed `fsync` as before.
- **R2. One device sync at a time, of either kind, and a failure of either
  is sticky** (`data_syncer.hpp`, BI-Q2 (a), BI-Q3 (a)), unchanged. A
  writeback start (Q13) is no sync, and its failure is dropped (Q14).
- **R3. A paced park holds no latch, page or claim** (the run's hold of
  the instance's gate stays, as at every park). It is taken only where the run task
  already yields (BI-R3), is ended by the log's stop, and a frame resumed
  after `Abandon` returns on its generation as at every other park.
- **R4. Pacing changes no set and no order**: the snapshot, the publish's
  collection, the maps after the pages, the anchor after the sync are as
  built. Only the time between two batches moves.
- **R5. A synchronous run is never paced**: mount's, shutdown's, `SYNC`'s
  and `RunGated`'s.
- **R6. A spike is one stage's, at most 10 minutes of run time**
  `[operator]`, building outside it; what does not fit is cut and the
  stage log says what.
- **R7. No overhead A/B at the close** `[operator]`; the close says "not
  executed".

## 4. Items (WAL-AF-001-Q), CLA's proposals

Every mark but Q1's, Q9's and Q11's is CLA's proposal **adopted on the operator's
standing go-ahead of 2026-12-07 (go-ahead-achieving-milestone)**, not the
operator's own per-item mark.

| item | question | options | CLA's proposal and reason | mark |
|---|---|---|---|---|
| Q0 | Whether the order opens | (a) now; (b) written only | (a): the operator's words ask for the work | **(a)**, adopted 2026-12-07 |
| Q1 | The backlog sync's device call | - | `fdatasync` | **`fdatasync`** `[operator]` 2026-12-07 |
| Q2 `[quiet-wrong]` | Whether a data sync may complete a durable ticket | (a) never; (b) where no capacity change is pending | (a): a ticket's holders were built against `fsync`, and `file_page_device.hpp:113` keeps `fsync` for the size and block map; (b) saves a sync at the publish for an argument about metadata this order does not make | **(a)**, adopted 2026-12-07; premise re-read at `6da719f99` (`file_page_device.hpp:113-115`, `data_syncer.cpp:146-151`) |
| Q3 | A backlog request with no sync thread (tests, tools, mount) | (a) synced inline as a data sync; (b) dropped | (a): one shape for every caller, as `Request` (`data_syncer.hpp:44-46`), and the device traces the suites pin keep their syncs | **(a)**, adopted 2026-12-07 |
| Q4 | The pacing's surface and default | (a) `checkpoint_spread_percent`, 0 to 90, default 50; (b) the same, default 0; (c) default 90 | (a): 0 is the run as built. 50 ends the paced part at half a period, where the gate's own spacing rule already sits, and leaves the rest for the log parks and the publish's tail; 90 puts the tail on the next tick (§1). On by default because the operator asked for the feature applied, with no measurement behind the number | **(a)**, adopted 2026-12-07 |
| Q5 | What is paced | (a) the snapshot's steps alone; (b) the steps and the publish's batches, under one deadline: the steps over the first half of the spread, the publish over what is left of it | (b): the publish writes every page dirty at its collection (§1), about as many as the snapshot once the run is long, so pacing the steps alone moves half the bytes into an unpaced burst | **(b)**, adopted 2026-12-07 |
| Q6 | `checkpoint_interval_ms`'s default | (a) keep 15,000; (b) 30,000; (c) 10,000 | (a): 15,000 is the operator's mark of 2026-12-05 and sits at PostgreSQL's observed 17 s on the same cell; 30,000 read +9.5 % NOPM against 5,000 at one rep with a 24.51 s mount (`bench/v3.6.12/results-wal-ad-002-s1-v3.6.12.md`, `results-wal-ad-002-s0-v3.6.12.md` §2a), and Q4 already adds half a period to the anchor's age; 10,000 has no reading | **(a)**, adopted 2026-12-07: no default moves |
| Q7 | What "the one sync line per file, optimized" builds | (a) the data file stays one file with one line; the line gains two classes - durable (ticketed `fsync`) served first and absorbing a pending backlog request, backlog (`fdatasync`, no ticket) only when no durable request is pending; (b) a second descriptor so a backlog sync and a durable sync overlap; (c) the data file split by relation | (a): (b) overturns "one at a time" (`wal.md` §6 item 5, BI-Q2 (a)) on an argument about `errseq` this order cannot test, (c) is a format event. Under (a) a durable caller waits out at most one device call in flight, which under Q4 is a step's 64 pages | **(a)**, adopted 2026-12-07 |
| Q8 | The spikes' method and cell | (a) `DEV-GATED`, GE's cell (`bench/v3.6.2/archive/ge/cell.sh`: eqbench scenario 5, 8 warehouses, 32 terminals) at 8 cores with `checkpoint_interval_ms = 5000` and a 60 s window, one rep an arm, the arm the binary; (b) `DEV-ASIS`; (c) C02 | (a): C02 is not run in this session `[operator]`; two gated arms of that cell fit 10 minutes; 5,000 ms puts twelve runs in a window where the default puts four, so the spike reads the checkpoint's share enlarged and says so; nothing is read across `DEV-ASIS` cells (`CLAUDE.md`) | **(a)**, adopted 2026-12-07 |
| Q9 | The close's verification | - | review, reasoning, `critics-developer`; no A/B | **as worded** `[operator]` 2026-12-07; the suite is run once on the closing build inputs, CLA's own choice |
| Q10 `[quiet-wrong]` | The publish's page set | (a) as built: every page dirty at the collection (BI-Q5 (a), CLA's proposal adopted on the go-ahead of 2026-10-11, not the operator's own mark); (b) a page is written iff its recLSN is 0 or below this run's `CHECKPOINT_BEGIN`, behind `checkpoint_publish` (`needed`, the default; `all` is (a)) | (b), revised from (a) on the operator's word of 2026-12-07 to consider an algorithm of a larger gain: (a) copies every page re-dirtied during the run a second time a period (359,196 of `KDS-0015`'s 2,336,937 pages, 15 %), each copy owing an image at the page's next write (`wal.md` §10), and under Q4 that set is about the snapshot's size. Soundness: §6, "S4". The cost is the next redo start, older by one run's length | **(b)**, adopted 2026-12-07; premise re-read at `6da719f99` (§6); **revised at S4's review**: a page created and not yet landed is written too (§6 S4 point 8), adopted on the operator's standing go-ahead of 2026-12-07 (go-ahead-achieving-milestone) |
| Q11 | The counters | - | IMP-006's item 2 and this session's (2) and (3) | **built in S1** `[operator]` 2026-12-07 |
| Q12 | An algorithm other than PostgreSQL's | (a) Q4, Q5 and Q10 (b); (b) a continuous writer that keeps the redo start within a byte target of the append point (InnoDB's adaptive flushing, SQL Server's indirect checkpoint), replacing the cadence run; (c) the data file written direct at a bounded queue depth (IO-AB-001) | (a): (b) has no burst by construction but replaces what an anchor and a `CHECKPOINT_BEGIN` are, a recovery contract change no review-only session should land; (c) is IO-AB-001's order. Q10 (b) is the part of (b)'s gain reachable inside the contract: one copy a page a period instead of two | **(a)**, adopted 2026-12-07; (b) and (c) recorded as candidates, not built |
| Q13 | Whether the backlog's device call is selectable | (a) `fdatasync` alone; (b) a setting `checkpoint_backlog`: `datasync` (Q1's call, the default) or `writeback`, which starts the kernel writing the file's dirty pages (`sync_file_range(SYNC_FILE_RANGE_WRITE)`) and neither waits nor flushes the device's cache | (b): a data sync is a write, a wait and a cache flush of its own beside the log's 2,500 a second, and what delays a log sync beside it is not determined (§1); a start with no flush leaves the device's cache to the log's own flushes, each carrying what arrived since the one before, and the publish's `fsync` then finds little to write. Which is the better default is the next C02 run's to read; `datasync` stays the default as the operator named it. Nothing durable rests on either (R1) | **(b)**, adopted 2026-12-07 on the operator's standing go-ahead (go-ahead-achieving-milestone); raised by the operator's word of that day to consider an algorithm of a larger gain |
| Q14 | What a failed writeback start does | (a) sticky, as a failed sync: the instance stops; (b) dropped: nothing stops | (b): the reason a failed sync is sticky - it has taken the descriptor's error, so a later `fsync` could report OK over lost pages - does not hold for `sync_file_range(SYNC_FILE_RANGE_WRITE)`, which waits for nothing and reads no error sequence (`[assumed]`, from `fs/sync.c` as recalled: only the two WAIT flags go through `file_fdatawait_range`; check: read the running kernel's source); a transient `ENOMEM` from a call that makes nothing durable would otherwise abort the server. Raised by S2's review (R1). R2's "a failure of either is sticky" is narrowed to the two syncs. Not `[quiet-wrong]` while the assumption holds; if it does not, a dropped failure is a lost page reported OK, so the mode stays off by default | **(b)**, adopted 2026-12-07 on the operator's standing go-ahead (go-ahead-achieving-milestone) |

## 5. Stages

| stage | what | gate |
|---|---|---|
| **S0** | This order: the survey, the items, the design (§6). Documents only | - |
| **S1** | The counters (Q11): the beside-data flag on the sync ring's entry and the commit's two spans booked again under it, the pages a data sync pushed, a run's share; tests | review; the subsystem's suites; spike: the base read with the counters |
| **S2** | `PageDevice::SyncData` (`fdatasync` on the file device), `DataSyncer`'s two classes (Q2, Q3, Q7), the run task's step asking for a backlog sync; tests | review; the subsystem's suites; spike H1 |
| **S3** | `checkpoint_spread_percent` and the run task's paced parks (Q4, Q5); tests | review; the subsystem's suites; spike H2 |
| **S4** | `checkpoint_publish` and the publish's filter (Q10 (b)); tests | review; the subsystem's suites and the crash rigs; spike H3 |
| **S5** | The close: Q6 recorded, specs (`wal.md` §8, §10, §11, `sys-views.md`), the manual, `known-gaps.md`, the register, `CLAUDE.md`'s WAL row; the full suite on the closing inputs; the merge of `origin/main`; the offer to `dev` | review; suite |

Five stages in one group, tagged by nobody here: `rule-dev-branch.md` rule 6, and the
skill's stop on a tag.

## 6. The design `[design]`

**S1 - the counters.** `CommitSpanLog`'s sync ring keeps
`DataSyncNear`'s answer with each event, in no wider a slot, and
`EndCommitWait` books a commit's two sync spans a second time, as the
operator's words put it by "the sync it waited on and the sync that
covered it": `w4_sync` as `w4_beside_data` when the covering sync carries
the flag, and `w3_sync_wait` as `w3_beside_data` when the sync served just
before the covering one carries it and overlaps that span. Rows of
`sys.commit_wait_spans` after the existing ones. The data syncer counts
the pages the store wrote to the device since its last sync, and the span
log keeps them as bytes by the bucket of the sync's length
(`sys.commit_wait_span_histogram`'s `bytes` on `data_sync`).
A run's report gains the log-sync time begun beside a data sync and the
commits' `w3 + w4` over its length, read as differences of the instance's
totals. Statistics only: nothing waits and no decision reads them
(`rules.md` §3a).

**S2 - the sync line.** `PageDevice` gains `SyncData()`, "the file's data
durable, and of its metadata only what reading the data back needs",
defaulting to `Sync()` so every other device is unchanged;
`FilePageDevice` overrides it with `fdatasync`. `DataSyncer` gains
`RequestBacklog()`: it sets a flag and wakes the thread, returning
nothing; with no thread it syncs inline as a data sync (Q3). Under
`checkpoint_backlog = writeback` (Q13) the backlog's call is
`PageDevice::StartWriteback` instead, which is no sync: it is not stamped
beside the log's syncs and not counted as one. The thread's
loop serves a pending ticket first - an `fsync`, which covers every byte a
backlog request asked for, so the flag is cleared before it - and a
backlog request only when no ticket is pending, as a data sync that moves
no ticket (R1, Q2). Both kinds go through `SyncOnce` under `sync_mu_`, are
stamped on the span clock and counted, and both stop the instance on a
failure (R2). `CheckpointTarget` gains `RequestBacklogSync()` (a scripted
target's does nothing); the run task's step calls it where it called
`RequestSync()` and dropped the ticket.

**S3 - the pacing.** `CheckpointerConfig::spread_ns` (0: as built) is the
time a cadence run's page writes are spread over; the server sets it to
`checkpoint_interval_ms x checkpoint_spread_percent / 100`. The run task
notes the clock after its begin record is durable. After a step that
moved the cursor, with pages left, it parks until
`start + (spread / 2) x pages_done / pages_total`; after a publish batch,
with batches left, until
`collected + (start + spread - collected) x batches_done / batches_total`,
or not at all when the collection came after `start + spread`. A park is
a `WaitUntil` on the clock and the log's stop, as `ParkBriefly`; time lost
to a log park is caught up, since the schedule is of progress against the
clock. `RunToCompletion` and `RunGated` have no park (R5). Added at the
build: a paced publish batch asks for a backlog sync as a step does, so
the publish's `fsync` does not find the whole collection to push; the park
is booked `idle.background`, as a gather's pace is; and the run's row
gains `pace_wait_us`. The simulator's and a fixture's checkpointers keep a
spread of 0: the paced path is covered by the task's cells on a manual
clock and by no crash rig.

What it costs, stated and not measured: the anchor is published up to
`spread` later; the snapshot it stands for is as much older, so the worst
replay range stays about two periods while the publish is whole, and the
publish's set grows with the run - which S4 answers.

**S4 - the publish writes what its anchor needs** (Q10 (b),
`[quiet-wrong]`). The publish's collection already carries each page's
recLSN (`page_store_checkpoint_target.hpp:66-69`: "reads the page ids and
leaves the recLSNs"). Under `checkpoint_publish = needed` the task writes
an entry iff `rec_lsn == 0 || rec_lsn < begin_lsn_`. The argument, each
premise `[source-read]` at `6da719f99`:

1. Recovery replays every record at or above the anchor's redo start, and
   a run's redo start is at most its `begin_lsn_`
   (`checkpointer.cpp:320-339`, `RedoStartFrom`); the fold publishes the
   minimum over the cores, lower still.
2. A page's recLSN is a lower bound on the LSN of every change of it that
   no landed copy holds (`wal.md` §8 item 2: "moves its recLSN up to the
   lowest LSN stamped since the copy ... the image holds every change
   stamped before the copy, and a change missing from it is stamped after
   its own mutation"), resting on the rule that a record's change is in
   the frame at its append or made under a page hold kept to the stamp.
3. So a page with `rec_lsn >= begin_lsn_` loses nothing at a crash after
   this anchor: every change the device lacks is replayed. It is left
   dirty and the next run's snapshot takes it.
4. What the whole publish covered and the filter keeps: a page another
   core logged below `begin_lsn_` and dirtied after the snapshot's slice
   passed it (`checkpointer.cpp:326-333`, CZ-S0) has `rec_lsn <
   begin_lsn_` and is written; a page no record describes (recLSN 0: an
   unlogged class, a Waystone directory's headerless page, a page created
   and never logged) is written before the maps, as BI-Q12 and the map
   write order need (`page.md` §5); a snapshot page a step did not land is
   still below `begin_lsn_` and is written.
5. A logged page allocated after the begin record is left unwritten with
   its free bit on the device: `page.md` §3 calls that state ordinary
   ("allocated but was never written"), and redo creates it from its
   `PAGE_INIT`, which is above the redo start.
6. The parked sync before the anchor's page still follows every write of
   the run, a step's among them.
7. **Re-read at `af9ee32d3` before the build** (the skill's rule for a
   `[quiet-wrong]` item). Premise 2 holds in the code: `StampPageLsn`
   keeps the minimum of the LSNs stamped (`device_page_store.cpp`, "the
   minimum, not the first"), and a clean the generation skips sets the
   recLSN to the minimum stamped since the copy. Premise 1 holds: the
   encoded redo start is the maximum of the fold and the highest anchor
   encoded, each at most an earlier run's begin record or this one's. One
   case the filter and the whole publish answer differently, and neither
   soundly: a record appended below the begin record whose stamp lands
   after the publish's collection. The whole publish wrote the page's
   change only if the page was dirty for another reason at the collection
   and its write came after the late stamp; a page clean at the collection
   was lost to it as well. The filter leaves the page whenever its recLSN
   read at or above the begin record at the collection. Both rest on the
   engine's standing premise that no core yields between an append and its
   stamp (`wal/stamp_audit.hpp`, `checkpointer.cpp`'s redo-start comment);
   a thread descheduled by the host for a run's length between the two is
   outside both, and the filter is exposed to it for one class of page the
   whole publish was not. Stated, not closed: it is the premise's gap, and
   a spread run is longer than an unspread one, which makes the gap
   narrower. The proposal stands as written.
8. **Revised at S4's review** (on `01e04cb9d`; section 8's S4 log). Points
   4 and 5 missed one page, and the proposal as built was unsound at one
   core, the default. `PAGE_INIT` is the one record that stamps no page
   (`wal/stamp_audit.cpp`), and a cadence run's start walks the frame
   table in slices with a yield between (DZ-S1). A page created during
   that walk in a slot already passed has its `PAGE_INIT` below the begin
   record, is in no snapshot and gives the redo start nothing (recLSN 0);
   its first row, stamped at or above the begin record before the publish,
   makes its recLSN read "leave it". The anchor then stands over a page
   whose creation is on no device and below the redo start: the mount is
   refused, or, on a reused id, the row is laid over the id's old bytes.
   The whole publish wrote that page - DO's section 5a case 4 rests on it.
   At two cores and above the fold's minimum covers it (every other core's
   redo start is from a run begun earlier).
   **The revision**: the store marks a frame from its creation until a
   copy of it reaches the device (`Frame::never_landed`), and the
   publish's table reads such a frame as recLSN 0, so the filter's first
   arm writes it. Chosen over the review's own proposal (leave a page only
   if this run's snapshot held it), which writes again every page first
   dirtied during the run; this one writes again only pages created since
   the begin record and not yet written, which the store cannot tell from
   the one that matters. A tighter form - the log's position at the
   creation kept on the frame, compared with the begin record - needs the
   store to read the log's position and is not built.
   Point 7's residual is overstated, by the same review: a record appended
   by a core and stamped late is above that core's latest begin record,
   which the redo start never exceeds, so it is replayed with the filter
   or without. The gap the filter had was this point's, not that one.
   Adopted as Q10's proposal revised, on the operator's standing go-ahead
   of 2026-12-07 (go-ahead-achieving-milestone).

The synchronous publish (`SuperBlockCheckpointAnchor::Publish`, mount's
and shutdown's) is unchanged: it flushes the store whole. The cost: the
next run's redo start is this run's begin rather than its publish, so the
replay range and the log kept grow by one run's length - `spread` under
S3, 7.5 s at the defaults.

## 7. What WAL-AF-001 does not do

- It does not change the map write order, the synchronous publish, or
  when an anchor may be published; it does not run C02.
- It does not replace the cadence run with a continuous writer (Q12).
- It does not pace a synchronous run, split the data file, or open a
  second descriptor.
- It does not move `checkpoint_interval_ms` (Q6 (a)).
- It runs no overhead A/B (R7).

## 8. Stage log (CLA, appended as stages land)

### Written and opened 2026-12-07

Written on `wal-af-001-data-sync-pacing` from `6da719f99`. Q0 to Q12 as
§4; Q8 and Q10 revised and Q11 and Q12 added the same day, on the
operator's later words (the status header). Nothing built.

### The body pool's branch merged 2026-12-07

On the operator's word (`raft-marks-2026-12-07.md` §5),
`origin/wal-segment-body-pool` (`577354838`) is merged into this branch
after S0; every later stage is built on the merged tree, and a spike's
base arm is a build of the merge commit, not of `v3.6.21`. The pool's
option is off by default and no stage of this order turns it on.

### S1 landed 2026-12-07 - the counters

**What was built** (`32c173563`, review applied in the commit after it):
the three counters of Q11 as §6 words them. `sys.commit_wait_spans` and its
histogram gain `w3_beside_data` and `w4_beside_data`; the histogram's
`data_sync` rows gain `bytes`; `sys.checkpoints` gains
`log_syncs_beside_data`, `log_sync_beside_data_us`, `commits`,
`commit_sync_us`, and the run's log line the same four. Text:
`docs/spec/sys-views.md` §6.4 and §6.6a, `manual/sql/sql.md`.

**Review** (`critics-developer`, report only, on `32c173563`): no race and
no wrong value found; the seqlock read stands after the refactor. Applied:
F3 (the `w3` test made an overlap: the sync before was called before the
covering one, and the span is not empty), F4 (the three direct map and
zero-page writes counted), F5 (two phases more in the commit cell, one
through-the-store cell for the bytes), F6 (the census cell's cleanup ahead
of its assertions), F7 (the base kept in the run's own report, a member
removed), F8 (the clamp's comment), F9 (a redundant bound). F1 (the order's
S1 paragraph said "the covering sync" for both spans, the code two syncs)
is answered by the operator's own pasted words, which name two syncs: §6
is amended to them, and to bytes by bucket for the data sync. F2 (the
spec) applied here. Rejected: F10's first half - `EndDataSync`'s default
argument is used by five cells of GE's, not one.

**Cells**: 308 of the span, data sync, checkpoint, view and expeditor cells
green in the Debug tree (`ctest -R`, one process a cell). The full suite:
not executed; it runs once on the closing inputs (Q9). **Overhead not
measured; not measured at the close either (R7).**

**Stages are offered to `dev` once, at the close**, after that one suite
run: `rule-dev-branch.md` rule 2b offers a stage whose suite is green, and
no stage here has one of its own.

**Spike** (R6; `DEV-GATED`, Q8's cell, `v3.6.20-9-g32c173563`, one rep,
4 minutes 30 seconds of the 10; raw under
`~/bench-runs/wal-af-001/s1/`, outside the tree). The cell of the base
binary (`6bcd4f139`) did not run - `cell.sh` was not executable when the
script reached it - and was not run again: the stage's reading is the S1
binary's own. Gate before the cell: 80,984 syncs in 6 s. A 57.0 s read of
the 60 s mix, `checkpoint_interval_ms = 5000`, 12 runs:

| | S1 binary |
|---|---|
| mix | 6,588 ops/s; p50 3.21 ms, p95 13.12 ms, p99 20.82 ms |
| `w3 + w4` a commit | 1,628 us over 349,380 commits |
| `w3_beside_data` | 20,794 commits, 94.20 s, 16.6 % of `w3 + w4` |
| `w4_beside_data` | 22,083 commits, 79.57 s, 14.0 % of `w3 + w4` |
| log syncs | 219,144 at 243 us; 8,224 beside a data sync at 907 us (14.0 % of the time); 217 us away from one |
| data syncs | 1,713, 6.85 s, 4.00 ms each, 1,129 KiB each |
| a run | 695 ms wall, 468 ms of it parked on the log, 379 steps, 16,910 pages |
| checkpoint pages written | 241,661, of which the steps' 202,920: the publish wrote 16 % |
| commits inside a run | 24,615 at 7,617 us of `w3 + w4` each |
| commits outside a run | 324,765 at 1,174 us each |
| the window inside a run | 14.6 % |
| device | 7.45 GB written, 548,225 write requests at 1.72 ms, 16.5 in flight |

Read: a commit inside a run waits 6.5 times a commit outside one on the
log's sync, and commits inside a run are booked at 44 % of the rate
outside (2,950 a second against 6,670), so the runs hold 33 % of the
window's `w3 + w4` in 14.6 % of its time. The two beside rows together are
30.6 % of `w3 + w4`. This is the figure S2 to S4 are read against; the
binary is the pre-review one, whose `w3` test was looser by F3.

### S2 landed 2026-12-07 - the sync line

**What was built** (`de7e5efdf`, review applied in the commit after it): a
cadence run's step asks for a backlog sync - `PageDevice::SyncData`, an
`fdatasync` on the file device (Q1) - where it asked for a ticket and
dropped it. The data syncer serves it only with no durable ticket pending,
completes no ticket by it (Q2), and lets a durable `fsync` pending beside it
absorb it (Q7); with no thread the call is made inline (Q3).
`checkpoint_backlog = writeback` makes the call a writeback start (Q13).

**Review** (`critics-developer`, report only, on `de7e5efdf`): no
correctness bug. Every caller of a durable sync was listed and none is
served by a data sync or a writeback start; the thread's loop has no lost
wakeup, no stranded ticket and no spin; every test wrapper of a page device
overrides `Sync` alone and so holds, counts or fails a backlog call as it
did the step's ticket. Applied: R1 (a failed writeback start stopped the
instance for a reason that is a sync's - now dropped, Q14), T1 (a failed
assertion in one cell ended the binary: a `jthread` and a release ahead of
its join), and the stale text it listed in `wal.md` section 8 item 2,
`sys-views.md` section 6.6a, `wait-events.md` and two comments. R2 (the
beside rows cannot see a writeback start's writes) is stated in
`sys-views.md` and below. The settings' rows in `server.md`,
`client-manual.md` and `kds.conf.sample` are the close's. Rejected: none.

**Cells**: the data sync, file device and configuration cells, 78 of 78
green (Debug, `ctest -R`), after the 358 of the stage's first run less one
cell of the stage's own that hung on its own hold and was rewritten. The
full suite: not executed. **Overhead not measured.**

**Spike** (R6; `DEV-GATED`, Q8's cell, one rep an arm, 12 minutes 12
seconds with the gate's waits, the three cells 4 minutes 6 seconds of it;
raw under `~/bench-runs/wal-af-001/s2/`). The gate refused twice before the
first cell (61,362 and 70,456 syncs against 73,332, after this session's
release build) and admitted at 81,844, 78,776 and 76,810.

| | `fsync` (S1's binary) | `datasync` | `writeback` |
|---|---|---|---|
| version | `v3.6.20-9-g32c173563` | `v3.6.20-11-gde7e5efdf` | `v3.6.20-11-gde7e5efdf` |
| mix, ops/s | 4,561 | 5,860 | 5,252 |
| mix p50 / p99, ms | 4.56 / 26.71 | 3.45 / 22.91 | 3.98 / 25.00 |
| `w3 + w4` a commit, us | 2,423 | 2,074 | 2,128 |
| data syncs: count, ms each | 1,460, 4.06 | 1,699, 4.12 | 23, 31.86 |
| log syncs beside a data sync: count, us each | 7,659, 851 | 7,215, 1,087 | 837, 1,079 |
| log syncs away from one, us each | 256 | 245 | 271 |
| a run: wall ms, parked on the log ms | 690, 396 | 699, 428 | 694, 438 |
| commits inside a run, `w3 + w4` us each | 8,090 | 7,142 | 8,658 |
| commits outside a run, `w3 + w4` us each | 1,916 | 1,654 | 1,643 |
| inside over outside | 4.2 | 4.3 | 5.3 |
| device: ms a write request, in flight | 1.70, 13.6 | 1.76, 15.3 | 1.67, 13.9 |

Read, with what it cannot say first: **the same binary read 6,588 ops/s
in S1's spike and 4,561 here**, so one rep an arm resolves nothing under
about 30 % in the mix, and no arm is ranked by its ops/s. What the three
arms agree on is inside one cell each and does not need the comparison:

- **H1 is not borne out.** An `fdatasync` costs what the `fsync` did (4.12
  against 4.06 ms): the file's size does not change between two steps, so
  the two calls do the same work on this filesystem.
- **The sync call is not what a commit inside a run waits on.** With the
  backlog's sync gone altogether (`writeback`: 23 data syncs in the window,
  the publishes'), a commit inside a run still waits 8,658 us against
  1,643 outside it. The step's sync was 14 % of the log's sync time by the
  beside rows and the runs' cost is about four times a commit's wait in
  all three arms: what is beside the log during a run is the run's page
  writes themselves - 14 to 15 write requests in flight at 1.7 ms each -
  and the run's own parks on the log.
- So the lever is the rate the pages arrive at (S3) and how many arrive
  (S4), which is what the two stages left are; the sync line's two classes
  stand as the order's "one sync line optimized" and cost nothing here.
- `writeback`'s beside rows are low by construction (the review's R2) and
  say nothing of its writes.

Q13's default stays `datasync`: no arm separates the two.

### S3 landed 2026-12-07 - the pacing

**What was built** (`af9ee32d3`, review applied in the commit after it):
`checkpoint_spread_percent` (50 by default, 0 to 90; Q4, Q5) and the run
task's line of progress against the clock, as section 6 words it, with the
three things added at the build that it names. `sys.checkpoints` gains
`pace_wait_us`.

**Review** (`critics-developer`, report only, on `af9ee32d3`): no
correctness bug in the engine. No division by zero and no overflow on the
line; an idle reactor reads a paced park within its 10 ms idle block and
does not spin on it; shutdown abandons a parked frame as at every other
park; nothing waits on "the next anchor", and what reads the durable redo
start (the log's recycling, a dropped relation's reclaim, a backup's
start) is later by the spread and refuses nothing; R4 holds. Applied: F1
(two cells read the process's checkpoint log by its last row, which is
another core's when the binary runs in one process - reset, and one row
asserted), F9 (two cells more: a batch that wrote nothing asks for no
backlog sync; the log's stop ends a paced park), and the text - F2 (a run
that outlasts the period costs the instance that period: `wal.md`), F3 (a
restore to a time resolves coarser by a run's steps: `backup.md`,
`backup-restore.md`), F4 (`server.md`'s replay bound), F5
(`wait-events.md`'s sites), F6 ("holds nothing" is "no latch, page or
claim"; the gate's hold stays: `wal.md`, R3). Rejected: F7 (one
`ParkUntil` for the brief park and the paced one - eight lines, for a
map half's park that would then also end on the log's stop), F8 (no yield
after a park that waited - a turn a step, and the line does not
accumulate it), and F9's third cell (a resumed run's line: the mutation it
would catch makes a resumed run park longer and nothing else).

**Cells**: 656 of the checkpoint, data sync, span, view, configuration,
simulator, recovery, backup and reclaim cells, 655 green (Debug,
`ctest -R`). The one red,
`DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
(growth 68 pages against a bound of 40), **is red at `f1ccec2d3`, whose
build inputs are `origin/dev`'s (`6da719f99`), and at `6bcd4f139`** - built
and run in this tree at both. It is not this milestone's, was recorded
nowhere, and is filed at the close. The full suite: not executed.
**Overhead not measured.**

**Spike** (R6; `DEV-GATED`, Q8's cell, `v3.6.20-13-gaf9ee32d3`, one rep an
arm, 13 minutes 32 seconds with the gate's waits, the three cells 4 minutes
4 seconds of it; raw under `~/bench-runs/wal-af-001/s3/`). The gate
refused once before the second cell and three times before the third.
`checkpoint_interval_ms = 5000`, so a spread of 50 is 2.5 s.

| | spread 0 | spread 50 | spread 50, `writeback` |
|---|---|---|---|
| mix, ops/s | 4,214 | 5,020 | 4,861 |
| mix p50 / p99, ms | 4.71 / 35.13 | 4.42 / 24.31 | 4.66 / 22.95 |
| new-order p99, ms | 40.87 | 26.27 | 24.19 |
| `w3 + w4` a commit, us | 2,637 | 1,672 | 1,894 |
| a run: wall ms, parked on the log ms | 1,020, 641 | 2,525, 330 | 2,552, 399 |
| the window inside a run | 19.7 % | 53.2 % | 49.2 % |
| commits inside a run: a second, `w3 + w4` us each | 1,717, 12,446 | 4,612, 1,823 | 4,224, 2,370 |
| commits outside a run: a second, `w3 + w4` us each | 4,392, 1,696 | 4,675, 1,503 | 4,779, 1,488 |
| inside over outside, the wait | 7.3 | 1.2 | 1.6 |
| data syncs: count, ms each, KiB each | 1,275, 5.87, 1,086 | 3,185, 2.26, 521 | 22, 0.81, - |
| log syncs beside a data sync: count, us each | 6,018, 1,405 | 93,403, 278 | 680, 265 |
| log syncs away from one, us each | 261 | 254 | 274 |
| device: ms a write request, in flight | 2.65, 19.5 | 1.05, 9.0 | 0.93, 7.7 |

Read, the arms' ops/s again ranked by nothing (S2's note):

- **H2 is borne out inside each cell.** Unspread, a commit inside a run
  waits 7.3 times a commit outside one and commits are booked at 39 % of
  the rate outside. Spread over half the period, it waits 1.2 times and
  commits are booked at 99 % of the rate outside: the run is 2.5 times as
  long and costs a commit almost nothing while it lasts. The device agrees:
  a write request takes 1.05 ms against 2.65 with 9 in flight against 19.5.
- **A step's `fdatasync` is cheap at a step's size.** Paced, every step
  gets a sync of its own (3,185 of 521 KiB at 2.26 ms), half the window's
  log syncs begin beside one, and they take 278 us against 254 away from
  one. So the unspread runs' 1,405 us beside a data sync was the megabyte
  behind the sync, not the call: section 1's reading.
- **`writeback` paced reads no better than `datasync` paced** (1.6 against
  1.2 inside over outside; one rep). Q13's default stands.
- The mix's p99 follows: 35.13 ms unspread, 24.31 and 22.95 spread; the
  new-order p99 40.87 against 26.27 and 24.19.

What the spike does not read: the same at `checkpoint_interval_ms = 15000`
(the default; a spread of 7.5 s over a snapshot three times the size), a
second rep, and C02.

### S4 landed 2026-12-07 - the publish writes what its anchor needs

**What was built** (`01e04cb9d`; the review applied in `65841fa6e`):
`checkpoint_publish = needed | all` (`needed` by default; Q10 (b)
`[quiet-wrong]`, as section 6 words it with its point 8). A cadence run's
publish writes, of the pages dirty at its collection, those with no
recLSN and those whose recLSN is below the run's begin record, and leaves
the rest dirty for the next run's snapshot. `publish_left` in the run's
log line. The synchronous publish (mount, shutdown) is the whole-store
sync it was.

**Review** (`critics-developer`, report only, on `01e04cb9d`; twelve
attacks on the claim "a page left is replayed whole from this anchor").
**One break, B1, at one core - the default** - and eleven attacks that
hold or inherit it; section 6 S4 point 8 states the break and the
revision. In short: a page created while the run's start walk yielded
between slices has its `PAGE_INIT` (the one record that stamps no page)
below the begin record and is in no snapshot; stamped above the begin
record before the publish, it was left, with its creation on no device
and below the redo start. Applied:

- B1, by the store's mark and not by the review's own fix: a frame is
  marked from its creation until a copy of it reaches the device
  (`Frame::never_landed`, in the frame's padding) and reads recLSN 0 in a
  publish's dirty table, where a 0 wins the merge of a page met twice.
  The review proposed leaving a page only if this run's snapshot held it,
  which writes again every page first dirtied during the run.
- Two cells: `CheckpointDataSyncTest.APageCreatedDuringTheStartsWalkIsWrittenByThePublish`
  (the creation logged inside the start walk's seam, the page stamped
  above the begin record, the device read after the anchor; **red with
  the mark switched off, read once, then restored**) and
  `DirtyTableCollectorTest.APublishTableKeepsNoLsnOverALoggedOne`.
- The stale text it listed: `wal/stamp_audit.cpp`'s and `wal/redo.cpp`'s
  comments, `checkpointer.hpp`, `device_page_store.hpp`, `page.md` §8's
  two sentences, `wal.md` §8 item 3 (and its doubled word), and this
  order's section 6 S4 points 4, 5 and 7, corrected by point 8.
- `01e04cb9d`'s message says the simulator's checkpointers run the filter.
  That holds for `ckdbs-sim-mc` (cadence tasks) and not for `ckdbs-sim`,
  whose checkpoints are synchronous; `65841fa6e`'s message says so.

Rejected: the filter loop as an in-place `erase_if` on the collection's
table (five lines; the table is read-only through `DirtyCollection`,
which the cells' scripted collection implements). Not built and recorded
as KG-534: the crash-and-recover form of the first cell, on a fresh id
and on a reused one.

**Cells**: 795 of the checkpoint, store, eviction, redo, recovery, backup,
reclaim, view, configuration and simulator cells at `65841fa6e`, 794 green
(Debug, `ctest -R`); the one red is S3's, red at `origin/dev`'s build
inputs. The full suite: not executed at this stage; once, at the close.
**Overhead not measured.**

**Spike** (R6; `DEV-GATED`, Q8's cell, one rep an arm, spread 50 in every
arm; raw under `~/bench-runs/wal-af-001/s4/` and `s4r/`). Two arms at
`v3.6.20-14-g01e04cb9d`, 7 minutes 9 seconds with the gate's waits, the
gate refusing once; then, after the review, one cell of the fixed binary
at `v3.6.20-15-g65841fa6e`, 5 minutes 8 seconds, the gate refusing once.
The three cells are 4 minutes 10 seconds of it; **with the gate's waits
the stage's spike is 12 minutes 17 seconds, past its 10**. The second
column is the filter as first built - unsound at one core, kept here
because it is what the fixed one is read against.

| | `all` | `needed`, before the review | `needed`, as landed |
|---|---|---|---|
| mix, ops/s | 5,090 | 4,990 | 6,889 |
| mix p50 / p99, ms | 3.98 / 24.07 | 4.43 / 23.07 | 3.15 / 17.20 |
| new-order p99, ms | 25.60 | 24.44 | 18.46 |
| `w3 + w4` a commit, us | 2,525 | 2,049 | 1,570 |
| checkpoint pages written | 212,702 | 168,631 | 217,045 |
| runs ended in the window | 11 | 12 | 11 |
| a run: wall ms, steps' pages, parked on the log ms | 2,525, 12,293, 606 | 1,318, 14,203, 383 | 2,531, 16,414, 285 |
| the publish's pages, estimate (written less runs times a run's) | 77,500, 36 % | about none | 36,500, 17 % |
| the window inside a run | 48.7 % | 27.7 % | 48.8 % |
| commits inside a run: count, `w3 + w4` us each | 120,285, 3,361 | 61,936, 3,487 | 172,697, 1,945 |
| commits outside a run: count, `w3 + w4` us each | 153,962, 1,872 | 201,186, 1,606 | 200,726, 1,247 |
| inside over outside, the wait | 1.80 | 2.17 | 1.56 |
| data syncs: count, ms each | 3,062, 3.45 | 2,347, 3.24 | 3,190, 2.37 |
| log syncs beside a data sync: count, us each | 71,019, 366 | 37,444, 367 | 67,434, 281 |
| log syncs away from one, us each | 255 | 251 | 246 |
| device: GB written, ms a write request, in flight | 6.26, 1.10, 8.8 | 5.52, 1.08, 8.4 | 7.16, 0.76, 6.8 |

Read, no arm ranked by its rate (S2's note; the third cell ran at 1.38
times the second's rate on a probe of 81,560 against 74,652):

- **The filter takes pages out of the publish, and the review's fix puts
  half of them back.** Under `all` the publish wrote about 36 % of a
  run's pages. As first built, `needed` wrote about none and the run
  ended at half the spread. As landed, the publish writes about 17 %:
  the pages created since the begin record and not yet written - new
  leaves and undo pages - which the store cannot tell from the one page
  B1 loses. The run is back to the whole spread, its batches on the line.
- **Pages a transaction, the one figure that crosses cells**: checkpoint
  pages written over commits booked is 0.776 under `all`, 0.641 as first
  built and 0.581 as landed. The landed cell's lower figure is partly its
  higher rate (more commits a page re-dirtied); it does not show the
  fix costing pages a transaction.
- Inside over outside reads 1.80, 2.17 and 1.56: spread, a commit inside
  a run waits under twice a commit outside one in every arm, and the
  arms are not told apart at one rep.

**Candidates, not built** (KG-533, KG-534): the log's position kept at a
frame's creation (as its recLSN, or beside it), so the publish writes a
creation only when it is below the begin record - it takes the 17 % out
again and moves what the redo start reads, so it wants its own review;
and, should that land, the steps taking the whole spread under `needed`,
the publish then being near empty.

### Closed narrow 2026-12-07

**Landed on `worktree-wal-af-001-data-sync-pacing`**: S0 `f1ccec2d3` (the
order); the body pool's branch merged `6bcd4f139`; S1 `32c173563`, its
review `8b21a9db5`; S2 `de7e5efdf`, its review `bd833dfdf`; S3
`af9ee32d3`, its review in `01e04cb9d`; S4 `01e04cb9d`, its review
`65841fa6e`; `origin/dev` (`d01e0b1c8`, which holds `main` at
`5e06f65c8`) merged `cf02563ba`; the close's documents `f54743391` and
the commit this section lands in.

**What is built and on by default**: a cadence run's steps ask the data
file for an `fdatasync` no durable ticket rests on, on a sync line that
serves a durable request first (`checkpoint_backlog = datasync`); the
run's page writes are held to a line over half the period
(`checkpoint_spread_percent = 50`); its publish writes the pages its
anchor needs and every page created and not yet written
(`checkpoint_publish = needed`); and `sys.commit_wait_spans` and
`sys.checkpoints` book a commit's wait beside a data sync, a data sync's
bytes and a run's share. `checkpoint_interval_ms` stays 15,000 (Q6). The
contract: `docs/spec/wal.md` §8 items 2 and 3, `docs/spec/sys-views.md`
§6.4 and §6.6a.

**The merge of `origin/dev`** (`cf02563ba`): one conflict, in
`raft-marks-2026-12-07.md` - `dev`'s sections 2 and 3 keep their numbers
and this branch's two became 4 and 5, with the citations. It brought one
build input, `KDS_WAL_SEGMENT_POOL` on by default (`722736822`, pushed to
`dev` unbuilt), so the suite below is also that default's first build and
run.

**The suite** (Q9: once, on the closing build inputs): `ctest -LE
bs-nightly -j4`, Debug, `KDS_WAL_SEGMENT_POOL=ON`, at `f54743391`, 5 minutes 22 seconds:
**6,100 of 6,101 green**. The one red,
`DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
(growth 68 pages against a bound of 40), is red at `f1ccec2d3`, whose
build inputs are `origin/dev`'s at `6da719f99`, and at `6bcd4f139`: found
by this milestone, not caused by it, cause not established, filed as
`docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`.
It is not a pass. No cell failed for the pool's default.

**Not executed**: the overhead A/B of the closing commit against the
opening one (the operator's word: no A/B); C02 (not allowed in the
session); any cell at the default interval; a second rep of any spike.

**Narrow, because**: the suite is not green whole (above); the three
defaults are read at no cell that judges them (KG-533); the publish's
filter is `[quiet-wrong]`, was found unsound once in review, and stands on
two assumed premises with no crash rig over it (KG-534); the spread and
`writeback` are under no crash rig (KG-535).

**The stages are offered to `dev` once, here**, and not stage by stage: no
stage had a suite of its own (Q9), so there was no confirmed stage to
offer before this run. `main` is not pushed, and **no tag is made and no
version moved**: the standing word stops before both, and `dev` carries no
tags (`docs/rules/rule-dev-branch.md` rule 6). The milestone moves no
superblock version.

### Landed on `main` 2026-12-07, `v3.6.22`

On the operator's word (`raft-marks-2026-12-07.md` §7) the work branch is
merged into `main` and pushed with the hook skipped - the suite is the
close's run at `f54743391`, 6,100 of 6,101, and nothing but documents
changed after it - and `z` is raised by one: `v3.6.22`, annotated on
`main`'s merge commit. `main` takes the segment body pool and
`KDS_WAL_SEGMENT_POOL`'s default with the branch. The close's "no tag is
made" is superseded by that word. The operator's second word, every added
setting on by default, moved nothing: `checkpoint_backlog = datasync`,
`checkpoint_spread_percent = 50` and `checkpoint_publish = needed` are
the defaults the stages landed.
