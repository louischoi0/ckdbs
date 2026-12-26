# Work order WAL-AI-001 - the log kept is what recovery needs: the anchor's redo start bounded by the newest run's pages and each core's oldest live transaction, not by the oldest core's checkpoint

Status: **OPEN. S1 and S2 built by goal run G1798075849017 (run 14) on the
branch `goal/1796863935153/r14`, not on `dev`** (§7, 2026-12-24; S3's state is
there). S0's stop was lifted by the operator's marks on A1 to A4
(`raft-marks-2026-12-24.md`); what is built is the census's amended design,
not §0's `F_c`. Not closed. New letters in `WAL`
(`docs/rules/rule-document-ids.md` rule 2.3). It reopens what
`known-gaps.md` KG-136 records as not taken (BP-Q5 (b); the shape AT-S8
left), on the figures of goal run G1797554006981 (run 10 of goal
1796863935153). It needs no other order; WAL-AH-001 (`max_wal_size`) and
WAL-AG-001 (a period not taken) stand beside it (§1.3).

Written by CLA on `wal-ai-001-log-kept-for-recovery` from `30c1845b4`
(`origin/dev`, `v3.7.5-26-g30c1845b4`), documents only, on the operator's
word of 2026-12-18 (KST), given in Korean and rendered in
`raft-marks-2026-12-18.md` §1. **Nothing was built for this order, no suite
was run and no `critics-developer` review was made of it.** Inside this file
`S0`, `R1`, `Q1` are `WAL-AI-001-S0`, `-R1`, `-Q1`.

Tags: `[source-read]` at `30c1845b4` with `path:line`; `[measured]` a figure
of run 10's results file, which is **on the local branch
`goal/1796863935153/r10` (`ea0ad8ec3`) and not on `dev`**:
`bench/v3.7.5/results-goal-g1797554006981-flush-stalls-v3.7.5-26-g30c1845b4.md`;
`[design]` CLA's proposal, unbuilt; `[assumed]` unverified; `[operator]` the
operator's word.

## 0. What WAL-AI-001 is

At 8 cores the engine keeps about 3.3 GB more log than replaying its pages
needs. The log's files in rotation are then 70 to 80 where about 30 would
do, and the device's flushes stall in a third of C01's seconds. The log is
kept because the anchor on page 0 is the lowest redo start over every
core's latest checkpoint, so that every core's `CHECKPOINT_BEGIN`, which
alone carries that core's live transactions and their undo heads, stays in
the replay range.

This order bounds the anchor by what recovery reads instead: the newest
run's page redo start, and for each core the higher of its latest
`CHECKPOINT_BEGIN` and the first record of its oldest live transaction. A
transaction whose every record is in the replay range needs no checkpoint
entry. No record, page or superblock format changes, and no timer is added.

## 1. Survey

### 1.1 What the code does `[source-read]`

- **The fold.** `SuperBlockCheckpointAnchor::FoldedAnchor`
  (`src/server/superblock_checkpoint_anchor.cpp:23`) returns the anchor
  with the lowest `redo_start_lsn` over every core's latest run, held at
  the mount's anchor until every core has published once. Never below what
  was encoded before (BC-R1). `D`, the highest redo start whose sync
  returned OK, is what recycling is handed.
- **Why the fold is kept with one pool**
  (`include/kds/server/superblock_checkpoint_anchor.hpp:86`): each core's
  `TransactionManager` holds its live set, unlatched, and recovery needs
  every live transaction's undo head in some `CHECKPOINT_BEGIN` inside the
  replay range. The alternative, one gathered checkpoint over an instance
  table, was declined at AT-S8.
- **The cadence is the instance's** (`include/kds/wal/checkpointer.hpp:370`):
  one run a period, the cores in turn, so a core's contribution to the fold
  is up to `cores` periods old; "that is what a crash replays and what the
  log keeps" (`:384`).
- **A run's own redo start is of the instance's pages**: the dirty table is
  one since AM-S2 step 3; the active table is not.
- **What analysis takes from a `CHECKPOINT_BEGIN`**
  (`src/wal/analysis.cpp:206`): the active transactions as losers with
  their undo heads, the dirty pages, the pending leaves.
- **What analysis takes from the records** (`src/wal/analysis.cpp:111`,
  `:76`, `:163`, `:184`): every record that names a transaction makes it a
  loser until a terminal record; an `UNDO_WRITE`, a packed one or an
  `UPDATE_ROW` sets the transaction's undo head, the newest overwriting.
  `ASSERT_PENDING`, which a checkpoint writes
  (`src/wal/checkpointer.cpp:179`), is the one kind that does not make a
  loser (CL-R1).
