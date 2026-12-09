# Goal run G1796799834719 - Submission (run 2)

@@NOW@@

Goal, as given: C02 (TPC-C shaped, 1 warehouse, 16 terminals) at twice the
score of PostgreSQL's `PGS-0004` configuration, penalties included, by
optimizing inside the engine, with standard SQL, no `[quiet-wrong]`, no
tail-latency blow-up and no implicit engine behaviour; the driver may
change while the transactions' logic stays.

Branch `goal/1796789189035/r2` (worktree `goal-1796789189035-r2`), cut from
`dev`, with run 1's branch merged at `00809e226`; head when written
`@@HEAD@@`, engine head `04b8ccef0` (`v3.6.28-14-g04b8ccef0`). Results
files: `bench/v3.6.28/results-goal-g1796799834719-c02-stock-v3.6.28-14-g04b8ccef0.md`
(stock driver, the headline) and
`bench/v3.6.28/results-goal-g1796799834719-c02-v3.6.28-13-ga79aa0f60.md`
(the first session's cells, driver-inclusive).

## Conclusion

**The goal is not reached. Headline, preliminary: engine-only, with the
archive's stock driver on both sides and the archive's windows (120 s +
600 s), KDS at this branch's four settings scores @@head@@ times PostgreSQL
17.12 in `PGS-0004`'s configuration - a ratio of @@ratio@@ on the means,
against the goal's 2.0.**

- **Preliminary** because it has @@reps@@ reps (@@state@@): the archive's
  CV factor needs three reps a side and is not applied. @@spread@@. Every
  other factor of the archive's score is in the rep scores (failed,
  deadlock, abort, rt90); the consistency checks read true in every cell
  listed.
- The denominator is the in-session PostgreSQL cells of that batch, by
  the operator's instruction. The first session's PostgreSQL cell read
  2,203 TPS where the archive's three reps of the same case read 2,484 to
  2,664: this session's device gives less than the archive's sessions
  did, and no ratio here is carried to the archive's figures.
- The KDS side is the binary of `04b8ccef0` with `leaf_division_cut = run`
  and `wal_sync_gap_us = 800` (run 1), `wal_pool_bodies = 16` and
  `wal_update_delta = on` (this run), the archive case
  `KDS-v3.6.28-AB`'s other settings and its driver options
  (`--templates only-dlw`).

What the four settings are worth against their defaults, same binary and
stock driver (screening: 120 s + 480 s, one rep each): **@@sd@@ TPS
against @@sa@@, +@@sdpct@@ %**, the device writing @@sdkb@@ KB a commit
against @@sakb@@.