- **The scan starts at the anchor's `redo_start_lsn`**, not its
  `checkpoint_lsn` (`src/server/expeditor.cpp:1557`); the pool is seeded
  with the anchor's `segment_no` (`:1160`); a restore reads
  `redo_start_lsn` (`:1297`).
- **The fold carries one core's four numbers together**
  (`superblock_checkpoint_anchor.cpp:35`), `segment_no` being that core's
  `redo_start_lsn / segment_size`.

### 1.2 What it costs `[measured]`

Run 10, `DEV-ASIS`, 120 + 600 s, `30c1845b4`, 2026-12-18 (KST). D is a
diagnostic binary whose fold returns the newest run's anchor: **unsafe, not
committed, a measurement of the factor only**.

| | base | D | |
|---|---|---|---|
| C01 NOPM | 86,384 (n=3, spread 7,556) | 116,126 (n=2) | +34.4 %, 3.9x the spread |
| C01 stalled seconds (device flush mean 4 ms or more) | 30.5 to 34.2 % | 12.9, 16.6 % | |
| C01 log files at once (p50) | 72 to 81 | 31 | 4.8 to 5.4 GB against 2.08 GB |
| C01 new_order p99 / p99.9 | 69 to 82 / 226 to 242 ms | 40 to 45 / 184 to 194 ms | |
| C02 NOPM, one pair | 114,820 | 164,625 | +43.4 %, no spread to read it against |

- Outside the engine, with the traced operations and bytes held, the
  stalled seconds follow the log files in rotation: 3.8 % on 16 (1 GB),
  28.2 % on 24, 36.6 % on 32, 46.2 % on 48, 60.5 % on 109.
- The fold's age at 8 cores and a 15 s period is 120 s: 3.0 to 3.8 GB of
  log, about 50 segments past what page redo needs.
- Not the lever, one cell each: `checkpoint_interval_ms = 7500` (73,479
  NOPM; a paced run takes about 12 s), `wal_pool_bodies = 4` with D
  (102,217 NOPM, new_order p99.9 381 ms).
- **Why D is unsafe**: a transaction that wrote before the redo start,
  wrote nothing after it and was live at the crash has no undo head in the
  range and is not undone.
- **Not known**: why more files in rotation stall the device's flushes. The
  probe shows the dependence, not the mechanism.

### 1.3 What the readings say `[design]`

- **A core's `CHECKPOINT_BEGIN` is needed only for a transaction with a
  record below the replay range.** If every live transaction of core `c`
  wrote its first record at or after `F_c`, a scan from at or below `F_c`
  sees every record of each. So core `c` asks only that the redo start be
  at or below `max(B_c, F_c)`, `B_c` its latest `CHECKPOINT_BEGIN`.
- **The bound is never below today's**: `max(B_c, F_c) >= B_c`. A
  transaction open and idle for long holds its core's term at `B_c`, as
  today.
- **At C01 the transactions last milliseconds**, so `F_c` is near the log's
  end and the redo start is the newest run's page term: D's retention,
  kept safe `[assumed]`; S3 reads it.
- **`F_c` must be read across cores**: the publishing core computes the
  fold, and a core's live set is unlatched. One published word a core,
  written on that core alone, is the smallest thing that serves (R3).
- **WAL-AH-001** asks a run when the log accumulated reaches a share of
  `max_wal_size`; a shorter retained log changes how often that fires, not
  its rule. **WAL-AG-001**'s core that takes no period keeps an old `B_c`
  and, with no live transaction, an `F_c` that is not a bound at all.
- **IO-AC-001 Q1** and the undo recycle of run 9 (`a6769bcdb`, local, not on
  `dev`) change the bytes logged, not the range kept; neither is needed.

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 `[quiet-wrong]` | With the redo start at `min(P, min over cores of max(B_c, F_c))`, recovery leaves what it leaves today: every loser undone, every winner whole, at any crash point | one power-loss or `kill -9` cell differs from the base's state, or a loser's row survives |
| H2 `[quiet-wrong]` | Nothing else recovery or a mount needs is carried by one core's checkpoint alone: pending leaves, `ASSERT_PENDING` reservations, the id high-water, any other per-core state | S0 names one that the new range can leave out |
| H3 `[quiet-wrong]` | A record that names a transaction and sets no undo head cannot be the only record of a loser in the range while an older undo record of it lies below | S0 or a cell shows such a transaction |
| H4 | At C01 the retained log falls to D's (about 31 files) and NOPM rises past the base's rep spread | the files stay above 40, or NOPM is inside the spread over 3 pairs |
| H5 | C02 does not regress, and no p99 or p99.9 rises past the base's spread | either does |
| H6 | The published word costs nothing read on the write path | C01's CPU a transaction or a single-core point write's rate moves past the rep spread |
| H7 | A long idle transaction costs what it costs today and no more | with one held open on a core, the retained log exceeds the base's |