**Driver-inclusive, reported apart and multiplied with nothing** (first
session, archive windows, KDS under goal run 1's patched driver
`oltpc_g2` with `pay-last`, PostgreSQL under the stock driver, one
PostgreSQL rep): `ZD` (the four settings) 2,938 / 2,973 TPS and `ZA`
(run 1's two settings only) 2,502 / 2,554 against `pg-1` 2,203 - 1.34
and 1.15 on the mean rep scores (the operator's instruction names them
1.33x and 1.14x; the cells compute to 1.34 and 1.15). `ZD` against
`ZA`, the same patched driver on both sides, is +16.9 %.

Tail latency did not rise with any change of this run (every type's
p99.9 fell from `ZA` to `ZD`, NewOrder 459 -> 129 to 159 ms). **Against
PostgreSQL it is mixed, and worse in four of the five types**: in the
decisive cells Payment is below PostgreSQL's at p50, p99 and p99.9, while
NewOrder, Delivery and StockLevel are above at p99 and p99.9 and
OrderStatus at p99.9 (NewOrder's p99.9 149 and 184 ms against 32 and 34 ms,
StockLevel's p99 22 and 24 ms against 1 ms; table below). The goal's "no
tail-latency blow-up" holds against this engine's own baseline and **is
not met against PostgreSQL's NewOrder and read-only tails**.

| transaction | KDS p50 | PG p50 | KDS p99 | PG p99 | KDS p99.9 | PG p99.9 |
|---|---|---|---|---|---|---|
@@tail@@

(ms; decisive cells, the reps of a side in the order they ran.)

Nothing here changes a statement's result or adds behaviour a setting
does not name: all five commits are off (or at the previous value) by
default.

## Improvements

Decisive cells (stock driver both sides, 120 s + 600 s, `DEV-ASIS`, under
the measurement lock, order `PG KDS PG KDS`; @@notrun@@):

| cell | side | TPS | score (rep) | device KB/commit | device write MiB/s | serialization aborts | deadlocks | failed | checks |
|---|---|---|---|---|---|---|---|---|---|
@@rows@@

### 1. `wal_pool_bodies` - `aa722e74b`

- **Constraint.** The segment body pool kept `kMaxPooledBodies` = 4
  (provisional) of the segments a reclaim retires in one batch and
  unlinked the rest; the rolls before the next reclaim then built their
  bodies, a 64 MiB zero fill and its sync on the commits' device. The
  archive's own `DBC02-KDS-v3.6.28-AA` r1 shows it: 76 to 87 of 211 to
  228 rolls built a body in the 600 s window.
- **Change.** The bound is a setting (0 to 64, default 4, the value
  before). Cost stated in `wal.md` §4.1: the disk the pool holds.
- **Measured.** Alone, screening (170 s + 150 s, patched driver, order
  `p4 p16 p16 p4`): 3,431 / 2,845 TPS at 16 against 2,978 / 2,840 at 4 -
  one pair apart, one equal; bodies overflowed 0 / 0 against 29 / 6. With
  the delta record, below.

### 2. `wal_update_delta` - `a79aa0f60` (DELTA_UPDATE_ROW, kind 45)

- **Constraint.** An `UPDATE`'s record carried the before-image and the
  new row whole; a C02 update changes a few bytes of a row.
- **Change.** Kind 45 is the same payload with the new row XORed against
  the before-image beside it, then packed; a reader XORs back to the
  `UPDATE_ROW` payload byte for byte, so analysis, redo, undo and backup
  read one form. Off by default: no manager writes the kind, every reader
  reads it. A format event without a superblock move: a build without the
  kind refuses a log holding it at redo.
- **Measured.** The update record 167 -> 121 B and the log 8.11 -> 6.77 KB
  a commit at the archive's windows. With the bound at 16 (`ZD` against
  `ZA`, patched driver, order `za zd zd za`): 2,938 / 2,973 TPS against
  2,502 / 2,554, **+16.9 %**; device 13.1 against 17.6 KB a commit;
  bodies built 18 to 21 against 77 to 89; NewOrder p99.9 129 to 159 ms
  against 459 to 460 ms; log syncs of 131 ms and above 58 to 69 against
  129 to 155.
- **The ten failures of the suite with the kind forced on for every
  stream** (6,181 of 6,192; a temporary edit, reverted; as committed the
  suite reads 6,191 of 6,192). Each was read at its assertion: **all ten
  are assertions on a record-kind count or on the pinned log bytes; none
  is a defect** (no wrong row, no failed mount, no refused redo).

  | test | assertion that failed | what it is |
  |---|---|---|
  | `WalPackedRowTest.ABtreeRowOfEveryValueShapeRoundTrips` | `wal_packed_row_test.cpp:359-361`, `:369-370`: `seen.heap_overwrite`, `seen.update_row` 0 for 1, `seen.undo_images` 0 | count: the test's scanner counts the row kinds it names and the file does not name kind 45 (`kDeltaUpdateRow`), so an update's one record is counted as none |
  | `WalPackedRowTest.ARollbacksCompensationAndADeletesUndoAppendRoundTrip` | `:384` `forward.heap_overwrite` | count, the same scanner |
  | `WalPackedRowTest.AHeapRowRoundTrips` | `:469` `updated.heap_overwrite` (4 rows) | count, the same scanner |
  | `WalPackedRowShapeTest.ARowOfSpareSlotsAndADroppedColumnsBytesRoundTrip` (`BTREE`, `HEAP`: 2) | `:429` `older.heap_overwrite`, `:437` `dropped.heap_overwrite` | count, the same scanner |
  | `PackedRowCrashTest.AnUpdateCutAtEveryRecordMountsWithTheOldRowOrTheNew` (btree, heap: 2) | `packed_row_crash_test.cpp:167`: `Count(kinds, kPackedUpdateRow)` 0 for 1 | count of kind 43; the cell's mounts at every cut and its old-row-or-new assertions did not fail |
  | `PackedRowCrashTest.ARollbackCutAtEveryRecordMountsWithTheRowsAsTheyWere` (btree, heap: 2) | `:216`: `Count(kinds, kPackedUpdateRow)` 1 or 2 for 3 | count of kind 43; the mounts and the rows-as-they-were assertions did not fail |
  | `WalGoldenLog.TheSingleCoreScriptWritesThePinnedBytes` | `wal_golden_log_test.cpp:276`: crc `0xe99a841f` against the pin | pinned bytes: the log holds kind 45 where the pin holds kind 43; `TheSingleCoreScriptIsDeterministic` passed |

  Not done: the scanner and the counts were not taught kind 45 and no
  golden pin exists for a delta log, so with the setting on those three
  files' cells do not guard it; the round trip, the refusals and the redo
  equivalence of kind 45 are `wal_update_row_test.cpp`'s. Filed as
  `known-gaps.md` KG-539 (numbered on this branch; to be renumbered at
  the merge if `dev` has taken 539).

### 3. The gap and a reclaim - `04b8ccef0` (fix to `c0625ccb8`)

- **Constraint.** `WalWriter::Pass` waited `wal_sync_gap_us` out with a
  reclaim asked for, and a reclaim arriving in the gap did not end it,
  while its comment said the gap is never ahead of a reclaim (operator's
  review of run 1).
- **Change.** A reclaim, pending or arriving, ends the gap: the pass's
  sync starts at once and the removal follows it. What a sync publishes
  is unchanged. Test `WalWriter.AReclaimEndsTheSyncGap`.
- **Verified.** Suite (Debug, `ctest -LE bs-nightly -j4`) on that tree:
  6,192 of 6,193, the one failure
  `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
  which fails at the base (BUG-001). kill -9 once at 40 s of C02 with the
  four settings: mounted in 5 s, 5,771,195 records scanned, 141,244
  committed, 8 rolled back, the four consistency checks true. Review
  (`critics-developer`): no defect; one comment narrowed as found; not
  taken: merging the test's two stub devices, dropping a redundant term.

### Candidates to merge into `dev` (the operator's merge; none merged here)

| commit | what | default |
|---|---|---|
| `e7ab14aee` | `leaf_division_cut = run` (run 1) | `median` - off |
| `c0625ccb8` | `wal_sync_gap_us` (run 1) | 0 - off |
| `04b8ccef0` | a reclaim ends the gap (fix to `c0625ccb8`) | no effect at gap 0 |
| `aa722e74b` | `wal_pool_bodies` | 4 - the previous bound |
| `a79aa0f60` | `wal_update_delta` (kind 45) | `off` |

Suite at `04b8ccef0`, which holds all five: 6,192 of 6,193 (BUG-001's
cell). Before `a79aa0f60` is used with the setting on outside a
measurement: the three test files above need kind 45 in their counts and
a pin.

## Rejected

- **A checkpoint period of 30 s (`SH` = the four settings +
  `checkpoint_interval_ms = 30000`, `wal_pool_bodies = 32`)** - not run.
  Its cell was past the 25-minute budget of a stage and claim C2 was
  denied. No evidence either way; the config is ready (Next 2).
- **A bound of 32** - not run; `ZD` at 16 still built 18 to 21 bodies in
  600 s.
- **Zero-padding a flush to avoid reading a pooled body** - dropped
  unmeasured in the first session.
- **A `SHOW META` field for the bound** - a review finding on
  `aa722e74b`, not adopted.
- **KG-507 as a folio effect** (does a small write into a body prewritten
  in 1 MiB writes send the whole folio to the device) - the first session
  emitted it as refuted by its probe (`probe/fol.c`, in the archive
  directory); the probe's output was not kept, so this file restates no
  figure of it.
- **A third rep a side, the CV factor, and a three-arm batch (PostgreSQL,
  KDS at defaults, KDS at the four settings) at three reps** - nine cells,
  about two hours; not in the run's time. The headline is preliminary for
  it.

## Bypasses

- **C1 - denied, not acted on.** `CLAUDE.md` 266-269 (a measurement's
  time budget): six archive-method cells, 87 minutes, against the
  80-minute budget of a close. Denied; five cells were run (67 minutes),
  PostgreSQL cut to one rep.
- **C2 - denied, not acted on.** The same rule: a third cell (`SH`, 12
  minutes) after the stock-driver pair that filled a stage's 25 minutes.
  Denied; the cell was not run.

Not bypasses, stated plainly:

- **The decisive batch was ordered by the operator** (instruction during
  the run, about 09:47 UTC: stock driver both sides, archive windows, two
  reps a side, interleaved, under the lock). It is past the stage budget
  on the operator's word, the one who lifts it. CLA chose the order
  `PG KDS PG KDS` (so that a refused fourth cell leaves `PG KDS PG`), 30 s
  of idle before a cell, and 10:50 UTC as the time a cell must be able to
  end by.
- **The session did not push: the runner's gate refused it.** The
  operator's instruction was `git push --no-verify origin
  goal/1796789189035/r2` (the pre-push hook runs the suite, and BUG-001's
  cell fails it at `dev`). The command was run once, at 10:17 UTC, and
  refused by the runner's policy before git ran ("this push is not
  allowed"): the policy lets a session push `dev` and `wf-*` branches
  only (`orchestration/runner/policy.py`, `_PUSH_DST_OK`). It is the
  runner's own refusal, which no claim lifts, and no other form of the
  command was tried. The branch and its commits are local in the
  worktree `goal-1796789189035-r2`; the runner's own final push runs the
  hook, so it is expected to be refused on BUG-001's cell - **the branch
  then needs the operator's push with the hook skipped**. The suite run
  on these build inputs is the one above: 6,192 of 6,193 at `04b8ccef0`;
  every later commit is documents and a results archive.
- Nothing was merged into `dev` or `main`, nothing pushed to them, no
  push forced, the archive's checkout left as it is.

## Spend

- **Time.** Run started 2026-12-09 07:04 UTC (16:04 (KST)); this file
  written @@NOW@@; limit 240 minutes, to 11:03 UTC (20:03 (KST)).
- **Sessions.** Two (runner runs 1796799836569 and 1796807620872); the
  first stopped at the runner's two-hour session limit and handed off.
- **Sub-agents.** `critics-developer` on each of the three engine commits
  (one in the second session, 43k tokens). Never more than one at once in
  the second session.
- **Measurement.** Under the lock: batch 1 25 minutes, the five
  archive-method cells 67 minutes, the stock-driver pair 23 minutes, the
  decisive batch about 13 minutes a cell (the runner's 85 % notice came
  at 10:28 UTC with its fourth cell in flight; the cell was finished). Waits on other sessions' lock:
  718 s, 15 s and 1,530 s in the first session, 93 s before the decisive
  batch.
- **Decisions taken by CLA with no operator answering** (auto gate):
  `DEV-ASIS`; both settings of this run off by default; the fix's shape
  (a reclaim ends the gap, the operator's stated preference); the
  screening pair's 480 s window; the decisive batch's order, idle and end
  time.
- **Cost.** Not readable from inside a session; the runner's token count
  is the record against the 80 USD budget.

## Next

1. **Make the headline final**: a third rep a side (or the whole batch
   again at three) under the archive's runner, so the CV factor applies;
   and the same batch with KDS at the settings' defaults as a third arm,
   which this run has only as one 480 s cell.
2. **The checkpoint's page writes are the largest stream left**: of the
   13.2 KB a commit the device writes under the four settings the log is
   6.8 KB and the pooled bodies under 1 KB; the rest is the checkpoint
   (1,800 to 1,900 pages a second on the collector's core). `SH` (30 s
   period, bound 32) is defined in
   `bench/v3.6.28/archive/goal-g1796799834719-c02-v3.6.28-14-g04b8ccef0/harness/`
   and takes one 13-minute cell beside `SD`. Its trade-off is redo time at
   a mount, which the cell's kill -9 check should read. Estimate: +8 to
   +13 % (basis: stock, customer and district pages are re-dirtied every
   period at one warehouse; confidence: low).
3. **The log's own bytes**: on the collector's core the packed page
   images are 376 MB and the packed splits 145 MB of a 480 s window
   beside 5.0 M row records of 121 B (606 MB). If the other cores read
   alike (unverified), images after a checkpoint are near a third of the
   log; a longer period cuts them with item 2, and it is the next record
   to measure before any change.
4. **The distance to 2.0 is not in the settings measured so far.** With
   the device's write rate at 37 to 48 MiB/s in every cell of either
   engine, twice PostgreSQL's in-session rate needs the device's bytes a
   commit near half of PostgreSQL's 20 KB with no more flushes - about
   10 KB against today's 13.2. Items 2 and 3 are that distance; the log
   on a device without this drive's flush stall (KG-507, KG-508,
   `DEV-FIXED` as the stand-in) says how much of it is the drive's.
5. **The tail against PostgreSQL**: KDS's NewOrder p99 and p99.9 are
   above PostgreSQL's in every cell while its Payment p50 and p99 are
   below. The commit's wait for the log (8.4 to 9.2 ms a commit) and the
   1.1 to 1.7 s max in every KDS cell of every arm are the two readings
   to take apart; run 1's Next 4 (log the writer's sync time and the
   stream latch hold over 100 ms) still stands.
6. **Teach the packed-row scanner, the crash cell's counts and a golden
   pin kind 45**, so the suite guards the delta record with the setting
   on.