## 3. Rules

- **R1** `[quiet-wrong]` The redo start that lands is at or below `P`, the
  page redo start of the run that publishes, and at or below
  `max(B_c, F_c)` for every core. It is never above a bound a core has not
  yet stated: the warm-up stands, a core that has neither published a run
  nor a word holds the mount's anchor.
- **R2** `[quiet-wrong]` `F_c` is a lower bound on the first record of every
  transaction of core `c` that is live or in rollback: stored before the
  first record's append, from a value at or below the LSN the append will
  get, and raised only after the transaction's terminal record is appended.
  A transaction with no record is no bound. A stale low value is safe; a
  high one is not.
- **R3** One word a core, written on that core's thread, read by any; no
  latch on a core's live set, none on `AppendUndo`, and no cross-core
  message on the write path. What AT-S8 declined is not built.
- **R4** `[quiet-wrong]` BC-R1 stands: the encoded redo start never goes
  down, and `D` is of a synced image only.
- **R5** No format changes: `CHECKPOINT_BEGIN`, the superblock's anchor
  slot and every record stay as they are, and a volume written by this
  build mounts on `30c1845b4` and back. If the anchor's `checkpoint_lsn`,
  `durable_lsn` or `segment_no` cannot keep one meaning under the new
  bound, the build stops at S0 and the design is reported.
- **R6** No timer, no new background activity, no setting. The operator's
  defaults stay (`checkpoint_interval_ms`, `max_wal_size` and its percent,
  `wal_pool_bodies`, `wal_sync_gap_us`).
- **R7** Restore, backup and the archive read the same anchor and keep
  their floors; a backup taken under the new bound restores.
- **R8** The retained range and each core's term are readable: the run's
  log line names which term bound it.

## 4. Items (WAL-AI-001-Q), CLA's proposals

That the order is written is the operator's; every item below is unmarked.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether KG-136 is reopened and the order opened | (a) open now, S0 first; (b) leave written | the operator's; CLA recommended (a) on §1.2 |
| Q1 | The form | (a) §0's bound, one published word a core; (b) one gathered `CHECKPOINT_BEGIN` over every core's table (declined at AT-S8); (c) each core appends its own active table when any run begins, a new record kind | (a). (b) reads unlatched sets across cores; (c) is a format change and a cross-core request, and is what removes H7's case |
| Q2 | Which transactions hold `F_c` | (a) every one with a record and no terminal record, a rollback in progress included; (b) those with an undo record only | (a): R2's bound is on the first record of any kind, which is what H3 needs |
| Q3 | A long idle transaction | (a) as today, its core's term stays at `B_c`; (b) its core is asked for a run out of turn; (c) Q1 (c) | (a). (b) is an implicit activity the goal's terms forbid without a mark |
| Q4 | The anchor's other fields | (a) `segment_no` from the landing redo start, `checkpoint_lsn` and `durable_lsn` from the publishing run; (b) all from the core that bounds | (a), after S0 reads every reader of each (R5) |
| Q5 | The diagnostic's place | (a) never in the tree; D's figures are quoted from run 10; (b) a test-only switch | (a) |
| Q6 | The measure of the close | (a) C01 3 pairs and C02 2 pairs at 120 + 600 s, PostgreSQL C01 the same day; (b) more | (a); the stalls start 3 to 5 minutes in, so no shorter cell |
| Q7 | KG-136 and the header's fold section at the close | (a) rewritten to the new bound, KG-136 closed; (b) kept beside | (a) |

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census and the proof, no build: everything analysis, redo, undo and a mount take from a `CHECKPOINT_BEGIN` or a checkpoint-written record, and whether it is one core's or the instance's (H2); every record kind that names a transaction and sets no undo head (H3); every reader of the anchor's four fields (Q4, R5, R7); where a transaction's first record is appended and its last (R2); the argument for H1 written out, with the rollback, the commit whose records straddle the start, and the warm-up. **If H2 or H3 is refuted, stop and report** | `wal-ai-001-s0-census.md` |
| S1 | The word and the bound: `F_c` published (R2, R3), the fold replaced (R1, R4), the run line (R8); unit cells for each term bounding, the never-down rule, the warm-up; power-loss points and `kill -9` under load with long, short and rolling-back transactions on several cores (H1) | code, cells, `docs/spec/wal.md` §11 and §12, the header |
| S2 | Restore, backup and archive under the new bound (R7); a volume moved between builds both ways (R5); H7's cell | cells, `docs/spec/backup.md` where it names the floor |
| S3 | The reading under `mlock measure` (Q6): H4, H5, H6, H7; the files in rotation and the stalled seconds a cell. The close: KG-136 (Q7) | `bench/<version>/results-wal-ai-001-s3-<describe>.md` |

Four stages: one `z` tag at the close. The full suite and a
`critics-developer` review stand at each stage that lands code, and again
after its fixes.

## 6. What WAL-AI-001 does not do

- It does not say why files in rotation stall the device, and does not
  narrow the log below what page redo needs: D still stalls in 13 to 17 %
  of seconds at 2 GB in rotation, 1 GB of it the pool.
- It gathers no instance-wide active table and latches no core's live set.
- It changes no cadence, pace, pool size or `max_wal_size`.
- It leaves out no page image (IO-AC-001 Q1) and opens no file with
  `O_DIRECT` (IO-AB-001; the probe read no effect on these stalls).
- It does not reach the goal's C01 figure by itself: D reads 0.84x run 9's
  PostgreSQL of the day before, and the goal is 1.4x.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-18

Documents only, from `30c1845b4`. Nothing built; the suite not executed; no
review. §1.1 was read from source in the writing session; §1.2 is run 10's
results file, read on its local branch; §1.3's bound is CLA's reasoning,
unproven until S0.

### Opened under the auto gate, and S0, 2026-12-18

Goal run G1797592469616 (run 11 of goal 1796863935153), on
`goal-1796863935153-r11` at `5fbd413b0`. No operator answered during the
run.

- **Adopted under the auto gate, not the operator's marks**: Q0 (a), Q1 (a),
  Q2 (a), Q3 (a), Q4 (a), Q5 (a), Q6 (a), Q7 (a), each as CLA proposed it
  in §4.
- **S0 landed**: `wal-ai-001-s0-census.md`. Documents only; nothing
  compiled, the suite not executed, no `critics-developer` review (no code
  to review).
- **H2 is refuted.** The `ASSERT_SNAPSHOT` run and its `ASSERT_PENDING`
  list are written by core 0's checkpoints alone
  (`src/server/core_runtime.cpp:363`), and the mount's assertion pass needs
  one whole in the replay range. The order's bound can pass core 0's
  latest begin record. The outcome would be a refusal (every assertion
  unenforceable for the mount), not a wrong answer.
- **H3 is not refuted**: every transaction's first record is `TXN_BEGIN`
  (`src/txn/manager.cpp:154`). **R5 holds**: no format or field meaning
  changes.
- **Two findings amend the design** (census §3, §4): the cores' words are
  read between the run's begin and end records, not at the encode; and the
  fold also covers a record appended and not yet stamped, which `F_c`
  covers only inside a transaction. The census proposes `W_c` and keeps
  today's fold for a synchronous publish.
- **S1, S2, S3 did not run**, by the S0 row's rule. No measurement was
  made. The order stays open; items A1 to A4 of the census are the
  operator's.
- **A second read of the census** by a sub-agent at `89262c596`, source
  only, corrected its §4 and settled A1's test and A4; the census carries
  the corrections.
- **Census items A1 (b), A2 (a), A3 (a), A4 (a): adopted under the auto
  gate as the design a later run builds, not the operator's marks.** The
  adoption does not lift the S0 row's stop: H2 was refuted, and three
  readings the amended design rests on are unverified (census §7).

### S0 read again, 2026-12-23 (goal run G1798040935977, run 13)

On `goal-1796863935153-r13` from `3b0b5bafe`, documents only; nothing
compiled, the suite not executed, no review (no code).

- **H2 is still refuted at `3b0b5bafe`** and no mark on A1 to A4 is in the
  tree, so the S0 row's stop applies again. S1, S2 and S3 did not run.
- The census gained §8: a `W_c` that costs nothing on the append path, two
  open readings closed and one made irrelevant, and a crash cell S1 owes (a
  dropped relation and removed leaves, whose page frees are gated on `D`).
- **Run 12 (G1798039101191) wrote an S1 past this stop and was stopped by
  the operator.** Its code is uncommitted in the worktree
  `goal-1796863935153-r12`. It was not taken here, reviewed or run.

### 2026-12-24 - the operator's marks on census items A1 to A4

Recorded by CLA in the worktree `marks-wal-ai-001-a1-a4` over `9b79945ab`.
Nothing built, the suite not executed.

- **`[operator]` A1 (b), A2 (a), A3 (a), A4 (a)** (`raft-marks-2026-12-24.md`
  §1), A2 in census §8.2's form. The S0 stop is lifted for the amended
  design; the order as written stays unbuilt.
- Run 12's code is now a commit, `a88028607` on the local branch
  `goal/1796863935153/r12`: unreviewed and unverified, and whether it is a
  starting point is not marked.

### S1 and S2, 2026-12-24 (goal run G1798075849017, run 14)

On `goal-1796863935153-r14` from `4cf42311c`, code at `71e98cf89`,
`4d5db9c7e` and `eca104f2e`. No operator answered during the run; what is
decided here is the auto gate's.

- **Started from run 12's `a88028607`**, taken as unreviewed new code. Its
  session's pass counts are not quoted.
- **S1 built**: `W_c` (`TransactionManager::PublishLogFloor`), the bound
  (`SuperBlockCheckpointAnchor::CoresBound`) and the landing
  (`Checkpointer::BoundedAnchorRecord`), the run line's `bound=` (R8). The
  spec is `docs/spec/wal.md` §3 and §11.
- **Three departures from the census, each to the lower side** (census §9):
  the word is a record's LSN, not the append point; the bound is read
  before the run's begin record, not after it; A1 (b) keeps the whole fold
  while an assertion is declared, not core 0's begin alone.
- **A defect of the base found by the new cells and fixed** (`71e98cf89`):
  a mount refused with `undo: leaf 237: page id 237 not found` at
  `4cf42311c`. The fix leans on a new gate of the unlinked leaf's free
  (the log durable past its units' ends). What it leaves is
  `docs/inflight/bugs/mount-undo-refuses-a-stale-page-of-another-class.md`.
- **Two `critics-developer` reviews.** The first found four defects, two of
  them `[quiet-wrong]` or mount-refusing (a word at a segment's first byte;
  a leaf freed ahead of a terminal record), all fixed; the second, after
  the fixes, found no ordinary interleaving that puts the start too high,
  and one missing cell, added in `eca104f2e`. The commit after the second
  review is that cell, a rename and comments; it had no third review.
- **Suite**: 6,284 run, 0 failed, 2 disabled and 2 skipped, Debug, on the
  sources of `eca104f2e`.
- **Crash cells** `[measured]`, rig `~/bench-runs/g1798075849017/`:
  - simulator, 2 to 6 cores, long, short and rolling-back transactions,
    with and without an assertion, with leaf frees and relation reclaims:
    3,200 seeds, 1,446 crashed, 44,695 bounded landings, 41,088 leaves
    freed, 18,814 relations reclaimed, 0 failed (`4d5db9c7e`); 1,200 seeds,
    0 failed (`eca104f2e`);
  - served `kill -9` over KWP, sessions on every core (`4d5db9c7e`'s
    binary): 72 rounds on three volumes (6 cores; 4 cores with an assertion; 8 cores mounted in turn by
    this build and the base, R5 both ways), 0 lost, 0 ghost, 0 wrong. The
    rounds run before it used the text port, which seats every session on
    one core, and are not counted;
  - mutants: a word that ignores unended transactions, a landing with no
    cores' bound, an assertion never seen, and the leaf's free without its
    new gate are each caught. **A landing that ignores the run's own page
    term `P` is not caught** in any configuration tried. Reading: the
    publish writes every page dirty below the begin record before the
    anchor (`wal.md` §8), so `P` rarely decides. `P` stays; no cell
    proves it.
- **S2** (`4d5db9c7e`'s binary; H7 `eca104f2e`'s): four base backups taken under the bound with load on five of six
  cores, each restored alone and with the archive to `latest`: 8 restores,
  0 lost, 0 ghost, 0 torn (R7). H7: with one transaction held idle the
  redo start trails the log's end by 3.3 and 4.8 s of log (median), the
  base by 7.8 and 7.8 s: not more than the base.
- **What holds the bound back**: a core that ends no transaction keeps its
  term at its last run's begin, as the fold did. The gain needs every core
  to be committing.

### S3 read, 2026-12-24 (goal run G1798075849017)

`bench/v3.7.5/results-wal-ai-001-s3-v3.7.5-39-geca104f2e.md`, B `eca104f2e` against A `4cf42311c`, governor
`powersave`: C01 +17.4 % over three crossed pairs (the gain 19,691 NOPM, the
base's spread 17,069), C02 +33.0 % over two; no p99 or p99.9 past the base's
highest rep; files kept 22 to 24 against 76 to 86 at C01. H4 in part, H5
holds. PostgreSQL 17.12's C01, one cell after the crossed window: 141,364 NOPM, so B
is 0.94 of it, A 0.80, and the goal's 1.4x (197,910) is not reached. The
multi-second single calls at C01, 12.6 s the longest, are in both arms and are
the harness's own read of `sys.relation_stats` holding its core
(`known-gaps.md` KG-541), not the commit path. The order is not closed, and
nothing here is on `dev`.

### 2026-12-24 - a further review, B1 accepted, the branch merged into `dev`

Recorded by CLA in the worktree `marks-b1-accepted` over `85bab4049`. No
code changed; the suite not executed on the merge.

- **A third `critics-developer` review**, of `4cf42311c..eca104f2e`, source
  read: no blocking defect. It read the bound, the assertion term, the
  leaf's gates on every free path and R5.
- **`[operator]` B1 accepted** (`raft-marks-2026-12-24.md` §2): the case of a
  volume that crashed under an earlier build stands.
- **Open from the review**: B2, a one-core cell asserting that a bounded
  landing's redo start is the run's page term `P`. At one core `CoresBound`
  lowers nothing and `P` is the only term; the cells at 2 to 6 cores cannot
  see it, which is why the mutant that drops `P` was not caught. B3, the
  gate-5 cell checks the gate and not its order.
- The order stays open. No tag.

### 2026-12-24 - B2 closed: a one-core cell for the landing's page term

By CLA on the branch `wal-ai-001-b2-one-core-page-term` (in the worktree
`goal-1796863935153-r14`, whose build tree it reuses), `3ea1ac6d1` and
`a04379fec`. Test only; no engine source changed.

- **Two cells in `tests/checkpoint_task_test.cpp`**: a run task's bounded
  landing at one core is the run's page term `P`, with a dirty page below
  the begin record and with a clean pool. Both fail under the mutant that
  drops `P` (run by hand, the source restored).
- **`critics-developer`**: no blocking finding. Applied: two comment
  wordings. Not applied: folding the test anchor into
  `InMemoryCheckpointAnchor` (it needs `final` taken off an engine header)
  and widening the fixture's `Make` (optional).
- **Suite**: 6,286 run, 0 failed, 2 disabled, Debug, at `3ea1ac6d1`.
  `a04379fec` changes comments only; on it the file's 27 cells were run,
  not the suite.
- Overhead not measured: no engine source changed.
- B3 (the gate-5 cell checks the gate, not its order) stays open.

### 2026-12-24 - the landing's page term is the begin record (goal run G1798104032323)

On `goal-1798104020786-r1` from `fcfd9af48`, code at `a8e7474bf`. No
operator answered during the run; what is decided here is CLA's under the
auto gate, not a mark.

- **`P` is no longer the run's oldest recLSN.** A bounded landing starts at
  `min(begin record, the cores' bound)`: the publish before it has written
  and synced every dirty page logged below the begin record, so none needs an
  older start (`Checkpointer::BoundedAnchorRecord` carries the argument, the
  torn page's included). Warm-up, a synchronous publish and a declared
  assertion keep the fold.
- **This replaces what B2's two cells pinned**: the redo start at one core is
  now the begin record, and the cells assert that.
- **What binds the start moved**: 47 of 55 landings a cell read `bound=pages`
  on `fcfd9af48` and 47 to 48 read `bound=cores` now (C01).
- **Crash evidence**: 6,400 simulator seeds in two passes, one with torn page
  writes (`--tear`, new), 249 torn pages healed; 72 `kill -9` rounds; 4,780
  I/O fault runs; 0 failures. The mutant that does not re-arm a page's image
  debt at a copy fails at seed 45.
- **Suite**: 6,288 run, 0 failed, 2 disabled, 2 skipped, Debug, with
  `7bba341e7`. Reviewed by `critics-developer`.
- **Measured**: `bench/v3.7.5/results-goal-g1798104032323-four-scenarios-v3.7.5-50-ga8e7474bf.md`.
- B3 stays open. The order stays open. No tag; nothing here is on `dev`.
