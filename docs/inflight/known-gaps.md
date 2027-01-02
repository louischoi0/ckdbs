# Known Gaps

What is missing, what does not survive a restart, and what the code does
differently from what a spec claims. Opened fresh for v3.0.0 on 2026-09-03;
the v2 list is at `git show 1769487:docs/inflight/known-gaps.md` and none of
it carried across.

An entry names the commit it was verified at and the doc that owns the
fix, or its section's opening lines do; where neither does, the coverage
file's `verified at` and `owner` columns say so. An entry whose
verification predates its subsystem's last change is a statement about an
engine that no longer exists; re-verify or strike it.
A bug entry `d83bd502` closed unreproduced is cited here as
`git show eeb88f47:<path>`.

**Every entry carries a number, `KG-<n>`, at the head of its lead**, given
at the census commit `a3e965e85` by EW
(`instructions/v3.6.0/workorder-ew-known-gaps-census.md`). **The numbering
rule**: a number is never reused. An entry struck, replaced or moved to a
spec takes its number with it; a new entry takes the next number above the
highest row of `instructions/v3.5.0/known-gaps-coverage.md` section 4,
wherever in this file it is placed, and adds its row there in the same
commit. That table is the register of numbers: which order covers each
entry, where its verification stood at the census, and every retired
number with the commit that retired it. An entry is cited by its number,
never by its line. **The census numbered and classed every entry and
re-read sixteen**; the others are as true as the commit each names.

## Eviction

- **KG-001. A resident scan is 2.5-3.7 % slower than before BE, and the rest of
  the cause is not found.** Measured at `eef442cf`
  (`bench/v3.0.0/results-be-close-v2.7.0-665-geef442cf.md`):
  - a full scan of 100,000 resident rows takes +274 µs at p50;
  - `range100` at 10,000 rows takes +28 µs.

  The neighbouring-stage bisection places it at BE-S2's slot array. Its
  larger part, cache-set aliasing from an exact 8 KiB slot stride, is fixed
  at BE's close. The rest is about 270 ns per page, and the store's hit
  path, within 1 ns of `e4b107af` on a microbenchmark, does not account for
  it. Owned by `docs/spec/eviction.md` (§3.1).

- **KG-002. The cold scan protects only a hot set touched more often than the scan
  laps the pool.** Measured at `2f08b71c` (the same results file, §3): a
  hot set of half a 16,384-frame pool, read once or three times, is 92 %
  re-faulted after a scan four times the pool. The scan drives about eight
  laps of the hand, and each lap lowers every hot counter. BE-Q7 names this
  the case for the scan ring's own order: `workorder-bg-scan-queue.md`,
  written 2026-10-07, stopped after BG-S1 (2026-10-08) and closed narrow
  on 2026-11-23 with its scan queue not built (BG-S2..S4), so this gap
  stands as measured. Owned by
  `docs/spec/eviction.md` (EV6, §3.1).

- **KG-003. A full pool still refuses what DX-S2's re-run does not reach.**
  Verified at DX-S2 (`dx-pool-under-pressure`). A write refused before it
  wrote a row drains the dirty queue and runs again (`eviction.md` §3.3);
  these are still refused `ResourceExhausted`:
  - a statement that wrote a row before its refusal (DX-R1), and a refused
    read;
  - any refused statement of an explicit transaction that holds an
    assertion reservation (`eviction.md` §3.3), its earlier statements'
    included;
  - every statement on a synchronous dispatcher (the newline debug port's
    `Dispatch`, the simulator, the fixtures);
  - a statement whose drain writes nothing - a pool whose unpinned frames
    are clean but not reclaimable, or whose dirty queue another core
    drained first - and one still refused at its deadline.
  - The re-run's drain runs on the statement's reactor, and its writeback
    waits there on the log for what it writes, as the tick's drain does.
  - DM-S1's cell (`bench/v3.5.0/results-dm-s1-ceiling-v3.5.0-89-gc003e7fe.md`
    §3) refused 143-220 point updates in 6 s on the base engine and
    1,683-5,515 at DX-S0. DX-S2's measurement of it is in the work order's
    stage log.

  Owned by `docs/spec/eviction.md` (§3.3, EV8).

- **KG-005. Two of BE's rules are argued, not tested.** Verified at `2f08b71c`:
  - **The reclaim walk's total bound** of `kClockUsageCap + 1` laps, which
    ends a reservation that other cores' hits keep warm. A two-core cell
    could not form the spin, and forcing it needs a seam between batches.
  - **`FailStop`**: a window that outgrows its share in a full pool.

  The third, drain mode under recovery and `Abort` at the cap, has had its
  cells since DX-S1 (`PoolOfDirtyFramesTest`). The `UPDATE` and carved-fill
  windows also have no cell of their own. Owned by `docs/spec/eviction.md`
  (§3.2, §3.3).

- **KG-006. A rollback compensation is refused a frame where drain mode cleans
  nothing, and that leaves the write un-undone.** Verified at DX-S1
  (`dx-pool-under-pressure`).
  - A thread holding a pin now drains too (`HeldFrames::kSkipPinned`).
    The rollback locator's write descent is such a thread: it holds the
    leaf while it fetches the right sibling.
  - What stays: a drain that writes nothing falls through to the retries
    and the refusal. Examples are a pool whose unreclaimable frames are
    all pinned or of a resident class, and a queue whose every frame is
    claimed elsewhere for all 8 retries.
  - `TransactionManager::Abort` then keeps unwinding and logs
    `TXN_ABORT`, so that one write stays un-undone. The damage is Census
    B's #11 (`bugs/a-fetch-refused-after-a-page-write-leaves-the-mutation-half-done.md`,
    closed unreproduced at `d83bd502`).
  - No cell drives a rollback into a pool that drain mode cannot clean,
    and none drives the locator's pinned fetch (a rollback of a row a leaf
    division moved, at a full pool, with the right sibling not resident).

  Owned by `docs/spec/eviction.md` (§3.3) and `docs/spec/txn.md`.

- **KG-007. Writers outside a statement meet the ordinary refusal.** Verified at
  `2f08b71c` (access statistics, then a page writer, write no page since
  DA): Waystone trails, the delete-mark purge,
  Cabin and assertion builds, and DDL page creation open no window. Census
  B classified each as refusing before its first write. No cell drives one
  into a full pool. **A declaration insert does write before its refusal**
  (verified at `cbe61e87`): `CREATE ASSERTION`, `CREATE TRANSITION` and a
  Cabin expression spill their text before the row is placed; each spill is
  logged at its append since the audit's G3, so a refusal after it leaves an
  unreferenced value the mount sweep collects, not a slot redo never built.
  Owned by `docs/spec/eviction.md` (§3.3).

## The native fold (EH)

- **KG-008. A grouped fold still takes every row through the frame**: at 7,560
  groups it is 64.4 ns of server CPU a row against PostgreSQL 18.7's
  59.7 ns (1.08x), the key encoded from decoded values and probed
  (`bench/v3.5.1/results-eh-close-v3.5.1-51-g5af42e1c0.md`, verified on
  `eh-native-fold-per-row` at `8db2923d4`). A fold behind a predicate, over
  a `varchar`, with `DISTINCT`, over a join or over a step that decodes
  every column takes the frame too (`aggregate.md` §1), and `ANALYZE` of a
  bytes-eligible fold runs the frame's path.
  FM-S0 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s0-v3.5.3-258-g5bb512ce6.md`): on a host with no counters a grouped fold of 10 groups reads 3.7 times the native global fold a row; the factor carries the grouping's own encode and probe, the frame's share not separated. Standing.
- **KG-009. The group table is reallocated every grouped statement** (`table_`
  grows from empty after `Reset`); keeping it needs a fill at `Reset`, a
  measured trade not taken.
- **KG-010. A core keeps up to eight pooled aggregators' capacity**, each the size
  of the largest fold it ran; before EH it kept one. Owner:
  `docs/spec/aggregate.md`.

## Testing

- **KG-011. A scenario driver's latency is the engine's plus a Python client's,
  and three parts of the client's are still not equal to the PostgreSQL
  twin's** (EF, verified on `ef-equal-client-scenario-drivers` at
  `ed8564eb4`; `bench/README.md`, "A ratio against another engine names
  both clients").
  - **A decoded read charges KDS about 2.9 µs more client CPU a
    statement** (11.5 µs against 8.6 µs on a lookup,
    `bench/v3.5.1/results-ef-s1-drivers-v3.5.1-6-g72580aa04.md`, pass
    D2), not attributed. It is the size of the two short reads the
    matched run reads behind PostgreSQL (`cargo-lookup` at `strict`,
    0.97x; `books-by-genre` over 200 unindexed loans, 0.96x).
  - **A returned row costs the KDS client a typed render** that
    PostgreSQL's text rows do not ask of its client: 1.4 µs to 1.7 µs
    against 0.7 µs to 0.8 µs a row of 8 columns. A read of thousands of
    rows through a decoding or rendering pair reads behind for it
    (`read-symbol-history` 0.88x) where two counting clients read the
    shape 1.50x.
  - **The twins are not the same workload in three places, by their own
    design**: scenario 2's twin rejects fewer bookings from the same seed
    (340 against 402 of 3,402), so its phases run fewer operations;
    its `manifest-scan` reads an index where KDS walks; and scenario 4's
    twin has no index on `symbol` and one unpaced day.
  - `ServerConnection.send_command` still builds four frames and decodes
    the row description on every statement (16.6 µs a statement on the
    EF host). It is the path of verification and of every A/B between
    two KDS binaries, where both arms pay it; rebuilding it over `fetch`
    would move every series under `bench/` at once (EF-Q8 (c), not
    taken).

  Owner: `bench/README.md`, `tools/ckdbs_cli.py`.

- **KG-012. An indexed `books-by-genre` is slower than the unindexed one at
  10,000 loans** (found by EF-S2's review at `6e356bdfa`, not
  attributed): 164.6 µs indexed against 148.5 µs unindexed on KDS, and
  0.88x of PostgreSQL's indexed rate, in
  `bench/v3.5.1/results-ef-s2-matched-v3.5.1-6-g72580aa04.md`. The
  shape returns about a sixteenth of `books`; whether the index should
  have been declined for it is the access ladder's question. To check:
  `ANALYZE` of the statement in both modes, and the planner's priced
  arms. PLAN-AE-001-S1 (`6fbb56436`) does not settle it: `books` held 2,000
  rows, and S1 read 10,000 and more, where the share at which a walk
  overtakes the index rises as the rows fall, to 6.0-6.3 % at 10,000.
  Since PLAN-AE-002-S4 `ADVISE PLAN` prices both arms of such a statement from
  the column's statistic (`plan-stats.md` §12); by its prices it would propose
  nothing here, the index at 1.13 times the walk where it asks 1.25, and the
  ladder still takes the index. Read again at PLAN-AG-001's close: the statement wants
  every row and its condition is the index's own prefix, so neither a step that stops
  (`index.md` IX8d) nor an entry's test (IX7a) reaches it, and it was not run again. A
  plan may now bound it with `CAP n` (IX8e).
  Owner: `docs/spec/index.md`, `docs/spec/plan-stats.md`.


- **KG-013. DH's close measured five cells and one recovery round; the controls
  were not measured.** On `dh-page-image-volume`, 2026-11-20
  (`bench/v3.4.15/results-dh-close-v3.4.15-5-g22818e44.md`): the operator
  stopped the measurement part-way, after a host shared with other
  sessions' builds had let 30 clean runs through in about three and a half
  hours. Not measured, A against B: `select-pk` at one and eight cores,
  `insert` at four cores, scenario 2, the four-core pressure cell (where
  DH-S0 read the image's build faster than the no-image one and left it
  unexplained), `strict`; the 10K-row update control has one round and no
  floor, and the recovery cell one round. "No cell slower for DH" is
  known for the five cells in the file and for no other. **The tree
  that merged DH with `origin/main` at `18f2e339` (CV, the audit's
  dead-code removals) was not suite-run before it was pushed**; DH's own
  tree ran 0 failed of 4,883 before that merge. A later tree holding that
  merge, `ca49f418`, ran 0 failed of 4,965 (landed at `d436b7b1`). **Owner: none.**
- **KG-474. The multi-core crash harness (EC) covers a mounted multi-core
  instance at the boundaries a schedule can choose, and nothing finer.** On
  `wf-ec` at `183c85129` (EC-S2), 2026-11-30. `ckdbs-sim-mc` (`sim/README.md`)
  turns N cores of one instance on one thread, cuts the devices at a
  seed-chosen step and mounts them at any core count;
  `SimMcTest.ACrashBetweenEveryPairOfCheckpointRunsWithATransactionOpenOnEveryCore`
  is the cell DH could not build. What it does not reach, each by
  construction (`workorder-ec-multi-core-crash-harness.md` §7):
  - **No lost wake**: its reactors never block, so a kick ends nothing; a
    lock release that kicks no core and a WAL writer that kicks no
    committer each survived 150 of 150 seeds. The wall-clock wake cells
    below (a release kick, a `strict` park, a group-commit kick) are
    therefore not re-expressed on it and stay timed by a wall clock. A core
    given no turn until its kick lands would make them expressible; not
    built.
  - **No interleaving inside one turn** (two threads at one latch), so
    `scripts/bs/mutants.sh`'s `holds-ignored` survives it too (300 of 300):
    an `INSERT`'s admission and reservation have no suspension between
    them.
  - **Core 0's tick is not driven**: reclaim and its mount-time collection,
    slot release, the unasked purge, plan capture, the transaction-id lead.
  - **Its cuts are three**: both devices at their last sync; the log's
    unsynced run cut at a byte; that with a subset of unsynced page writes
    kept. No torn page, no scattered log cut, no second pending image a
    page (EC-Q5, not built).
  - **Its workload is narrow**: list appends, reads and locked
    read-modify-writes over one relation and inserts under one `SUM`
    assertion over another; no DDL beside a writer, no foreign key, no
    index, no heap.
  - **Run in Debug only so far**: `scripts/bs/mutants.sh` and
    `scripts/bs/nightly.sh` carry its corpora and were not run with them;
    the mutants it kills were applied by hand to the Debug tree.
  **Owner: none.**
- **KG-015. Restore and PITR over a log of packed images are covered only
  implicitly.** Same commit. The simulator's backup cell
  (`SimLoop.ABackupTakenAcrossTheRunRestoresToItsStopOnEveryCommittedSeed`)
  and `PointInTimeTest.ARestoreToAnLsnPastTheStopEndsJustBeforeIt` run
  with the write fetch's image on, so their logs can hold
  `PACKED_PAGE_IMAGE` records; neither asserts that one lies in the
  window it restores over. **Owner: none.**
- **KG-016. The sim's constraint stream cannot kill a mutant that ignores held
  assertion contributions.** On `bs-test-hardening` at `76a2c08c`,
  `scripts/bs/mutants.sh`'s `holds-ignored` (every held contribution
  skipped in `assertion_check.cpp`'s admission) survived 9 of 9
  `ckdbs-sim` runs. The sim writes `p0`, `c0` and `a0` from one session
  in autocommit (BS-A12), so two admissions are never in flight at once.
  Two cells kill it, 3 of 3 rounds:
  `AssertionRaceTest.AHoldCountsInEveryAdmissionAndInNoSnapshotAndIsRoomAgainOnceGivenBack`,
  which holds on one thread, and
  `AssertionRaceTest.TwoCoresAdmittingIntoOneGroupAdmitExactlyOneAndRefuseTheOtherAtAdmission`,
  on two cores. The other three mutants, which admit every row, loosen
  the bound by one, and never refuse a parent `DELETE`, die in both the
  sim and the cells. **Owner: none.**

- **KG-017. A split page created after the split's first write is guarded by one
  unit cell, not the sim.** Found 2026-10-16 on
  `worktree-fix-h9-chain-ascent` off `8cacbb3d`, closing H9. Two shapes
  create a page after writing one: a full parent's divide or right-split,
  and a root grown over a leaf `SplitLeafAndInsert` divided (the old leaf
  is rebuilt before the root is created). Both are safe because the split
  claims every page, device room included, before it writes. A mutant that
  grows the device at a page's creation instead of at its claim passed all
  1,200 runs of `--faults grow` (200 seeds x uniform/zipfian x
  clean/sync-crash/crash, 1,500 ops x 2 iterations): at those sizes no
  parent fills, and a first split of a rising key stream is an append,
  which writes nothing before its root. The mutant is killed by
  `BtreeTest.ADivideWhoseSecondPageTheDeviceRefusesWritesNothing` alone.
  Whether the sim ever grows a root over a divided leaf has not been
  counted. **Owner: none.**

- **KG-018. `DropTableReclaimServingTest.ATwoCoreMountReclaimsOnceEveryCoreHasCheckpointedWhileServing`
  failed once under host load.** On `worktree-bm-scan-kernel-open` at
  `6b771ec1`'s tree, one full Debug `-j8` suite failed its
  `IsAllocated(id)` expectation (`tests/drop_table_reclaim_test.cpp:684`)
  at a host loadavg of 30 from other sessions; the stage (BM-S4, the scan
  kernel's strings) touches no reclaim path. It then passed 6 of 6 alone
  and 12 of 12 under `ctest --repeat`. **Owner: none**, no cause observed.
  It failed once more on `worktree-bx-unique-index` at BX-S1 (`a994ecc3`'s
  parent tree), 10 of 10 alone.

- **KG-019. `ContentionCountersTest.APageLatchWaitCountsItsSpinTurns` failed once
  under `-j8` load** on `worktree-bx-unique-index` at BX-S3 (on top of
  `e542bb7d`), a stage that changed tests only; 10 of 10 alone. **Owner:
  none**, no cause observed.

- **KG-020. `SetExprTwoCoreRigTest.TwoCoresIncrementingOneRowLoseNoIncrement`
  timed out once under `-j8`** (its `KickUntil(..., 60000ms)`,
  `tests/set_expr_two_core_rig_test.cpp:90`) in a full Debug suite on
  `worktree-fix-ddl-build-fault-net` at `c8a1e45c`, with another session's
  suite on the host (loadavg ~14 on 8 CPUs). 5 of 5 alone (about 2 s);
  under 16 concurrent copies, 32 of 32 at `c8a1e45c` (12-21 s) and 32 of 32
  at the base `4f175ba9` (20-26 s). The change under test is not on the
  cell's path: two `UPDATE`s' relation `IX` are compatible, and a row wait
  goes through `AwaitWriteBlock`, which it did not touch. The wait prints
  no per-writer progress, so slow cannot be told from stopped. **Owner:
  none**. (The form that ran out of retries in under a second was EN-S2's,
  closed.)

- **KG-021. `IdAllocationAcrossCores.TwoCoresWritingOneRelationIssueOneSequence`
  times out under `-j8`.** It failed its `KickUntil(..., 20000ms)`
  (`tests/id_allocation_across_cores_test.cpp`) in full Debug suites on
  `worktree-ap-s2-trail-on-fetch-id` at `7fc2c57` and
  `worktree-ap-s3-rule-0-prime` at `0fcdfcc`, then passed 10/10 alone.
  Reproduced 2026-10-09 (BA-S3, `worktree-ba-open-marks` at `2f8f7c42`):
  2 of 4 plain `-j8` suites; under `-j8` plus eight concurrent copies, 9 of
  80 runs failed there and 10 of 72 at the base `d43845a0`, so BA-S2 did not
  change the rate. The wait prints no per-writer progress, so a slow host
  cannot be told from a stopped writer. The sibling
  `ContentionCountersTest.TwoCoresInsertingIntoOneRelationContendWhatAnInsertTakes`
  prints it: 14 of 32 runs under the same load expired with both writers
  part-way (52-400 of 400 rows after 20 s, core 0 committing `strict`
  against a real log file) - slow, not a lost wake, which for this cell is
  a reading by analogy. The sibling now commits `relaxed` and `group` only,
  with fewer rows and a longer bound. **Owner: none**; the bound is not
  widened.

- **KG-456. A streamed walk emitted no row inside 5 s, once, under `-j4`, and did
  not reproduce.** Seen once, on `fa-what-still-stops-a-core` with FA-S4's
  step B uncommitted over `0379c7d81`, in
  `StreamingReplyTest.AWalkParkedOnAClientThatDoesNotReadIsCancelledAtTheCeiling`
  (`tests/ce_streaming_reply_test.cpp:319`): after the `SELECT` was sent,
  `Within(5000ms, emitted > 0)` was false. The cell passed in the session's
  four earlier full runs, 8 of 8 alone and 15 of 15 under `--repeat
  until-fail:15 -j4` of its file at the same tree. It runs on the two-core
  rig, whose sequences are handed no lead (`tests/two_core_rig.hpp`), so the
  step's new branch is not on its path `[source-read]`. The cause is not
  established: the host's swap was full (7 of 7 GiB by `free`) through the
  run, and a reactor's 20 ms idle block cannot account for 5 s. Bound not
  widened; keep the next failure's output. Owner: none.

- **KG-457. The simulator and the two-core rig carve a block at a time: neither
  reaches the durable lead** (FA-S4, `[source-read]` on
  `fa-what-still-stops-a-core`). `sim/instance.hpp`'s instance and
  `tests/two_core_rig.hpp` build their `TrxIdSequence`s with no lead, so the
  seeded crash corpus, the torn-write cells and every rig cell exercise
  `Carve` and never `TakeWindow` or `MaintainLead`. The lead's crash order
  is pinned at the sequence (`TrxIdLeadTest`, a write told from a sync) and
  the wiring by one `ExpeditorTest` cell; no cell crashes a served instance
  with a raise in flight. Making the lead the sequence's only mode would put
  both on it and cut the block carve and its early carve. Owner: none.

- **KG-022. An expeditor's `Start()` failed once under `-j8` and did not reproduce.**
  Seen once, on `ay-s2-containment-wake` at `33b9433`, in
  `ExpeditorTest.AtOneCoreTheDispatcherHoldsTheInstancesLockTable`; green
  since. The suspected cause is unconfirmed: `TwoFreeLoopbackPorts()` probes
  and releases before the instance binds, and at one core no listener uses
  `SO_REUSEPORT`, so a clash fails `Start()`. Since AZ-S4 the file's
  `Start()` assertions print the status through `Started`, this cell's
  included (`tests/expeditor_test.cpp:533`); one in another cell,
  `TheTickRetiresADropsMarksWithNoFurtherDdl` (`:403`), is a bare `.ok()`. Re-verified at
  `7dd9b789` by reading. **Seen a second time, with the cause printed**,
  on `wf-wal-ab-002` over `219f9c6b4` (WAL-AB-002-S2's tree, 2026-12-03,
  `-j4`, another session's work on the host): `ExpeditorTest.OnConflictDoUpdateRefusesARowItsViewCannotSee`
  (`tests/expeditor_test.cpp:2141`), `Start() failed: code 7: bind()
  failed: Address already in use` - the probe-and-release window above,
  now read rather than suspected; the full suite re-run on the same tree
  passed it. Owner: none.

- **KG-023. AX-S2b's release-kick cell failed once under `-j8` and did not
  reproduce.** Seen once, on `worktree-ay-s0-order` at `14cfdfa`, in
  `RowWaitWakeRigTest.AWriterParkedOnAnotherCoresRowProceedsAtTheReleaseKick`
  (`tests/row_wait_wake_rig_test.cpp`), message not captured. Its bounds are
  wall-clock (`Within(2000ms)`, `Within(1000ms)`), which a loaded host can
  exceed. Since AZ-S4 its timed waits print what is safe to read across
  threads; that cannot separate a busy reactor from a statement that never
  parked. Bounds not widened; keep the next failure with
  `--output-on-failure`. Re-verified at `7dd9b789` by reading. Owner: none.

- **KG-024. A `strict` park cell failed once under `-j8` and did not reproduce.**
  Seen once, on `worktree-fk-walk-ceiling-wait` at `448c35c1`, in
  `StrictParkRigTest.AnExplicitStrictCommitParksAndPublishesAtItsSync`
  (`tests/strict_park_rig_test.cpp:200`): after the gate's release the
  `COMMIT` did not answer inside `Within(2000ms)`. Thirty repeats of the
  file alone passed at the same commit, and the same `-j8` run passed at
  `941d05e8`. The suspected cause is unconfirmed: nothing kicks core 1
  after the release but the WAL writer's own kick, which is best-effort,
  and a skipped one costs the rig's 5 s idle block. The commit it was seen
  at changes no commit or park path. Bounds not widened. Owner: none.
  **Seen a second time**, on `dc-select-for-update` at `f6a12f5d`'s tree,
  at the same line, in a `-j8` run beside another session's build (load
  average 13): eight repeats of the cell alone passed, and the same `-j8`
  run passed whole when repeated. That tree changes no commit or park path
  either.

- **KG-025. A rollback's schema-word move has no cell that kills its removal since
  AX-S2.** Removing `MoveSchemaWordIfCatalogWriter` from
  `TransactionManager::Abort` leaves
  `DdlFenceRigTest.ADropIndexRolledBackOnCoreZeroKeepsTheRowAPeerWroteWhileItWasOpen`
  and the full Debug suite green (verified at `b54a769`, AX-S3), because a
  peer resolves the index while the drop is open. The move is nearly inert
  (`EndDdlScopeById` moves the word again through `InvalidateAfterCompensation`);
  by reading, the one shape it orders is a rolled-back `CREATE INDEX` whose
  index a peer's memo holds (`ddl-transactional.md` §5b). Re-read at
  `7dd9b789`: the call is still in `Abort`. Owner: `txn.md` §4.1 and
  `ddl-transactional.md` §5e.

- **KG-026. The assertion scan's floor is a fixed defect with no regression test
  under it.** The defect (AL-7c) started the assertion resume at the anchor
  fold's `checkpoint_lsn`, which can sit past a core's own `ASSERT_SNAPSHOT`
  (`assertion.md` §6.1). Both callers now pass the fold's `redo_start_lsn`
  (`Expeditor::Open`, `CoreRuntime::Open`); reverting that leaves
  `tests/expeditor_test.cpp` green. No instance cell reaches it, because
  each core's `ShutdownCheckpoint` syncs the store first, so removing that
  sync would make the defect reachable silently. The cheap harness is a unit
  cell over the anchor fold and the floor choice with records
  `{redo=1000, ckpt=1000}` and `{redo=100, ckpt=5000}` expecting floor `100`
  (the fold never decreases, so record order matters). Re-verified at
  `7dd9b789` by reading. Owner: `docs/spec/wal.md` §16.

- **KG-027. `wal_ring_full_refusals` is proved zero where it must be and unproved
  where it fires.** A nonzero value needs an append to lose the drained ring
  space to another core `kRingDrainAttempts` (4) times running
  (`src/wal/manager.cpp`), which one thread cannot stage. The only statement
  of the gap is the comment in `tests/wal_manager_test.cpp`; it says
  `client-manual.md` repeats it, which `7dd9b789` does not (no ring-counter
  row there). Owner: `docs/spec/wal.md` §16.

- **KG-028. A stale headerless bit an older build left is not repaired.** Verified
  at `f9014108` by reading: a region whose first flush lost its free-map
  write, re-created at the next mount by a build before the audit's G18,
  wrote its new free map beside the old headerless map, so both landed and
  the region now loads; an id the cursor reissued there as a headered page
  stays marked headerless - written unstamped, read unverified, past both
  WAL gates. Since G18 the state is never made, but nothing detects one
  already made: that would take reading each such page. Owner:
  `docs/spec/page.md` §5.

- **KG-029. A split-sized record can still lose its drains, and fail-stop the log.**
  Verified at `f9014108` by reading: the largest `BTREE_SPLIT`, a
  `CHECKPOINT_BEGIN` and, since the audit's G17, every assertion snapshot
  chunk are cut to `kLargestSplitRecord` (about 272 KiB), which leaves the
  ring room beside other cores' records - but if other cores refill more
  than `ring_capacity` less that size during each of the
  `kRingDrainAttempts` (4) drains, the append is refused and the log
  fail-stops (`wal.md` §6-5). At the default 1 MiB ring that needs about
  752 KiB of other cores' records per drain; at the 512 KiB floor, 240 KiB.
  `ASnapshotRunBesideAnotherCoresAppendsDoesNotStopTheLog` shows the common
  case only. Owner: `docs/spec/wal.md` §6.

- **KG-030. Two drivers' text still describes the old heap.** Verified at
  `18e7b511` by grep: the drivers that declared `(id int64, ...) HEAP` and meant `id`
  as the tuple key (`aggregate_benchmark.py`, `kwp_load_benchmark.py`,
  `bulk_insert_benchmark.py`, `scenario1_backtest.py`) declare `BTREE` since
  BZ, the storage BZ's heap has with the key still declared. The prose of
  `cabin_scope_ab_benchmark.py` (its `HEAP` relations were created with no
  storage word, so BTREE, since SUS-1) and of `scenario1_backtest.py`'s
  summary line still calls a relation a heap with no index; no measurement
  reads that text. Owner: `instructions/v3.4.0/workorder-bz-heap-hidden-key.md`.

- **KG-509. The bench host's one device slows after a burst of writes, a
  cell can leave it slow for the next, and no harness but GE's probes it.**
  On `wf-ge` at `3ddad5856`, 2026-12-02
  (`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`,
  "A finding about the bench"): a lone syncer (`syncbench`, 4 KiB appends,
  6 s) read 10,119 to 58,979 syncs between cells of one pass; after
  2.5 GiB written before a cell, one binary's two spans went from 5,007 to
  23,909 µs a commit and its rate from 4,215 to 1,260 tps (that pass is
  void as an A/B); the device recovers most of the way in about 80 s of
  idle. GE-S2's cells ran back to back with no reading of the device
  between them, so a cell's place in its pass is in its figure; whether
  KG-481's stalled write cells are the same thing is not shown. GE-S3's
  launchers and the grid's of GE's close measurement probe before each cell
  and wait where the probe reads under 33,000 syncs (the close's two added
  launchers probe and do not wait)
  (`bench/v3.6.2/archive/ge/s3/launchers/s3_probe.sh`); the threshold is
  this device's, set by eye from one evening's probes, and
  `bench/README.md` carries no rule for it. **The probe counts a lone
  syncer's syncs and does not see slow log writes**: at `a20f3c1cc`, in
  GE's second close A/B
  (`bench/v3.6.2/results-ge-close-layout-overhead-v3.6.2-22-ga20f3c1cc.md`),
  it read 33,780 to 45,408 before 12 cells whose log writes took 4 to
  24 µs on the mean (1 µs in the other 4; 1 µs, 3 in one cell, in the
  first A/B 1.5 hours earlier), and
  those cells' server CPU an operation was 386 to 691 µs against 342 to
  365 µs (KG-511). That A/B's first cell began 58 s after the full suite's
  end, and its four clean cells were its last four; whether the suite's
  writes are the cause is not shown, and the host had 6.9 of 8.0 GiB of
  swap in use. A measurement hazard, not an engine defect.
- **KG-473. `kwp_load_server_test.cpp`'s cells listen on fixed ports, and one
  failed when its port was taken.** On `wf-fd` at `b4a5e983c`, 2026-11-30,
  the hook's suite at `-j4` on the shared host failed
  `KwpLoadServerTest.ALoadSessionOutlivesTheLifetimeCeilingThatEndsATextTransaction`
  at `TcpServer::Listen(25725)` (`text.ok()` false in 0 ms,
  `tests/kwp_load_server_test.cpp:887`), and the cell passed 3 runs of 3
  alone. The file binds 22 `constexpr` ports; a port another process holds
  refuses the listen. Which process held it is unverified (a socket census
  at the failure would show it). Owner: `tests/kwp_load_server_test.cpp`.

## WAL

- **KG-031. A log this build wrote is not one a pre-DH build of the same
  superblock can always replay.** Since DH-S1b (on `dh-page-image-volume`
  over `8fc41252`) the write fetch's image is record kind 35,
  `PACKED_PAGE_IMAGE`, wherever the page packs to under a page (`wal.md`
  §10). No superblock or segment version moved (DH-Q11 (a)): a build that
  predates DH mounts a cleanly shut volume as before (read, not tested: it
  holds when the shutdown checkpoint completed), and refuses a crashed one,
  one whose shutdown checkpoint failed, a backup or a PITR whose replay
  range holds a packed image, at redo, as `no applier for record type
  UNKNOWN` - the older build has no name for kind 35 - after its own redo has applied the records
  before it, which a later mount on this build applies again. Nothing at
  the door says which build a volume needs; the refusal is the statement.
  **The same holds one step later for the image's format 2** (goal run
  G1798165042035, `wal.md` §10): a build with DH that reads format 1 only
  refuses it at redo, as `format 2 is not one this build reads`.
  **Not executed**: an older binary against a newer log - the claim rests on
  reading redo's refusal of a page record it has no applier for, at
  `f4138860` (`src/wal/redo.cpp`), and on
  `RedoTest.APageRecordWithNoApplierEndsRecoveryByName`, which drives that
  branch with a reserved kind, not with kind 35 on an older build. Owner:
  `docs/spec/wal.md` §10.
- **KG-032. Only the write fetch's image and a split's pages are packed;
  the other whole-page images are logged verbatim.** Re-read at FY's close on
  `wf-fy` at `933b34aa0` (`instructions/v3.6.0/workorder-fy-packed-split.md`,
  `bench/v3.5.3/results-fy-close-v3.5.3-289-g933b34aa0.md`). A split is one
  `PACKED_BTREE_SPLIT` (kind 37) carrying each page as DH's pack where it
  packs: about 24,660 bytes a split fall to 4,200-10,200 and the whole log a
  row by 22 % to 41 % (medians: an online index build 0.669, an ascending
  insert 0.676-0.766, scenario 5 0.730-0.745), a change in the commit wait
  not resolved by the close's run-to-run spread. `storage::LogFullPageImage` still logs verbatim - the
  index build's root, a catalog chain's link edit, the assertion build,
  `PURGE INDEX`'s rewritten leaf and a var-heap link edit (FD-Q2 (a); FD-S1
  measured one such image in a 100,000-row build). A page that does not pack
  - random or compressed bytes in wide columns - is carried verbatim in
  either record. Owner: `docs/spec/wal.md` §10.
- **KG-518. Scenario 5's split bytes are median divisions of mid-chain
  leaves, not append splits.** Measured at BTREE-AA-001-S0 at `7005d128a`
  with a spike not landed, on `wf-btree-aa-001`; the line cites re-read at
  `95109b395` (`instructions/v3.6.0/btree-aa-001-s0-census.md` §3,
  `bench/v3.6.9/results-btree-aa-001-s0-v3.6.9-14-g7005d128a.md`;
  `DEV-ASIS`, `group`, one core and four). Leaf divisions carry 87.9 to
  89.5 % of the split bytes, append splits 1.8 to 2.6 %, compactions 2.6 to
  2.7 %, secondary-index splits 3.4 to 3.8 %. A leaf with a right sibling
  divides at the median (`docs/spec/heap-and-tuple.md` §4.1), and both
  halves pack to about 1,600 B, so each such division leaves two half-full
  leaves. `[assumed]`, unverified: scenario 5's per-district keys put a
  district's newest key below the next district's lowest key in one leaf,
  so the new key sorts inside the leaf, the median cut keeps the next
  district's keys in the right half, and that district's later fills divide
  again instead of appending. Falsifier: a count of divisions whose leaf
  holds keys of two districts (key div 10^9 for `s5_order_lines`, div 10^7
  for `s5_orders` and `s5_new_orders`) reading under half the divisions.
  The median cut is inferred from the halves' sizes; no counter records a
  cut or where the incoming key landed (cf. KG-238). Changing where a leaf
  divides was
  outside BTREE-AA-001 (its §7), so nothing was built; logging an append
  split as its changes (the order's B1) would save 0.36 to 0.55 % of the
  log, under its 5 % bar. Cost only: log volume and leaf fill, not a wrong
  answer. Owner: `docs/spec/heap-and-tuple.md` §5; a new order would own
  the cut.
- **KG-519. A leaf split's record images the parent whole** (packed, KG-032). Measured at
  BTREE-AA-001-S0 at `7005d128a`, as KG-518 (census §3): in scenario 5's
  divisions the parent packs to 4,025 to 4,202 B of a 7,300 to 7,500 B
  record, the largest page in it, for a change of one separator entry
  (`PromoteSeparator` records the absorbing parent,
  `src/storage/btree/btree.cpp:651-653`, reached from a division at
  `:1024` and an append at `:1277`; `LogBtreeSplit` images every recorded
  page, `include/kds/storage/log_page_image.hpp:77-121`). Logging a division as
  an operation (FY's P3; BTREE-AA-001's B2, its Q4 (a) proposing paper
  only, unmarked) would log the parent as one separator; its obligation is
  the division's code frozen as a format and a torn leaf with no image to
  heal from (`instructions/v3.6.0/workorder-fy-packed-split.md`). Not priced:
  S0's spike counted no B2 record. Cost only. Owner: `docs/spec/wal.md`
  §10; a new order would own it.
- **KG-503. A log this build wrote is not one a pre-GA build can replay
  once it holds a row write.** Verified at `7e8e60776` on `wf-ga`
  (`instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md`,
  GA-R4). Since GA-S2 every row record and undo append is logged under kinds
  38 to 41 (`PACKED_HEAP_INSERT`, `PACKED_HEAP_OVERWRITE`,
  `PACKED_BTREE_INSERT`, `PACKED_UNDO_WRITE`) wherever the packed record is
  shorter, which was every one of 32.8 million in the close's scenario 5
  runs (`bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md`). No
  superblock or segment version moved (GA-Q3 (a)). A build that predates
  GA-S2 mounts a cleanly shut volume as before (read, not tested: it holds
  when the shutdown checkpoint completed, so the replay range holds no row
  write) and refuses, at redo, a crashed volume, one whose shutdown
  checkpoint failed, and a backup or a point-in-time range that holds a row
  write - where kinds 35 and 37 (KG-031) needed a write fetch's image or a
  split in the range, this needs one `INSERT` or `UPDATE`. The refusal is
  `no applier for record type UNKNOWN` (a GA-S1 build names the kind), after
  that build's redo has applied the records before it, which a later mount
  on this build applies again. Nothing at the door says which build a volume
  needs. **Not executed**: an older binary against a newer log - the claim
  rests on reading redo's refusal of a page record it has no applier for
  (`src/wal/redo.cpp`) and on
  `RedoTest.APageRecordWithNoApplierEndsRecoveryByName`, which drives that
  branch with a reserved kind on this build. Owner: `docs/spec/wal.md` §5.2.
- **KG-504. What a row write still logs beyond the bytes it changed: the
  parts GA left.** Verified at `7e8e60776` on `wf-ga`; the parts are §1's
  and the candidates §2's of
  `instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md`. GA
  built V1, the record's payload packed whole: it takes the zero bytes (the
  tagged cell's padding and the high bytes of integers and ids, parts B and
  C) out of every row record and undo append, 26 to 28 % of scenario 5's
  log a commit at the median (24 to 29 % pass by pass). After it the row's own records are still 53 to 56 % of that
  log (3,140 to 3,182 B a commit over 38.9 records, 80.8 to 81.6 B a
  record, 32 of them the header). Left, none built:
  - **the envelopes** (part A): a 32-byte header and 20 fixed bytes a row
    record, 28 more an undo append, at about 39 records a commit - 24.7 to
    25.3 % of the log before GA (S0), the largest part, and what no
    candidate of the order takes;
  - **an update's carried cells in its redo record** (V2, part D): the
    `HEAP_OVERWRITE` still carries every cell the statement did not assign.
    S0 read the carried cells' nonzero bytes at 7.1 to 7.4 % of the log
    after V1, half in the redo record, and V2 packed at 3.3 to 3.4 points of
    the whole log - under GA-Q3's tenth, so not opened. V2 makes redo depend
    on the page's prior bytes for an update;
  - **the before-image as the cells that changed** (V3): it changes what an
    undo record is and puts a delta on every version walk's path
    (`txn.md` §3.3). On paper only;
  - **the undo append not logged, rebuilt by redo** (V4, part E): the
    before-image's record was 17.3 to 17.7 % of the log before GA and is
    larger than the redo it mirrors. Redo would write the undo page from the
    page's prior tuple with the allocator's offsets reproduced. On paper
    only;
  - **the spill's pair as one record** (V5, part F): `VARHEAP_APPEND` and
    the undo record that releases it, 6.0 to 6.2 % of the log before GA; the
    var-heap's own record is not packed.
  `INDEX_INSERT` is not GA's (the order's §6). Figures:
  `bench/v3.5.3/results-ga-s0-v3.5.3-298-gd5eb5e2e4.md` (the parts) and
  `bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md` (after GA). Owner:
  `docs/spec/wal.md` §5.2.
- **KG-505. The row pack is paid on the statement's path, under the page's
  hold, and the commit wait it was aimed at is not resolved in half the
  cells.** Verified at `7e8e60776` on `wf-ga`
  (`bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md`).
  `WalManager::AppendRow` packs on the caller's stack before the stream
  latch but under the holds the caller logs under: the leaf's exclusive hold
  at an insert and at an update, the undo page's at an undo append. S0 timed
  it at 28 to 208 ns a record. In the close's A/B the server's CPU a commit
  of scenario 5 is 0.9 to 1.9 % higher at one core `strict` in every pass
  of five and unchanged at four cores (medians 1.000 and 1.004); no cell's
  throughput fell at its median, and one pass of twenty (four cores
  `strict`, pass 5: 0.811, its commit wait 1.32 times its pair's, its CPU a
  commit 1.03) fell outside its cell's other passes. That cell run again,
  six paired passes on a host another project's benchmark was loading, gave
  0.946 to 1.575 (median 1.163): over its 11 pairs 9 are at or above 1, and
  what took the one pass's time in the commit's sync was not found. **The commit
  wait**: `commit.wal_flush`'s mean is lower in every pass at one core
  `strict` (0.936 to 0.992) and at four cores `group` (0.681 to 0.960), and
  has a pass on each side of 1 at one core `group` and at four cores
  `strict`; its quantiles are in the same log2 bucket in both arms. A log
  24 to 29 % smaller is therefore shown; a shorter commit wait is shown as
  a median only. The counted one-core cells `W256` and `SP` of that file ran
  in two modes in both arms (KG-039's sync placement) and decide nothing. Owner:
  `docs/spec/wal.md` §5.2, §6.
- **KG-506. The next segment's body is built beside the commit's syncs,
  and a commit's sync of 262 ms and over goes with nearly every one.** On
  `wf-ge` at `3ddad5856`, 2026-12-02
  (`bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`,
  `bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`;
  scenario 5, `group`, 32 terminals). The log's preparer zeroes a 64 MiB
  body and `fsync`s it once a segment, on the log's device
  (`src/wal/file_log_device.cpp`, `BuildBody`). At 4 and 8 cores 9 or 10
  log syncs a cell last 262 ms and over against 9 to 12 rolls, none with
  the log on tmpfs; that class is 20 to 30 % of `w3_sync_wait` +
  `w4_sync` a commit by an estimate from buckets (14 to 38 % by the
  buckets' edges) and 33 to 55 % of `w4_sync`, and the longest
  transaction is 0.4 to 1.6 s over the two files' runs. **A measurement arm that wrote no body**
  (each taken by a hard link from a pool made outside the cell; branch
  `ge-s3-arm-no-body-in-window`, never merged) took 80.7 % off the two
  spans at 4 cores (7,606 to 1,472 µs) and 56.8 % at 8 (8,368 to
  3,617 µs), two runs an arm, against A/A spreads of 74.6 % and 42.7 %,
  with no sync of 262 ms and over left; the rate rose 56 % at 8 cores,
  7.5 % at 4 (inside the spread) and **fell 26.0 % at one core**
  (KG-499). More went than the body's own class: the 8.2 to 16.4 ms class
  (KG-507) cost the commits 593 to 2,540 µs against 3,345 to 3,993 µs with
  as many syncs of that length. **The arm is no form of a fix**: it was
  not run through the suite or the simulator, it differs from the base in
  five ways beside the body's write (that file's Stamp), and one of its starts was refused on
  a pooled body that still held an earlier log ("lsn 67108776 is at or
  past the append point 22328"; the mechanism was not traced). **Nothing
  is built.** GE's bar (the two spans down a third at 4 and 8 cores with
  no one-core, `strict` or `relaxed` cell moved) is not shown cleared:
  `strict` and `relaxed` were not run. The form that would take the arm's
  fall, a retired segment's file taken as the next body, is
  `[quiet-wrong]` at recovery's reading of the log's tail - a stale
  record at the position its LSN names - and owes a proof before any
  build. No order owns it; GE's order, §5a ("Recorded at GE-S3"),
  recommends one: the recycled segment, its proof at recovery, a restore
  and a point-in-time recovery, the one-core row with FA-S4's policy in
  scope, `strict` and `relaxed`, and the rate, the CPU an operation and
  the lock wait beside the spans. Cost only. Owner: `docs/spec/wal.md`
  §4.1.

  **Restated by GF** on `wf-gf` at `65bc610ee`, 2026-12-03
  (`instructions/v3.6.0/workorder-gf-segment-body-off-the-commits-sync.md`,
  closed narrow; `instructions/v3.6.0/gf-s0-census.md`, the code read at
  `ca4e8125a`; `instructions/v3.6.0/gf-s2-proof.md`, read at `a87902f51`;
  `bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`,
  the base binary of `8a5b2fb88` and a spike binary of `36c60e45c`, never
  merged; no build input differs between `8a5b2fb88`, `a87902f51` and
  `65bc610ee`):
  **GF took this entry up and built nothing. The body is built as it was,
  and no form that takes its cost is shown safe or shown to pay.**
  - **The arm's refusal is traced** (the census's §6): a pooled file that
    had been another instance's segment 0 was segment 0 of a fresh
    instance, and recovery's analysis and redo took up 12,128 stale
    records and replayed 12,087 (run) before the WAL gate refused a
    page's LSN at the store sync (that place read from the code and the
    order of the log's lines, not stepped through). The arm's pool
    crossed instances; KG-512 is the same take-up with no pool.
  - **A paced build** (an `fdatasync` after each 1 MiB of the body) took
    3.9 % and 5.3 % off the two spans at 4 and 8 cores against A's mean,
    inside the A/A spread, one run an arm; the syncs of 262 ms and over
    went from 6 to 10 a window to 0 to 2 and the wait stayed. Not built.
    Its `sync_file_range` form was not run.
  - **The recycled form is not proved** (the proof's §3, §4, §9; argued
    from the source under three assumptions about the device and the
    file system, nothing run, no cell written). Under a pool protocol of
    eight rules seven of its nine lemmas hold on paper - one of them with
    a writer's rule more (the seal writes its short tail as zeros), two
    with a constraint on what may link or copy a file of the log's
    directory that no test closes - and an eighth holds only given the
    ninth. The ninth, "no old record is read as the stream's", holds for
    a record an earlier segment wrote as a record and **does not hold
    for bytes inside a logged payload**: the reader accepts a record on
    its length, an
    unkeyed CRC32C and `lsn == position` (`src/wal/record.cpp`,
    `RecordReader::Next`), a page that does not pack, a spilled value and
    an index entry are logged as their bytes stand, and on a recycled
    body such bytes can lie at the stream's end at a mount.
    `[quiet-wrong]` in that unbuilt form: rows no declared invariant
    admitted, with no refusal. The reader's half is read from the source;
    **that a client can place the bytes through SQL is assumed**, and
    whether a `varchar` value can carry a zero byte was not read.
  - **No guard for it was spiked or measured** (the proof's §3.4): a seed
    in the CRC is a format event; zeros made durable ahead of the stream
    are assumed to cost as the paced build does; a test of every appended
    byte lets a client force rolls; a body of unwritten extents
    (`FALLOC_FL_ZERO_RANGE`) leaves no residue and puts the extents'
    conversion inside the commit's sync, a cost never measured.
  - **The arm measured again did not repeat GE-S3's rate at 8 cores**
    (GF-S1, one run a group): its two spans were 64 to 79 % under each
    group's lowest A run and its rate inside the A/A spread at 4 and 8
    cores - 2,418 tps at 8 against A's 2,167 and 2,392, where GE-S3 read
    4,430 and 4,591 - with the longest transaction at 169 to 578 ms
    against 440 to 2,691 ms. What went with the rate is KG-511's; the
    one-core fall is KG-499's. `strict` read inside a band that shows
    only a move past 60 %; `relaxed` was not run.

  **That GF ended at the proof is CLA's proposal, adopted under auto gate
  (GF-Q7 (b)), and not the operator's decision; the recycled form is not
  ruled on.** No open order owns this entry. GF's order (§5a, "Recorded
  at GF-S2") recommends one, in this sequence: whether bytes a client
  chose are in the threat model, and the guard that follows; what makes
  the arm wait flushes out (KG-511); the one-core cause (KG-499); only
  then cells and a build. Cost only as the tree stands.

  **Restated at WAL-AB-002's close** (method `DEV-GATED`, the host's
  NVMe, each cell after 90 s idle and a probe at or above 73,332 syncs in
  6 s; `bench/v3.6.5/results-wal-ab-002-s3-v3.6.5-36-g7c5b194c4.md`;
  scenario 5, `group`, 32 terminals): the default build (no pool) still
  builds a body a segment, and its log syncs of 262 ms and over number 5
  in each of two 4-core cells and in one 2-core cell, against 16 and 12
  rolls. With `KDS_WAL_SEGMENT_POOL` on (newest-first take, the preparer's
  read; WAL-AB-002-S2) one cell each read 1 at 4 cores and 0 at 2, and
  an estimated 16.5 KiB a transaction to the device against 18.7 and 19.4
  (the data file's syncs not separated). One cell an arm, no bar: **not
  struck**. Whether the class exists on a device that does not delay
  (`DEV-FIXED`) was not read. The option stays off by default.

  **Restated at WAL-AB-003's close** (method `DEV-FIXED`, `wt`, `L100` and
  `L1000`, 4 cores; `bench/v3.6.5/results-wal-ab-003-s0-v3.6.5-36-g7c5b194c4.md`,
  `-s1-`): in 16 read cells of the default build and of the pool (8 of A
  in S0, 4 a level in S1) no log sync reached 262 ms and no transaction
  reached 38.6 ms; at `L1000` 5 log syncs of S0's A cells fell in 8.2 to 16.4 ms.
  A second in which the log rolled cost a commit 0 to 12 µs more than the
  others, in both arms alike. What the class is on the host's NVMe is not
  read by these cells (WAL-AB-002 R6), and `L0` is not read. **Not
  struck**; the default still builds a body a segment.
- **KG-507. 1.9 to 2.9 % of the log's syncs last 8.2 ms or more, most of
  them in a mode of about 10 ms: the drive's own, and what turns it on is
  not established** (the last reading below; the ones before it are what
  each run could see)**.** Same files and
  commit, on the host's one device (an NVMe SSD with a write-back cache,
  under LVM and xfs; `instructions/v3.6.0/ge-s0-census.md` §2). The log
  syncs of 8.2 to 16.4 ms are 38 to 48 % of `w3_sync_wait` + `w4_sync` a
  commit at 4 and 8 cores and 32 terminals - the largest of KG-498's
  three classes. A lone syncer on an idle host sees the same mode; taking
  the data file off the device leaves it; building no segment body leaves
  as many such syncs (923 to 1,078 a window with no body against 850 to
  892 with one) and lowers what each costs the commits (KG-506). The block layer was not
  traced in that run, which could not say whether the mode is
  the device's own housekeeping, the filesystem's, or the write pattern's,
  and no candidate of GE addresses it. A second device model
  was not measured. Cost only; a property of this host until another
  device is read. **What brings the mode on, as far as a lone syncer shows**
  (goal run G1796789916324, on `goal-1796789189035-r1` at `c0625ccb8`,
  `bench/v3.6.28/results-goal-g1796789916324-c02-v3.6.28-7-gc0625ccb8.md`
  §5): at 16 KiB a write and under it comes **once per 64 flushes** - once per 1 MiB at 16 KiB a
  write and once per 0.25 MiB at 4 KiB - whatever the pause between
  syncs (0 to 400 µs), and as often with `O_DSYNC` or `O_DIRECT|O_DSYNC`
  writes as with `fdatasync`. So at those sizes it is by the count of
  flushes, not by the byte, the clock or the call.
  `wal_sync_gap_us` (`wal.md` §6 step 3, 800 by default) lowers the count.
  **A lone FUA writer did not take the class where a lone flusher did**
  (goal run G1796863950772, on `goal-1796863935153-r1` at `0d181e12e`,
  `bench/v3.7.0/results-goal-g1796863950772-c01-v3.7.0-3-g0d181e12e.md`,
  "The probe"): 16 KiB `O_DIRECT | O_DSYNC` writes into written extents,
  800 us apart, read 0 of 3,150 at 8.2 ms and over between two `fdatasync`
  runs of 39 of 2,495 and 39 of 2,504 (one in 64), which points the count
  at the flush command and is against the sentence above on `O_DSYNC`
  writes. Not uniform: a lone FUA run 60 s after a C01 cell read 169 of
  10,673. A probe only; no engine path writes the log that way. **At C01
  the syncs of 16 ms and over are beside the data file's syncs, and taking
  those away does not take the wait away** (goal run G1797383496312, on
  `goal-1796863935153-r8` at `f76f3c381`,
  `bench/v3.7.3/results-goal-g1797383496312-commit-flush-v3.7.3-5-ga0822dae4.md`):
  in two minutes of a traced cell, 96 and 98 % of the time in log syncs of
  16 to 50 ms and of 50 ms and over is beside a data-file `fdatasync`; with
  the checkpoint's backlog written by `writeback` and the log by
  `O_DIRECT | O_DSYNC` the overlap falls from 960 to 7 and 19 us a
  transaction and `w4_sync` reads 1,738 and 1,930 us against 1,639.
  **The block layer is traced, and the mode is the drive's own** (goal run
  G1798165042035, at `87e293e8a`; its tracepoints read without a privilege;
  `bench/v3.7.5/results-goal-g1798165042035-four-scenarios.md`, "The
  drive"): the time is inside one flush request, issue to complete. The
  drive alternates between a mode with nearly none of these flushes and one
  with **one of 10 to 13 ms each 64 flushes or each 2 MiB or so written,
  whichever comes first**; the modes change by themselves, 5 to 20 s apart
  under one unchanging write pattern. **The bytes are the log's and the data
  file's together**: 1 in 2.14 MiB at C01, and PostgreSQL's cell on the same
  drive reads 1 in 1.73 MiB. So above 32 KiB a flush the count follows the
  bytes a transaction writes, not the number of flushes, and no form of the
  page writes tried (buffered, `O_DIRECT`, paced between flushes,
  contiguous) moves it; FUA page writes raise the log's mean flush to 7.5
  and 8.1 ms. What turns the drive's mode is not known. **More flushes of the
  same bytes were no gain either**: a sync gap ended once 32 KiB of log
  wait read 908 flushes/s against 506 at C01 and 125,635 NOPM against
  136,936, one cell each.
- **KG-508. The log on a device of its own is not measured: the measuring
  host has one physical device.** GE's candidate D (`wal_dir` on a second
  device, no code) is not determined, and a manual page for it is not
  written on a figure that is not D's. The stand-in arm of GE-S2 - the
  data file on tmpfs, the log alone on the device, one run a cell, same
  file and commit as KG-506 - took 35 % off `w3_sync_wait` + `w4_sync` at
  8 cores, outside that pair's 18 % spread, and nothing outside the A/A
  spread at 4 cores and at 1; the long syncs kept 0.74 to 0.95 of their
  share of the syncs' time. The class that goes with the data file's
  syncs (16.4 to 262 ms; 67 to 90 % of its log syncs begin beside one) is
  16 to 21 % of the two spans. To determine D: the grid of GE-Q3 on a
  host with a second device. Cost only.
- **KG-512. A volume and a restore of it carry one identity, so nothing
  refuses an operator who points both at one log directory.** Restated at
  WAL-AB-001-S2 on `wal-ab-001-s2-wip` at `cc122ae7e`, which closed the
  entry's first form: a fresh data file started on a log directory another
  instance left was recovered from that instance's log and served its rows
  (GF-S0, `instructions/v3.6.0/gf-s0-census.md` §6). Every segment header
  now carries the superblock's `volume_id`, the server draws one for each
  volume it creates, and every scan refuses a segment that carries another
  before it reads a record of it (`src/wal/log_scanner.cpp`,
  `ValidateSegmentHeader`; `docs/spec/wal.md` §4.1); the probe's case does
  not mount and the first volume's log is left whole
  (`VolumeIdentityTest.AFreshDataFileOnAUsedLogDirectoryDoesNotMount`).
  **What is left**: a restore keeps the backup's identity, by design - the
  restored volume goes on reading the backup's own segments
  (`VolumeIdentityTest.ARestoreKeepsTheIdentityAndRedrawsTheLineage`) - so
  the identity does not tell a volume from a restore of it. The engine
  lays a restore out onto an empty or absent directory only
  (`src/server/restore.cpp`, `LayOutRestore`), so it never puts the two on
  one log; an operator's configuration that does is not refused, and what
  a mount then replays was not traced. The lineage, which a restore
  redraws, is in the superblock and in no segment. Not run. Owner:
  `docs/spec/wal.md` §4.1; WAL-AB-001's close (S7) strikes or restates it.
- **KG-513. A record torn across device sectors is accepted where its mix
  of kept sectors and what lay beneath the others carries the record's
  CRC.** Read at GF-S2 on `wf-gf` at `a87902f51`
  (`instructions/v3.6.0/gf-s2-proof.md` §3.1 and §3.3's (a3)); **restated
  and, for the first time, run at WAL-AB-001-S2** on `wal-ab-001-s2-wip`
  at `cc122ae7e` (`instructions/v3.6.0/wal-ab-001-s1-proof.md` §6).
  Since segment format 3 a record's bytes 4 to 7 are a tag, under its
  segment's key, of its LSN, its length and the CRC32C of its bytes from
  8 on (`src/wal/record.cpp`, `DecodeRecord`). A torn record that keeps
  its first sector keeps its own length, tag and LSN, so what is left to
  test is that CRC, which has no key: the mix is accepted exactly when
  the bytes in the lost sectors differ from the record's by a member of a
  fixed, public set, 2^-32 of all values. **The tag changes none of it,
  and no key over the CRC can.** The cell
  `WalRecordTagTest.ATornRecordWhoseMixLiesInTheCrcsKernelIsStillAccepted`
  pins the gap on the codec, over zeroes and over other bytes, and fails
  the day a guard lands. `[assumed]` (the proof's M1): after a power cut a
  write no returned sync covered can be on the device in any subset of
  its sectors, the others holding what was durable there before - zeros,
  on a fresh body. By accident: once in 2^32 such torn records (Estimate,
  CLA's; basis: zeroing whole sectors is an error pattern that does not
  depend on the CRC; confidence: medium). By construction: the record's
  own writer can aim its payload so that the mix passes; that a client
  can shape a logged record so through SQL is `[assumed]`, and which
  sectors a cut keeps is not the client's to choose. **What analysis and
  redo then do with such a record was not traced, and whether a result
  can be wrong is not established.**
  **Two wider forms S2 closed** (the proof's §6.2; neither was an entry
  here): the open's scrub kept a torn record's 32 header bytes over the
  zeroes it wrote, so (1) the same mount's later scans tested that header
  over zeroes, and (2) after the reopened stream wrote there, a second
  cut that lost that sector put the old header back under the new run's
  bytes - a true tag either way, and in (2) another writer's record. The
  scrub now leaves a marker no key accepts
  (`src/wal/stream.cpp`, `ScrubTail`; `docs/spec/wal.md` §4.2;
  `WalTaggedStreamTest.ATornRecordAimedAtItsHeaderOverZeroesIsNotReadAfterTheOpen`
  and `...ATornRecordsHeaderDoesNotComeBackUnderALaterRunsBytes`, each
  red with the marker left out).
  **What a pooled segment body adds** (WAL-AB-001-S3, on
  `wal-ab-001-s2-wip` at `c93ee5bab`; built behind
  `KDS_WAL_SEGMENT_POOL`, a build option on by default since 2026-12-07, and then only at two
  cores and above - `docs/spec/wal.md` §4.1): on a pooled body the lost
  sectors hold an earlier segment's bytes and not zeros, so **the gap is
  wider there than over zeros** - a client other than the record's
  writer, given exact knowledge of the record's bytes there, can have
  laid the bytes that make the mix pass (the proof's §6.1), and the
  by-accident rate no longer rests on the lost sectors being zeros. In a
  default build no body is pooled and the entry stands as written above.
  No cell runs the wider form: the simulated cut is a suffix of the
  unsynced bytes and tears no record by sector. It qualifies `wal.md` §5.2's "The record's CRC
  makes the split atomic", which holds to the CRC's strength. The guard
  the proof names and does not design is a digest of the record's bytes
  whose collisions depend on the key (its §6.3, Q4 (b), not taken). No
  order takes it. **Since WAL-AB-002-S2 the pool hands over its newest
  file** (`instructions/v3.6.0/wal-ab-002-s1-proof.md` §3): the segment
  whose bytes lie under a later one is, in the common case, the one
  pooled last, which needs no count of the pool to name, so the wider
  form's condition may be easier to meet, by an amount not quantified;
  its statement and every bound stand. Owner: `docs/spec/wal.md` §4.2.
- **KG-514. With `KDS_WAL_SEGMENT_POOL` on, a body the pool hands over can
  be out of the page cache, and the log's own write into it then reads
  each page before it writes it: 64 to 177 µs a write against 1.**
  Measured on `wal-ab-001-s2-wip` with `c93ee5bab`'s code, 2026-12-03
  (`bench/v3.6.4/results-wal-ab-001-s4-v3.6.4-34-gc93ee5bab.md`,
  `bench/v3.6.4/results-wal-ab-001-s5-v3.6.4-34-gc93ee5bab.md`; scenario
  5, `group`, 32 terminals, 4 and 8 cores, two rounds at S5). A log write
  is a buffered `pwrite` of about 1 to 2 KiB; into a page that is in the
  file and not in the cache it is a read first. A built body's pages were
  written seconds before the log reaches them; a pooled body is a retired
  segment's file, 5 to 13 segments behind the tail when it enters the
  pool, and the pool handed over its oldest before WAL-AB-002-S2
  (`FileLogDevice::TakePooled`).
  On the measuring host the kernel's `kswapd` took 91 to 889 MiB of file
  pages in every cell's 26 s window with about 14 GiB free - why is not
  established, and no call in the engine drops a page - and the 11
  bodies taken read 0 to 7 MiB of 64 in the cache. Every second whose
  tail segment was a taken body was slow (41 of 41; a second is slow over
  10 µs a write), 44 of 105 seconds with the pool on against 1 of 207
  without; the device read 14,339 sectors a second in those seconds
  against 503. What it costs: a reactor that meets the slow write in
  flight spins it out (KG-511), so server CPU an operation is 559 to
  1,338 µs against 348 to 615; no effect on the rate is read inside an
  A/A range of 89 % and 130 %. With the pool's bodies and the two newest
  segments kept in the cache by a reader outside the server, the write
  is 1.2 to 3.0 µs and the CPU is the unpooled build's. **Cost only; no
  result is wrong; a default build does not pool.** Not measured: an
  engine-side form of that reader; a host that keeps its file pages; 1
  and 2 cores, `strict`. The order's Q10 is marked as CLA proposed it
  (`raft-marks-2026-12-03.md` §12) - the newest body taken, and a taken
  body read in by the preparer - **built at WAL-AB-002-S2** behind the
  same option (the preparer's read, `wal_pool_read`); whether it removes
  the slow write is WAL-AB-002-S3's measurement (H3), and a roll that
  meets the read in progress waits on it. **Restated at WAL-AB-002's
  close, narrow** (method `DEV-GATED`, the host's NVMe, no level;
  `bench/v3.6.5/results-wal-ab-002-s3-v3.6.5-36-g7c5b194c4.md`): the
  option on, with the read, ran in Release at 2 and 4 cores (the smoke:
  3 bodies taken, 3 read, every acknowledged row back after a kill); at
  4 cores one B' cell read server CPU an operation 346 µs against A's 345
  to 350 (this entry's `DEV-ASIS` figures above are another method and
  are not set beside it, R6). **H3 - no slow second on a taken body -
  was not executed**, `DEV-FIXED` was not run (its root command is refused
  in the runner's session; H1 unrun), and H7 (the pool fills from
  retirement) is not decided. Not struck. The option's default stays off
  (the order's Q6 (a)). Owner: `docs/spec/wal.md` §4.1;
  `instructions/v3.6.0/workorder-wal-ab-002-pool-read-on-a-fixed-device.md`.
  **Restated at WAL-AB-003's close** (method `DEV-FIXED`, `wt`, 4 cores;
  `bench/v3.6.5/results-wal-ab-003-s1-v3.6.5-36-g7c5b194c4.md`): with the
  option on and the preparer's read, server CPU an operation is under A's
  interval at each level read (`L100` 344 and 350 µs against 355;
  `L1000` 333 and 334 against 342 to 346). H3 holds at `L1000` (no second
  with a log write over 10 µs in any cell) and is not decided at `L100`:
  one B' cell had 8 such seconds, 7 before the pool took any body and one
  whose tail file was not recorded. H7 is not decided: a third to a half
  of the rolls still built in the 15 to 20 s after the fill. `L0` and the
  host's NVMe are not read. **Not struck**; the default stays off.
  `instructions/v3.6.0/workorder-wal-ab-003-dev-fixed-levels.md`.
  **Restated at WAL-AB-004's close** (method `DEV-GATED`, the host's NVMe,
  4 cores, both arms built at `8207dfd4f`;
  `bench/v3.6.7/results-wal-ab-004-s1-v3.6.7-6-g8207dfd4f.md`): with the
  preparer reading each taken body whole (5 to 9 a window), no roll waited
  on its body or built it inline, the rate read inside A's interval
  (6,166 to 6,614 tps against 5,862 to 6,840), and the wal directory
  peaked at 1,280 MiB against A's 1,088 plus the pool's bound of 256. Server
  CPU an operation read 0.2 to 3.1 % above A's two-cell interval in every
  B' cell, cause not traced (the read's own copy, as an estimate, is a
  tenth of the excess). The share of the read the drive served is not
  isolated: the data file's reads share the device's count. The slow-write
  seconds (WAL-AB-002's H3) were not read on the drive. **Not struck**;
  the default stays off.
  `instructions/v3.6.0/workorder-wal-ab-004-pool-read-back-on-the-drive.md`.
  **The line ends there** (WAL-AB-004-Q1 (c), the operator's, 2026-12-04):
  no further order measures the pool; the option stays off by default.
- **KG-033. Where pages are faulted in often, a write still pays most of the
  image's price.** On `dh-page-image-volume`, closing code `22818e44`,
  measured 2026-11-20 (`bench/v3.4.15/results-dh-close-v3.4.15-5-g22818e44.md`).
  With a table three times the pool (1M rows, 2,048 frames, one core) a
  statement logs 0.81 images, each owed by the page's fault-in, which the
  instance's cadence does not reduce; the pack halves their bytes (about
  6,900 B to about 3,080 B a statement) and the build is 14.8 % faster
  than before DH and still 19.5 % under the same build with no image
  debt. With the table resident the price is 2 % at four cores and inside
  the floor at eight. What reduces it there is the pool's size, not a
  setting DH added; conditioning the fault-in's debt on an image already
  in the replay range was noted and not proposed (the order, §2.1).
  Accepted by the operator at DH's close (`raft-marks-2026-11-20.md`
  §18). Owner: `docs/spec/wal.md` §10.
- **KG-034. Above one core the replay range is up to `cores` checkpoint
  intervals, and one more for each turn a core loses.** Since DH-S1a
  (on `dh-page-image-volume` over `df0dcd70`, read and unit-tested there)
  the cadence is the instance's: one run starts each
  `checkpoint_interval_ms` and the cores take turns (`wal.md` §11), so a
  core's contribution to the anchor's fold comes from a run up to `cores`
  intervals old, its redo start about one interval below that run, where
  the run was one interval old - about 135 s at eight cores and the
  15,000 ms default. The default was 5,000 ms until WAL-AD-002-Q5, and
  each measurement below names the interval it ran at; none ran at
  15,000 ms. Until every core has run once after a mount the fold stays
  where the mount's completion checkpoints put it, now for up to `cores`
  intervals. What follows the fold follows it there: a crash replays that much log, the log keeps that
  much from recycling, a dropped relation's pages and a dropped index's
  wait that long to be reclaimed, and a backup's start is that far behind
  its `BACKUP START`. **Measured once** at DH's close (eight cores, 50 s of
  100,000-row updates, `kill -9`; one round, no floor): recovery read
  1,456,727 records against 161,207 and the mount took 0.72 s against
  0.19 s; the WAL directory held 268.4 MB against 201.3 MB. Accepted by
  the operator (`raft-marks-2026-11-20.md` §18). A core whose tick meets a run in progress, or the
  spacing rule, waits a whole period for its next ask, and its turn stays
  owed; nothing retries sooner. A cadence checkpoint that outlasts the
  period costs the turns its run spans: 1.2 periods halves the rate
  (`CheckpointGateCadenceTest`). **Measured at FD-S1**
  (`wf-fd`, `edbfd3066`, five rounds of the same shape) (`instructions/v3.6.0/workorder-fd-log-volume-and-replay-range.md`, `bench/v3.5.3/results-fd-s1-v3.5.3-99-gedbfd3066.md`): the mount
  0.81 to 1.43 s (p50 0.98), 3.7 to 4.9 million records replayed, about 41
  to 47 s of load against `cores + 1` = 45 s (estimate, medium confidence),
  and the WAL directory 335 to 470 MB at the kill; the range was not shown
  to pass `cores + 1` intervals, so no sooner retry is proposed (FD-Q1 (a)). **Read again at WAL-AD-001-S1**
  (`wf-wal-ad-001`, `d00c1f838`, scenario 5, `DEV-GATED`, one run a cell;
  `bench/v3.6.9/results-wal-ad-001-s1-v3.6.9-3-gd00c1f838.md`): at the 5 s
  default the range read 0.46 and 0.98 of `(cores + 1) × interval` at one
  core and 0.92 to 0.93 at four, so it lies between about one interval and
  `cores + 1` by where the kill falls in the cadence, not at `cores + 1`;
  every 5 s kill followed an untimed idle tail the cadence ran through,
  which may explain the one-core reading. The mount was linear in records replayed, 0.26 to 0.36 s a million
  (0.40 to 1.76 s at 5 s). A 30 s interval replayed the whole 45 s run
  (1.62 s at one core, 3.40 s at four); its steady range and mount are
  unmeasured (Estimate: about 10 s at four cores; basis: 150 s of load at
  the 5 s cells' record rate; confidence: low). With
  `checkpoint_interval_ms = 0` nothing recycles until another path
  completes a checkpoint (`wal.md` §11 step 4): the WAL
  directory grew about 12 MB/s at one core and 24 MB/s at four. **Read at
  eight cores and 30 s at WAL-AD-002-S0** (`wf-wal-ad-002`, the
  `v3.6.12` binary, C02 under `KDS-0016`, `DEV-GATED`, one kill;
  `bench/v3.6.12/results-wal-ad-002-s0-v3.6.12.md` §2a): `kill -9` at
  300.2 s of load, past one 240 s rotation, fell at the rotation's worst
  point (the oldest core's next run due, no anchor published). The fold
  was about 269 s of log behind, about 9 intervals = `cores + 1`; the
  replay range 6.98 GB, the log directory 6,784 MiB at the kill, and the
  mount 24.51 s (analysis 9.13 s, redo 14.60 s, 34.3 million records
  scanned); the archive's four consistency checks passed. A kill at 115 s
  replayed the whole run since the start (3.13 GB, 12.58 s), the warm-up
  stated above. The same cell at 5 s and eight cores was not killed
  (Estimate: up to about 45 s of log, a sixth of the 30 s range in time,
  about 1.5 GB in bytes, a fifth, at the 5 s arm's 33 MB/s of log; basis:
  `(cores + 1) x interval` and WAL-AD-002-S1's `wal_append_lsn`, a run
  outlasting the 5 s period lengthening it (5.52 s read in S1's ramp-up);
  confidence: low). No bar is set
  (WAL-AD-002-Q3 (a)). **The default is 15,000 ms since WAL-AD-002-Q5**
  (the operator's mark, `instructions/v3.6.0/raft-marks-2026-12-05.md`
  §2), **and its range and mount are unmeasured** at any core count: the
  operator's word was to move it without a measurement (Estimate at eight
  cores on that cell: up to about 135 s of log, half the 30 s range in
  time and more than half in bytes, a mount of 12 s or more; basis:
  `(cores + 1) x interval`, the 30 s kill's 24.51 s over 269 s of log, a
  mount linear in records replayed, and more log a second at a shorter
  interval; confidence: low). **Not covered by the suite**: that the cores' ticks
  are armed in phase (`src/server/core_runtime.cpp`) - the gate's cases
  drive the gate with in-phase asks, and a stagger put back would pass
  them, giving one run every interval x (1 + 1/`cores`); a test of two
  reactors' timers at a 20 ms period was judged a flake on a shared host
  and not written. Owner: `docs/spec/wal.md` §11.
- **KG-035. A refused catalog report on a new page, or a catalog row no empty page
  holds, spends one page.** Re-read on `worktree-fix-catalog-page-ceiling`
  at `0e539d46`, 2026-10-18. `InsertRow` leaves the page allocated, empty
  and unlinked: a free needs BF-R4's replay gate, and no reclaim walk
  reaches an unlinked page (`page.md` §5, `drop-table.md` DT1), the trade
  `heap::ChainInsert` makes. Since superblock 31 the page is a `CreateNew`
  page from the general supply, not one of a finite reserved range, so the
  leak costs file space and no catalog capacity. This predates AZ-S1: the
  page used to hold the row. **No owner.**


- **KG-037. A sync's cost still grows with the live run by one test a segment,
  and nothing bounds how fast the run is recycled.** Verified at ET's
  close, `6378a20c6`, on `et-sync-only-what-was-written`. Since ET a
  device sync `fdatasync`s only the segments written since their last
  sync (`wal.md` §6-5): a `strict` payment at 5 live segments is p50
  232.4 µs, where it was 467.1 µs, and equal to the 1-live figure
  (`bench/v3.5.1/results-et-close-v3.5.1-102-g6378a20c6.md`). What is
  left:
  - a sync still copies every live segment's record under the device's
    table lock and loads each one's `written` and `synced` after it -
    measured at FD-S1 (`bench/v3.5.3/results-fd-s1-v3.5.3-99-gedbfd3066.md`): 12.0 ns at 5 live segments, 19.6 ns at 16,
    84.5 ns at 64, by a micro-benchmark of the copy alone, 0.005 % of a
    `strict` payment at 5; accepted as it stands (FD-R1);
  - the live count is a state of the log - how far the fold moves at the
    checkpoint cadence (`wal.md` §11), 3.5 to 4.1 on the mean at eight
    cores in FD-S1's update load - read as `wal_sync_segments`' delta over
    `wal_sync_calls` (FD-S1), or at a roll as `wal_roll_sync_segments`; no
    field reports it at a moment;
  - the first sync after a mount covers every adopted segment, as
    before (ET-S0, P7).
  Owner: `docs/spec/wal.md` §6, `wal/file_log_device.cpp`.


- **KG-038. Two inline syncs are still booked to no wait event** (found by the
  review of EG's close at `01c6c741c`, read in code, not measured): a
  DDL with no transaction of its own syncs on the statement's stack
  through `AwaitDdlDurability` and `SyncAll`
  (`src/server/command_dispatcher.cpp`), at `strict` and at `group`; and
  a `group` commit on a dispatcher that cannot park drains and waits
  inline rather than parking. EG-S1 booked the `strict` arm of
  `WalManager::Commit` alone, so these two read as their statement's CPU
  time. Also from that review: `docs/spec/wal.md` §2 and §16 still say
  every WAL write goes through `IoBackend`, where the log's seam is
  `LogDevice` (§6 was corrected), and §6's heading still reads
  `[PROPOSED]` over text that describes the code as built; and
  `bench/v3.5.1/results-eg-close-v3.5.1-33-g01bd189f4.md` carries bare
  numbers under unit-bearing headings, against `bench/README.md`'s rule.
  Owner: `docs/spec/wait-events.md`, `docs/spec/wal.md`. *(FE-S2 on `wf-fe`: closed: both syncs booked to `commit.wal_flush`, `wal.md` §2, §6 and §16 corrected (`wait-events.md`); the EG close results file is not rewritten after the fact.)*

- **KG-039. On a one-core instance a `strict` commit syncs on its reactor, so
  every other session waits out each commit's sync** (EG-S0, recorded on
  `eg-one-client-durable-write` at `d50d304f8`; re-measured and narrowed
  by FA-S4 on `fa-what-still-stops-a-core`,
  `instructions/v3.5.0/workorder-fa-what-still-stops-a-core.md` §7).
  `DefersCommit` (`src/server/command_dispatcher.cpp`) answers false there
  and `WalManager::Commit` calls `Sync()` on the statement's stack. **Kept
  so, and no longer for want of a kick**: since FA-S4 a one-core instance's
  writer kicks core 0, and its `group` commits' sync is the writer's once
  the device is slow - the drain keeps it while a sync takes under 5 ms,
  since a hand-off costs a batch two thread wake-ups, and gives a run of
  them away after one that did not (`WalManager::SyncGroupInlineWhileFast`).
  A `strict` commit is not
  deferred there because deferring is `txn.md` §4.1's publish-after-durable:
  its marker caps every new snapshot for the length of its sync (the level
  table's disclosed `READ COMMITTED` exception) and a synchronous caller
  that meets what the parked commit holds is refused for as long, neither
  of which a one-core instance has (`WalManager::KeepStrictCommitsInline`).
  Eight sessions' autocommit writes on one core, FA-S0
  (`bench/v3.5.2/results-fa-s0-census-v3.5.2-6-geec5268ae.md`): the longest
  hold 15.3 ms to 15.4 ms, 89 to 127 holds over 10 ms in 5 s, one inline
  sync a commit. The inline sync is booked under `commit.wal_flush` in
  `sys.wait_stats` and `sys.session_waits` (`docs/spec/wait-events.md`),
  never in `sys.ash`. **`group` is the one-core rung that does not keep
  stopping its core**: what it still leaves on the reactor is every inline
  sync of 5 ms or less, and the one that showed the device had turned slow
  - the rule learns only from a sync it made, so each spike of an otherwise
  fast device is met inline once, at its full length. To change `strict`:
  the operator's mark on whether a
  one-core instance takes the cap and the refusal window (FA-Q3). Owner:
  `docs/spec/wal.md` §6.
- **KG-040. A segment roll does I/O inside the instance's append latch, and at
  `relaxed` under a bulk writer its hold is hundreds of milliseconds to
  seconds.** **Re-measured by FX-S0** on `wf-fx` at `74aa16870`: at
  `relaxed` a mean 1.5-3.6 s a roll (max 16.3 s), the sync gate 1.4-2.3 s of
  it and the next segment's creation 0.03-1.6 s; `group` and `strict`
  16-25 ms (`bench/v3.5.3/results-fx-s0-v3.5.3-246-g74aa16870.md` §3). **FX-S3
  re-proved DY's rung 4 under ET on paper** (lemmas B to D hold, C on the
  condition that the renames are not behind the clean-segment skip) and
  found DY-Q6 (c) not provable on today's segment header, which names no
  history (`workorder-fx-cures-that-are-quiet-wrong.md` §7); no build order
  is open and DY-Q6 (b) stands.
  `WalStream::Append` rolls under the stream latch; `Roll` reaches
  `StartSegment` (`src/wal/stream.cpp`), which syncs the segment it leaves
  through `SyncDevice` and creates the next. Deliberate (`wal.md` §6 step 1,
  `include/kds/wal/stream.hpp`). Priced by BQ at `4cf30270`: p50 ~330 ms,
  p99 ~790 ms, max 1.2 s at `relaxed` under one bulk writer; ~6 ms p50 at
  `group` (numbers in `wal.md` §6 step 5). BQ closed with the latch kept
  (BQ-Q6 (a)); the open leads are H4 option 3 (no zero prewrite, tail
  unchanged) and rung 4, H6 - releasing the latch for the roll's I/O,
  `[quiet-wrong]`, licensed since DY-Q0 (a) (below) and not built
  (`instructions/v3.0.0/workorder-bq-wal-segment-roll.md` §7). The
  re-dirtied-page recLSN fix that kept the log from recycling is at
  `0e88060a`, not re-measured. Re-verified at `7dd9b789` by reading.
  **Since CZ (closed 2026-11-18, on worktree `cz-checkpoint-roll-wait` at
  `74861601`) the cadence checkpoint no longer waits a roll out on its
  reactor**: it tries the latch and parks (`wal.md` §11). Every other
  taker still waits a roll out - a commit, a drain, `EnsureDurable` and a
  foreground statement on a page latch a roll's appender holds - and the
  roll's own length is unchanged (hold median about 250 ms in CZ's close
  cell, `bench/v3.4.12/results-cz-close-v3.4.12-113-g74861601.md`).
  **The zero prewrite stalls commits under a log that rolls** (DG-S0,
  measured on worktree `dg-wal-segment-body` at `e9952d64` with a
  measurement spike, `bench/v3.5.0/results-dg-s0-premise-v3.5.0-36-ge9952d64.md`,
  ext4):
  - A body built ahead is 64 MiB of zero writes (35-50 ms) and an `fsync`
    of 287-503 ms.
  - Beside a 24 MB/s log, a one-row commit's p95 is about 171 ms at
    `group` and 174 ms at `strict`, against a p50 of under 1 ms. 79 % of
    its samples of 10 ms or more at `group` (76 % at `strict`) are due
    inside that `fsync`.
  - Without the fill, the commit's median rises 76-94 % instead.
  - DG was closed on 2026-11-21, abandoned with nothing built. The body stays reserved, zero-filled and synced ahead. Owner:
    `docs/spec/wal.md` §6.

  **Re-measured by DY-S0** on worktree `dy-segment-roll-off-the-latch` at
  `630ecc359`, on another host and filesystem than BQ's (xfs, 24 CPUs;
  `bench/v3.5.0/results-dy-s0-premise-v3.4.17-178-g630ecc359.md`): at
  `relaxed` the hold is p50 574 ms and at most 3.0 s over 60 rolls, 95.2 %
  of it the wait for the writer's sync in flight, and a point reader's p99
  beside the bulk writer is 1,300-1,700 times its p99 alone; at `group`
  and `strict` the hold is 1.4-1.7 ms at the median, over 10 ms in one or
  two rolls a run, and the reader is not slowed. With the sync, the header,
  the rename and the directory sync taken out, a seal and a flush of at
  most 74 us would stay under the latch; the body was ready at every one
  of 122 rolls. The proof of rung 4 closes on paper for a segment entered
  under its temporary name and named by the next sync
  (`instructions/v3.5.0/workorder-dy-segment-roll-off-the-latch.md` §7),
  at the price of a `relaxed` commit lost at a process kill. **DY was
  closed on 2026-11-29, abandoned with nothing built**: the operator
  licensed rung 4 (DY-Q0 (a)) and refused that price (DY-Q6 (b)), and the
  one way round it, a mount that adopts a temporary segment (DY-Q6 (c)),
  amends the open and was not taken. **DY was reopened on 2026-12-02** on the
  operator's re-mark of DY-Q6 (a), and owns the stall (`instructions/milestones.md`).
  **FZ-S2 met it under scenario 5** on `wf-fz` at `ce67483ff`
  (`bench/v3.5.3/results-fz-s2-run-queue-grid-v3.5.3-312-gce67483ff.md` §4): at
  `relaxed`, 4 cores, 32 terminals, roll-blocked waits summed to 1,263 ms/s over
  the cores, statement polls filled 93 % of each core's wall time with its
  thread on CPU 43-49 %, and the run queue's wait and the lock wait were 29 %
  and 23 % of an operation's latency (by the view); at `group` (32 and 64
  terminals) the roll-blocked waits were 7-12 ms/s. DY's proof was
  read against the whole-run sync ET has since narrowed (`a351dfa2c`), so
  a later order re-proves lemmas B to D against ET's per-segment sync first.

- **KG-478. Scenario 5's mix above one core runs at 0.36 to 0.77 of
  PostgreSQL's rate on the same CPUs, and eight cores are slower than
  four.** On `wf-fn` at `a25bdd434` (`v3.5.3-152-ga25bdd434`), 2026-12-01
  (`bench/v3.5.3/results-fn-s2-floor-cores4-v3.5.3-154-g0868f4032.md`,
  `results-fn-s3-floor-cores8-v3.5.3-154-g0868f4032.md`): KDS at `group`
  beside PostgreSQL 18.7 at its defaults, 8 and 32 warehouses, 8 and 32
  terminals, reads 3,868 to 5,068 tps against 6,306 to 6,707 at four cores
  and 2,696 to 4,032 against 7,227 to 8,748 at eight; at 32 warehouses and
  32 terminals KDS falls 26 % from four cores to eight. `commit.wal_flush`
  is the largest wait in all eight cells, at 1.3 to 2.7 transactions a
  device sync. No order owns the commit's wait above one core; FN's order,
  §5 (FN-Q6), proposes one. Not a wrong answer: every cell passed its
  checks. On `wf-fn` at `a110d5e0c` (the same engine): **under an added round trip the ratio does not hold** (FN-S3a,
  `results-fn-s3a-round-trip-cores4-v3.5.3-174-ga110d5e0c.md`, one round,
  4 cores, 32 terminals, 8 warehouses): 0.73 of PostgreSQL's rate at 0 µs,
  0.75 at 200 µs and 1.06 at 600 µs, both engines at half their loopback
  rate at 200 µs; KDS's row lock wait is 3.2 and 8.9 times loopback's.
- **KG-481. A write cell of the close driver stalls one run in four to
  five.** On `wf-fn` at `a110d5e0c` (the engine `a25bdd434`'s), 2026-12-01
  (`bench/v3.5.3/results-fn-s1a-close-driver-placement-v3.5.3-174-ga110d5e0c.md`):
  one binary as A and as B, `update-lit` and `insert` at `cores = 1` and 4,
  6 s windows - 5 of 24 runs with driver and server on CPUs 0-7 and 6 of 24
  with the driver on E-cores fall below 0.85 of their cell's median (down to
  1,194 statements a second against 11,975), with p50 unmoved (222 to
  301 µs), `commit.wal_flush` at 203 to 3,305 µs a statement against 134 to
  152, and the device syncs of the window down with the rate. B over A
  reaches -91.5 % on one binary. What stalls a sync - the device under the
  host's other load, or the engine's writer - is not separated (a
  histogram of the sync's own duration would say). Cost and a measurement
  hazard: a two-round A/B of a write cell's rate is not a reading.
- **KG-533. WAL-AF-001's three defaults are on and read at no cell that
  judges them.** Verified on `wal-af-001-data-sync-pacing` at `65841fa6e`;
  the last sentences on `wf-wal-af-002` at `a0beb0592` (WAL-AF-002 S3).
  `checkpoint_backlog = datasync`, `checkpoint_spread_percent = 50` and
  `checkpoint_publish = needed` are the defaults on the operator's words of
  2026-12-07 ("no A/B", "apply the recommended value"), with CLA's values.
  What stands behind them is a review a stage and one 60 s spike a stage
  on scenario 5 at `checkpoint_interval_ms = 5000`, one rep an arm
  (`instructions/v3.6.0/workorder-wal-af-001-data-file-sync-beside-the-log.md`
  §8). Not read: C02, whose score is the milestone's goal and which the
  session was not allowed to run; anything at the default interval of
  15,000 ms, where a spread of 50 is 7.5 s over a snapshot three times the
  size; a second rep; the overhead A/B of the closing commit against the
  opening one, not executed. The spikes rank no arm by rate: one binary
  read 6,588 and 4,561 ops/s in two of them, so each reading is a ratio
  inside one cell (a commit's wait inside a run over outside one: 7.3
  unspread, 1.2 spread). Of the two forms the readings pointed at, WAL-AF-002
  built the first: a page's creation record stamps it, and the publish
  writes 0.0 to 0.1 % of a run's pages where it wrote 8.8 to 10.4 %
  (`bench/v3.6.22/results-wal-af-002-s3-close-v3.6.22-16-ga0beb0592.md`,
  `DEV-GATED`, S4's cell, four reps an arm, no rate, p50 or p99
  regression). The second is built on `goal-1796863935153-r5` at
  `e49dd66b2`, unmerged when written: the steps take nine tenths of the
  spread, the publish the last tenth (goal run G1796951689472,
  `bench/v3.7.2/results-goal-g1796951689472-steps-share-v3.7.2-6-ge49dd66b2.md`:
  at C01 commits inside a run 1,689 to 1,717 a second against 707 to 751,
  two pairs of 60 s + 180 s cells; the share is CLA's, where WAL-AF-004
  names four fifths). With the half and the publish near empty a run ended
  at half its spread (about 1.3 s of 2.5), and a commit inside a run waited
  1.97 times one outside, against 1.68 before. WAL-AF-003 added a fourth setting,
  `checkpoint_backlog_pages` (default 64 at its close, a request after
  every full step; 128 since), and read it at C02. This was verified on `wf-wal-af-003` at
  `288e3b364`:
  - the cell was cut to a 120 s window, one rep an arm, the 64 arm twice
    (`bench/v3.6.22/results-wal-af-003-s2-backlog-pages-v3.6.22-25-g288e3b364.md`);
  - 128 and 256 cut a run's data syncs to 29 to 60 % of 64's;
  - but no arm moved the log's sync or NOPM above the 64 arm's
    12.5 % spread;
  - 128's delivery p99 rose 2.8 to 3.2 times, and 256 doubled the data
    syncs of 16 ms and over.

  So C02 has now read the backlog's frequency, at the default interval.
  The operator then read S2's figures as the host's and set the default
  to 128 (`instructions/v3.6.0/raft-marks-2026-12-08.md` §3); 128 is the
  default with no reading that shows it a gain, and its cost at a 600 s
  window and three reps is unread.
  `checkpoint_spread_percent` and `checkpoint_publish` at C02 remain unread
  by any arm of their own, and so does an overhead A/B at 600 s.
  **`checkpoint_backlog` is read at C01, and reads neutral** (goal run
  G1796863950772, on `goal-1796863935153-r1` at `0d181e12e`,
  `bench/v3.7.0/results-goal-g1796863950772-c01-v3.7.0-3-g0d181e12e.md`):
  `writeback` 1,891 TPS (one rep) against `datasync` 1,966 and 2,023 (and
  1,890 in an ungated rested cell), 60 s + 180 s on a gated device; the
  commits' wait for the log's sync 6,982 us against 6,680 and 6,522. `checkpoint_backlog_pages` has no valid C01
  cell. **Over 120 s + 600 s it reads neutral in rate too** (goal run
  G1797481023701, on `goal-1796863935153-r9` at `a6769bcdb`,
  `bench/v3.7.5/results-goal-g1797481023701-bytes-a-transaction-v3.7.5-27-ga6769bcdb.md`,
  one cell): 91,183 NOPM between neighbours of 89,546 and 87,506, the log's
  syncs beside a data sync 8 us a transaction against 1,782. **The device's
  flushes stall with the checkpoint run whichever way it asks**: 25 to 48 %
  of the seconds of a run, 1 to 14 % of those between two runs, from three
  to five minutes into a C01 cell on; a volume copied whole in place of a
  reflink stalls as often. What in the run's page writes does it is not
  established; PostgreSQL on the same device writes three times the bytes a
  second and stalls 1 to 3 % of its seconds. Owner: `docs/spec/wal.md` §8.
- **KG-534 `[quiet-wrong]`. The publish's filter rests on three premises,
  two audited in debug builds and one run by cells.** Verified on `wf-wal-af-002` at `a0beb0592`
  (WAL-AF-002 S1 and S2), the third premise on `goal/1796779684267/r2` at
  `0d181e12e`. Under `checkpoint_publish = needed` a cadence
  run's publish leaves dirty every page whose recLSN is at or above its
  begin record; a wrong leave is a committed change on no device and below
  the redo start - a refused mount or, on a reused page id, a row laid over
  the id's old bytes. Every record that names a page now stamps it,
  `PAGE_INIT` included (WAL-AF-002 S2): a created frame's recLSN is at most
  its creation's LSN, `never_landed` is cleared by that stamp or by a landed
  copy whose bytes carry a `page_lsn`, and a frame neither reached reads
  recLSN 0 in the publish's table. The crash cells run the filter: a
  filtered publish, a crash after its anchor and a mount, on a fresh id and
  on a reused one (`tests/checkpoint_publish_crash_test.cpp`, `Kg534/*`).
  What the filter still rests on: (1) no core yields between a record's
  append and its page's stamp - checked in debug builds by the suspend
  audit (`wal/stamp_audit.hpp`), which no record kind is exempt from; (2)
  every creator formats its page before it logs the creation and stamps
  it after, so a landed copy carrying a `page_lsn` holds a formatted page -
  read in the source and run by the crash cells, checked by no audit; (3)
  every append that names a page runs on a core's reactor thread or on the
  thread that mounts and shuts down, never on one of the engine's other
  threads - `[source-read]`: every append goes through
  `WalManager::AppendThrough` (`src/wal/manager.cpp`), and the entry
  functions of the WAL writer, the segment preparer, the data syncer's two
  threads, the disk queue's, the archiver and a backup's worker reach no
  append (a backup's two marks are appended by the statement's thread and
  name no page) - and checked in debug builds by the same audit: each of
  those threads declares itself at its entry (`DeclareOffReactorThread`),
  an append naming a page on a declared thread is counted
  (`OffReactorPageAppends`) and reported by every reactor's suspend audit,
  and `ExecSuspendAuditTest.ARecordNamingAPageAppendedOffAReactorThreadIsReported`
  (`tests/exec_chain_test.cpp`) runs it. The audit covers the threads that
  declare: a thread added to the engine that neither declares itself nor
  is a reactor is not told from one, and release builds check nothing. The
  suspend audit's findings are recorded and read by the cells that ask,
  not by the server or the crash rigs. `ckdbs-sim`'s
  checkpoints are synchronous and never reach the filter; `ckdbs-sim-mc`'s
  cadence tasks run it, unspread. `checkpoint_publish = all` is the publish
  as it was. Owner: `docs/spec/wal.md` §8 item 3.
- **KG-535. The spread and `checkpoint_backlog = writeback` are covered by
  no crash rig.** Verified on `wal-af-001-data-sync-pacing` at `65841fa6e`. The
  simulators and the power-loss rigs build their checkpointers with the
  spread at 0 and the backlog call at its default, so a run parked on its
  line, a backlog sync beside a durable one on a real thread, and a
  `sync_file_range` start are exercised by their own cells on a manual
  clock and by the spikes only. An eviction drain's writeback request
  (`DataSyncer::RequestWriteback`) makes that start in the default
  configuration, and no simulator's device models it. A paced park holds no latch, page or claim
  and is taken where the task already yields, which is the argument that
  it adds no crash state. Owner: `docs/spec/wal.md` §8 item 2.
- **KG-536. A failed writeback start is dropped and reported nowhere: an
  eviction drain's, in every configuration, and a checkpoint step's under
  `checkpoint_backlog = writeback`.** Verified on
  `wal-af-001-data-sync-pacing` at `65841fa6e` (the order's Q14). The step asks
  `sync_file_range(SYNC_FILE_RANGE_WRITE)` and goes on; its failure stops
  nothing, on the reading - `[assumed]`, from the call's manual page and
  not from a fault - that the call starts writeback without reading the
  file's error sequence, so a write the kernel then fails is still
  reported to the publish's `fsync`, which is sticky and stops the
  instance. Not counted either: no row of `sys.checkpoints` or of the
  spans says a start failed. What would check it: the publish's sync over
  a `dm-flakey` device failed between a start and the sync. Owner: `docs/spec/wal.md` §8 item 2.
- **KG-537. The "beside a data sync" rows see one sync back, and nothing
  under `writeback`.** Verified on `wal-af-001-data-sync-pacing` at
  `65841fa6e`. `sys.commit_wait_spans`' `device_sync_beside_data` marks a log
  sync whose device call began while a data-file sync was in flight or
  within 16.384 ms after one ended, and `w3_beside_data` looks at the one
  sync served before a commit's covering sync and no further back; a log
  sync slowed by the device still carrying an earlier data sync's pages
  past that window is booked away from one, and under `writeback` the
  steps make no call the line times, so the rows read near nothing while
  the device carries the same pages (S3's spike: 680 log syncs beside
  against 93,403 under `datasync`). The rows attribute a wait to the
  call, not to the device's load. An eviction drain's writeback request is
  such an untimed call in every configuration. Owner:
  `docs/spec/sys-views.md` §6.6a.
- **KG-538. A period not taken trades a restore-to-a-time's resolution and
  the redo's length, at a bound the operator has not marked.** Verified on
  `wal-ag-001-idle-checkpoint-skip` (WAL-AG-001-S1). With
  `checkpoint_skip_log_percent` on (1 by default) a moved log is left without a cadence
  run for up to four periods (`CheckpointGate::kIdleSkipMaxPeriods`, a
  constant), so a restore to a time under a trickle resolves to four
  periods where it resolved to one; and a core's contribution to the fold
  is up to the idle test's bytes (10.24 MiB at the defaults since
  WAL-AH-001: 1 % of the 1 GiB checkpoint threshold; 12.8 MiB of a segment
  when this was verified) and a period's appends behind the log, so a crash
  replays and the log keeps that much more. After a write and idleness the
  fold passes the write only once every core has run past it, four periods
  apart: up to `4 x cores` periods (8 minutes at eight cores) for a
  dropped relation's pages to be reclaimed. The four and the bytes were
  adopted on the operator's standing go-ahead, not marked by the operator
  (`raft-marks-2026-12-08.md` §7). A write by another thread inside the
  one call that appends a run's begin record and reads the append point
  after it is taken for the run's own and raises no floor: the other cores
  then hold `D` below it until the next write. A synchronous run (`SYNC`, a
  backup's) sets no mark, so its records read as a moved log and cost one
  round of forced runs, `cores` of them four periods apart. A segment roll
  inside a run's own begin or end append reads as a write the same way: one
  such round, at most once a segment. A core past `CheckpointGate::kCores`
  (64) has no mark and takes every period. Owner: `docs/spec/wal.md` §11.
- **KG-540. `max_wal_size_mb` bounds neither the log on disk nor, under
  the clock's spread, the gap between two runs; and its items but one are
  unmarked.** Verified on `goal-1796863935153-r6` at `fe8b7a228`
  (WAL-AH-001 S1 to S3). (1) The threshold is read from the newest cadence
  mark of any core; the redo start is the fold of every core's
  contribution, so at eight cores the log kept reads 2.1 to 3.0 GiB at the
  archive's C01 whatever the threshold (`wal-ah-001-s0-census.md` §3), and
  a run entered with up to 2.3 GiB since the oldest mark in S3's cells.
  (2) A run asked for by volume is paced over the clock's spread, and an
  ask that finds a run in flight waits for it, so no threshold brings two
  runs closer than a run's length: at a 90 % spread, 12.2 s of the 15 s
  period (S3: a 10.24 MiB threshold moved the runs' starts from 15.0 s
  apart to 13.1 s). (3) A clock's tick after a volume-asked run is refused
  by the half-period spacing only, not by the idle test, which reads the
  asking core's own mark: past half a period the clock's run is taken
  whatever was appended since the last run. (4) A synchronous run sets no
  mark, so a volume run can follow a `SYNC` at once. (5) The tick is new
  work at `cores = 1` (two relaxed loads a sixteenth of the period). (6)
  The simulator keeps its own idle base, its device's 512 KiB segment, and
  asks for no run by volume. (7) No cell pins the data floor raised on a
  volume entry, or the ask left unset at `checkpoint_interval_ms = 0`.
  (8) Q0 to Q3 and Q5 to Q10, and the tick's divisor of 16, were adopted
  under a goal run's auto gate, not marked by the operator
  (`instructions/v3.7.0/workorder-wal-ah-001-max-wal-size.md` §8). Owner:
  `docs/spec/wal.md` §11.

## Multi-core state

- **KG-042. The transaction lifetime ceiling bounds explicit transactions only, and
  defers to a statement that is running.** Verified on
  `worktree-txn-lifetime-ceiling` from `1aebdfe8`, 2026-10-12. The sweep
  (`txn_lifetime_ceiling_ms`, `docs/spec/txn.md` §1) rolls back an explicit
  transaction, idle or busy, DDL inside it included, between 1x and 1.25x
  its lifetime. What it leaves:
  - **An autocommit statement is not bounded by it.** It is its own
    transaction and the sweep reaches only a session's explicit one. Since
    FB-S1 `statement_ceiling_ms` (off by default) cancels a statement that
    has run for it, where a cancel is taken (`protocol.md` §10); unset, or
    for a statement that reaches no cancel point, a long autocommit
    `SELECT` holds its view for as long as it walks.
  - **A statement in flight defers the sweep for as long as it runs.** It
    is never interrupted - a walked write gives its core back (Statement
    scheduling, below) but the sweep does not end it - so one that never
    ends holds its transaction past the ceiling.
  - **Background read views are not reached** (`txn.md` §1, exemption 2,
    `[PROPOSED]`): the sweep walks connections, and the re-mint it would
    need is unbuilt.
  - **A swept KWP session's portals are kept.** A portal bound inside the
    transaction keeps its sealed batches after the rollback, as it does
    after a client's own `ROLLBACK`; the rows it delivers were read under a
    transaction that no longer exists.

  Owner: `docs/spec/txn.md` §1.

- **KG-043. A core that stops is not an idle core, and it pins the instance's
  commit-order floor for good.** The floor
  (`include/kds/txn/instance_visibility.hpp`) is bounded by the minimum
  issue cursor over attached cores; an idle core is unpinned by burning its
  block on its own tick (`PinsFloor`, `txn/manager.cpp`). A core that wedges
  or shuts down takes no tick, so the floor stays and the window grows one
  entry per commit for the life of the process. Not reachable today: the
  expeditor stops every core together. Re-verified at `7dd9b789` by reading.
  Owner: `instructions/v3.0.0/workorder-an-read-view.md` AN-R14.

- **KG-044. Two cores recording one pattern can strand a trail in a directory
  slot.** `LookupOrCreateWaystonePage` (`src/stats/waystone_dir.cpp`) reads
  a child slot under one page hold, releases it, allocates, then re-acquires
  to link, so two cores colliding on one `DirIndexAt` can both read
  `kEmptyDirSlot`, both allocate, and the second link overwrites the first:
  a stranded trail and a leaked page. Invariant 8 prices it: a lost trail is
  a lost replay, never a result. Not closed because holding the parent
  across `CreateNew` would put a page latch across a durability wait.
  **Still reachable since CF-S1b, for an opted pattern**: every core records
  an opted pattern, and while `WAYSTONE ON` or the mount makes the root, the
  recorder still links the child slots below it. Re-verified at `7dd9b789`
  by reading and on `cf-waystone-premise` at `46c632aa`. Owner:
  `docs/spec/waystone-concpets.md`.

- **KG-045. Nothing deepens a Waystone directory, and a deepening would be a third
  root writer.** `ClaimPatternWaystoneRoot` is deleted (CF-S1b). The root and
  its depth have two writers: `Catalog::SetPatternWaystone` (`WAYSTONE ON`,
  which roots only a row with no directory, under page 9's hold) and
  `Catalog::RenewPatternDirectories` (the mount). Neither replaces a root a
  run is recording into. `GrowPatternDirectory` has no caller outside
  `tests/waystone_dir_test.cpp`, so every directory is depth 1 and a
  colliding instance displaces. Handing either writer a deepened root would
  leave the row at the old root and depth: a miss for every key, not an
  error. So a deepening needs a replace under page 9's hold and a move of the
  schema word. Not live; `waystone_dir.hpp` carries the trap. Restated on
  `cf-waystone-premise` at `46c632aa`. Owner:
  `docs/spec/waystone-concpets.md` §5.

- **KG-046. A Cabin builds rarely on a busy instance, and that is the price of one
  store.** §6a's banking gate refuses while anything is unresolved anywhere
  (`TransactionManager` sets `in_flight_at_mint` from
  `InstanceVisibility::AnyUnresolved`), so one autocommit write in flight on
  any core declines every build on every core. Correct, and conservative in
  the only legal direction (an unobserved value is answered by the
  authoritative scan), but a Cabin may never fill on a write-heavy instance;
  `SHOW CABINS` reports `unbankable_views=` and nothing else tells that from
  "never probed". Sharpening it needs a per-value record of which unresolved
  transactions could contradict a build, a structure §6a does not have.
  Re-verified at `7dd9b789` by reading. Owner: `docs/spec/cabin.md` §6a.
  **What it cost a join before DQ** was measured by DQ-S0 at `68e5a69f`
  (`bench/v3.5.0/results-dq-s0-premise-v3.5.0-96-g68e5a69fd.md`). With one
  write held open, a join on a cabined inner column walked the inner
  relation once per outer row in every statement: 116x to 159x (10,000 inner
  rows) and 183x to 249x (100,000, the build cap raised) the same join with
  the Cabin dropped.
  Since DQ-S2 a top-level join within `join_build_max_rows` answers those
  misses from the statement's map and walks once a statement
  (`join-inner-build.md` §5a). Since DQ-S3 a correlated `EXISTS` does
  too, through the prefix map (verified by DQ-S3's tests over
  `910d8d63`). A join past the cap still walks once per outer row. The Cabin itself still never fills while the gate
  refuses.

- **KG-047. A cabined join whose misses are all recording touches walks once per
  outer row, and can be refused for its budget where the uncabined join
  answers** (DQ-Q11). A correlated Cabin probe's recording touch (a key's
  second, `n = 2`) is a whole walk of the inner relation. A statement whose
  outer keys are all at that touch pays one walk an outer row: the second
  run of a join over keys seen once before. DQ-S0 at `68e5a69f` measured it.
  At the engine's defaults, 60,000 inner rows and 2,000 outer rows make
  120,000,000 row touches, so `max_rows_touched` refuses the statement. The
  same join with no Cabin answers in 10.7 to 14.6 ms, and every later run of
  it is served from the sets. The window is an inner relation within
  `join_build_max_rows` (65,536) and k x N above the budget: past the cap
  the build declines too, and the uncabined join is refused as well. That is the "accelerator turning a
  rows-returning statement into a budget refusal" `cabin.md` §4a says §1
  forbids, on a top-level join. DQ's E1 leaves this case open by its own
  rule (DQ-Q2 (a): a recording touch walks and records, so the Cabin
  converges). DQ-Q2 (b) and (c) remain the operator's:
  - (b) the recording touch probes the map, and joins stop converging their
    Cabin;
  - (c) a bounded number of recording walks a statement.
  Owner: `docs/spec/cabin.md` §4a.

- **KG-048. A converged cabined join reads dearer after DQ, and the cause is not
  isolated** (DQ-Q13). DQ's close at `7e31d272`
  (`bench/v3.5.0/results-dq-close-v3.5.0-101-g7e31d272b.md`) measured these,
  each against the engine DQ opened from:
  - The first all-served statement of a run whose first statement the miss
    fallback answered (the third, after the recording statement) reads 10 %
    to 35 % dearer in six readings (about 0.10 to 0.33 ms on about 1 ms,
    1,000 hits).
    - About two thirds follows the fallback's statement: it is gone with
      `join_build_max_rows = 0`.
    - The rest moves with code placement: keeping the fallback's helpers
      out of line removed it and added 1 % to 2 % to whole-relation walks.
  - After a 1.5 s idle gap every all-served statement reads 7 % to 10 %
    dearer, so it is not a periodic task's window.
  - Join statements read +0.2 to +0.5 us (0.5 % to 1.2 %) in M1, a
    tuple-key join among them, whose inner probe takes no branch DQ
    changed; its compile and `RunStep` are DQ's changed code.

  **Accepted by the operator at DQ's close** (*"accept it and close"*,
  `raft-marks-2026-11-23.md` §6), as a measured cost.
  **Diagnosed on the lifted budget as placement, not instructions**
  (the results file's last section, same binaries):
  - The compile is level on every shape.
  - The served path's functions are the same size in both binaries, and
    the new `MissWalk` moves every function after it.
  - The 1,000 sets the second statement records land in the memory the
    first statement's freed map left: that statement faults 74 pages
    against 265. Statement #3 then pays reading them, on the reactor
    thread, with no page faults.
  - With the fallback off, the binary still reads +100 us at #3.
  - Each placement remedy measured trades the cost onto another shape.
    Keeping the helpers out of line costs 1 % to 2 % on whole-relation
    walks; a fixed mmap threshold costs 150 us on every statement that
    builds a map.
  Owner: `docs/spec/join-inner-build.md` §5a.

## Foreign keys

- **KG-049. An `UPDATE` that fails for any reason but a foreign-key violation
  keeps the absent parent's `S` it resolved**, and so does an `ON CONFLICT
  DO UPDATE` arm, whose `SET` is an `UPDATE`'s hoist. Narrowed by EZ-S1 on
  `wf-ez` (`foreign-keys.md` §2c): an `INSERT`'s refusals give the insert
  hoist's absent parents back. What is left is at most one absent parent a
  foreign key column, the `SET` value being constant. **Cost: a refusal,
  bounded by the client's rollback**, never a wrong answer. **Owner: none.**
- **KG-050. The borrow ledger's `Holds` is a linear scan, and D9(a) asks it more.**
  Every parent `S` and the `IS` above it go through `BorrowChain`, whose
  intention test scans the transaction's holdings, so a transaction's asks
  are quadratic in its borrows. Measured at AY's close (`v2.7.0-530-g0552d55`,
  one core): ~0.2 ns x K a row for K distinct parents, +3.43 us a row
  (~6 %) at K = 16,384, of which ~2.1 us is paid at the decide. By source
  read, not profiled, that part is `LockTable::Release` (`ReleaseHeld` erases
  from the front of a partition vector, `WakeWaiters` rescans it: O(n^2/64)
  a decide). A keyed partition would remove it; a hashed holdings set would
  not. Neither is built; the numbers are not re-measured and their results
  file is not in the working tree. Source structure re-read at `7dd9b789`.

- **KG-051. A moved row's undo head is read after the leaf visit, under a view
  that holds back no floor.** Verified at `da3df5af8` and the cure's commit. The wrong answers shown are closed on one
  thread, with no persisted format moved; what is left is below. The reverse
  check collects a row an undecided writer moved (`src/exec/fk_check.cpp`),
  then walks its undo only after `BtreeVisit` returns, under
  `MintCheckView`. The writer can end in that span and the floor pass it.
  Three shapes were run on one thread, each answering `DELETED 1` and
  leaving a child referencing no parent before its cure
  (`tests/fk_parent_hold_test.cpp`):
  - a growth reuses the head's page and **another row's record** sits at
    the head's address (red at `4aabb0d39`, EX-S1);
  - the same with **another relation's row of the same Keystone id**, which
    `ResolveThroughUndo`'s tuple key comparison passes (red at `da3df5af8`);
  - no page reused: the mover wrote the row twice and rolled back, the
    floor passed its id, and the view answered **the mover's own first
    version** visible (red at `da3df5af8`).

  **The cure** (`foreign-keys.md` §4): the walk's reads are a seqlock's. The
  check loads the undo recycle epoch (`txn/undo_log.hpp`, raised before a
  reused page's bytes change) before its visit and after each row's walk,
  and asks its view about the row's writer again after the walk. A moved
  epoch or a writer the view now sees discards what the walk read - a
  `Corruption` included - and the collection runs again; after 4 rounds the
  check answers `TxnConflict`. The other-row case is therefore answered by
  the re-check (`FK_VIOLATION` in its cell) where it was refused as
  corruption. Since the undo purge also reuses a page by its writers' commits
  (`txn.md` §4.1), each round takes its snapshot after its first load of the
  epoch: under the caller's earlier one the walk could step into a page
  reused before the load
  (`FkParentHoldTest.AMovedRowIsReadUnderASnapshotTakenAfterTheRecycleEpoch`).
  **What is left**:
  - **Two cores have not driven it**: the rig puts each interleaving in
    place through the walk's own fetch of the undo page
    (`testing_race::ActOnFetchStore`), on one manager and one log. The
    ordering argument for two cores is in `undo_log.hpp`'s header and is by
    reading: it rests on the epoch word's own order and the undo page's
    latch.
  - **A round can be lost to a reuse that touched no record of the row**:
    the epoch is the process's, and a round's span is the child's whole
    visit and its walks. A check that collected any row (an undecided
    writer's `UPDATE` of any child row that does not reference the parent
    is one) on an instance reusing undo pages faster than the child is
    walked loses its rounds and is refused `TxnConflict` where it answered
    before. Not measured. Narrower: the one row re-read by its key under a
    new pair of loads, not the collection.
  - **The read path's walk is covered by its leaf, by reading, not run on
    two cores**: a step VM reader walks with its span released and its
    caller's hold on the page standing (`src/exec/step_vm.cpp`,
    `AcceptTupleAt`'s phase 2; every caller hands in a held `Location::leaf`,
    `VerifiedTuple::ref` or walk leaf), which is the frame's shared latch
    where latches are armed (`cores > 1`). The row's writer cannot roll the
    row back under it, so it stays unresolved and below no floor. A
    registered snapshot alone would not cover it: it holds the floor below
    a commit it cannot see, not below a rollback. The unlatched in-memory
    store lets a seam roll back under a held leaf, and there the third
    shape answers a `SELECT` a version never committed (run at `3cdfe880f`,
    `8,0` for a committed `7,0`); that is the rig's, not a defect shown.
    **At `cores = 1`** no latch is armed, and the cover is that nothing
    else runs between the copy and the walk: `UndoLog::Read` fetches its
    page with a plain `GetForRead` (`src/txn/undo_log.cpp`), which waits
    for the device on the core's thread, and only a `kScanNoWait` fetch is
    refused and parked (`storage/page_store.hpp`). By reading at
    `51ab2e3ec`; no cell drives a walk whose undo page is not resident.
    The named key's undecided-insert test
    (`UndecidedInsert`) reads after its leaf's release too; a misread there
    ends in `AlreadyExists` or in the placement's own descent, which judges
    the key again under its leaf. The index backfill's walk is KG-086.
  **Owner**: `docs/spec/foreign-keys.md` §4; EX's order, §7.

**The check-to-write window closed at AY-S5** (D9(a), `foreign-keys.md`
§2a, §3a), pinned on one thread by
`FkParentHoldTest.AParentDeletedBetweenAChildsCheckAndItsWriteIsRefused`.

## Multi-core state, continued

**A volume written before `1b5d252e` at `cores > 1` no longer mounts**
(closed at BD-S2, `62470f56`): superblock 20 and later refuse version 19
(BD-R8, `heap-and-tuple.md` §4.1).

- **KG-052. Two concurrent `CREATE ASSERTION`s can place `sys.assertions` rows out
  of issue order.** By reading, on `bb-s0-order` at `bddd450c` (BB §1.8),
  re-read on `worktree-bb-issue-under-the-leaf` at `6dc792c9`; no cell
  reproduces it. `sys.assertions` is the one system relation whose rows carry
  a Keystone word. Its id is issued before the build
  (`src/exec/assertion_catalog.cpp`, `AllocateRowId(kSysAssertionsTable)`) and
  placed after it, by `EncodeRow` and `ChainInsert` under the
  root page's hold (`catalog.md` CT7) - two latched spans, so two
  creates on two cores can place out of issue order: defect A's shape, on a
  system relation. Across a tail-page boundary the one issued first and
  placed second is refused `OutOfRange` after its build. **Not read**:
  whether any reader depends on `sys.assertions`' key order. BB fixed the
  user relations only (BB-R9, on BB-Q5: system relations out). No orphaned
  page was ever reachable here: the insert holds the chain's root exclusive
  across `ChainInsert` (CT7, since AT-S17), so two cores never grow this
  chain at once. Owner: `assertion.md` §7.

- **KG-053. An unexplained ~0.4 s stall inside foreground time, on the post-AT
  engine only.** AT-S13 (`v2.7.0-391-gf6f2073`, 2026-09-26): in three of
  seven runs of the measured commit one `update-disjoint` arm took
  ~0.37-0.41 s longer than its siblings, inside `sched_foreground_polled_us`
  and once on every core at once; the three `df8cc5f` runs show none. An
  instance-wide hold or a WAL append behind device writeback under the log's
  latch would produce it. Not investigated, not re-measured. Owner: whoever
  measures next, from `wal.md` §3 and `page.md` §6.

- **KG-054. The Cabin controller's seeded build stops core 0 for a whole-relation
  walk.** A created or extended Cabin's build
  (`CabinOptimizerExecutor::BuildSeededSets`) runs inside the tick's one
  timer callback with no yield, a shared latch on the leaf it stands on, and
  a create holds `sys.cabins`' root exclusive across a catalog scan and a
  log append; every session on core 0 waits for the walk. Not a statistic's
  wait - an entry set is the Cabin's feature (`rules.md` §3a's readings) -
  so DL did not close it; what DL closed is the other cores' wait behind
  it: `SHOW CABIN_OPTIMIZER` and `SHOW META` read a published copy and wait
  for no tick. Off by default (`cabin_optimizer`). Verified on worktree
  `dl-statistics-queue-no-statement` at `b0a824db` by reading. DT read
  it and built nothing (DT-Q6 (b), `workorder-dt-write-path-yield.md` §7,
  at `6e43ec8c0`): the build runs in the tick's timer callback, no
  statement, and has no session a `BuildRun` is built on. Owner:
  `docs/spec/cabin-controller.md`.

- **KG-055. A multi-core test instance binds its probed port with SO_REUSEPORT.**
  `ExpeditorTest`'s fixtures probe a free loopback port and then bind it;
  above one core every listener sets `SO_REUSEPORT`, so two concurrent ctest
  processes that probe the same port both bind it and exchange connections
  silently (`tests/expeditor_test.cpp`'s `FreePorts` comment states it).
  Unobserved; a flake, not an engine defect. Re-verified at `7dd9b789` by
  reading. Owner: the test fixture.

- **KG-056. The structural re-run has no cell that forces it; the stale-root
  refusals that did are gone, an insert's since FX-S1 and a write lookup's
  since goal run G1798165042035** (verified on `wf-fx` at `9dc228ca3`). DK's D2 moves a descent right along
  the leaf chain, never a write from the named root (DK-Q10, `[quiet-wrong]`:
  a growth goes over `path[0]`). **Since FX-S1 an insert's restart that
  finds its named root marked grown over asks the relation's anchor and
  descends from the root it names** (`heap-and-tuple.md` §5; the proof is
  `workorder-fx-cures-that-are-quiet-wrong.md` §7, S1-L1 to S1-L4). FX-S0 had
  counted 9 of 9 `refused_btree_descend` at `cores = 8` as the stale root
  (`bench/v3.5.3/results-fx-s0-v3.5.3-246-g74aa16870.md`); the count after
  the cure is in FX's close results. A write lookup
  (`UPDATE`, `DELETE`, `FOR UPDATE`, a rollback finding its row) asks the
  anchor too: the dispatcher's re-run answered a statement's refusal, but a
  rollback has none. A rollback whose compensation fails for any other
  cause leaves its transaction undecided and stops the log (`txn.md` §6).
  **What is left, a coverage loss**: `StructuralRerunRigTest` forced the dispatcher's structural re-run
  (BA-S14) through the insert refusals FX-S1 removed, and now asserts only
  that every refusal it meets is re-run, which a run meeting none passes; no
  cell forces the re-run. `refused_btree_descend_stale_root` still counts
  the refusals left (EX-S4). Owner: `docs/spec/heap-and-tuple.md` §5.

- **KG-057. An eight-core append workload reaches the clustered tree's bounded
  re-descent refusal, and the cause is not established.** The scenario
  rebaseline (`bench-rerun-scenarios`, `v2.7.0-531-g9a0525d`, 2026-09-30)
  saw a write descent restart `storage::kMaxDescentRestarts` (4) times and
  refuse `TXN_CONFLICT retryable=1 ... gave up after 5 attempts`
  (`src/storage/btree/btree.cpp`): scenario0 `cores = 8` `strict` on one
  `trades` insert in 3 of 3 runs (key 113, root page 138 each time) and
  scenario2 `cores = 8` `group` three times, all on fresh relations under
  eight appending sessions. The message names split churn or a descent from
  a memoised root that has since grown a level; the repeated key and page
  fit the stale root, unproven. Since BA-S14 (`6aa76ec7`) a statement that
  wrote nothing before the refusal is re-run inside the engine, so that case
  no longer reaches the client; not re-measured. Until BTREE-AC-001-S1 an
  `INSERT` that had spilled a value before the refusal counted as one that
  wrote, and its refusal was answered: a four-connection load's `oc_stock`
  insert, whose every row spills, reached the client that way. Since S1 the
  spills are released before the test
  (`tests/btree_ac_root_growth_rerun_rig_test.cpp`). No cell isolates which
  cause fires (a grown-over root carries a mark `SecureParents` reads and
  `DescendTo` does not). The cited results files are not in the working
  tree. Constant and message re-verified at `bf289a82`: since DK (`46ee8a6e`)
  a descent moves right up to `storage::kMaxLeafHops` leaves before a
  restart, `DescendTo` still reads no grown-over mark, and the message
  names both causes (the stale-root-leaf entry above). **The causes are
  told apart since EX-S4** (`wf-ex`, over `28a0fda61`):
  `refused_btree_descend_stale_root` counts the refusals whose named root
  carried the grown-over mark at the descent's first restart, and the rest
  of `refused_btree_descend` is a descent that restarted from what was
  then the tree's root, the chain moving under it. **No eight-core run has
  read the two**: the tree's rigs are two-core, and the scenario run that
  saw the refusal was not repeated. The cause is still not established;
  what is new is that the next eight-core run reads it off `sys.meta`.
  Owner: `docs/spec/heap-and-tuple.md` §5.

- **KG-058. No cell drives a stale writeback against a re-faulted frame.** AT-S8
  step 1b draws every frame's dirty generation from the store's own counter
  (`++dirty_gens_`, `src/storage/device_page_store.cpp`), so a frame evicted
  and faulted back never repeats the value a concurrent writeback recorded at
  its copy; the interleaving needs two writebacks and an eviction inside one
  device write, and no cell forces it. Re-verified at `7dd9b789` by reading.
  Owner: `docs/spec/page.md` §6.

## Keystone ids

- **KG-059. Restated at KEY-AA-001-S3: the engine retires a user
  relation's delete-marked rows, and owes no keyed tombstone.** Verified at
  KEY-AA-001-S3's commit on `wf-key-aa-001`. K1 as restated frees a deleted
  key (`heap-and-tuple.md` §4.1d), so a retired slot owes its key position
  nothing, and the debt this entry recorded - a keyed, never-visible
  tombstone an engine-internal purge would have had to leave - is gone with
  the binding. A btree's tombstones are retired by the driver, by an
  `INSERT` that finds its leaf full and by one naming the key; every heap's
  by its slot release (`heap-and-tuple.md` §4.1e). What the retire still
  leaves is KG-522's. Owner: `heap-and-tuple.md` §4.1e. The entry is kept
  for KEY-AA-001's close to strike.

- **KG-522. A tombstone whose retire note is lost waits for a write to its
  leaf.** Verified at KEY-AA-001-S3's commit on `wf-key-aa-001`, by reading
  and by `tests/tombstone_retire_test.cpp`'s queue cells, and read again at
  KEY-AA-001-S4 (`wf-key-aa-001`, over `59936a176`); no workload was
  measured against it. The btree retire's driver visits only the leaves a
  `DELETE` noted (`exec::RetireQueue`, memory only), and no pass walks a
  relation whole. A note is lost by a restart; by a queue at its bound of
  2^18 notes (`sys.meta`'s `retire_notes_dropped`); by a split that moves a
  tombstone off its noted leaf before the visit; and for a tombstone a
  rolled-back insert over it restored after its leaf's visit. Such a
  tombstone keeps its slot and its spilled values until an `INSERT` fills
  its leaf or names its key - on a relation used as a queue, whose leaves
  below the insert point take no insert, for the relation's life. Never a
  wrong answer: a note names where to look and every slot is judged on its
  page. The driver's reach is one relation and `analytic`'s slice of leaves
  a 50 ms step, so deletes scattered over more leaves a second than that
  fill the queue. **Not built, the operator's to choose**: a whole pass of
  each btree at mount, as a heap's release makes (its cost is a read of
  every leaf of every relation after every restart), or a pass of a
  relation on its first `DELETE` after a mount. No statement retires such
  a tombstone: none retires a deleted row at all (`heap-and-tuple.md`
  §4.1c). Owner:
  `heap-and-tuple.md` §4.1e.

- **KG-523. A key `UPDATE` moves one row of a btree, and nothing else.**
  Verified at KEY-AA-001-S5's commit on `wf-key-aa-001` (over
  `504e8f6e7`), by `tests/key_update_test.cpp`'s refusal cells and by
  reading. Refused `NotImplemented`, each with its byte: a key `UPDATE`
  on a heap, whose row keeps its rowid (KEY-AA-001 Q13 (b)); one whose
  `WHERE` does not name exactly one row by its key whole with `=` - a
  list, a range, a walk, no `WHERE` - since a statement moving more than
  one row could meet a row it placed (Q11 (a); a swap in one statement is
  therefore three statements in one transaction); `ON CONFLICT DO UPDATE`
  assigning the key; and a move on a dispatcher with no transaction
  manager. **A refusal the insert raises after the old key's delete-mark
  is not re-run**: an assertion's arrival that would wait on another
  transaction's reservation, or a full pool at the insert's window, ends
  the statement - undone whole in autocommit, the transaction to be
  rolled back inside `BEGIN` - where the same wait before any write
  parks it. Never a wrong answer: both writes are one transaction's.
  H6, the statement's cost against its `DELETE` and `INSERT` in one
  transaction, is read and not decided (KEY-AA-001-S6, `DEV-ASIS`,
  `bench/v3.6.11/results-key-aa-001-close-v3.6.11-45-g5cd96b9d0.md`):
  13 % more rows a second, a p50 32 µs lower, a p99 about 90 µs higher,
  in one round trip against four and with the arms' order not rotated.
  Not verified, named at S5 and still open: a template's `INTO` over a
  key `UPDATE`; the run-time refusal of a plan that pins the statement
  off its key arm; `ANALYZE UPDATE` of a key `UPDATE`.
  Owner: `heap-and-tuple.md` §4.1f.

- **KG-524. With the engine's retire, C02's short transaction types read a
  higher p99 than at the opening commit; what the p99 follows is read, and
  Payment's part of it is not explained.**
  Measured at `5cd96b9d0` against `863b0c2a5` (KEY-AA-001-S6;
  `bench/v3.6.11/results-key-aa-001-close-v3.6.11-45-g5cd96b9d0.md`,
  `DEV-GATED` as TXN-AA-002-S1 cut it, C02's arm M, four reps an arm in
  two configurations of two, read apart). NewOrder's p99 is above both
  opening-commit reps of its configuration in 3 of 4 reps (25.00 ms against
  22.49 and 22.99 ms; 23.38 and 25.18 ms against 22.58 and 23.25 ms),
  Payment's in 3 of 4 (27.62 ms against 26.12 and 26.87 ms; 30.70 and
  30.86 ms against 26.73 and 28.54 ms), StockLevel's in 3 of 4 (by 0.02,
  0.18 and 0.78 ms) and OrderStatus's in both reps of the default
  configuration (by 0.06 and 0.23 ms), beside no type's p50 above the
  opening commit's higher rep, a Delivery p99 down by three quarters and a
  throughput 3.2 % over and 1.1 % under the opening commit's in the two
  configurations. **Restated at the stage's second session** (set 3, the
  opening commit's binary with TXN-AA-002-S1's arm P, a `PURGE` session
  every 10 s, two reps back to back under the same cut;
  `bench/v3.6.11/results-key-aa-001-close-set3-v3.6.11-45-g5cd96b9d0.md`),
  read on `wf-key-aa-001` at `752da4b5d`:
  - **The retire's log is not the cause**: 0.75 % more log bytes a commit
    on the means (10,390 to 10,635 against 10,411 to 10,510), and as many
    commits a releasing sync.
  - **On the opening commit's binary NewOrder's, OrderStatus's and
    StockLevel's p99 follow what the log's sync met in the rep.** That
    binary alone read
    22.32 and 25.00 ms, 14.48 and 20.28 ms and 12.12 and 15.45 ms in the
    two adjacent arm P reps, beside a device write time of 2.964 and
    3.842 ms and a commit wait of 2,232 and 2,868 µs a commit; the second
    is at the closing commit's highest reps or above them. Across the
    opening commit's six reps the three p99s rank with the device's write
    time at +0.89, +0.89 and +0.94 (Spearman, n = 6) and with commit wait
    a commit, a part of every latency, at +0.94, +0.94 and +1.00. On the
    closing commit's four reps, of the three, NewOrder's p99 alone ranks
    with commit wait (+1.00; OrderStatus's -0.40, StockLevel's +0.40). That
    cut of the method - one probe a set, none a
    rep - does not hold the device closely enough to read a 1 to 2 ms
    difference in a p99; the seconds in which the cell stalls fall on the
    checkpoint's 5 s cadence (41 or 42 runs a 210 s window, 35 to 42 s of
    it).
  - **Not separated**: whether Delivery keeping up adds to the p99. Of the
    opening commit's six reps only the two arm P reps come near keeping up
    (0.968 and 0.999), and they read the lowest and the highest p99.
  - **Not explained**: Payment's p99 in the closing commit's two
    `ash_interval_ms = 100` reps, 30.70 and 30.86 ms against 26.45 to
    28.54 ms in the opening commit's four reps of that configuration
    (arm M and arm P), where its default-configuration reps read 25.41 and
    27.62 ms; and NewOrder's 25.00 ms in one default-configuration rep at a
    commit wait (2,685 µs) where the opening commit read 22.99 and
    23.25 ms.
  - **Not verified**: whether the closing commit raises the device's write
    time itself (3.241 to 3.449 ms against 2.992 to 3.328 ms in arm M),
    which this cut cannot separate from the drive's state. The check: the
    A/B with the device held (`DEV-FIXED` at a level), or `DEV-GATED` with
    a probe a rep and more than two reps a configuration, arm P beside
    arm M.

  **Restated at the stage's fourth session** (set 4, a `DEV-GATED` re-run
  of arm M by the operator's (B), A and B in ABBA blocks, `ash_interval_ms =
  100` and ASH in every rep, read with the close's four reps of that
  configuration: six reps an arm;
  `bench/v3.6.11/results-key-aa-001-close-set4-v3.6.11-45-g5cd96b9d0.md`),
  read on `wf-key-aa-001` at `82c70f703`:
  - **The closing commit's median is on no bar's worse side of the
    opening commit's spread**, throughput and each type's p50 and p99
    (inside it for throughput and every p99), and every p50 is lower. The p99 means are higher: NewOrder +4.0 %, Payment
    +4.2 %, OrderStatus +1.4 %, StockLevel +0.5 %; none separates at six
    reps (one-sided Mann-Whitney p = 0.120, 0.155, 0.531, 0.242).
  - **Rep by rep, three closing-commit reps still cross** the opening
    commit's highest: one in NewOrder's p99 (26.75 ms against 26.00) and
    the close's two `ash_interval_ms = 100` reps in Payment's (30.86 and
    30.70 ms against 29.81), which stay the two highest of the twelve and
    are not explained.
  - **The closing commit writes 1.1 % more bytes a commit to the device**
    (33.83 to 34.99 KiB against 33.55 to 34.09 KiB) in 1.5 % fewer writes,
    beside a device write time 6.3 % and a commit wait a commit 3.3 % higher
    on the means; of it, the log's 0.75 % is read (set 3), the rest is not.
  - **Not verified**: whether the +4 % p99 means are the retire's cost or
    the drive's; what the extra bytes are. The check is unchanged: the A/B
    with the device held (`DEV-FIXED`, whose rig needs root).

  **KEY-AA-001's H4 is refuted on the per-rep reading**, on the close's
  first reps and on set 4's twelve; on B's median against A's spread
  (KEY-AA-001-Q17, CLA's proposal adopted under auto gate, chosen after the
  figures were read) no regression is detected, a reading that catches a
  cost of half a rep-to-rep standard deviation in about 1 draw of 6 at six
  reps an arm. Not a pass: this entry stays open for the p99 means and the
  bytes. Owner: `heap-and-tuple.md` §4.1e.

- **KG-060. What bounds the retire of a tombstone** (BH, `instructions/v3.0.0/workorder-bh-purge-key.md`
  §0), verified at `469e0b92` (BH-S4) and restated for the engine's retire
  at KEY-AA-001-S4 (`wf-key-aa-001`, over `59936a176`), by reading:
  - **One open older snapshot keeps every tombstone deleted after it.**
    Under an idle REPEATABLE READ session the driver leaves each such
    tombstone and asks again 1 s later (`heap-and-tuple.md` §4.1e), and an
    autocommit `INSERT` naming such a key on a declared-Keystone heap is
    refused at `exec::kPurgeHorizonWaitNs` (1 s), `TxnConflict retryable=1`.
  - **Nothing wakes that `INSERT`'s wait.** Neither a horizon advance nor a
    deleter's decide kicks the waiting core: the wait polls, one of "what
    still polls" (Locks, below).
  - **A crash or a refusal between a key's retire and its spill release
    leaks that row's spills**, which no sweep reclaims (the mount sweep
    covers `sys.assertions` only). Spills of versions older than the
    tombstone, in the undo chain's keeping, were already leaked before BH.
  - **The leaf space a retire frees comes back only when the leaf fills**:
    a retired slot keeps its directory entry until a full leaf is compacted
    before it would split (`btree::CompactLeafAndInsert`, BH-S5) or
    divided, so a thinned leaf holds its slots until an insert needs them.
  - **A retire removes no secondary-index entry** (BH-Q8 (a)); a key
    placed again appends beside them (`index.md` IX4b), and `PURGE INDEX`
    (`index.md` §2.2) takes the retired version's out.
  - **The audit claim carries the exception**: a deleted key may be named
    again by an `INSERT` (`heap-and-tuple.md` §4.1d), and an external
    system that captured a Keystone id must treat a deleted key inserted
    again as a new identity.
  - **Every future read view inherits the horizon obligation**: a view kind
    that can read a superseded user row must be registered with the horizon,
    read latest state only, or be excluded by a relation `X` - or a retire
    may remove a row it is entitled to read, a wrong answer with no error
    (`heap-and-tuple.md` §4.1c; BH-S1's Census A).
  Owner: `heap-and-tuple.md` §4.1c.

- **KG-520. A leaf whose rows were all retired stays in the leaf chain, and a range
  walk pays for it.** Measured at `52d6f4f6f` (TXN-AA-002-S1, S2 and S4; the
  engine's `src/` and `include/` those of `d6b8084df`), where a `PURGE
  FROM` statement that build had did the retiring; the engine's own retire
  leaves the same leaf (`heap-and-tuple.md` §4.1e, read at
  KEY-AA-001-S4 (`wf-key-aa-001`, over `59936a176`)). A retired slot
  keeps its directory entry, and a leaf is rebuilt only when an insert
  fills it (KG-060; `heap-and-tuple.md` §4.1c, "A leaf of retired slots
  takes its keys back"); where keys only ascend, as in a relation used as a queue,
  no insert reaches a leaf below the insert point, so it stays linked with
  no live row. A walk over it still fetches and classifies it: in C02
  (`instructions/v3.6.0/txn-aa-002-s2-decision.md` §1.2) about 2 µs a
  leaf whether its slots are delete-marked (2.04 µs) or retired (1.88 µs),
  and the oldest-order read still grew 0.208 to 0.476 ms (client mean,
  first and last 30 s) inside a 210 s window with that purge every 10 s
  (`txn-aa-002-s1-switches.md` §0). Over a 600 s window with the same
  purge (`txn-aa-002-s4-close.md` §0, one rep the archive's guard
  discarded) the relation's leaves grew 700 to 5,902 while its
  delete-marked rows fell to 6,604, the read grew 0.235 to 0.958 ms at
  245.6 pages a call, and Delivery fell to 0.801 completed a queued
  request. `[assumed]` That the pages a call are those leaves: the leaf
  chain was not dumped. A walk passing such a
  leaf whole (TXN-AA-002's C3), or a retire unlinking it (which reopens
  DK-R5, `heap-and-tuple.md` §5), is `[quiet-wrong]` and a candidate for
  its own order (`txn-aa-002-s2-decision.md` §3.1, §3.2); that order is
  BTREE-AB-001. Since its S1, `pass_emptied_leaves = on` lets a read
  walk pass such a leaf after one look at its slot directory: the leaf is
  still fetched, only its slot loop is cut (`heap-and-tuple.md` §4.1e).
  Since its S3 and S4, `unlink_emptied_leaves = on` has the retire unlink
  such a leaf from its parent and its left sibling, and free its page once
  every task and transaction begun before the unlink has ended and the
  durable redo start is past it (`heap-and-tuple.md` §4.1e, `page.md` §5).
  **The gap stays open**, restated at BTREE-AB-001-S5 (`wf-btree-ab-001`, read over
  `b364e9e69`):
  both settings are off by default (R4), so a walk still fetches every
  emptied leaf unless the operator turns them on; and with the unlink on,
  a root leaf, a relation's head leaf and every level-1 node's leftmost
  child are never unlinked, so one emptied leaf per level-1 node stays in
  the chain (F1 passes it), and an internal node left with that one child
  stays. What the unlink buys on C02 is read in the order's close. What the user can do: `manual/sql/sql.md`
  §3 "A deleted row's retire", "A relation used as a queue". Owner: `heap-and-tuple.md`
  §4.1c.

- **KG-062. The whole-relation walk is 1.2-1.8 % slower at 48 bits between fair
  placements of the two binaries, and no call accounts for it.** Verified
  at `efa6adba` (BK-S2) against `5979b5e7`,
  `bench/v3.0.0/results-bk-close-v2.7.0-767-gefa6adba.md` §3:
  `COUNT/MIN/MAX` over a 100-id window, which walks every row, reads
  +1.7 µs [+1.5, +2.2] at 1,000 rows and +12.1 µs [+10.6, +16.0] at 10,000
  between fresh copies of A and B - 1.2 ns a row of a 74 ns walk, server
  work - and up to +5.3 % from B's file in its worst placement, while a
  byte-identical copy of B read 2.1 % faster than B's file and two copies
  of A agree to 0.05 µs. No write or point read moved (-0.85 to +0.10 µs at
  p50). B executes one call fewer per decoded row than A (`RowKeystoneId`
  deleted), so the increment is not the code BK-S2 wrote; the hypothesis
  that fits is code placement (B's binary is 16 KB larger), which a stage
  build would price and `perf` (locked out, `perf_event_paranoid` = 4)
  would attribute - neither was run. Reported, not resolved, and gating
  nothing (BK-Q4). The next walk measurement needs fresh copies of both
  sides and a same-bytes copy as the null (the file's "Baseline for the
  next run"). The merged tree (`a45311b5`, BJ's review code over B) is not
  measured. Owner: `docs/spec/heap-and-tuple.md` §4 (the Keystone word)
  and the results file above; BK's order
  (`instructions/v3.0.0/workorder-bk-keystone-48.md` §6, BK-S4) records how
  it was found.

## Transactions

- **KG-526. TXN-AA-003's closing commit reads 4 to 5 % more server CPU a
  transaction than its opening commit on C02, cause unread** (measured at
  the close on `wf-txn-aa-003`, `v3.6.16-6-g694c0c395`; closing commit
  `0dc3059d0` at `reclaim_skip_ids = 0` against `88c62d407`, release,
  `DEV-GATED`, two pairs of one 240 s rep an arm:
  `bench/v3.6.16/results-txn-aa-003-close-v3.6.16-6-g694c0c395.md`).
  Server CPU a transaction +4.9 % and +4.1 %, NOPM -6.4 % and -4.7 %, the
  window's waits equal. The S1 diff adds no per-transaction work (the
  G = 0 path is one relaxed load and up to two relaxed tally increments a
  horizon pass, about 1,350 a second instance-wide), so the source gives
  no mechanism; release code layout is a candidate, unverified. Method:
  a binary of `88c62d407` with the three S1 tallies alone, and `perf stat`
  instructions and IPC a transaction per arm. The TXN-AA-003 close stopped
  on it; nothing of S1 was withdrawn from `dev`.

- **KG-525. An old snapshot can keep the idle burn running while the
  commits are stopped** (read from the source at `88c62d407`, on
  `wf-txn-aa-003`, TXN-AA-003-S0's review; unrun, confidence medium).
  `MaybeBurnIdleBlock` (`src/txn/manager.cpp:636-680`) terminates because
  its own `Reclaim` drains the window below `kBurnWindowThreshold`
  (4,096). An entry committed after the oldest live snapshot pins the
  floor at its id (`src/txn/instance_visibility.cpp:401-405`) and is not
  erased; with 4,096 or more such entries held while the commits stop and
  two or more cores idle, the burn's pass cannot close the gate, the next
  idle core with the lowest cursor pins the floor, and the idle cores burn
  in turn, a carve and a superblock sync each, until the snapshot ends
  (an explicit transaction's at `txn_lifetime_ceiling_ms`). Costs syncs
  and ids, never an answer. Read by TXN-AA-003-S1's idle cell's held-
  snapshot variant (`instructions/v3.6.0/workorder-txn-aa-003-reclaim-skips-the-window-latch.md`
  §7a.2 step 4): **reproduced in-process on `wf-txn-aa-003`** (S1's
  commit, Debug), `VisibilityWiringTest.KG525AHeldSnapshotKeepsTheIdleCoresBurningUntilItEnds`
  reads 18 burns in 10 ticks on 2 idle cores with a snapshot older than
  4,608 window entries held, and at most 2 once it ends (the cell gates
  only the second figure). Not read on a served instance.

- **KG-472. The claim-first re-run's ceiling wait is unpriced on the bench,
  and two of its cells are cut** (read at `258b7c606`, on `wf-cr`, CR's
  close). CR-S1 made the re-run wait for the snapshot ceiling to cover the
  commit it lost to (`txn.md` §5). Its rig cells force the marker case
  (`ClaimFirstMarkerRigTest`), but in CR's close measurement
  (`bench/v3.5.3/results-cr-close-v3.5.3-75-g258b7c606.md`) the wait fired
  in none of its 90 NEW runs - 60 of them on a hot row at 2, 4 and 8 cores,
  `relaxed`, `group` and `strict` - so what it costs where it fires is not
  measured. Not built: a sim schedule reaching the marker case, and a cell
  for a deadlock closed through a re-run (CR-S2's record says why); not
  run: CQ-S0 M1's re-measure, debit first and last. Also observed there
  and not examined: `hot-4c-group` answered 46,503 refusals with no
  claim-first re-run, a shape where EN's four-in-a-row threshold may never
  be reached.

- **KG-063. An autocommit `SELECT` can answer a commit a crash would lose**
  (`[quiet-wrong]` for a client that acts on it; read at `188bd9fbf`, on
  `eq-commit-that-wrote-nothing`). A `group` or `relaxed` commit is
  published at its append (`TransactionManager::FinishCommitBody`), before
  its sync, and an autocommit read mints its view over the published
  ceiling and waits for no sync, so its rows can include a commit the next
  crash undoes. EQ closed this for an explicit transaction's `COMMIT` only
  - a `READ WRITE` one that wrote nothing and a `READ ONLY` one both wait
  for their views' `snapshot_lsn` to be durable (`txn.md` §1, EQ-R2) -
  and EQ-R2 names those two alone, so the autocommit read is outside it.
  Closing it would
  hold an autocommit read's reply on the same wait, which an autocommit
  read pays nowhere today. **EX-S5** (`wf-ex`, over `393a29018`): stated
  in `txn.md` §1 as the level's contract, with the read a client that must
  not act on a lost commit uses (`BEGIN READ ONLY ... COMMIT`) - EX-Q2 (b),
  CLA's proposal adopted under auto gate, **not the operator's mark**. The
  wait (EX-Q2 (a)) is not built and not priced. **Pinned by FU-S3** (`wf-fu`,
  over `bc2884ea3`):
  `NoWriteCommitTest.Kg063PinsAnAutocommitReadAtGroupAnsweringACommitTheNextCrashLoses`
  drives the read across a crash - at `group` it answers a `relaxed`
  commit's row before the sync, and the mount after a cut with no flush has
  no row.
- **KG-458. A unique key's refusal can answer a commit a crash would lose**, the
  same gap reached by a write (`[quiet-wrong]` for a client that acts on
  it; measured by EL-S0's cells on `el-commit-outcome-and-at-most-once`
  from `41da315bf`, `tests/el_token_recipe_rig_test.cpp`). At `group`,
  with the holder's commit published and its sync held, a resend's token
  insert inside a transaction and an autocommit burn are both refused
  `already present` / `already held` at once, and a log cut before the
  holder's sync mounts with no token row. So a client that reads "the
  first attempt committed" off the refusal can be told a commit that a
  power cut then takes back. At `strict` above one core the refusal waits
  for the holder's sync. **E2 built** (goal run G1796830201026, `25a50e4cc`;
  EL-Q7 (a) and FV-Q2 adopted under the auto gate, **not the operator's
  mark**): an `AlreadyExists` refusal, and a statement whose
  `ON CONFLICT DO NOTHING` skipped a row, is answered only once the log is
  durable up to the commit ceiling read at the statement's end
  (`CommandDispatcher::AwaitObservedCommitDurable`, `txn.md` §1), at a
  session rung of `group` or `strict`. The cell is EL-S0's, turned:
  `TokenRecipeRigTest.AtGroupAnAnswerOffAHeldTokenWaitsForTheOriginalsSync`
  and `CommitOutcomeRigTest.AResendParkedOnAnOriginalWhoseSyncFailsIsNotToldItCommitted`.
  Both are red with the wait's call removed (the refusal is answered under
  the held sync) and green with it; the suite at `25a50e4cc` read 6,199
  passed, 2 skipped, 0 failed. Its overhead on a duplicate-heavy cell is
  not measured (the scenario A/B of `docs/goal-runs/G1796830201026.md`
  meets no duplicate). **The entry stays open for what E2 leaves**:
  (0) a KWP load chunk refused `AlreadyExists` is answered at once: it
  enters through `CommandDispatcher::ExecuteInsert`, past `StageStatement`
  where the wait sits (`src/server/kwp_load_server.cpp`), and a loader
  switches on that code;
  (1) a session at `relaxed` waits for nothing, as EQ's `COMMIT` does;
  (2) every other answer that rests on a published commit is still sent
  at once - `FK_VIOLATION`, `TRANSITION_VIOLATION`, an assertion's
  refusal, an `UPDATE` or `DELETE` answering `0` rows, and KG-063's
  autocommit read; (3) the wait's target is the ceiling, not the holder's
  own LSN, so it can cover one later commit of another session.
- **KG-459. A relay that reads a table in tuple key order from the highest key it
  has seen can skip a committed row** (`[quiet-wrong]` for an outbox built
  that way; reasoned by EI-S0 on `ei-atomic-commit-across-services` from
  `41da315bf`, cell-tested since FU-S3; EJ §1.3 and F0 state it). Issued keys
  follow the issue cursor, not commit order (`heap-and-tuple.md` §4.1,
  §4.1a), so a transaction holding key 10 can commit after one holding key
  11: a relay that saw 11 and resumes above it never reads 10. A hashed or
  embedded primary key's id is not drawn from the cursor at all, so there
  a key mark orders nothing. Nothing in the engine gives a reader commit
  order; EJ's feed is the order that would
  (`instructions/v3.5.0/workorder-ej-change-feed-and-standby.md`). Until
  then a relay claims rows by a state column, or deletes what it
  published, and never resumes from a key mark. **Pinned by FU-S3** (`wf-fu`,
  over `bc2884ea3`, one thread):
  `FuAdmittedAnswerTest.Kg459PinsARelayResumingAboveItsMarkSkippingAKeyThatCommittedLater`
  (`tests/fu_admitted_answers_test.cpp`) runs EI-S0's reasoning.

- **KG-460. Write skew outside the named units is admitted at both levels, with
  no refusal** (`[quiet-wrong]` for an application that takes `REPEATABLE
  READ` for serializable; verified on `wf-ek` at `ecc238ad9`, where
  `tests/write_skew_census_test.cpp` pins it). Two transactions that each
  check a condition by reading and then write different rows both commit
  where the condition is (1) a lower bound on a group, (2) over two
  relations or a filtered group, (3) the absence of a row over a predicate
  that bounds no tuple key and that no unique index names, or (4) a row
  the writer read without `FOR UPDATE`. This is the standing ruling, not a
  defect of it (`txn.md` §1: no `SERIALIZABLE`; write skew closed by named
  units), and the recipes that close each shape today are in
  `manual/sql/sql.md` §5. **What no declaration covers**: shape 1 where the
  groups differ in size (the complement's one literal bound fits one size;
  only shape 2's locking read remains), and shapes 2 and 4 and shape 3
  outside a unique index, each held by `FOR UPDATE` only while every writer
  follows the recipe. **What is not
  built**: a lower bound on an assertion's group, a share-strength
  locking read (it needs a sixth lock mode, since `S` admits an
  `UPDATE`'s `U`), and a level. The census and what each of the three
  would need are in
  `instructions/v3.6.0/workorder-ek-write-skew-outside-named-units.md` §7.

## Locks

- **KG-065. A write refused by a lock unit waits on that unit's slot, and a wake is
  not a grant.** A refusal on the ask's own unit waits on its slot since
  AX-S2b, one in another unit since AY-S2, and a first encounter with a
  holder between its decide and its release since AY-S3
  (`tests/row_wait_wake_rig_test.cpp`). What stays open, retryable and never
  a wrong answer:
  - **A wake is not a grant.** `TryAcquire` does not queue, so a third
    writer can take the unit between the flip and the re-run; under
    sustained contention the waiter ends at the 1 s fault net naming the
    last holder.
  - **What still polls** has no slot behind it: no lock table, a holder only
    the header names, an assertion's group, and a statement waiting on a
    writer's decide or the read horizon - `PURGE DROPPED COLUMNS`, and an
    `INSERT` naming a declared-Keystone heap's deleted key
    (`heap-and-tuple.md` §4.1c). The
    unique check's busy holder left this list at `f1ce9953`: its busy arm
    probes the named row in `U` (`WaitForRowWriter`, the reverse foreign-key
    walk's probe), so it parks on the wake of the unit the holder writes the
    row under (`index.md` §10.2). A holder that writes the row under no
    unit, which only a dispatcher with no lock table does, still polls.
    **A granted probe - the holder has released - waits for the snapshot
    ceiling** where the holder committed above it, kicked at the marker's
    lift (`foreign-keys.md` §3a; on `worktree-fk-walk-ceiling-wait` from
    `d9f89624`, `RowWaitCeilingRigTest`'s four cells that end at the lift,
    red before it: the three foreign-key cells at the 1 s net, the unique
    cell refused at once; a fifth pins the refusal a ceiling wait gets at
    the net). A holder still in flight when its row's probe is granted
    polls `IsInFlight`; no cell reaches that arm and no writer is known to
    take it.
  - **What a poll costs, measured at `046b09053`** (EE-S0,
    `bench/v3.4.17/results-ee-s0-premise-v3.4.17-220-g046b09053.md`): a
    polled wait ends at the waiter core's next drain tick, every core
    arming the WAL drain at `wal_drain_interval_us` (1 ms by default), so
    cross-core it answers 0.6-0.7 ms later at p50 than a slot-woken wait -
    +630 us for an assertion group's reserver, +573 us for a horizon wait
    on a deleter (that build's row purge; the wait is `heap-and-tuple.md`
    §4.1c's). With the drain off (`wal_drain_interval_us = 0`) the idle
    block's 10 ms ceiling bounds it, and 15 and 11 of 30 of those waits
    ran past 2 ms toward it (4 and 3 past 9 ms). Of the polled arms only those two are reachable with a
    lock table by any writer known. **Neither opens a `sys.lock_waits` row
    or counts in `relation_stats`' `lock_waits`**, which count waits on a
    slot only. On one hot row, eight sessions and 3.6 million waits, none
    ended at the fault net; at 2 ms held inside the transaction a commit
    cost 7 parks and the slowest transaction 344 ms.
  - A holder that never decides costs a cross-core writer the 1 s fault net
    and its defect warning, as a same-core writer pays.

  Re-verified at `f5d310ec` by reading (`TryAcquire` non-queueing, the rig
  cells exist); the unique check's `kBusy` arm at `f1ce9953`, by the four
  `RowWaitWakeRigTest.ABusyUniqueKey*` cells, red before it. Spec:
  `docs/spec/txn.md` §5.

- **KG-067. The per-relation lock header is not built, and its eight-core number
  reproduces BP-H10's** (CP's C3, the order's §3, §8.4). A standing range
  fence costs every point write of the relation one walk of the 64
  partitions: about 1 µs a statement at four cores at CP-S0
  (`bench/v3.4.7/results-cp-s0-premise-v3.4.7-1-gcc54a296.md` §7), against
  a point write whose own floor is about 36 µs (CP-Q12 (a) reads the rule's
  "floor" as the write's). **At eight cores and eight writers, measured at
  `046b09053`** (EE-S0, EE-Q5 (a);
  `bench/v3.4.17/results-ee-s0-premise-v3.4.17-220-g046b09053.md` §5), it
  is **+1.78 µs of server CPU a statement** over an unfenced 12.1 µs, paired
  over 22 blocks (t-interval +0.63 to +2.93 µs), about +15 % against
  BP-H10's +12 %, with 2.4x the partition-latch waits; the client's p50
  does not move outside its block spread at that concurrency. A relation
  header holding its entry and its fences under one latch is the design;
  **under EE-Q5 (a) it is re-proposed as its own item**, and no order for
  it is written. Read at `f5d310ec`; the measurement at `046b09053`.

- **KG-069. A hot row's client-visible refusal is not a lock's.** At CP-S0, eight
  sessions on one row had 7.9 % of their `UPDATE`s refused `TXN_CONFLICT`
  by `txn.md` §5's first-updater-wins - a version committed after the
  statement's snapshot, READ COMMITTED's no-re-read window - while the
  family parked 17 asks and granted every one. No lock cell reaches it and
  the decide slot (CP's C4 design; its order, EE, was abandoned) would not
  either; removing it is a re-read loop, an
  isolation-level change no order has taken (the CP order's §8.5).

- **KG-532. Six settings default on by the operator's word, and the tree
  that carries the new defaults was never built or run.** Written on
  `defaults-on` from `801dae785` (`v3.6.17-29-g801dae785`), by reading
  only. `Expeditor::Config` now defaults `pass_emptied_leaves` and
  `unlink_emptied_leaves` on (BTREE-AB-001), `reclaim_skip_ids` 64
  (TXN-AA-003), `call_yields_to_durable_commit` on (SCHED-AA-001),
  `latch_spin_us` 20 and `lock_wake` `first` (TXN-AA-001), on the
  operator's words of 2026-12-06
  (`instructions/v3.6.0/raft-marks-2026-12-06.md` §2), pushed with the
  suite not executed. What is not known: whether it compiles (three
  edited cells in `tests/config_file_test.cpp`); which cells that open an
  `Expeditor` with a default `Config` pin the earlier defaults (with
  `first` forced at TXN-AA-001-S2, 6 of 6,038 failed, each a cell pinning
  `every`); any reading of the six together at C02. 64 and 20 are CLA's
  values, taken from the orders' own estimates (TXN-AA-003 §0, "G of 16
  to 64"; TXN-AA-001 §8a M1, "20 us") and measured nowhere. What each
  entry below still records stands with the setting on: KG-526 (the
  yield read once, by a switch, server-side), KG-528 (the spin and the
  wake unread at C02), KG-529 to KG-531 (`lock_wake = first`'s three
  residues, now on the default path), KG-520 and BTREE-AB-001's two p99
  cells (one rep an arm, cause unread), and TXN-AA-003's S2, not run. A
  member's own initializer in `CommandDispatcher`, `LockTable`,
  `exec::Budget` and the simulator's options is unchanged: a test or a
  harness that builds those without an `Expeditor` still gets the earlier
  behaviour, and their comments say "off by default" of the member.

- **KG-528. `latch_spin_us` and `lock_wake = first` are built and
  switched off, and neither is read at the cell that judges it.**
  Verified on `wf-txn-aa-001` at `3c0f2d8a8` (TXN-AA-001's close). The
  bounded spin of three latches (S1, default `0`) and the first-waiter wake
  (S2, default `every`) are gated by the full suite only: TXN-AA-001's H1
  to H4 (a window wait under 5 us, C02's throughput and each type's p50
  and p99, lock waits a transaction falling by a fifth, no fault-net
  refusal or deadlock added) are the measurement host's to read at C02
  (`cores = 8`), and the overhead A/B of the closing commit against the
  opening one is not executed (the order's R2). A default moves only on
  that reading and the operator's word (its Q5). Owner:
  `docs/rules/rules.md` §3, `docs/spec/txn.md` §5.
- **KG-529. A statement refused a page drops a lock wait its body
  registered without `DropWake`.** Verified on `wf-txn-aa-001` at
  `3c0f2d8a8`, read, not driven. `StageStatement`'s page-miss rewrite
  (`src/server/command_dispatcher.cpp:1627-1632`) keeps the waits: the
  `write_block` and the relation `lock_wait` are installed after it
  (`:1668`, `:1706`), beside `page_wait`. The page wait runs first and
  its re-run overwrites the outcome whole (`:906`, `:1938`; the streamed
  refusal at `:852`), so either wait's slot - registered on a unit - is
  let go with no `DropWake`. From before TXN-AA-001: under `every` a
  release flips the record and never erases it; only the same
  transaction's grant on the unit (`src/txn/lock_table.cpp:321-323`)
  removes it, until which it keeps the entry and costs a flip and a kick
  a release. Under `lock_wake = first` the next selection on the unit
  erases it (only the table holds its slot,
  `src/txn/lock_table.cpp:698-701`); one flipped before the drop is a
  claim until then: a waiter it holds back waits for that selection, at
  worst the fault net. Never a wrong answer. Owner:
  `docs/spec/txn.md` §5.
- **KG-530. Under `lock_wake = first`, a destroyed parked frame's wake can
  miss its kick.** Verified on `wf-txn-aa-001` at `3c0f2d8a8`, read, not
  driven. `WakeHold`'s destructor calls `DropWake`, which selects again
  and kicks by `CurrentCore()` (`include/kds/txn/lock_table.hpp:1037`,
  `src/txn/lock_table.cpp:479`); destroyed off its reactor, where
  `CurrentCore()` reads 0, a core-0 waiter it flips goes unkicked and
  learns of the flip at its idle block's expiry (`max_idle_block_ms`):
  a delay, never liveness (the park is level-triggered). Owner:
  `docs/spec/txn.md` §5.
- **KG-531. Under `lock_wake = first`, a selection is quadratic in a
  unit's waiters, under its partition latch.** Verified on `wf-txn-aa-001`
  at `3c0f2d8a8`, read, not measured. `WakeAdmissible` tests each unflipped
  waiter against every holder and every flipped waiter
  (`src/txn/lock_table.cpp:690-722`); at C02's 16 terminals that is about
  16 x 16 plus 16 x the holders comparisons a release, unread
  beside the partition latch's waits (KG-528). Owner: `docs/spec/txn.md`
  §5.

## Page reclamation

What BF (`instructions/v3.0.0/workorder-bf-drop-table-page-reclaim.md`)
leaves, each verified on `worktree-drop-table-page-reclaim` at `f2de416c`. A
dropped relation's pages are reclaimed (`drop-table.md` DT1); these are the
pages and the cases it does not reach.

- **KG-074. Pages no root reaches stay leaked.** A reclaim frees what a tombstone's
  roots reach, so these stay allocated for the life of the volume:
  - a page left unlinked by a failed heap growth, btree split or var-heap
    growth;
  - a failed `CREATE INDEX`'s page that its freeing does not reach (BX-Q6
    (b), `index.md` §12): one a failed divide left unlinked, one whose
    frame a writeback held, every page of a tree the guarded walk refused,
    and every page after a crash before the map was written. A create
    refused **after** its tree is logged is not here since BY: its slot is
    owed and an index job reclaims it (BY-R1, BY-R2) - unless the slot's
    best-effort seed itself failed, which leaves the tree no slot names.
    Verified on `reindex-drop-index-reclaim` at `4f55b8a2`;
  - a `CREATE TABLE` that did not stand, in two cases only since DV-S2
    (`instructions/v3.5.0/workorder-dv-unreachable-page-reclaim.md`): one
    that failed before its anchor existed (its root or var-heap page hangs
    from nothing), and one rolled back in the run whose queued reclaim a
    crash lost - the transaction is decided, so the next mount's undo does
    not see it (DV-Q8 (a)). Every other one is reclaimed: queued at its
    transaction's end, or found by the mount's undo (`drop-table.md` DT1).
    Three narrower windows stay: **a crash loser's own index root whose
    image reached the log and whose anchor slot did not** - a heap's
    Keystone index or a primary key's, made by `exec::CreateEmptyIndex`,
    which logs the root's image before `Catalog::CreateIndex` seeds the
    slot, so a log cut between the two leaves one `kIndexLeaf` page the
    anchor does not name (18 pages in DV-S2's sim matrix: 0.05 a 1,000
    ops over its 357,716, which CLA read as under DV-Q1's bar and left;
    every one under `io` faults, where it is 2.57 a 1,000 of those cells'
    7,002 ops - the per-cell rate at which DV-S0 read the create's pages
    over the bar); a crash during a mount after its undo retired the
    `sys.tables` row and before its reclaim ran, since the next mount reads
    the row as already undone; and a create whose anchor the walk refuses.
    Read on `dv-unreachable-page-reclaim` at `8204fbec2`;
  - a refused catalog report's page (WAL, above);
  - a previous run's undo pages (UP4, `txn.md` §4.1);
  - a dropped assertion's Bound Cabin chain;
  - the Waystone pages below.

  **Counted, not swept** (DV, closed narrow): the volume census
  (`sys.volume_census`, `sys-views.md` §6.4a) reports every class above at
  a mount that asks, and nothing frees a page for being unreached - no
  sweep is built (DV-Q7 (a)). DV-S0 measured which classes leak
  (`bench/v3.5.0/results-dv-s0-census-v3.4.17-180-gdb21cbffc.md`): a failed
  growth or split and a refused unique index build leaked 0 pages; **a
  refused catalog report's page, a dropped assertion's chain and an online
  build's root between H2 and H3 were produced by no run**, so their rates
  are unmeasured.
- **KG-075. Every `WAYSTONE OFF`, and every committed `DROP TABLE` that ends an
  opt-in, leaves that row's Waystone pages allocated; a mount no longer
  does.** Since DV-S2 a mount takes its stale directories back before it
  renews them - trail pages freed, interior pages reused as the fresh
  roots (`waystone-concpets.md` §4c) - so a volume no longer grows with
  mounts: 100 mounts of two opted shapes strand 0 pages
  (`VolumeCensusTest.WaystoneMountsStrandNothing`; 900 before). What stays:
  the directory an `OFF` or a drop's end clears (a root and its trails:
  about 8 pages an `OFF` in DV-S0's cell, 9 pages a drop in
  `VolumeCensusTest.ADropTablesEndOfAnOptInStrandsItsDirectory`), freed by
  nothing, because the
  clear runs beside recorders that may hold the old root and a headerless
  id is never freed (DV-Q4'); an interior page a mount took and no row
  needed; and a stale trail page a mount could not free (deferred, or its
  bytes no longer `kWaystone`). A page `WAYSTONE ON` made and did not use
  (a concurrent `ON` rooted the row first, the row was found opted with a
  root, or the write failed) is logged `leaked by WAYSTONE ON`, and a page
  the renewal's second pass did not use `leaked by the mount's renewal`;
  neither is freed. Verified on `dv-unreachable-page-reclaim` at
  `82235ad2c`, the commit that lands DV-S2.
- **KG-076. At `cores > 1`, a reclaim waits for every core's first checkpoint.**
  The durable redo start does not move until every core has published, so
  with `checkpoint_interval_ms = 0` nothing a mount found is freed until a
  clean shutdown's checkpoints. This is BF-R4's stated cost, and BF-S1's
  premise cell is what showed the arm is needed.
- **KG-077. A crash forgets the free list.** After a crash the allocation floor
  hides the run's freed ids below it for the next run; a clean restart
  finds them again. The undo log's recycle list states the same loss.
- **KG-078. A drop committed during a run is freed at the next checkpoints, not at
  once.** Its gate is the durable redo start past its commit, which takes
  a checkpoint that finds the dropped relation's dirty frames written back
  - about two cadence intervals at `cores = 1`, and up to about `cores + 1`
    above one (DH: a core's own run comes every `cores` intervals, `wal.md`
    §11).
- **KG-079. A refused reclaim stays pending.** A reclaim refused - a page reached
  twice by the walk, an unreadable page, a failed free or map sync - leaves
  the tombstone owing for the rest of the run. It is driven again at the
  next mount, and each refusal is counted `reclaim_refused`.
- **KG-080. `SHOW PAGE` of a reused id shows its new owner's bytes.** It reads any
  page id a client names. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-081. BF-R10's per-page owner checks inside a descent, a chain walk and a
  var-heap fetch are not built.** The check is made once per bind instead:
  a relation's anchor and first page must still carry its oid. The
  verifier also checks every remembered location. Neither is the
  authority, which is the replay gate and the statement epoch.
- **KG-082. An orphan Cabin set lives until a restart.** A probe compiled before a
  drop may bank a set of the dropped relation's locations after it, where it
  announces after the drop too (one that announced before it banks nothing,
  `cabin.md` §6). No write compiled after the drop appends to that set, and
  only a stale memo naming that `cabin_id` can reach it. **The statement
  epoch does not cover that**: it gates page reclaim and is asked by no Cabin
  probe (AUDIT_001 24-1). What does is narrower - a foreign key's reverse
  check runs in a transaction whose open id declines every bank, and which
  runs again where the schema word moved before its first intention; a
  `SELECT` mints its snapshot just after it reads the schema word and before
  it compiles, so the drop, the bank and a later write's commit would all
  have to fall between those two, on other cores. Read, not reproduced. A
  store that refused an announce for a dropped `cabin_id` would end both, and
  would have to forget that refusal when a `DROP TABLE` rolls back. A
  rolled-back `CREATE TABLE` whose `CABIN` column observed values leaves
  its set the same way: the rollback retires the
  `sys.cabins` row and nothing forgets the set, but no row names the
  `cabin_id` afterwards and the id is never reissued. Read on
  `fix-rolled-back-cabin` off `f2ef45c1`.
- **KG-083. A tree freed in one pass would pass every cell.** On a volume of one
  map region, a map flush writes the region's one page whole, so the
  per-level syncs matter only to a tree spanning regions - past 65,280
  pages - and no cell builds one.
- **KG-084. A `REINDEX` on a relation whose anchor is full is refused.** The new
  tree needs a slot while the old one's is held until the reclaimer frees
  the old tree (BY-R5), so at `kAnchorMaxIndexEntries` slots the rebuild
  is refused `ResourceExhausted` before any page is built, until the
  reclaimer's jobs remove dropped indexes' slots (`index.md` §12). Verified
  on `reindex-drop-index-reclaim` at `9da66f0e`
  (`AtTheSlotCapARebuildIsRefusedAndTheOldIndexStands`).
- **KG-085. A `REINDEX` whose backfill fails is not tested on its own.** It goes
  through `CREATE INDEX`'s build (BY-R7), whose BX-S6 free is tested
  through a unique build over duplicates; a `REINDEX` cannot meet that
  failure - the old unique index already refused the duplicates - and no
  other backfill failure is reachable by a cell without exhausting the
  pool or the device. Verified on
  `reindex-drop-index-reclaim` at `9da66f0e`.

- **KG-086. A backfill can be refused, or index a stranger, through a recycled undo
  record.** Between `ResolvedForEveryReader`'s check and the read, another
  core's purge can recycle the record, and a new record holding another
  relation's row with the same tuple key passes the backfill's identity
  check: its append is refused `Corruption` or leaves a surplus entry
  readers re-check (IX2). Never a wrong answer; no cell forces the window.
  A build's open DDL keeps its undo to the floor's rule (`txn.md` §4.1);
  `PURGE INDEX`, its driver and the heap slot release walk the same way and
  open none, so for them the window opens once the writer's commit is settled
  (read at `b5540f41e` and the change that added that rule). **Their append
  that fails so** is judged as a failed read is, by whether every reader is
  past the superseding writer. Two refusals stay possible there, retryable
  and never a wrong answer: a stranger's image naming a var-heap value
  already released, and one read past a stranger's delete-mark, which leaves
  the stranger's writer as the one asked about. So does a surplus entry.
  Re-verified at `7dd9b789` (`index.md` §10.1 states the same). Re-read by
  EX-S0 on `wf-ex` at `acbb5b13b`: the backfill's comparison is the tuple
  key's (`src/exec/index_ddl.cpp:383`), an undo record names no relation
  (`txn.md` §3.3), and EX-S1 changed nothing here - telling relations apart
  moves a persisted format (EX-R4).

## Statement scheduling

Verified at `0064d8bd` (BA-S15). Owned by `docs/spec/sched.md` §3 and
`docs/spec/protocol.md` §10.

- **KG-087. Only a `SELECT`'s outermost walk, a write's walk and key loop, a relation-`X` build (or an online `CREATE INDEX`), a `GATHER STATISTICS` and a `PURGE INDEX` yield.**
  The walk yields every `exec::SlicePolicy::pages_per_slice` (64) pages, a
  `CREATE INDEX`, `REINDEX INDEX`, `CREATE ASSERTION` or `CREATE
  TRANSITION` build every 64 relation leaves (`CREATE ASSERTION` and
  `CREATE TRANSITION` since A1 stage 2b, `IndexBuildSliceRigTest`). A
  `GATHER STATISTICS` (CY) and a `PURGE INDEX` (DD) give it back every 16
  leaves (`GatherRun`, `PurgeIndexRun`, each a `BuildRun`; re-read at
  `bf289a82`). A walked `UPDATE` or `DELETE` gives it back every 64
  leaves, and one that finds its rows by keys - a list on the tuple key,
  a unique key named whole, an index its `WHERE` enters, a heap's tuple
  key window (DU), an `OR`'s branches (PLAN-AD-001) - every 64 descents, 16 for an `analytic` session (DT,
  verified at the merge of DT and DU; `sched.md` §3). Nothing else running
  gives its core back:
  - **the collection of a write found through an index**: its index range -
    or each branch of an `OR` in turn, a btree's leaves over a tuple key range
    among them - is read whole, to `max_locks_per_txn` entries, before the
    first row is written and inside one hold;
  - an `INSERT`, of one row or of many (`VALUES` lists, `INSERT ...
    SELECT`): it has no resume path;
  - a write by one key;
  - **the read pass of a write whose `WHERE` holds a subquery**
    (`WriteWalk::CollectTargets`): a whole-relation walk with no cursor,
    so nowhere to stop; the write walk after it is sliced;
  - **every fetch a written row makes under its leaf** - its undo chain, a
    spilled cell, its index entries - and above all **a parent `DELETE`'s
    reverse foreign-key check** (`CheckNoChildrenBeforeDelete`), which
    walks a child relation whole under the parent leaf's exclusive hold:
    no slice boundary splits it, so one row of such a `DELETE` can hold
    its core for a child's whole walk. Named by DT-S0's review; **sized by
    FA-S0** at 10.8 ms to 12.1 ms a deleted parent row over a 400,000-row
    child with no Cabin on its foreign-key column, and left (FA-Q1 (b): what
    stops the core is the walk, wherever it is made; a column Cabin on the
    child's column answers the check by a probe);
  - a locking read's walk (DT-Q7 (a));
  - a tuple key descent, run inline by design, and a key set's descents
    (CU-Q8; "Key sets (CU)" below states the bound);
  - **an index step's collection, and an index step that is not the
    outermost**: since FA-S1 the outermost index step gives its core back
    every 1,024 of the descents that resolve its rows (256 for an
    `analytic` session; `exec::SlicePolicy::descents_per_slice`), and the
    entries of its range are still collected whole before the first descent
    (verified at `8c1b97995`, at 256 descents a slice: 19.0 ms to 28.0 ms a
    hold down to 1.5 ms to 4.4 ms for 50,000 rows; the hold is not
    re-measured at 1,024, where a hot slice is about four times as long);
  - a join's inner walk under one outer page.

  Each holds its core until it ends or `exec::Budget` stops it. 64 is
  BA-Q11's value, not re-measured in BA-S15, and not re-measured for a
  write: a write walk's slice is a `SELECT`'s by DT-Q2 (a), and a slice of
  leaves whose every row is written costs more than one that is read.
- **KG-461. A walked write's CPU moved 12 % with 20 bytes of its frame, and nobody
  knows why** (FA's close, `bench/v3.5.2/results-fa-close-v3.5.2-14-g8c1b97995.md`
  §11 to §13). With FA-S2's slice clock carried in `WalkSlice`, a walked
  `UPDATE` matching nothing cost +12 % to +14 % CPU at `cores = 4` on every
  core but core 0 - same polls, same counters, the time inside the poll - and
  taking the walk's time check out did not remove it; with the clock a
  member of the dispatcher (`8cc42322c`) it read zero, and with that member
  declared last (`b9ccf671a`) the point writes read inside the control's
  spread, where `8cc42322c` had read an `INSERT` 3 % above it. **The cause is
  a hypothesis** - where a walk's scratch sits on its thread's stack - that
  the host, which has no profiler, could not test, and the last step is not
  separable from the placement of one binary copy against another (1.3 % to
  4.1 % on the point shapes). **So a change to `WalkSlice`, to `WriteWalk`'s
  members or to the dispatcher's member order is a change to measure on a
  peer core**, and a same-binary control is owed beside any reading under
  about 4 %. Verified on `fa-what-still-stops-a-core` at `b9ccf671a`.
- **KG-088. What a write's pause costs and what it can refuse** (DT, verified at
  `6e43ec8c0`; `instructions/v3.5.0/workorder-dt-write-path-yield.md`
  §7):
  - **each resume parses and compiles the statement again**, resolves its
    foreign-key parents again and, on a btree, descends to its place and
    passes over the last leaf it finished. **Priced at the close**
    (`bench/v3.5.0/results-dt-close-v3.4.17-154-g6e43ec8c0.md`, `cores =
    1`, `relaxed`, one host): a keyless walked `UPDATE` writing 100 rows
    of 100,000 costs **+212.5 µs of server CPU (+6.4 %) on a btree**
    against `60dc593af`, in 15 of 15 rounds, and -77.3 µs (-2.4 %) on a
    heap, whose walk no longer dirties the pages it writes nothing in.
    How much of the btree's figure is the pause and how much the look
    below was not separated. A walk under one slice and a write by one
    key pay nothing (DT-R4: the eight point statements are -10 ns to
    -240 ns against the same base, its control within 50 ns);
  - **a write walk reads a leaf twice where it writes it**: the look under
    a shared hold, then the write fetch (`sched.md` §3). A leaf it writes
    costs one more fetch and stage 1 again for its rows up to the first
    that qualifies - at worst every row, where the one qualifying row is
    the leaf's last. Not skipped at the visit by what the look found: a
    slot is not a row across an in-place compaction. **Its worst case is
    not measured**: a walk whose written rows are spread over every leaf
    (the close's relation admits no such predicate without a reload);
  - **a long write walk's pages are now the checkpoint's between two
    slices, and each page it copies is imaged again at its next write**
    (`wal.md` §10). Before DT a walk held its core and the cadence
    checkpoint did not run during it. Measured at the close on a walk
    writing the same 7,150 leaves about 70 times in 20 s: 57,094 to
    64,001 page images in the window where `60dc593af` logs 1,152 to
    3,584, and **9 % to 21 % more WAL a walk**. The same window's WAL
    sync-gate wait is 1.4 s to 1.5 s against 5.8 s to 6.3 s and no walk
    passes 1 s where 9 to 11 did; that the checkpoint's run is what lets
    the log recycle was not isolated;
  - **a co-located read still waits about 50 ms at p99 beside a walk that
    writes 50,000 rows** (50.9 ms and 51.1 ms; 0.66 s and 3.39 s at
    `60dc593af`; 0.32 ms to 0.37 ms beside a walk that writes nothing).
    **Not located**: the window holds 117 holds of 10 ms or more outside
    a run, the longest 50.6 ms, against 68 commits and 1.36 s of log-roll
    holds (22.3 ms the longest); no wait event accounts for it. A
    per-poll attribution of `sched_hold_out_run` would say whether it is
    the statement's end;
  - **not measured at the close**: `cores > 1`, `strict`, an `analytic`
    session's 16-leaf slice, a write driven by a list, a cancel's latency
    at the pause, a pool smaller than the relation, a heap as the long
    walk's target;
  - **the relation's `IX` is asked before the first pause** (DT-R7), so a
    walk that claimed no row holds it to its decide from there, and the
    first-intention memo check runs there: a catalog write between the
    statement's resolution and its first pause re-runs it, or under the
    synchronous `Dispatch` answers `TXN_CONFLICT`; a transaction at
    `max_locks_per_txn` that claimed nothing is refused at its first
    pause;
  - **a subquery's relation dropped or renamed between two slices refuses
    the statement mid-walk**, as it did at a held row's park: the resume
    resolves it again and nothing holds it across the pause;
  - **a heap key loop whose descent declines after a pause is refused
    `TXN_CONFLICT`** though it may have written nothing
    (`WriteWalk::DescentDeclined` reads a resume as "rows were offered"):
    a refusal, never a wrong answer, and no cell forces a declined descent
    there;
  - **a cancelled write is not logged as a statement**: the log gets
    `RefuseParkedWrite`'s warning, with no statement text.
- **KG-089. A write's page miss still stops its core: DT measured it and built
  nothing for it** (DT-S0, `bench/v3.5.0/results-dt-s0-premise-v3.4.17-150-g60dc593af.md`,
  measured at `60dc593af`). On that host - a device whose probe p50 is
  47 µs - a cold point `UPDATE` holds the reactor 87 µs to 91 µs a read
  on average, p99 in [256, 512) µs, 27 % to 28 % of the core at 2,000
  writes a second, and the co-located sessions' p95 rises from 0.40 ms to
  1.5 ms to 2.0 ms while their p99 does not move against the same writers
  with no device in the path. DT-Q1's bar read p99 and stopped the
  run-again and the cold-leaf park there. **One host, one rate, `cores =
  1`, `relaxed`**: on a device as slow as DE-S0's (463 µs a read) one read
  is near the bar. **Since FA-S2 a write's slice ends at its time as well
  as at its count** (`exec::SliceClock`, FA-Q2 as revised): the walk asks
  the clock every 8 leaves or descents and a slice older than 2 ms ends at
  its next boundary - 2 ms and up to 8 leaves for a resumed slice, 8
  leaves, 2 ms and up to 8 more for a statement's first, so an `analytic`
  session's first slice of 16 is its count's alone. **Each read still stops
  its core for its own length** - the cold-page park is not built, and in
  FA-S0's cold cell one read took up to 24 ms beside the cell's dropper -
  and a slice cut by its time costs the write a resume (a parse, a compile
  and a descent). **No cell shows the time bound**: FA-S2's cold walked
  write held its reactor up to 25 ms to 26 ms in either arm, single stalled
  reads. Re-read on `fa-what-still-stops-a-core` at `8c1b97995`.
  The census an order for the park would start from is DT's §7 (Census B
  and C). **A read sent ahead takes most misses off the write where the key is
  known** (IO-AE-001-S1, `bench/v3.7.11/results-io-ae-001-s1-v3.7.11-81-g1b118220b.md`,
  `DEV-GATED` once a mount, `relaxed`, 4 cores, medians of three): a writer's p50 falls from 829 to 347 us at 8 cold keys a
  batch and from 5,216 to 1,294 at 64, asked by `SELECT` over eight connections 100
  device reads ahead.
  At 8 keys the point readers beside the writer paid in their p50 in both pairs
  whose base did not stall, back to back. A verb for it, `WARM`, is an option a
  server may switch on (IO-AE-001, `page.md` §12.3); a write's own miss still
  stops its core.
- **KG-090. Three things DT-S0's measurement met and nobody owns** (measured at
  `60dc593af`, the same file):
  - the co-located sessions' p99 is near 5 ms beside 2,000 point
    `UPDATE`s a second with the page cache answering - no device wait,
    cause not attributed;
  - a walked `UPDATE` that matches no row still commits and takes 2.7
    times a `SELECT` walk's time (121 ms against 45 ms over 128,960 pages
    at `6e43ec8c0`). The 1.05 MB of WAL a walk it appended there was the
    images of leaves it fetched for writing and wrote nothing in: 0 at
    `6e43ec8c0`, where it looks first (DT);
  - a walked `UPDATE` under a pool a quarter of its relation, the page
    cache kept from answering, was refused five times `buffer pool full
    ... 32768 resident (0 pinned, 32753 dirty), nothing reclaimable`
    before the cell's memory limit killed the server. One attempt, not
    repeated (DX's subject).
  FM-S3 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s3-v3.5.3-261-gf7d1a2687.md`): each item given an owner - (1) a candidate, the run queue's wait (`sched.md`, FZ's written order); (2) `sched.md` §3's walked write: at 30,000 rows a walked `UPDATE` matching no row costs 1.98 and 2.57 times the `SELECT` walk (8 of 8 rounds each) and logs 64 bytes, a begin and an end record, no leaf image - its time half stands, not located; (3) `eviction.md` §3.3, DX's drain (not re-run).
- **KG-091. A `DELETE` on a relation with an assertion opens no no-refuse window
  between its reservation and its undo record** (read at `60dc593af`,
  `DeleteInner`'s `mark`; DT-S0's review). Read: a refusal at the undo
  append fails the statement and the transaction's abort gives the
  reservation back, so nothing is left half done. That abort is why DX-S2's
  re-run is withheld from an explicit transaction holding a reservation
  (`eviction.md` §3.3): re-run unpoisoned, the `DELETE` would reserve the
  departure a second time and its `COMMIT` keep both. **Unverified**: no cell
  refuses that append; a pool at its floor under a `DELETE` on an asserted
  relation, with the append's fetch failed, would check it.
- **KG-462. A page read still stops its core for every reader but three** (DE,
  verified at `1942cb9a`; the third FA-S2's; `page.md` §12). A read that
  would have to wait for the device leaves the reactor only for a statement
  that is itself a plain `SELECT` whose head is a descent run inline, for a
  `SELECT`'s outermost walk awaited on a reactor, and for its outermost
  reverse walk's descent. A blocking `pread` on the reactor,
  for the device's whole time, is still what these make:
  - a write and its read phase - an `UPDATE`'s or `DELETE`'s locate, an
    `INSERT`'s descent, a foreign-key or unique check (DE-Q7 (a): an issued
    key's first page write comes before its descent, and a write path's
    callers recover from a failed fetch in ways a refusal cannot pass
    through);
  - a locking read, a `SELECT` run inside another statement, a traced
    (`ANALYZE`) `SELECT`, a walk the query layer or a write's subquery
    drives to its end where it stands;
  - a walk's own descent to its first leaf (`BtreeSeekLeaf`,
    `BtreeLeftmostLeaf`), and every fetch under a walk's leaf - an undo
    chain, a spilled value, an index walk's base fetch, a join's inner step;
  - a build's walk, `GATHER STATISTICS`, recovery and every background
    task.

  **Narrowed by IO-AF-001, not shortened** (`page.md` §12.1, on by default since
  its close): an index step's base fetches, a key set's and a write's locate have
  the pages of their later rows asked for ahead, so fewer of their reads find the
  device still to wait for. One that does stops its core as above. Not reached: a
  join's inner probe by key, an ordered index run, a Cabin's set, an `INSERT`'s
  descent, a foreign-key or unique check, a heap's rows under a key set or a
  write.
- **KG-093. What the read that leaves costs, and where it stops** (DE, verified at
  `1942cb9a`):
  - a descent's statement is **run again from its head** for each page it
    is refused, at most eight times (`CommandDispatcher::kMaxMissReruns`)
    and inside the fault net; after either, and after a cancel, it reads
    the rest synchronously. A head with more cold pages than eight - a
    probe into a cold inner relation - blocks its core for the
    remainder, as before DE; a long key set asks for its later pages at each refusal
    (`page.md` §12.1), and a statement of 64 cold keys parks one to four times
    where it parked eight and then blocked (IO-AF-001-S4, 16 pages, by how loaded the host was). Each run is parsed and compiled again, and
    `sys.statement_stats`' per-shape page reads and rows count the
    discarded runs, as BA-S14's re-runs do;
  - **the page parks and every other wait of the statement share one
    deadline**: a `SELECT` that spent the fault net parked on pages and then
    meets a relation wait (a DDL's `X`) is refused `TxnConflict` at once,
    sooner than before DE;
  - a park's deadline, like every wait's, is read when the reactor turns:
    on an otherwise idle core it is late by up to `max_idle_block_ms`;
  - the path rests on the operating system's page cache: the reader's
    thread leaves the page there and the statement's next fetch copies it.
    Under memory pressure that drops the page in between, that fetch waits
    for the device on the reactor after all - a slow read, never a wrong
    one. `O_DIRECT` is not built, and with it this path would leave nothing
    behind;
  - **one `SELECT` of a long key set did not take its reads off the core** before
    the window (`read_ahead_pages`), and has not been read in this form since: before batches of 64 cold keys it left 7,153 page reads on a core in a slice of
    4 s where nothing sent ahead left 7,240, and the same keys shared over eight
    connections 2,337 (medians of three)
    (IO-AE-001-S1, `bench/v3.7.11/results-io-ae-001-s1-v3.7.11-81-g1b118220b.md`);
  - **the refused `RWF_NOWAIT` read itself starts the device's read**, on the
    ukjin host's kernel and xfs: 64 cold pages, all refused, were all served
    from the operating system's cache 0.5 to 1.1 ms later with nothing else
    asking (IO-AE-001-S4, `nowait.py` in `bench/v3.7.11/archive/io-ae-001-s4/`).
    The disk queue then asks for a page already under way; whether the device
    reads it twice was not measured. Not read on another kernel or file system, and no code relies on it;
  - on a file system whose `RWF_NOWAIT` can answer "would wait" for a lock
    rather than for the device (XFS's inode lock), a statement is parked
    that need not have been. ext4 is what was measured;
  - `ThreadDiskQueue::kPageReadThreads` (B-thread, IO-AA-001-S2) is 4,
    `[provisional]` (IO-AA-001-R7): no engine cell has priced another
    number, and reads past four in flight queue behind them. IO-AA-001-S1's
    standalone spike read four threads plateau near 31,000 8 KiB reads/s on
    the host's NVMe from depth 8 on, where one ring reached 54,000 to
    117,000 (`bench/v3.6.5/results-io-aa-001-s1-v3.6.5-44-gecd79c56b.md`);
  - at `cores = 1` the instance now runs the reader's threads and core 0
    has a wake descriptor in its readiness set, the two departures from
    "build nothing at one core" DE-Q14 names;
  - B-ring (`disk_queue = ring`, IO-AA-001-S3) is off by default:
    `RingDiskQueue::kRingDepth` is 32 a core, `[PROPOSED]` from S1's
    spike, and no cell has priced another depth or a full queue under load
    (`disk_queue_full` read 0 in every S4 cell). IO-AA-001-S4 read it on
    DE's rig (`bench/v3.6.5/results-io-aa-001-s4-v3.6.5-47-g765451c59.md`):
    a miss parks 34 to 44 % less than under B-thread, and costs its core 8
    to 12 µs more CPU than the opening commit's (H3 refuted: the read's
    system calls move onto the asking core); at rest it reads inside the
    opening commit's floor in 5 of 6 rounds (H4, narrow), though at the
    close's rest cell it read above the opening commit in 5 of 6 paired
    rounds (+10 % on the mean, inside the cell's spread). Whether B-ring
    becomes the default is the operator's, unasked; inside a container's
    default policy the kernel refuses the queue (S0) and B-thread runs;
  - B-thread at rest at `cores = 1` costs core 0 at most 4.3 % (95 %) more CPU
    than the opening commit (20 paired rounds of a resident cell, T - O
    mean -14.0 ms over 10 s, 95 % interval -46.7 to +18.7 ms,
    `bench/v3.6.5/results-io-aa-001-close-v3.6.5-48-g8b97db594.md`); S4's
    +15 to +27 % in 3 rounds is not the arm's. B-ring at rest is read on
    six rounds only (interval -8 % to +28 %), so R8 at rest is open for
    `ring`. The cell reads at two levels in every arm, unexplained; a cell
    holding core 0 out of its idle states would separate them.
    Verified at `wf-io-aa-001` `8b97db594`.

- **KG-094. What DE costs work that never misses** (measured at the close and its
  spike, `bench/v3.4.14/results-de-close-v3.4.14-6-g1942cb9a.md`; A is
  `35086008`, the commit DE opened from):
  - a resident point `SELECT` at `cores = 1` costs about 0.2 to 0.4 us more
    server CPU a statement at the closing code than at A (medians of four
    server lifetimes, 20 to 24 us a statement; +0.33 to +0.66 us at
    `1942cb9a`), where two servers of A's own binary differ by -0.18 to
    +0.02 us and a single lifetime by up to 0.6 us. A build with no page
    reader, no arm and no one-core wake table carries the same, so it is
    not those; it is not separated from DE's per-statement code - the
    refusal's admission test, the note's read, a larger `DispatchOutcome`
    and `SelectRun` - or from binary layout, on a host with no PMU;
  - a resident walk read 8 % fewer pages a second at `1942cb9a` than at A;
    at the closing code it is within about 1 % (two runs each, ranges
    overlapping). What the 8 % was is not isolated;
  - a cold point `SELECT` that parks is itself 2 to 3 % slower at its p50
    (+13 to +21 us of about 640 us) than when it blocked its core, and
    spends 41 to 49 us more CPU: the refused run, the wake and the run
    after it;
  - `pool_misses` counts a refused fetch and the fetch after it, so it is
    about two a cold read where a read parks, not one; `io.page_read` is
    still one a device read.

  Not covered: a `tsan` build of `tests/de_page_read_rig_test.cpp`; the
  park's own `io.page_read` count on a reactor (the synchronous loop's is
  pinned); a re-run over a real KWP sink (a counting session sink pins the
  rewind); a session closed while its read is in flight.
- **KG-095. A yielding build still stalls its core at a WAL segment roll.** A
  roll holds the append latch across its sync (the WAL entry above), and a
  build that logs per row - `CREATE ASSERTION`'s `ASSERT_BUILD`, about 129 B
  a row - crosses segments inside a slice: at 1,000,000 rows on `cores = 1`
  its two rolls held a same-core point read 529 and 540 ms, where every
  other probe was answered within a slice (`CREATE INDEX` logs its tree
  only at the end; `bench/v3.4.0/results-a1-close-v3.4.0-11-gf53e62db.md`
  §7). The slice bounds everything but the roll.
- **KG-096. A live build's waiters can still meet the fault net.** A relation-`X`
  build's waiters on other cores are not refused at the fault net while
  it advances (`txn.md` §5, `holder_progress.hpp`).
  A build advances only while its core runs it, so a co-located statement
  that does not yield, or many sliced statements queued on that core, can
  leave it silent past the net, and its waiters on other cores are then
  refused `TXN_CONFLICT` though the build is live. A rename registers and
  never advances, so its waiters always have the plain net.
  `CREATE ASSERTION`'s and `CREATE TRANSITION`'s waiters each have a
  fault-net cell since EZ-S4 on `wf-ez`
  (`DdlFenceRigTest.AWriterOnAPeerOutlivesTheFaultNetBehindACreate{Assertion,Transition}OnCoreZero`);
  the window above - a build its own core leaves silent past the net -
  is what stands.
  **The assertion cell's 20 ms net is a statement about the host's
  speed**: on an Android host under PRoot (Debug, verified at
  `b838f688d`) `CREATE ASSERTION`'s build is silent longer than the net
  with nothing co-located, and the cell's writer is refused 11 runs of 11
  at a 20 or 30 ms net, granted at 40 to 320 ms run alone, and refused
  again at 40 ms beside another process's load. Where in the build the
  silence lies (its walk reports per leaf and per row; what follows the
  last row reports nothing) was not located. On the same host at
  `5f644224c` (TOOL-AA-001's close, a 100 ms net set only in an
  uncommitted host shim), the cell was refused once inside the full
  suite at `-j4` and granted 3 runs of 3 at `-j1`; even 100 ms is not a
  bound there under load.
  Not covered: an assertion adopted after a real
  yield with a checkpoint between its slices: `AssertionPublishRigTest`'s
  relations fit one slice, so its publish seam runs in a tail that never
  yielded.
- **KG-097. A cancel is observed only where a walk - a `SELECT`'s or a write's -
  or a build run (a relation-`X` build, `GATHER STATISTICS`, `PURGE
  INDEX`) yields, or at the next frame** (a write's since DT, verified at
  `6e43ec8c0`). An `INSERT`, a write by one key, and a write walk or key
  loop shorter than one slice that `C_CANCEL` or a closing connection asks
  to stop run to their end, and the cancel then refuses the session's next
  frame. So a dropped connection can still find such a write applied. No
  cell drives a write's cancel over the wire: the cells set the session's
  flag, which is what both set. FB-Q2 (a) keeps this rule: a statement
  gains the cancel where it gains a yield, and `protocol.md` §10 lists
  what does not yield; no write's cancel is undone after the fact.
- **KG-098. A core holds at most 4,096 suspended walks** (256 before FB-S1).
  Each holds one of its manager's `txn::kMaxRegisteredReaders` reader-lease
  slots across its suspensions. The 4,097th walk suspended at once on one
  core is refused `OutOfSpace` at its head (cell at the edge:
  `TxnManagerTest.SlotExhaustionIsOutOfSpaceAndAReleaseReopensIt`, on
  `wf-fb`).
- **KG-099. What the suite does not cover:**
  - **A `strict` commit beside a suspended walk.** A deferred commit now
    names its `DispatchAsync` call, and that fix is covered by reading
    only.
  - **`C_CANCEL` end to end through `TcpServer`.** Registration,
    unregistration at close and at `Detach`, and capability negotiation
    are covered by reading only. The cells drive `KwpSession` and the
    registry directly.
  - **The teardown cell kills its mutant only under AddressSanitizer**, so
    only outside the push gate.
    `WalkSliceRigTest.ACoreTornDownWithAWalkBetweenSlicesReleasesItFirst`
    passes in Debug with `Scheduler::DiscardTasks`'s call removed; under
    BS-S1's `asan` configuration, which the nightly runs (`scripts/bs/`),
    the mutant dies of a heap-use-after-free 5 runs in 5 (verified on
    `bs-test-hardening` at `0e9ea02e`).

- **KG-479. An idle reactor wakes every millisecond.** On `wf-fn` at
  `a25bdd434`, 2026-12-01
  (`bench/v3.5.3/results-fn-s4-kernel-time-16-cores-v3.5.3-155-g2646468ef.md`):
  every `epoll_wait` of an idle server asks a 1 ms or a 0 ms timeout, about
  1,850 calls a second a reactor, though `max_idle_block_ms` is 10
  (`include/kds/sched/scheduler.hpp:78`); with no tracer an idle server
  uses 18 % of one CPU at 16 cores, 5.8 % at 4 and 2 % at 1. A timer is due
  within a millisecond at every wake; every core arms a
  `wal_drain_interval_ns` timer (`src/server/core_runtime.cpp:434`), and
  on `wf-fn` at `78fe5c7a2` (the same engine) `perf` reads
  `wal::WalManager::DrainOnce` on the idle wakes (FN-S4a,
  `results-fn-s4a-kernel-time-by-symbol-v3.5.3-177-g78fe5c7a2.md`: 2,050
  samples in 10 s, about 21 % of a CPU at 16 cores, `epoll_wait` 39 to 45 %
  of it); that it is the only millisecond timer is unverified (a count of
  firings by owner would say). Cost only.
- **KG-480. The build names one thread, the WAL writer.** Every other
  thread of `kds_server` reads `kds_server` in `/proc/<pid>/task/*/comm`
  (24 threads at 16 cores), so a reactor, the page reader's threads and
  the data-sync thread are told apart by their CPU amount alone and a
  profile cannot be read by their role. The WAL writer's thread reads
  `kds-wal-writer` since GC-S1 (`src/wal/writer.cpp`, `WalWriter::Run`).
  Verified at `a25bdd434`, the writer's name at GC-S1's commit. `perf` is
  on the bench host since 2026-12-01 (the operator's); FN-S4a's profile is
  read by CPU type and by symbol, not by thread.
- **KG-482. A third of the 16-core server's system-call time is `futex`
  and `sched_yield`, and the latch behind them is not named.** On `wf-fn`
  at `78fe5c7a2` (the engine `a25bdd434`'s), 2026-12-01
  (`bench/v3.5.3/results-fn-s4a-kernel-time-by-symbol-v3.5.3-177-g78fe5c7a2.md`,
  one run): scenario 5's mix at 16 cores, 8 terminals, `relaxed`, with 4
  row lock waits in the mix - 46 % of the server's CPU is system time; of
  the E-cores' cycles `sendto` is 16.8 %, `futex` 8.0 %, `epoll_wait` 6.2 %
  and `sched_yield` 6.1 % (P-cores: 12.6, 9.2, 6.9 and 2.2 %). Seven of
  the eight busy reactors ran on E-cores. The reports carry no call
  chains (the build has no frame pointers), so which of the engine's
  yield and latch sites is hot is unverified; a frame-pointer build or
  `perf record --call-graph lbr` would say. Cost only.
  **The yield is named** (GC-S2, `wf-gc` at `2d51e0c86`, 2026-12-02,
  `bench/v3.5.3/results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`, "The yield (H6)", one profiled cell of the same shape with frame
  pointers): 15.8 % of the server's samples are under a `sched_yield`,
  and 11,112 of those 11,151 are called from
  `DevicePageStore::PinFrameAndRelease` under `FetchAndPin` - the page
  latch's wait, which spins and then yields
  (`include/kds/storage/page_latch.hpp`, `AcquirePageLatch`); the log's
  flush holds 3. Which pages, and whose hold they wait for, is not
  established: the cell's terminals share scenario 5's warehouse and
  district rows. The `futex` half is still unnamed. Cost only.
- **KG-498. A parked `group` commit waits through two device syncs, and
  `w1_drain` and `w2_flush`, the spans a change to the flush works on,
  are 0.0 to 0.2 % and 0.0 to 0.1 % of the wait in GC-S2's cells (0.8 and
  1.3 % for `w2_flush` in two of the close's cells, on a busier host), so
  a change to the flush has at most that to take off (none was tried,
  GC-R1).** On `wf-gc` at `2ea8e01b1`,
  2026-12-02 (`bench/v3.5.3/results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`; scenario 5, `group`, 1, 4 and 8 cores, 8 and 32
  terminals, one run a cell): 88 to 94 % of the parked commits wait until
  two device syncs have ended - one that ended without covering their
  record, then the one that covered it - so `w3_sync_wait` is 42.8 to
  60.0 % of the wait and `w4_sync` 39.3 to 56.1 %, and everything the
  engine does between the park and the resume outside a sync (`w1_drain`,
  `w2_flush`, `w5_resume`) is 0.7 to 1.1 %. The wait is carried by the
  long syncs: 2 to 8 % of them last 8.2 to 16.4 ms and carry 17 to 36 % of
  the syncs' time, and under half a percent last 262 ms and over and carry
  17 to 26 %. Why a sync is that long - what it has to write, what else
  the device is doing - is not established; the cells share a device with
  the data file and with other sessions' builds. GC spiked none of its
  three candidates (GC-R1). Not measured: a cell with nothing but the
  commit in it, `strict`, `relaxed`, 32 warehouses. Cost only.

  **Restated by GE** on `wf-ge` at `3ddad5856`, 2026-12-02
  (`bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`;
  scenario 5, `group`, 32 terminals at 4 and 8 cores, one host, one
  device): **the two syncs are the device's, and why a sync is long is
  parted into three classes by its length.** With the log on tmpfs
  `w3_sync_wait` + `w4_sync` is 0 to 20 µs a commit against 4,632 to
  9,075 µs on the device, at 1.39 to 1.90 times the rate. On the device 83
  to 90 % of the two spans is spent in events of 8.2 ms and over (an
  estimate from buckets), behind 1.9 to 2.9 % of the log's syncs: 8.2 to
  16.4 ms, 38 to 48 %, the device's own cache flush (KG-507); 262 ms and
  over, 20 to 30 %, the next segment's body built on the log's device
  (KG-506); 16.4 to 262 ms, 16 to 21 %, 67 to 90 % of whose log syncs
  begin beside a data-file sync (KG-508). A class is the commit's own
  wait and the classes are not exclusive. **A second sync in flight and a
  write durable at its return were not spiked** (GE-R1): what either can
  shorten is the events under 8.2 ms, at most 14.8 to 24.7 % of the two
  spans, and an `RWF_DSYNC` write took a write's and an `fdatasync`'s
  time. The reading that `w3_sync_wait` is the length-weighted rest of the
  sync in flight is refuted (4.3 to 13.6 times the measurement in GE-S2's
  cells; 8.5 to 19 times on GC-S2's archive,
  `instructions/v3.6.0/ge-s0-census.md`). Still not
  measured: a cell with nothing but the commit in it, `strict`,
  `relaxed`, 32 warehouses.
- **KG-499. At one core confined to one CPU the WAL writer waits 2.9 ms a
  sync for the reactor's CPU.** Same file and commit, cell `c1-t32` (the
  first pass at `2d51e0c86` reads 2,859 µs, 62 %): with `cores = 1` and the
  server's threads held to one CPU, the writer's thread made 4,659 of the
  cell's 4,686 syncs (FA's policy gives them to it once a sync passes
  5 ms) and waited on the run queue 2,877 µs a sync, 66 % of that cell's
  `w3_sync_wait` and half of its 5,739 µs "sync", which is timed from the
  writer's call to its return - so the sync reads slow, and the policy
  that reads it keeps the writer syncing. A server with a second CPU for
  the writer is not measured. FA-S4's policy is not re-opened by GC
  (GC-Q9 (a)). Cost only.

  **Restated by GE** on `wf-ge` at `3ddad5856`, 2026-12-02: **a CPU of
  its own for the writer does not shorten the wait for the sync in
  flight.** With the writer's thread on a second CPU at `cores = 1`
  (`c1-t32`, one run;
  `bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`)
  `w3_sync_wait` is 4,147 µs against 3,510 and 4,376 µs without it,
  `w4_sync` is down 69 % and the rate is unchanged. **And at one core
  shorter syncs did not raise the rate**: a measurement arm that built no
  segment body (KG-506) took 73.1 % off the two spans there and the rate
  fell 26.0 % (2,960 to 2,190 tps, two runs an arm), the commit's p99 at
  61.3 ms against 32.7, the log synced 5.8 and 7.3 times as often and
  3,196 and 7,632 of those syncs inline on the reactor against 51 and 96
  (`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`).
  The cause is not determined; FA-S4's inline policy is one candidate and
  was not re-opened by GE (GE-Q5 (a)).

  **Restated by GF** on `wf-gf` at `65bc610ee`, 2026-12-03
  (`bench/v3.6.2/results-gf-s2-one-core-writer-placement-v3.6.2-35-ga87902f51.md`:
  12 cells at one core, `group`, 32 terminals, A (the binary of
  `8a5b2fb88`) and GE-S3's arm (a spike binary of `36c60e45c`, never
  merged), three runs each with the writer's thread on CPU 1 and three
  as built, the device probed before every cell;
  `bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`):
  **the arm's one-core fall still has no cause, and a commit's wait cut
  in part bought no rate at one core.**
  - **In the base binary a CPU of its own for the writer took 43 % off
    the two spans and the rate did not rise** (7,788 to 4,471 µs and
    2,950 to 2,862 tps, on the means of three runs; every run's spans
    with the placement are under every run's without, and the rates
    overlap). Nearly all of it is `w4_sync` (4,283 to 1,173 µs on the
    means; `w3_sync_wait` 3,505 to 3,298 µs), as in GE's restatement
    above. The writer's wait for a CPU went from 12.5 to 17.4 s of a
    27 s window to 0.02 to 0.03 s, in both binaries. The time a commit no
    longer waited reappears as lock wait (354 to 1,381 µs an operation on
    the means) and run-queue wait (1,130 to 2,576 µs). GE-S2's one run of
    that placement read the same way.
  - **The log's I/O still bounds the rate**: GE-S2's floor, the log on
    tmpfs with the two spans at 0 µs, ran the shape at 3,947 tps against
    2,838 tps. No one-core cell of GF-S2 has spans between 517 µs and
    0 µs with a rate over A's, so where the bound lies between them is
    not read.
  - **The arm's mean rate is under A's in three passes**: -26.0 % (GE-S3),
    -23.3 % (GF-S1, one run an arm), -13.5 % (GF-S2), and -12.7 % with
    the writer on CPU 1. On runs GF-S2 is mixed: one arm run of three as
    built, and two of three with the placement, are under A's lowest run
    less the A/A spread.
  - **The inline sync (H1) is not determined**: GF-S1's arm cell showed
    the whole signature (p50 1.9 times, lock wait 8 times, run-queue wait
    2.7 times A's) with 26 of its 38,505 syncs inline, and both cells
    meant to turn the policy off are void by the plan's own test.
    **The hand-off on the reactor's CPU (H1b) is not determined** by the
    rules written before GF-S2's pass; beside the rules, the placement
    removed the writer's wait and the arm's mean deficit did not move.
  - **[hypothesis] H1c**: in the arm's low band (three cells of six,
    2,201 to 2,355 tps, the cells whose commits waited least) the
    reactor's thread is blocked off its CPU while sessions are ready.
    Its one written test does not refute it, on three cells: 12.42 to
    13.32 s blocked of 27 s against 9.07 to 11.76 s in A's six. Where
    the thread sleeps is not read; that needs the scheduler's
    tracepoints, which are root's on the bench host. What puts a cell in
    the low band is not read either.

  FA-S4's policy is unchanged by GF (GF-Q2 carries no mark). Not run at
  one core: `strict` and `relaxed`. No open order owns this entry.
- **KG-500. `sys.commit_wait_spans` loses a commit that waits longer than
  the log's writes take to fill its ring.** A ring holds 16,384 events
  (`CommitSpanLog::kEntries`) and a commit reads the event of its own
  write at its resume: at the 9,800 to 24,400 device writes a second
  GC-S2's second pass measured in scenario 5, a commit that waits more
  than 0.7 to 1.7 s is counted `unattributed`, with its time, and never
  booked from another's event (the comment at `kEntries` carries these
  figures since `a20f3c1cc`; it read "12,000 to 24,000" and "0.7 to
  1.4 s" before).
  The second pass's four cells booked every commit; the same cells show
  device syncs of half a second and over, so a cell with more writes a
  second or a slower device will show some. `syncs_waited_1` holds two
  cases the count does not part (a covering sync begun after the write;
  one noted before the park and published after). The spans' cost was
  looked for at GC's close and not seen above the run's resolution: server
  CPU an operation moved -6.5 to +0.7 % between the arms of a pair, so a
  cost under about 7 % is not excluded
  (`bench/v3.5.3/results-gc-close-commit-spans-overhead-v3.5.3-283-g2ea8e01b1.md`).
  Reporting only.
- **KG-510. GE-S1's counter read 2.3 to 4.5 % more server CPU an
  operation at 4 cores in three plain pairs of four; with its `high_lsn_`
  moved, a second A/B reads no regression by its rule, at a resolution
  that cannot see 3 %, and whether the layout was the cost is not
  measured.** The first A/B, on `wf-ge`, `5168f2ee3` against `3ddad5856`, 2026-12-02
  (`bench/v3.6.2/results-ge-close-counter-overhead-v3.6.2-18-g3ddad5856.md`;
  scenario 5, `group`, 32 terminals). The counter is the data file's
  syncs on the span log's clock, a log sync classified beside them and
  the bytes an event carried by its length's bucket
  (`wal/commit_span_log.hpp`). At one core server CPU an operation is 211
  and 212 µs against 211 and 211 µs (two runs an arm; under about 1 % is
  not excluded). At 4 cores it is 2.9 and 2.3 % higher with the counter in
  the two pairs planned (346 to 356 µs, 347 to 355 µs), against 0.4 and
  0.2 % between a binary's two runs, which refuted the hypothesis written
  before the run that it would resolve no cost. Three pairs added after
  that reading: 3.0 % lower under `perf`, 3.1 % lower and 4.5 % higher.
  Over the four plain pairs the mean is +1.6 % and the paired 95 %
  interval -3.8 to +6.9 %. The one plain pair that reverses holds the one
  cell whose flushes were waited out for 28.7 µs a commit in a `yield`
  loop (0.7 to
  1.7 µs elsewhere); without it every plain run with the counter (355 to
  364 µs) is above every plain run without (346 to 348 µs). The device's
  state at a cell's start runs the other way in two pairs and is not
  separated. A profile of one pair lists no symbol of the span statistics
  or of the commit's park at 0.3 % of the samples or over. **A candidate,
  read and not measured**: each ring grew by 264 bytes, so the write
  ring's `high_lsn_`, stored at every device write, sits 16 bytes below
  the sync ring's `head_`, which every commit reads on its core as it
  parks (`src/wal/manager.cpp`, `BeginCommitWait`); the estimate from that
  alone is 0.1 to 0.5 µs an operation, an order of magnitude under what
  the pairs read. **The second A/B, on the operator's word**, `5168f2ee3`
  against `a20f3c1cc` (`high_lsn_` beside `head_`; eight pairs at 4 cores,
  one at one core;
  `bench/v3.6.2/results-ge-close-layout-overhead-v3.6.2-22-ga20f3c1cc.md`):
  the rule written before it ran did not fire - the closing server less
  the opening one is -0.7 µs an operation on the mean, above it in 4
  pairs of 8 - and its paired 95 % interval is -16.5 to +16.2 %, which
  cannot see 3 %, so the first A/B's cost is not cleared by it: 12 of the 16 cells spun 47 to 376 µs a commit waiting
  flushes out (KG-511). With that wait-out in a model written after the
  cells were read, the closing server is -7.0 µs against the opening one,
  95 % interval -18.6 to +4.7 µs (-5.3 to +1.3 %); the +11.3 µs the first
  A/B's three clean pairs read lies outside it, and inside (-21.8 to
  +14.3) once the cell of the largest wait-out and the four clean cells
  are left out. Both of the run's 75 s waits at a slow probe fell before
  a cell of the closing server. One core: one pair, -0.2 %. **Not measured**: whether the layout was the cost (no cell of
  `3ddad5856` ran beside the others), and a cost under 4.7 µs. GE closed
  narrow on this reading. Cost only. Owner: `docs/spec/wait-events.md`; a
  clean A/B of three binaries - eight pairs with every cell's wait-out
  under 5 µs a commit - would settle both.
- **KG-511. A thread that meets another's log write in flight spins until
  it ends, and in cells with slow log writes server CPU an operation
  tracked that wait at 0.88 µs a µs, up to 691 µs against 354.**
  `WalStream::WaitOutFlushInFlight` (`src/wal/stream.cpp`) is a `yield`
  loop behind `flush_in_flight_`, entered from `Flush`, `FlushLocked` and
  `DetachBelow`. On `wf-ge` at `a20f3c1cc`, 2026-12-02
  (`bench/v3.6.2/results-ge-close-layout-overhead-v3.6.2-22-ga20f3c1cc.md`;
  scenario 5, `group`, 32 terminals, 4 cores, 16 cells of two binaries):
  server CPU an operation is 353.6 µs + 0.88 x the flush wait-out a commit
  (95 % interval 0.83 to 0.94; 99.0 % of the cells' variance; a model
  written after the cells were read). Where a device write of the log
  took 1 µs on the mean the wait-out was 0.7 to 1.0 µs a commit and the
  CPU 342 to 365 µs; where it took 4 to 24 µs the wait-out was 47 to
  376 µs and the CPU 386 to 691 µs. Not seen at one core (0.0 µs in both
  one-core cells, and in the first A/B's four). What slowed the writes in those cells is not determined
  (KG-509). GC named "a flush handed over, not waited out" as its
  candidate B and left it unspiked on wait-outs of 1.1 to 1.9 µs a commit
  (`bench/v3.5.3/results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`,
  GC-R1: under a tenth of the wait); that reading is of the wait, not of
  the CPU, and of cells with fast writes. Cost only; no result is wrong.
  Owner: `docs/spec/wal.md` §6.

  **Read again at WAL-AB-001-S4 and S5** on `wal-ab-001-s2-wip` with
  `c93ee5bab`'s code, 2026-12-03 (the two results files KG-514 names):
  with the body pool on and a taken body out of the page cache, the
  wait-out is 11.6 to 36.1 % of the reactors' wall time at 0.92 to
  1.01 µs of CPU a µs, and 3.6 to 8.9 % of `commit.wal_flush` (an upper
  bound: the tally includes wait-outs outside a commit); with the body
  cached it is 0.0 to 0.1 %. What slows the write there is KG-514's. The
  order's Q6 is marked (a) on those figures (`raft-marks-2026-12-03.md`
  §12): the hand-over is not built in WAL-AB-001, and this entry stands.

  **Restated by GF** on `wf-gf` at `65bc610ee`, 2026-12-03
  (`bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`;
  one pass, one run an arm a group): **in GF-S1's three cells above one
  core, a binary that builds no segment body in the window waited
  flushes out for 0.5 to 2.2 ms a commit.** GE-S3's arm (a spike binary
  of `36c60e45c`, never merged; KG-506), run again at GF-S1, read 542 µs
  at 4 cores, 2,191 µs at 8 and 531 µs at 4 cores `strict`, against 1 to
  2 µs in every A and paced-build cell above one core, with server CPU
  an operation at 836, 2,523 and 845 µs against A's 345 to 585 µs; this
  entry's line gives 831 and 821 µs for the two 4-core cells, an
  extrapolation past its fitted range. GE-S3's own arm cells, read back
  from its archive: 634 and 522 µs at 4 cores, 192 and 0.8 µs at 8, the
  same arm on a pool made the same way - and its rate at 8 cores was
  56 % over A's where the wait-out was under 200 µs, and 1 % over A's
  higher run, inside the A/A spread, where it was 2,191 µs. What makes
  that binary
  wait flushes out is not read. At one core the wait-out is 0 µs in
  every cell of GF-S1 and in all twelve of GF-S2.

  **Restated at WAL-AB-002's close** (method `DEV-GATED`, the host's
  NVMe; `bench/v3.6.5/results-wal-ab-002-s3-v3.6.5-36-g7c5b194c4.md`,
  one B' cell, two A cells, 4 cores): with the pool on and its taken body
  read whole by the preparer, server CPU an operation is 346 µs against
  A's 345 to 350 - no CPU cost is read there. The wait-out itself
  was not tabled (H3 not executed). Not struck: one cell, one method, and
  the spin is unchanged in the tree.

- **KG-501. A reactor's time outside its polls is read on one core at a time.**
  `sys.meta`'s `sched_*` fields are the reading session's core's, and the
  placer moves that session, so a sampler reads the loop's time charged to
  nobody on one core and mixes two cores' counters across a move. FZ-S2
  found it 3.5-4.9 % of the queued time on three sampled cores and 42 %
  on one, and FZ-S4 could not price L6, a loop that drains arrivals more
  often, for want of every core's figure
  (`instructions/v3.6.0/workorder-fz-run-queue-wait.md` §8). Verified on
  `wf-fz` at `a097d6a5d`. Owner: `docs/spec/sched.md` §4.
- **KG-502. A statement's wait before its frame is read is booked nowhere.**
  `sched.run_queue` starts at the task's submission, which the io handler
  makes after it reads the frame; a reactor woken from `epoll` that waits
  for its CPU, or a frame that waits behind the round's polls before phase
  1 reads it, is in no event (FZ-S0). FZ-S3 measured the server threads' OS
  run delay whole (27-34 µs an operation at 4 cores with the harness
  apart, the WAL writer's included) and could not separate
  this share (`bench/v3.5.3/results-fz-s3-outside-the-engine-v3.5.3-313-ged6e4f231.md`
  §3). Verified on `wf-fz` at `a097d6a5d`. Owner: `docs/spec/wait-events.md`.

- **KG-515. At four cores the frame cache's misses die away and are not shown to stop.**
  H4 of GD ("C2 makes a resident statement's frame allocations zero global
  allocations in steady state on every core") holds at one core in nine
  shapes of nine (GD-S3). At four cores,
  six consecutive windows of 8,000 statements on the same eight sessions
  made 0 global frame allocations in every window for two shapes, 0 in the
  last three for a third, and still 0 or 1 a window for three others (at
  least 5 in the last 144,000 statements, two windows with a core unread,
  against about 528,000 frames recycled over the cores read). By the code a
  late miss is a size class's peak of live frames rising on a core, as
  sessions that move between cores meet there, which is bounded, or a frame
  over 2,048 B, which is always a heap allocation; which one was not read
  (the counter carries no class). No run was long enough to show the bound
  reached for every shape, whether those windows are the steady state H4's
  refutation clause names is undecided, and none counted a foreign free (`bench/v3.6.4/results-gd-close-v3.6.4-19-g85d92ba8e.md`
  §C). The counter is a reactor thread's, so a frame freed by a thread that
  is no core is seen by no reading. Verified on `wf-gd` at `85d92ba8e`.
  Owner: `docs/spec/sched.md` §3.
- **KG-516. No gate runs the suite in a build with the frame cache.**
  `KDS_CORO_FRAME_CACHE` is on in a `Release` build and off in the Debug
  tree the push gate runs, and under every sanitizer. What ran with it on:
  `tests/coro_test.cpp` against the `Release` library (25 cells of 25), the
  simulation corpus (175 runs byte-identical with it and without) and the
  bench servers. The full suite in a cache-on tree was never executed
  (`scripts/bs/config.sh noassert` would be its runner), and no ASan or
  TSan build was made on GD's host: that the option is off under them is
  CMake's default and `coro.cpp`'s `#error`, by reading. Whether a cache-on
  suite joins a gate is the operator's
  (`instructions/v3.6.0/workorder-gd-coroutine-frame-cost.md` §5a).
  Verified on `wf-gd` at `85d92ba8e`. Owner: `docs/spec/sched.md` §3.
- **KG-517. What GD's cuts and its frame cache do to a statement's server CPU is unmeasured.**
  M1 over the whole change read B - A inside both same-binary controls in
  20 cells of 20 at GD-S2 and again at the close, on a host (Android under
  PRoot) whose controls' median differences run -16.9 % to +41.0 % of A and
  where a point statement reads 570 to 850 us; the cache's effect there is 0.74 us a
  point `SELECT` by the frame's price (46 ns recycled against 201 ns from
  that host's allocator). H5's refutation clause (B - A inside Acopy - A's
  range) is met on that host and is not read as a verdict, for the rig's
  floor; GD-R8 (nothing above A at one core) is neither broken nor shown. M1 on a host
  without PRoot, where a point statement is 2.4 to 7.0 us, is the reading
  that answers it; the uncached price is that host's allocator's and is not
  a server host's (`bench/v3.6.4/results-gd-close-v3.6.4-19-g85d92ba8e.md`).
  Verified on `wf-gd` at `85d92ba8e`. Owner: `docs/spec/sched.md` §3.
- **KG-539. With `wal_update_delta = on`, three test files' counts and the
  golden log pin do not guard the delta record.** Verified on
  `goal-1796789189035-r2` at `a79aa0f60` (goal run G1796799834719,
  `docs/goal-runs/G1796799834719.md`, Improvements 2). The suite run once
  with kind 45 forced on for every stream read 6,181 of 6,192: ten cells
  failed, each at an assertion on a record-kind count
  (`tests/wal_packed_row_test.cpp`, whose scanner does not name
  `kDeltaUpdateRow`; `tests/packed_row_crash_test.cpp:167` and `:216`,
  which count kind 43) or on the pinned bytes
  (`tests/wal_golden_log_test.cpp:276`). None is a wrong row, a failed
  mount or a refused redo, and the crash cell's mounts at every cut did
  not fail. The setting was off by default when this was read; it is on by
  default since the operator's word of 2026-12-10, so these cells meet it
  wherever a test runs through the server's configuration. What is missing: kind 45 in those counts, and a golden pin of a
  delta log. Kind 45's round trip, its refusals and its redo equivalence
  are `tests/wal_update_row_test.cpp`'s.
- **KG-527. The WAL writer's kicks of a core with nothing made durable
  carry about 5 % of C02's throughput, and why is not read.** Verified on
  `wf-sched-aa-001` at `f0e785e96` (SCHED-AA-001-S2,
  `bench/v3.6.16/results-sched-aa-001-s2-v3.6.16-8-gf0e785e96.md` §2 to
  §6). The writer kicks every core whose count of parked durability waits
  is above 0 (`src/wal/writer.cpp:184-196`; `wal.md` §3): 32.2 % and
  33.3 % of its kicks at C02 reach a core none of whose waits the durable
  mark covers. A spike that kicked covered cores only took those wakes
  away, left `w5_resume` unmoved, and **the throughput fell**: `d` -5.28 %
  (outside rep1's spread of ±3.60 %) and -4.97 % (inside rep2's -5.31 %
  to +5.22 %), 0 of 9 blocks up, the writer's sync cycle 7.4 % and 8.9 %
  longer. The cause is not read: three candidates, none separated (the
  results file's §5). **So a change that makes the writer's kick exact
  reads as a regression at this cell until the cause is read, and the
  kicks for nothing are not to be removed as waste.** What limits the
  figure: two `DEV-GATED` reps of alternating 20 s windows in one binary,
  one cell (eight cores, 20 sessions), one host, no rep of one arm alone,
  no `DEV-FIXED` arm; the spike is not landed. **SCHED-AA-002 (closed
  2026-12-06, measurement only) did not read the cause either.** Verified
  on `wf-sched-aa-002` at `05c8d4ed3`, from its S0 and S1 results files
  (`bench/v3.6.17/results-sched-aa-002-s0-v3.6.17-14-g2a03a6851.md`,
  `-s1-v3.6.17-15-gd0c9fab63.md`):
  - **the loss itself is not resolved at `2a03a6851`** (H1): the exact
    kick (arm B) against today's read +2.98 % inside ±4.03 % and -4.01 % inside ±7.10 %,
    6 of 11 blocks up; neither spread is at or under the order's 3.6 %;
  - **the writer's gap between two device syncs is longer under arm B** in
    all 11 blocks (+15.0 % and +16.3 %, both outside), as at S2;
  - **the drain's pump (M1) is read as not the cause** (CLA's reading
    under auto gate; the spread misses the order's 3.6 %): a writer that tries a
    flush and asks itself for the flushed point after each pass, with
    exact kicks, takes 21 % more syncs a second and cuts the gap from 79.9
    to 15.5 µs, and **loses 9.99 % of the throughput against arm B**
    (outside ±5.89 %), `COMMIT`'s server p50 +21.4 %;
  - **no kick is lost under the exact rule**: 0 over 12,395
    timeout-ended durable resumes (S0, S1); 412 and 306 waits covered by no
    mark at their leave are of a cause not read;
  - **the idle-state depth (M2) and the CPU scheduler's wake path (M3) are
    not read**: their arms need privileged host commands from a launcher
    the operator approves, and none existed in the run (its S2, not
    opened).

  So the rule above stands: a kick made exact is not to land as a
  cleanup. What would read the rest: M2's and M3's arms under an approved
  launcher (HOST-AA-001's host), and a `DEV-FIXED` arm saying whether the
  loss follows the sync's length. No order is written for them.
  Owner: `docs/spec/wal.md` §3.

- **KG-551. A `SELECT` pinned to `SCAN` ran 120.6 s beside three writers, until its
  client gave up; the cause is unverified** (`794d4fe1d`, one run in six, four cores, a
  btree loaded with 20,000 rows). Registered on the operator's word of 2026-12-31. The evidence,
  how to run it again and what is not known:
  `bugs/pinned-scan-runs-two-minutes-beside-writers.md`. Owned by `docs/spec/sched.md`
  until the cause names another.

## Placement per transaction (BL)

Verified on `worktree-bl-session-balancer` at BL-S3's commit, measured in
`bench/v3.0.0/results-bl-s1-placement-premise-v2.7.0-857-g3552a03c.md`;
the first bullet re-read on `worktree-bl-touchpattern-delete` at `05cd011f`
and re-priced at BQ's close (2026-10-12, from `4cf30270`'s measurement);
the first bullet re-measured and the second added on `bl-ruling2-remeasure` at `418670a3`
(2026-10-21, `bench/v3.4.0/results-bl-ruling2-remeasure-v3.4.0-22-g418670a3.md`).
BL closed on 2026-10-22 (the order's §6, "BL closed 2026-10-22"), with
ruling 2 marked (a): core 0 is the first batch core.
Owned here since the close; the order (`instructions/v3.4.0/workorder-bl-session-balancer-priority-affinity.md`)
holds the history, and the mechanisms are `docs/spec/crosscore.md` CC1 and
`docs/spec/sched.md` §5.

- **KG-100. A bulk writer stalls point readers through the segment roll; at
  `418670a3` a held placement that keeps readers off core 0 spares them
  most of it, and the shipped balancer does not hold one.** Two couplings through the one WAL were found at BL-S3's commit,
  where readers stalled 0.25-0.8 s. **The first is gone**: BL-S4's ruling 1
  (`raft-marks-2026-10-12.md` §11) deleted `Catalog::TouchPattern`, whose
  logged rewrite of a pattern's heat every repeated point `SELECT` made.
  **Re-measured 2026-10-12** by BQ-S1 under BQ-Q1 (a), `05cd011f` against
  `3338cf0c` in BL's C1 cell (`relaxed`, four cores, three placements,
  three runs each;
  `bench/v3.0.0/results-bl-ruling1-remeasure-v2.7.0-909-g4cf30270.md`):
  reader service p99 fell from 262-283 ms to 1.7-3.0 ms (medians), and the
  reader cores' stream-latch wait from 2.3-3.5 s per 10 s to 0-0.31 s; the
  schedule p99 stays 277-295 ms (medians) and the p99.9 and maximum do not
  move. **The second stands, and is what is left**:
  - **a segment roll holds the stream latch across device I/O**:
    `WalStream::Append`'s roll seals, flushes and runs `StartSegment`'s
    device sync, which waits out the writer thread's sync of every live
    segment, all under the latch (`wal.md` §6 step 1). Core 0's 10 ms
    group-commit drain takes the same latch, and core 0's stream-latch wait
    is 3.0-3.9 s of every 10 s at both commits.

  `Latch::lock` blocks the reactor, so every session on a core whose
  reader or drain meets a roll waits the roll out. **BL-S4's partition
  waits on the roll**, whose fix was the order's §6 ruling 3. BQ took it
  as its subject and answered it on 2026-10-12: the latch is kept, with its
  cost named (this file's WAL entry on the roll; `wal.md` §6 step 5; the
  first trace is in BL-S1's results archive, `wal-coupling.md`),
  so no fix to the roll is coming from BQ, and releasing the latch for the
  roll (BQ's rung 4) needs the operator's own word (BQ-Q5 (b)). Ruling 2
  is marked (a): core 0 is the first batch core while the partition is active.

  **At `418670a3` the stall lands mostly on core 0**: readers held off
  core 0 escape most of it, and readers on core 0 do not (the results file
  above).
- **KG-101. BL-S3's balancer places readers on core 0 under a bulk writer.**
  `LoadPlacer::Decide` reads each core's load words (`busy_ppm`,
  `active_sessions`, the window end) and nothing else, so it does not know
  that core 0's reactor runs the group-commit drain. It separates two
  saturating batch sessions onto their own cores, and readers fill what is
  left, core 0 among it. 8 of 9 balanced runs at `418670a3` ended with a
  reader on core 0. **Since BL-S4 (`402317a2`) this holds only where the
  bulk writer declares no batch level**: a session that declares
  `analytic` or `background` makes core 0 a batch core and keeps every
  interactive session off it from its next head, but a writer that declares
  nothing leaves the partition inactive and the placement BL-S3's. Not
  re-measured since BL-S4.
- **KG-102. Tools that pin a session by reconnecting until `SHOW META` names a
  core** (`tools/multicore_benchmark.py`, `lock_contention_benchmark.py`,
  `bi_checkpoint_stall.py`, `bb_concurrent_benchmark.py`, `bl_mixed.py`'s
  placements, `ba_census.py`'s arms) measure the balancer's placement on a
  BL-S3 binary: a pinned session may move at a head whenever
  `LoadPlacer::Decide`'s conditions hold (`load_placer.hpp`). No setting
  turns the balancer off; against a pre-BL-S3 binary (`3552a03c`) they
  measure what their docstrings say.
- **KG-104. BL-R5 is built only in part**: under D19's fallback core 0 still hands
  accepted sockets round-robin, not to the least busy core; since BL-S4 the
  round-robin passes over the batch cores while the partition is active.
  The balancer corrects the placement at a session's first head, so the
  accept-time choice was not separately measured.
- **KG-105. A session's level is not observable per session** (BL-R8, BL-S4):
  `sys.meta` describes the instance and the asking session's core, not the
  session, so only `SET PRIORITY`'s reply names the level; the partition's
  instance numbers (`batch_sessions`, `batch_cores`,
  `load_c<k>_partition_moves_out`) are printed. Verified on
  `worktree-bl-s4-partition` at `402317a2`. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-106. BL-R7's remainder: a declared partition does not bring a
  `transactional` reader inside 2x its isolated p99** (§5.2 bar (v),
  measured at BL's close on `worktree-bl-s4-partition` at `f4bad273`,
  `bench/v3.4.0/results-bl-close-v3.4.1-10-gf4bad273.md`): 6.5 ms median
  against 0.47 ms isolated. Where it was read, the excess is the checkpoint
  task, rotating over cores, holding a reader core's reactor on the stream
  latch during a segment roll. **Rung 3's probe was run on 2026-11-18**
  (`bench/v3.4.12/results-bl-rung3-probe-v3.4.12-24-g67973ebc.md`, on
  worktree `bl-rung3-probe` at `67973ebc`) and **rung 3 is not opened**
  under §5.2's condition:
  - The `levels` excess (12.2 ms against 649 µs isolated, on that host)
    is the checkpoint on a roll: all 227 reader samples at or above 10 ms
    overlap a checkpoint run, and 216 also overlap a roll hold.
  - Under the balancer, readers that connected beside the `normal` walker
    took no more slow samples than the others.
  - Forced onto one core with the balancer off, the walker costs a reader
    535 µs against 506 µs p99 on the medians. The paired runs, though,
    range from 0.91x to 3.14x, so this is not a clean bound.
  Whether rung 3 is ruled out is the operator's mark. **CZ's close
  re-measured bar (v) on 2026-11-18** (CZ-Q6 (a); worktree
  `cz-checkpoint-roll-wait` at `74861601`, `bench/v3.4.12/results-cz-close-v3.4.12-113-g74861601.md`):
  in the probe's `levels` cell with the cadence checkpoint parking on a
  busy stream latch the reader p99 is 1.55x isolated with 5 of 5 pairs
  within 2x, against 3.17x and 2 of 5 without it. **Bar (v) is met in
  that cell on that build.** BL's other mixed cells and placements are
  not re-run, and the cell was read on one host. What else v0 does not
  separate:
  - a `normal` session's statement that does not yield holds an
    interactive core from a `transactional` one, and a `background` write
    batch holds a batch core from an `analytic` read - the pick inside
    `foreground` is FIFO (rung 3 is unbuilt; BL-Q13 keeps yielding writes
    out of BL);
  - at `cores = 1` there is no partition, so a level acts by its walk slice
    alone;
  - a session waiting on a lock held by another level's session waits for
    it (inversion; BL-Q12's counter is unbuilt);
  - buffer frames, the log's sync order and the lock table ignore the
    level;
  - **the batch sessions share the batch cores**: an `analytic` walker
    beside a `background` inserter on one batch core completes about a
    twentieth of the walks it does with a core of its own.
- **KG-107. What the suite does not cover:** a TLS or SCRAM session moving (the
  channel and gate travel inside the `Connection`, covered by reading only),
  a cancel sent to a session after it moved (the registry entry is keyed by
  session id and holds the session's flag; reading only), and bytes that
  arrive in the kernel between the source's unregister and the
  destination's register (level-triggered registration; reading only).

## Expressions in `UPDATE ... SET` (BJ)

Written at BJ's close on `worktree-bj-expression-update`. Owned by
`docs/spec/types.md` §3.2b and `instructions/v3.0.0/workorder-bj-expression-update.md`.

- **KG-108. Refused by name at their byte, never parsed and dropped:** `IN`, `BETWEEN`,
  `LIKE`, `EXISTS`, `IS TRUE` and `IS DISTINCT FROM`; a boolean literal
  (`TRUE`/`FALSE`); `<>` (inequality is `!=`); a correlated subquery; a
  subquery over a catalog view; the row form `SET (a, b) = (SELECT ...)`;
  `DEFAULT`; a negative count of places in `ROUND`/`TRUNC`; an expression
  that reads a column or the clock assigned to a foreign-key column.
- **KG-111. What the suite does not cover:**
  - `NOW()` carried across a parked SET (the WHERE-position cell exists; the
    SET one is covered by reading, the same `ParkedWrite::context`).
  - **An autocommit UPDATE's two subqueries reading one snapshot.** The fix
    pins the UPDATE's snapshot; the race it closes needs a commit between two
    subqueries of one statement and has no cell.
  - A function's purity is declared nowhere: nothing reads it until AQ
    evaluates a function on the write path.
- **KG-112. What it costs, measured at `e458e272`** (`bench/v3.0.0/results-bj-close-v2.7.0-757-ge458e272.md`):
  a literal point `UPDATE` is **+0.25 to +0.70 µs (0.5-1.3 %)** and a literal
  every-row `UPDATE` about +6 to +19 ns a row slower than before BJ; the share
  between the parser and `UpdateInner` is not attributed (`perf` is locked out).
  A constant-folding or lazier-allocation second attempt was not made.

## The read and update paths (BN)

Written at BN's close on `worktree-bk-read-update-paths`, verified at `8679367e`. Owned by
`instructions/v3.0.0/workorder-bn-opt-read-update-path.md` and the specs each
stage changed (`heap-and-tuple.md` §3.4, `types.md` §3.2b, `protocol.md` §5).

- **KG-113. A prepared statement's parse is kept only where it is a named
  statement's and its bind carries no NULL** (EA-S1, verified on
  `ea-prepared-statement-reuse`; `protocol.md` §5). The unnamed statement, a
  bind with a NULL, a `?` the bind's walk does not reach (a `RETURNING`
  item, a SET value's scalar subquery, a query-grammar form) and a `?`
  against a byte it could fuse with still substitute and parse at every
  execution - 11.9 - 20.9 % of a prepared statement's server CPU at EA-S0
  (`bench/v3.4.17/results-ea-s0-premise-v3.4.17-202-g481d101aa.md`). **A text
  value holding a quote binds only through a kept parse**: refused at
  `C_BIND` elsewhere, and refused by name at its `?` by a form that reads
  the statement's text again (the query layer after a native compile
  declines). **The compiled chain is not kept** (EA-Q3 (a), CX-Q37 (a)):
  with the parse gone, `exec::Compile` is 8.1 % of a prepared point
  `SELECT`'s server CPU and 18.9 - 22.1 % of a three-relation join's.
- **KG-114. A text statement over KWP lexes its text twice**: `C_PARSE`'s
  `FingerprintOf` for the informational `pattern_id`, then the statement's
  own parse - 0.23 µs on a point statement and 0.86 µs on a three-relation
  join, 3.4 - 8.1 % of its server CPU (EA-S0, same file). Left by EA-R4.
  **EM's C1 found no cut that pays** (EM-S1, `em-front-end-reuse` at
  `259a7fa3a`, `bench/v3.5.1/results-em-s1-poc-v3.5.1-70-g259a7fa3a.md`):
  parsing an unnamed statement once at `C_PARSE` and keeping it made every
  text point statement 0.36 to 0.45 µs dearer, and the query-layer `SELECT`
  0.41 µs, because the kept parse's allocations and copies cost more than
  the lex removed. C1 was not built.
- **KG-115. Waystone records a trail for a point `SELECT` by tuple key only if an
  operator opted the shape in.** Closed for every shape not opted by CF-S1b
  and CF-S1c (verified on `cf-waystone-premise` at `46c632aa`): a `SELECT`
  nobody opted pays one atomic load while nothing is opted, or one hash miss
  while something is, and is never sighted (`waystone-concpets.md` §4b).
  BN-S1's census put recording and the replay attempt at 7-9 % of a point
  read's server CPU, and CF-S0 at 2.7-3.9 %
  (`bench/v3.3.0/results-cf-s0-premise-v3.3.0-97-g3d628df4.md`); an opted
  point read still pays it. The gate's own saving is unmeasured until
  CF-S2's close.
- **KG-117. A released var-heap slot's space is used again only by a value of
  its length or with its whole page, and a value owed at a stop is never
  released** (narrowed by VHEAP-AA-001-S2 to -S6, verified at S6's commit): a
  superseded value's slot takes a value of exactly its length, released first
  or handed over as it stands, and a page of nothing but released slots takes
  any (`heap-and-tuple.md` §3.4a to §3.4d). What is left:
  - **Values that vary in length leave holes** until their page's last one goes.
    Under random updates at the plateau, 23.1 % of a chain's value bytes are dead
    with lengths uniform in 2,048 to 4,096 B, against 2.2 % and 1.8 % at one
    length of 3,072 and 200 B (`bench/v3.7.11/results-vheap-aa-001-s5-v3.7.11-110-gee365963d.md`).
  - **After a stop or a crash** the values pending are forgotten: each stays
    allocated until `DROP TABLE`, and its page with it (Q3 (a), the
    operator's). The emptied pages are found again by the first append at
    their chain's tail; a relation none is appended to keeps them unused. The
    released slots beside live values are not, and wait for their page.
    That append reads the chain whole, as it did before (37.9 to 370 ms over about 8,000
    pages by the cache, `bench/v3.7.11/results-vheap-aa-001-s4-v3.7.11-108-gdb120fe35.md`).
  - **What each step can lose**: a slot given up at the instance's 2^20, until
    its page empties (`varheap_slots_dropped`); a value past 2^20 or whose release failed,
    until `DROP TABLE` (`owed_values_dropped`, `owed_values_refused`); a page
    past 2^20 or whose set-back failed, until a later walk from its
    chain's root, normally a mount's (`varheap_pages_dropped`, `varheap_pages_lost`).
  - **The chain never shrinks**: a relation keeps the pages it once needed.
  - **A rewrite faster than the step grows the chain by what the step is
    behind**: a step has 0.2 ms of core 0, half of it for pages, and the next
    comes 1 ms later while much moves (§3.4a). Before S6 (2 ms every 10 ms) ten passes with no pause
    between them held 6,301 pages for 5,000 loaded, in the same file; not read
    again since.
- **KG-542. What a value longer than a page costs and nothing bounds**
  (TYPE-AA-001-S5, verified at the stage's commit):
  - **Its log is about 2.05 times its bytes** (measured at S0): each append
    that grows the var-heap chain logs the old tail as a page image for its
    link; one that takes a page set back or a slot logs none. A record for the link alone would halve it, for every spill.
  - **The memory bounds count rows, not bytes** (`sort_max_rows`,
    `join_build_max_rows`), and a `SELECT` ships its batches at a slice
    boundary, asked once a leaf, so a leaf of rows with long values is held
    whole.
  - **Nothing yields inside a value or between a leaf's**: a chain is read a
    page at a time where the statement stands, and a retire releases its values
    in one call, a record a chunk: an `INSERT` whose full leaf drops tombstones
    or that names a deleted key, before it answers, and the driver up to 16
    leaves or heap pages a step with no yield between (one leaf of 50 tombstones
    of 1 MiB is 6,450 releases). A release refused there reaches the log at
    `warn` or the driver's step, and no client.
  - **A cold long value is read mostly on the reactor**: a statement parks for
    at most 8 of its pages (`kMaxMissReruns`) and reads the rest, up to 121 at
    1 MiB, where it stands. Its pages are not asked for ahead.
  - **A tuple key `UPDATE` of a row with a long value can be refused by a tight
    pool after its delete-mark**: its window opens at the insert half, so the
    refusal is not re-run and inside `BEGIN` it fails the transaction. The
    order is older than long values; the share asked grew from 64 to 193.
  - **A cold var-heap chain can still be walked inside a row's window**, where
    another relation's append takes the chain's tail-hint slot (1,024 hashed)
    between the tail's find and the row's append, or the remembered tail cannot
    be read. The walk's own pages are reclaimable, so a stop needs a pool with
    nothing else to give; none was seen. Carrying the found tail into the append
    would close it.
  - **A crash between a retire's record and its releases leaks the chunks not
    reached**, BH-R7's gap as long as the chain.
- **KG-558. What a vector costs and nothing bounds, and what its milestones left unproven** (TYPE-AC-001 and PLAN-AF-001,
  verified at each close's commit; owner `docs/spec/types.md` §2g). None is a wrong answer known:
  - **A search by distance holds its rows and its core** where it is the query layer's, which since PLAN-AF-001-S1 a
    column beside a text constant is not (`types.md` §2g): every row its `WHERE` kept is in
    memory, bounded by `sort_max_rows` rows and by no byte count (1,048,576 rows of 768 dimensions are 3.2 GB), and the
    layer yields nowhere.
  - **A vector bound in binary is written out as text and parsed again at each bind** where it stands inside a call: 31, 60 and 122 µs at
    384, 768 and 1,536 dimensions, 21 to 41 % of a search of 100 resident rows
    (`bench/v3.7.11/results-plan-af-001-s3-v3.7.11-150-g50d9630ab.md`). Curing it needs a second kind of constant in a parsed statement,
    which the kept parse and its hash must meet.
  - **Beside a search of 10,000 cold rows some reads still wait 4 to 9 ms**, two to seven in some 310; the cause was not looked for
    (`bench/v3.7.11/results-plan-af-001-s4-v3.7.11-153-g8ca3b10ab.md`).
  - **Vectors out of the row are read one after another**, a cold one some 95 µs, wherever the statement is not a search
    `page.md` §12.2 sets rows aside for: a distance the `WHERE` compares, a join, a key set, a distance in the list alone, a write, the layer.
  - **A row is decoded whole where its vector is not asked for**: a `DELETE` of it, and a unique key's check of the
    row that holds a key. An `UPDATE` was cured at TYPE-AC-001-S4 (+5.1 % at 128 dimensions).
  - **A native `WHERE` reads both vectors of every row its walk visits** before its other conjuncts are asked: the
    filter's columns are decoded together.
  - **An index step counts a vector page as one descent** of its slice, 1,024 to a slice, and a cold page costs more
    than a descent in memory; the slice's 2 ms bounds it.
  - **No AVX-512 and no NEON kernel**: no host could run the corpus on either. An AArch64 build answers the same bits by the scalar, three to
    ten times AVX2's time on this host.
  - **No dimension under 64 was measured for the row**, nor a log on a drive, nor more than one core.
  - Not run with a vector: the sanitizers, `ckdbs-sim-mc`, a standby's replay, an older build on the volume.
- **KG-559. What a long read still costs the session beside it** (PLAN-AF-001-S3 and S4, one core; owner `docs/spec/sched.md` §3). None is a
  wrong answer, and each is older than that order:
  - **A read that arrives during a walk's slice waits for the rest of it and for the whole of the next**: a walk that yields is queued again
    before the sockets are polled, so the newcomer stands behind it (`Scheduler::RunOnce`, `TcpServer::SubmitStatement`). Letting the newcomer
    first would take up to one slice, 2 ms, off its wait, and change the turn of every task: an order of its own, unbuilt and unmeasured.
  - **An index range of 1,000 rows off the device that reads no vector** sets a point read's p99 at 4.7 to 9.0 ms, more than a search of as many
    cold rows does (1.6 to 2.6): its heap pages are read on the core. Why it passes a slice's 2 ms by so much was not looked for.
  - **Searches beside C02 at ten warehouses stalled**, 200 a second of 1,000 resident rows: p95 0.87 s where the p50 is 2.6 ms, and 0.93 s on the build
    before PLAN-AF-001, whose query layer answered them; at one warehouse 2.7 ms. Not looked for
    (`bench/v3.7.11/results-plan-af-001-s5-v3.7.11-156-gc65df56c4.md`).
- **KG-560. A debug build aborts on a join of more nested walks than its pin ceiling** (found with AUDIT_001, verified on `audit-001-integration`
  at `ffc460aa9`; owner `docs/spec/page.md` §3). Each step answered by a walk keeps its leaf's pin while the deeper steps run (`parser-v2.md` I15
  R1), so nine relations joined by walks (`join_build_max_rows = 0`, no index on the key) pass `DevicePageStore::kPinCeiling` (8) at `cores = 1`
  and the process aborts, naming the count. Nine joined by key aborted too before that order, and do not now: a descent's page is given back.
  A release build checks nothing and answers both. Curing it is a `PinAllowance` per walking step past the first.
  The script is `AUDIT/AUDIT_001_20270102_1143/repro/r_pins.py`.
- **KG-118. What the suite does not cover:**
  - the race BN-S3's review found and the order fixed - an assertion adopted
    on another core between a statement's refused `IS` and its row's `IX` -
    has no cell; the ask sits after the conflict check, where it always did;
  - the var-heap tail hint across a `DROP TABLE` reclaim that reuses the
    dropped chain's root id: the cell (`ARootIsBornWithNoHint`) uses the
    in-memory store's id order, not a reclaim on `DevicePageStore`.

## The scan row (BM)

Written at BM's close on `worktree-bm-scan-kernel-open`, verified at `952c67e5`; the first and
last entries restated at BT's close, verified at `4274ed81`. Owned by
`instructions/v3.0.0/workorder-bm-scan-row-kernel.md`,
`instructions/v3.2.0/workorder-bt-accept-tuple-row.md` and `parser-v2.md` §7.

- **KG-119. A rejected scan row costs 27.4 ns after BT, and what is left of its
  fixed cost is what BT-R3 keeps**: `bn`'s net row at `4274ed81` is 27.4 ns
  of server CPU against 31.0 at `eeb88f47` in the same run
  (`bench/v3.0.0/results-bt-close-v2.7.0-997-g4274ed81.md`), 0.94 times
  PostgreSQL 18's 29.1 ns from BM's close (not re-measured). BT-S1's
  ablations (`bench/v3.0.0/results-bt-s1-premise-v2.7.0-992-geeb88f47.md`)
  priced what remains: the rejected row's two counters and its row charge
  about 3 ns together (kept: `ANALYZE`'s counts and the budget's refusal
  row are BM-R2's), and at most 0.7-1.0 ns for `AcceptTupleAt`'s
  `Status` return - an upper bound that also holds its `PageSpanGuard` and
  the call itself (kept: BT-R1 keeps visibility in that one call). No profile was taken after BT;
  BM's (29.3 ns on the frame-pointer build) put 7.4 ns in the kernel's
  compare and 6.2 in the slot loop, which BT did not touch.
- **KG-120. A recent row's visibility is not memoized** (BM-R7, BM-S5 struck at
  BM-S1, `bench/v3.0.0/results-bm-s1-scan-row-v2.7.0-942-gf5a7efb2.md`).
  Beside a point writer, as BM-Q8's cell specifies, `LookupCommit` and the
  window latch were 3.8 % of the scan core's CPU against the 10 % gate. The
  share rises with the rows on the window path: 10.7 % beside an every-row
  writer, 15.6 % with every row on it and no writer, a lookup costing
  12-15 ns. Neither of those two shapes is the gate's cell, and a
  statement scanning rows written since the floor pays them.
- **KG-121. A step's first visible row of a statement takes the full path**: the
  kernel is armed only once that step's checks have run (BM-R6), so a
  statement whose step sees one row gains nothing from it.
- **KG-122. The kernel holds a conjunct against a literal only**: a column on the
  right, a function conjunct, a spilled `varchar`, a `uint64` tuple key and
  `UPDATE` / `DELETE`'s own row loops are filtered as before.
- **KG-123. The every-row `UPDATE` may still pay a few µs for BM-S2** (verified
  at `952c67e5`, `bench/v3.0.0/results-bm-s6-remedy-v2.7.0-948-g952c67e5.md`).
  S2 put a `Status`-building check on every row of `UPDATE`'s path, +4.2 to
  +4.7 % at the close; the remedy asks each as a predicate first, and the
  pooled re-measure reads +8.9 µs literal and +3.2 prepared over A of
  ~740, within the spread - but B2 is slower than A in 12 and 11 of 15
  runs, and one batch of three reads +16.9 and +14.8. Measured at 1,000
  rows, `cores = 1`, `relaxed` only. BT-S4 deleted the per-row conjunct
  check (UPDATE's and DELETE's walks check once, BT-R5), and BT's close
  reads the every-row `UPDATE` 3.1 / 3.5 % under BT's opening - inside the
  largest A-against-A' gap, so whether BM-S2's residual is gone is not
  resolved at 1,000 rows; at 200 and 10,000 rows B is below A in 6 of 6
  runs literal and 5 of 6 prepared (`bench/v3.0.0/results-bt-close-v2.7.0-997-g4274ed81.md`).

## Carve and checkpoint stalls

Verified at `e5a7e1b7` (BA's close,
`bench/v3.0.0/results-ba-s17-census-v2.7.0-736-ge5a7e1b7.md` and
`results-ba-close-overhead-v2.7.0-736-ge5a7e1b7.md`; diagnosed in
`results-ba-carve-diag-v2.7.0-736-ge5a7e1b7.md`). Owned by `docs/spec/wal.md`
§11a and, for the checkpoint, BI (`workorder-bi-checkpoint-off-the-reactor.md`,
closed 2026-10-11 at `ec827a19`) and DZ
(`workorder-dz-checkpoint-reactor-residue.md`, closed 2026-11-27 at
`27e85e848`). The entries below DZ rewrote were verified at `27e85e848`,
each saying so.

- **KG-556. One `UPDATE` of 64 rows in the pool can hold its core for up to 1.8 s,
  and what it waits for is not known** (IO-AF-001-S4, at
  `fd67a25dc`, `cores = 1`, `durability = relaxed`,
  `bench/v3.7.11/results-io-af-001-s4-v3.7.11-130-gfd67a25dc.md` §6). In 18 of 42
  slices of 3.6 s one statement held the core 121 to 1,818 ms, ten of them 1,022 to
  1,269, and the other sessions' p99 went with it. The engine books it as time on the core, which a
  blocking call it does not time would be as well. Six slices each at the opening
  commit, with the window off and with it on, so no part of that milestone's.
  Suspected, unproven: a log segment's roll or a buffered write held back by the
  kernel (KG-100, KG-463). A trace of the thread's system calls over one would settle it.
- **KG-463. A `BEGIN` still persists the transaction-id ceiling on its own path
  where the durable lead has no room** (FA-S4, on
  `fa-what-still-stops-a-core`; `txn.md` §4.2). Until FA-S4 that was every
  window whose early carve's sync had not landed: 327 ms to 1,025 ms, 77 to
  86 times in 5 s at 60,000 ids a second
  (`bench/v3.5.2/results-fa-s0-census-v3.5.2-6-geec5268ae.md`). A served
  instance's windows are now cut from a lead core 0's tick keeps durable
  ahead of them. What is left: **the instance's first id where it comes
  before the first tick**, one data-file sync on that statement; **a window
  that outruns a raise whose sync is still in flight**, which persists on its
  path once and doubles the lead for the run; **a burst from idle**, since
  the tick sizes the lead from the rate of its last ticks and a lead sized
  for a trickle is 65,536 ids; and **every core but core 0 depends on core
  0's tick** - a core 0 held past what the lead lasts sends the peers to the
  same path. The lead's constants are `[PROPOSED]` and none is tuned.
  **Measured at `ed0ffce03`**, four interleaved rounds against the base
  (`bench/v3.5.2/results-fa-s4-commit-and-carve-v3.5.2-10-ged0ffce03.md`): 2
  raises in 5 s where the base made 72 to 92; no hold above the cell's floor
  at one core; at four cores 1.2 ms to 13.8 ms in three rounds and **255 ms
  in one** - the burst from idle, whose first raise's sync lost to its
  windows. A larger `kTrxIdLeadFloor` is the knob for that case and is not
  tried.
- **KG-464. The ceiling raise's page-0 write can wait out a staged checkpoint batch**
  (DZ-S3's review, `[source-read]`; re-read at FA-S4 on
  `fa-what-still-stops-a-core`): when page 0 is in a step's staged batch, the
  raise's `WriteBack(kWait)` (`Expeditor::StageTrxIdCeiling`) waits for that
  batch's write (armed) on core 0's tick; `kSkip` would be unsound, the
  claimed copy possibly predating the raise. Reached only where a raise
  meets a checkpoint that collected page 0 between the raise's encode and
  its write, and a raise is now made once in seconds where a carve was made
  once a window. Not measured beside a run. A raise that loses to a window
  counts twice in `contention_carves` (the tick's and the core's own), and
  no cell drives the expeditor's staged persist through a crash; the
  sequence's is driven (`TrxIdLeadTest.ACrashWithARaiseWrittenAndNotSyncedReissuesNothing`).
- **KG-126. What a cadence checkpoint still does on its reactor, since DZ** (verified
  at `27e85e848` on `dz-checkpoint-reactor-residue`,
  `bench/v3.5.0/results-dz-close-v3.4.17-209-g27e85e848.md`): no poll over
  10 ms at 64 Ki, 256 Ki or 1 Mi dirty frames, `cores` 1 and 4 - the walks
  in slices, the writes on the data-sync writer thread, the map halves tried
  on a busy barrier (`wal.md` §11). What is left: a poll of up to 9.6 ms at
  1 Mi between the last step and the publish's first batch that the census's
  pieces do not name; the begin record's O(n) pieces over the walked table
  (the redo start, the cursor's copy, the record's cut) in one poll, not
  timed apart - the start phase's longest occurrence was 3.2-3.6 ms at 1 Mi,
  equal to the longest walk slice in three of four cells; the inline log
  gate after 16 deferrals at `relaxed`, and each tried site's blocking call
  after 16 busy answers (the begin and end appends, the log flush, a map
  half); the anchor page's write, which the census bench does not exercise,
  and the begin and end appends and the assertion visit, which it does not
  time apart. A synchronous run (mount, shutdown) still writes, walks and
  waits on the map barrier on its thread.
- **KG-127. The collector's slice is sized and not measured apart** (DZ's close
  review, verified at `27e85e848`): `dirty_table_collector.hpp` sizes a
  slice at 0.3-0.7 ms from DZ-S0's per-chunk cost, and the close measured
  the start's longest slice at 3.2-3.5 ms at 1 Mi; the slice that ends the
  walk also sizes the sort's buffer and spends a sort slice, and no field
  times it apart. Under the bar, by a margin the comment overstates.
- **KG-128. A claim staged across a park is longer than a write's** (DZ-S2's review,
  `[source-read]`, verified at `27e85e848`): a step's pages
  stay claimed from the copy until the writer thread has written the batch,
  so a `kWait` writeback of one of them - `SYNC`, the carve's page 0, a
  shutdown flush - waits out the batch (armed), or cleans it on its own
  thread once written (unarmed), and `FreePage` answers `kDeferred` for that
  long; a batch can take the kernel's writeback throttle's full time (DZ-S0:
  up to 1.26 s a step). Not measured beside a run. `FreeUnbuiltTree`'s
  documented leak on a deferred frame is likelier for it.
- **KG-129. A paced publish's map write can carry the bit of a page another core
  created unlogged after the collection** (BI-S4, `[source-read]`). The
  publish collects the dirty pages, writes them, then writes the maps; a
  Waystone page another core creates between the collection and the map
  write has its bit on the device without its bytes, and a crash before the
  next flush leaves it allocated and never written. The whole-store `Flush`
  had the same window before BI; BI-Q12 closed the step's, which was a
  whole run long. Not measured.

- **KG-557. A heap's key set and a heap's write ask a cold page twice** (by reading, at
  `fd67a25dc`; owner `docs/spec/page.md` §12.1). Neither names a heap's rows, so their window
  asks for nothing ahead, and their loops watch their reads all the same (`RunKeySetStep`,
  `WatchesRow`): a miss of any row but the last is first read without waiting, which the device
  refuses where the page is cold, and then read as before. One more system call a cold page, no
  reply changed; the cost is not measured. Cure: neither loop watches on a heap. Left at
  IO-AF-001's close since it would have voided that close's overhead run.

## The frame table's structure latch (DO)

Verified at DO-S3's commit on the worktree `dg-wal-segment-body` (the
order's §7 names it). Owned by `docs/spec/page.md` §8 and §12 and
`instructions/v3.5.0/workorder-do-frame-table-long-holds.md`.

- **KG-130. A synchronous dirty-table walk stalls its caller for the whole walk**
  (`Flush`, `SYNC`, a mount's or shutdown's checkpoint): about 49 ms for H1
  at 1 Mi dirty frames under three readers on DO's host. **A cadence run's
  walks are sliced since DZ-S1** (`storage/dirty_table_collector.hpp`): its
  longest walk slice at 1 Mi was 3.2-3.5 ms at DZ's close (`27e85e848`).
- **KG-131. A fetch can still wait milliseconds with no long hold**: up to 4.4 ms
  at 1 Mi frames and 2.3 ms at 64 Ki under three readers - the one mutex's
  unfairness between fetches (and against the walker's re-take, which the
  handover bounds but does not remove). CW's C1, not built: CW closed at
  V0.
- **KG-132. The fuzzy table's premise is checked in debug builds only, and
  recorded, not fatal** (DZ-S1, DZ-Q8 (a); verified at `27e85e848`): the
  suspend audit records a
  suspension between a record's append and its page's stamp
  (`wal/stamp_audit.hpp`), and only where the audit is installed - the
  server's reactors and the rigs that install it, not the simulator.
  Release builds check nothing. The crash cells run the window's write on
  the walking thread of the one-core simulator, so the fold - the cover
  across runs - is not exercised by any cell, and DZ-R1's two-core cell
  waits for a simulator with cores (EC; DZ-Q7 (a)).
- **KG-133. The per-fetch holds are a stripe's, one of 16, and still a latch**
  (goal run G1796882317000 put the hit, the unpin, the grant's dirty mark and
  the stamp under their page's stripe; before it each was the instance's one
  latch): two a read hit, three a write hit and a fourth at its stamp, each
  a cache line moving between the cores that share a hot page - a relation's
  root - and the pin gauge (`live_pins_`) and the hit counter are atomics
  every core writes. A hit that takes no latch is not built. The pricing
  below is of the one latch. CW-S0 priced them against DO's tree at `6ddcae43`
  (`bench/v3.5.0/results-cw-s0-premise-v3.5.0-91-g6ddcae43.md`):
  - a point read's whole fetch protocol, both holds and both page-latch
    compare-and-swaps of each of its 4 fetches with the lookup and the pin,
    is 626 ns, or 2.8 % of its server CPU at `cores = 2`;
  - an `insert1`'s is 1,392 ns (6.0 %), most of it three exclusive
    fetches: page 7 and the rightmost leaf, which every core's sessions
    write, and the core's own undo tail.

  CW closed at V0 with nothing built, so C1 is not built either.
- **KG-134. The scan ring's and the writeback's unpins, and `PageRef::MarkDirty`,
  still look the frame up by page id**, two holds an unpin (outside E4d),
  each of the page's stripe since goal run G1796882317000.
- **KG-135. A stale fetch of a claimed id given back unpublished** would now be
  served in a release build where the armed hit used to answer `NotFound`
  (E4b's comment in `FetchAndPin`): a defect class `InsertFrame`'s create
  refusal guards, with no known path into it. Re-read by EX-S0 on `wf-ex`
  at `acbb5b13b` (the file is unchanged at `ce82d7090`): the armed hit's guard is a debug `assert`
  (`src/storage/device_page_store.cpp:3046`), `InsertFrame` refuses the
  create `Corruption` (`:838-843`), and no cell names either. **Not driven
  and not shown unreachable**: a statement cannot hold an id it does not
  own, no seam puts a fetch between a claim and `ReleaseClaim`, and a
  release-build check on the hit is the free-map bit the hit was built not
  to ask (`page.md` §8, DO).

## Per-core structures kept (BP)

Verified at `ccf9cfc1` (`v2.7.0-909-gccf9cfc1`; the census,
`bench/v3.0.0/results-bp-s1-census-v2.7.0-909-gccf9cfc1.md`). Each was
measured under BP-R2's bar and kept; the cost stays and is stated here.
Owned by `instructions/v3.0.0/workorder-bp-per-core-residue.md` §7.

- **KG-136. Every core checkpoints in its turn** (AT-S8, BP-H7): runs per 5 s period
  are 1 / 2 / 3.9 at cores 1 / 2 / 4, and pages written per 1,000 rows rise
  11-18 % from one core to four. Under BP-R2's throughput and p99 terms;
  one instance-wide run would need every live transaction's undo head
  published, a recovery-correctness change (BP-Q5 (b), not taken). Since
  DH-S1a (`8fc41252`, merged at `799a767d`) the cadence is one run a
  period for the instance, the cores in turn (`wal.md` §11), so these
  figures are of the per-core cadence DH replaced; not re-measured.
- **KG-137. A whole catalog memo drops when the schema word moves for a root a
  level grew over** (BP-H6): at most 2.7e-4 drops per statement, 0.08 % of
  statement CPU at worst.
- **KG-140. A `cores = 1` every-row `UPDATE` runs 3-6 % slower since BQ joined BP's
  branch, cause not found** (carried open at BP's and BQ's close,
  2026-10-13). `ccf9cfc1` is the one fast build; every build from the merge
  `6139c2de` on is slower, about 1 point of it the harness's position
  offset. About half the gap sits in `WalManager::Append`'s own frame
  (1.05 % of samples to 2.97-3.60 %), its callee `WalStream::Append` flat.
  Three bounded attempts (a bisect, aligned builds, a lazy `RollRecord`)
  did not find it. Point statements and `cores = 4` are within noise
  (`bench/v3.0.0/results-bp-bq-close-v2.7.0-924-g3e77e7d1.md`).
- **KG-141. BP-H10's fence premium is +5.1 %** after BP-S6 at `cores = 8`; its next
  cut, BP-Q15 (b), is a protocol change for its own order.

## Backup and restore (BR)

Verified on `br-backup-restore` (BR's close). Owned by `docs/spec/backup.md`;
the procedures are `manual/server/backup-restore.md`.

- **KG-142. Not built** (BR §0.2, as ED left it; verified on `wf-ed` at
  `a10563f14`, and the standby's part on `wf-ha-aa-001` at `4b2862cb0`):
  compression and encryption in the server - a backup and the archive are piped through the operator's own tools (ED-Q4 (b), ED-Q5 (b),
  `manual/server/backup-restore.md` section 4a) - a native object-storage
  target, a parallel copy, concurrent backups, a logical dump, and the log's
  tail shipped before its segment is sealed: a standby follows sealed segments
  only (`standby.md`). Incremental backup is built (ED-S3, `backup.md` B15-B17).
- **KG-553. What HA-AA-001 built and left unproven, and what limits a
  promotion** (verified on `wf-ha-aa-001` at `4b2862cb0`; owned by
  `docs/spec/standby.md`).
  - Not exercised: two hosts or a network between them; an archive on another
    device or filled by an `archive_command`; a promotion with the archive cut
    off, outside its cells; TLS on a standby's port in the suite; a sanitizer
    build, and a whole build without TLS; a standby fed by `ckdbs-sim-mc`; two
    standbys on one archive.
  - `[quiet-wrong]` An archive directory already empty when `PROMOTE` is asked,
    its mount missing, reads as one with nothing left, and the standby is
    promoted short. The operator compares `next_segment` first
    (`manual/server/standby.md` section 5).
  - `[quiet-wrong]` A segment's lineage is its file's name: a restored sibling's
    segment under this lineage's name is accepted. The marker is not seen past a
    hard link, or a data file moved without it. A field in the segment's header
    and a flag in page 0 would close them, each a format move.
  - An assertion snapshot between `ASSERT_DROP` and the drop's eviction holds the
    restart point for up to 128 checkpoint runs: log kept, no answer changed.
  - A promotion scans the log again from its restart point, 1.3 to 2.9 s of 4.6
    to 6.8 s under C02.
  - **A promotion is a mount, so what refuses a mount refuses it**:
    `docs/inflight/bugs/mount-undo-finds-no-leaf-for-a-row-after-io-faults.md`,
    `docs/inflight/bugs/mount-undo-refuses-a-stale-page-of-another-class.md`, a
    torn page 0 or map page, and KG-034's replay range above one core.
- **KG-144. A restore leaks**: a page the source freed after the copier read its
  map region stays allocated in the restore, as after a crash; Waystone
  pages the restored rows' directories no longer reach stay allocated where
  they were written (the restore's mount takes back what those directories
  do reach, as any mount, DV-S2), and so do the growth pages a pre-DA build
  gave `sys.access_stats`' chain, which nothing reaches since DA. Neither
  was produced by DV-S0's restores, so neither is measured.
- **KG-477. What ED built and left unproven** (verified on `wf-ed` at
  `a10563f14`; `workorder-ed-backup-second-pass.md` §7): no simulation cell
  restores to a time (the harness's backup has no log past its stop and no
  archive); `io_sweep.py` tears no path D copy (the harness has no
  snapshot); the copier's rate and chunk, the fail-closed reserve and the
  idle hour stay `[provisional]`, unmeasured by ED's close; an incremental's
  `BACKUP COPY` verifies the parent's files whole on the session's reactor
  before it returns; the restore's check that every page it laid out torn
  reads whole runs after the completion checkpoint cleared the owed mark,
  so a later plain start of a volume that failed it opens it - the page is
  still refused at its first read by its checksum; ED-Q6 (b) - the backup's
  thread started with the instance and parked - is marked and not built,
  so KG-150 stands.
- **KG-146. The reference client's SCRAM and TLS have no cell in the suite** (DS-S1,
  DS-Q8): `tools/ds_auth_drill.py` starts an `auth = scram`, `tls = on`
  server and drives `kwp.py`, `ckdbs_cli.py` and `kds_backup.py` at it, and
  is run by hand - it needs the `openssl` command. The client has no
  channel binding, as the server offers none, so SCRAM over an unverified
  TLS channel (`--tls-insecure`) does not notice a relay. Verified on
  `ds-known-gaps-contained` over `8274c951` (DS-S1).
- **KG-147. No cell sends a `BACKUP` label or target that holds a single quote.**
  `tools/kds_backup.py`'s `quote()` (`tools/kds_backup.py:72`) doubles it,
  and a `BACKUP` statement never reaches the SQL lexer: its words are read
  by `SplitBackupWords` (`src/server/command_dispatcher.cpp:2212`), which
  reads `''` inside a quoted word as one quote (since BR, `d861b46a`), so
  the doubling is the matching escape. Read on `ds-known-gaps-contained`
  at `4055d666a`; not run, so the round trip is unverified. **Owner:
  none.**
- **KG-148. The LVM reference script is not run here**: the development VM grants no
  root (`br-s0-census.md` H9); path D's drills use the freeze script.
- **KG-149. A hung `archive_command` is bounded only where an operator set the
  bound** (DS-S2, verified on `ds-known-gaps-contained` over `5ae44e5f`):
  `archive_command_timeout_s` is `0` by default, and unset a command that
  never exits still holds the archive until a restart. A bounded command's
  exit is read by a 20 ms poll on the archiver's thread. A process the
  command moved to another process group or session outlives the bound.
  The value is cast to 32 bits unchecked, as every numeric key's is.
- **KG-150. A backup starts a thread after startup, which `sched.md` §9's invariant
  1 forbids and no document declares.** Read at `a4d2fb3b` while DE was
  reviewed: `BACKUP COPY` starts the copier's thread and `BACKUP STOP` the
  finisher's (`src/server/backup.cpp:166`, `:340`), each joined by the next
  call. The invariant reads "no thread creation after startup"
  (`docs/spec/sched.md:260`), and its declared exceptions - the WAL writer,
  the data-sync thread - start at boot. `backup.md` names the archiver's
  thread (`:116`) and not these two. Nothing is known to go wrong; the
  spec and the code disagree, and neither `sched.md` nor `backup.md` says
  which is meant.
- **KG-151. What BR costs when on** (BR-S10, `bench/v3.0.0/results-br-close-backup-restore-v2.7.0-913-ga8110b05.md`):
  the archive shares the WAL device's bandwidth - wide `INSERT`s lose 27-29 %
  with the archive on the data device, 3 % with it elsewhere; the archiver
  keeps 1.5x the mean log rate and 0.78x a 5 s peak, so it falls behind at a
  peak and drains after it (39 segments held once). A base copy runs at its
  256 MiB/s throttle and, at `cores = 1`, quadruples the workload's p99 for
  the seconds it runs (`cores = 4`: at the floor).
- **KG-152. The copier's rate (256 MiB/s) and chunk (128 pages), the fail-closed
  reserve (4 segments) and the hour that ends an idle backup stay
  `[provisional]`**: BR-S10 measured each at one value only (its results
  file says why each stays).

## Transitions (BV)

Verified on `cn4-transition-refresh` (BV's close). Owned by
`docs/spec/transition.md`.

- **KG-153. Not built** (BV §0.2, CN-4 §7):
  - a trigger or any action on a transition;
  - a stored history or audit log;
  - a state machine spanning columns or relations;
  - guarded edges;
  - freezing a row in a terminal state.
- **KG-154. A crash between a `DROP TABLE`'s commit and the retirement of its
  Transitions leaves an inert row.** The row names a relation that is gone
  and can never return, because an oid is never reissued. It keeps its name
  taken until `DROP TRANSITION`, and `SHOW TRANSITIONS` prints it with
  `rel=oid=<n>`. Nothing at mount sweeps it. Re-read on `wf-ey` at `33a4ae2b1` (EY-S4): the
  retirement is the drop's own step after its commit
  (`src/server/command_dispatcher.cpp:5716-5744`), so a retirement that
  fails with no crash leaves the same row, logged at `Warn`. A mount sweep
  is proposed and held behind KG-386's third tear
  (`instructions/v3.6.0/workorder-ey-half-done-residue.md` §7, EY-S4).
- **KG-155. The sim harness has no Transition op.** BV-S3 replaced it with
  exhaustive cut-everywhere crash cells (`tests/transition_crash_test.cpp`)
  for `CREATE`, an `UPDATE` along an edge, and `DROP`. A seeded workload
  interleaving state moves with transactions, rollbacks and faults is not
  generated.
- **KG-156. The sim harness generates one hidden-Keystone relation, with the
  shapes only, in autocommit.** Since DR-S2 (worktree `dq-cabin-miss-build`,
  branch `worktree-dr-primary-key`) the shapes' stream creates `k0`, a heap
  with the primary key `(g, id)` as a unique index over a hidden Keystone
  or - one seed in two - a btree with it embedded, `id` in 20 bits
  (KEY-AB-001-S3, on `wf-key-ab-001` over `f7c0ed209`), and inserts,
  updates, deletes and reads it by its whole key and moves its keys
  (`sim/workload.cpp` `KeyedOp`), the oracle reconciling it by `id`
  (`sim/loop.cpp` `CheckKeyedWrite`). **Not generated**: a keyed write
  inside an explicit transaction, a hidden-Keystone heap among the main
  tables (whose ops issue and name tuple keys, drop, purge and cycle
  columns), a key of another type, and a foreign key naming `k0`. A
  hidden-Keystone heap's surface - the hidden column skipped by `*`,
  `RETURNING *`, `DESCRIBE`, positional `INSERT` - stays covered at unit
  level (`tests/heap_hidden_key_test.cpp`).
- **KG-157. `CREATE`/`DROP TRANSITION` inside an explicit transaction commit at the
  statement**, as `CREATE`/`DROP ASSERTION` do. A `ROLLBACK` does not undo
  them.

## Column slots and `ADD`/`DROP COLUMN` (BW)

Verified on `worktree-bw-instant-add-drop-column` over `bc42a011`
(`instructions/v3.3.0/workorder-bw-instant-add-drop-column.md`).

- **KG-159. An `UPDATE`'s bare literal is refused by the encoder with no byte**
  (BJ-Q3 (c); verified by running on `ds-known-gaps-contained` over
  `e8597253`, DS-S3's review): `UPDATE t SET v = 'seven'` on an integer
  column answers "column 'v' expects an integer" and names no position,
  per row, since `CompileAssignments` types an expression at compile and
  leaves a bare literal to the row's gate. `EncodeAssigned` appends nothing
  because its cells also hold computed values, which are at no byte. An
  `INSERT`'s `VALUES` name theirs since DS-S3; **an `INSERT ... SELECT`'s
  rows name none by rule** - a selected literal would carry its offset in
  whichever text it was parsed from, a view's included - and a refusal the
  var-heap raises for anything but the value's size names none either.
- **KG-160. Rows are never resized after a `DROP COLUMN`** (CD-OI-1 (a), verified on
  `cd-column-slot-cleaning` at `0badb7d6`). `PURGE DROPPED COLUMNS` zeroes a
  dropped column's cells, releases their spills and frees a slot an `ADD`
  had placed, but the bytes stay inside the row size: a dropped declared
  column's are never reusable, and a `SPARE 0` relation gains no `ADD`
  capacity. Resizing (a `REBUILD` into a new tree) needs the invariant-13
  ruling and is not built.
- **KG-465. `PURGE DROPPED COLUMNS` holds its core's statement epoch for its
  whole length; its relation is held a slice at a time since FX-S2**
  (verified on `wf-fx` at `f345189c0`). Since FX-S2 the run's `IX` is given
  back at every yield and asked again, try only, at the next slice, the
  memo revalidated and the column-set digest compared under each new grant;
  a column DDL behind it is granted between two slices and the purge stops
  `TxnConflict`, flagging nothing, to be run again (`alter.md` AL11; the
  proof is `workorder-fx-cures-that-are-quiet-wrong.md` §7, S2-L1 to S2-L4).
  FX-S0 had seen the DDL wait the whole purge - 0.67 s and 1.87 s, granted,
  and once refused after 16.5 s while a segment roll stalled the purge
  (`bench/v3.5.3/results-fx-s0-v3.5.3-246-g74aa16870.md` §2): the wait is not
  cut at the 1 s fault net, as this entry used to say. **What is left**: the
  run's `SuspensionHold` keeps the core's statement epoch at the head's word
  across its yields (FX-S2 built narrow), so for the purge's wall time
  another relation's `PURGE DROPPED COLUMNS` asked after a later DDL fails
  its gate and waits out its 1 s loop, and a dropped relation's reclaim
  waits; a purge stopped by a DDL is not resumed - its client runs it again,
  and every row already cleaned stays clean. A slice's try-only re-ask can
  win against a DDL woken on another core - measured at FX's close (the DDL
  waited the purge out) and answered by deferring to a woken waiter, which
  no cell holds (the close results). A DDL behind a purge still waited
  0.13-2.92 s in the close's rounds before it was granted.
  A dispatcher that cannot park runs it whole, holding the relation
  throughout. A relation with many rows blocked by open writers is walked
  whole again by each re-run inside PURGE's 1 s loop. Owner:
  `docs/spec/alter.md`.
- **KG-162. The CABIN AUTO controller's memory-resident entry is keyed by
  (relation, position)** and survives a drop and a reuse: a candidate
  parked in BUILDING after a refused create on a dropped position stays
  parked for the column that reuses the position until a restart (CD-S3's
  departure). Performance only; an operator's `DROP CABIN` of an auto Cabin
  leaves the same stale entry.
- **KG-164. A column `CREATE CABIN` takes no relation lock**, the controller's or
  an operator's, so a Cabin can land on a column between `DROP COLUMN`'s
  restrict check and its write, or on an open `ADD`'s column and outlive
  its rollback. It is never served - no statement can name the column -
  and `DROP CABIN` cannot reach it by name; `PURGE DROPPED COLUMNS` drops
  one on a dropped position and an `ADD` one on the position it takes (CD,
  verified at `0badb7d6`), so no column inherits it.

- **KG-543. While a type conversion's last transaction rolls back, another
  core can find the column missing** (TYPE-AB-001-S3, on `wf-type-ab-001` over
  `214510929`). The transaction drops the old `sys.columns` row and names the
  new one under one hold of the chain's root, but an abort compensates a row at
  a time and may hold no page across them (`TransactionManager::Abort`), so a
  schema scan between the two reads neither live. A statement compiled on it is
  refused for an unknown column and succeeds when run again. Reached only when
  the tail fails after its first write; reproduced by
  `ConvertColumnFailedFetchTest`, which reads the schema at that moment. Never
  two live columns and never a value under the wrong type.

- **KG-545. Beside a type conversion on a slow drive, a reader on the same core
  can stall for seconds** (TYPE-AB-001-S4, `cores = 1`, the build of the
  milestone's close). With the log on the host's NVMe after back-to-back cells, a
  point read of the relation waited once a run: 61 to 379 ms, and 2.7 to 2.8 s
  where every value spilled. With the log on tmpfs the longest was 21 ms, and on
  the same drive rested 5 ms (one run). A whole-relation `UPDATE` that spills
  stalled it 0.8 s, so the stall is not the conversion's alone. That the core is
  held by an append waiting for the log to drain is a hypothesis: `sys.ash` took
  no sample inside a stall. Owner: `docs/spec/wal.md` (backpressure).

## Expression and predicate Cabins (AQ)

Verified on `worktree-aq-expression-cabins` at AQ-S1
(`instructions/v3.3.0/workorder-aq-expression-cabins.md`).

- **KG-165. A `DROP TABLE` inside an explicit transaction leaves its expression
  Cabins' texts in `sys.cabin_exprs`** (AQ-Q11). The drop can still roll
  back its Cabins' rows, so the texts are removed only by an autocommit
  drop, after its commit; once the transactional drop commits they are inert
  - nothing reads a text no `sys.cabins` row names - and take a little
  catalog space for good. The same holds for a crash between an autocommit
  drop's commit and the removal, and for a `DROP CABIN` whose text delete
  failed after its row was gone.
- **KG-166. A column Cabin's `CREATE` and `DROP` take no relation lock**, as before
  AQ; only the expression and predicate shapes take the relation `X`
  (AQ-Q13), because their text names columns by position and a create
  racing `DROP COLUMN` would leave one naming a dropped column.

## Unique indexes (BX)

Verified on `worktree-bx-unique-index` at BX-S2
(`instructions/v3.3.0/workorder-bx-unique-index.md`).

- **KG-167. A unique build over string keys sharing their 32-byte prefix costs
  O(n²) entry visits**: each row's check walks the whole run (BX-R7 as
  built).
  FM-S0 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s0-v3.5.3-258-g5bb512ce6.md`): reproduced - a unique build over keys sharing a 40-byte prefix takes 158 ms of server CPU at 500 keys and 2,302 ms at 2,000 (n^1.93), 80 times the distinct keys' at 2,000 (those 20 bytes against 60, so the factor is not the prefix's alone; the growth with n is). Standing.
- **KG-168. A busy verdict counts any undecided writer of a row the run names**,
  whether or not its pending version carries the key (`CheckUniqueKey`'s
  conservative busy): a write can wait on a transaction that only touched a
  row whose stale entry names the key. A wait it did not need, never a
  duplicate admitted.
- **KG-169. Row 2 onward of a multi-row `INSERT`, and a KWP load row past its
  chunk's first, meeting an undecided writer of its key is refused
  `TxnConflict`** rather than waited for (BX-Q3 (a)): `ExecuteInsert`
  cannot park mid-statement.
- **KG-170. `ON CONFLICT` reacts to one arbiter** (BU-Q18, CG-Q1 (b)): the tuple
  key, or the column named in `(<col>)` when it is the one column of a
  unique index. A conflict on any other unique index is refused
  `AlreadyExists`, where PostgreSQL's target-less form skips or updates on
  every one, and a multi-column or expression target is refused
  `NotImplemented`. A refusal, never a wrong row. Re-verified on
  `cg-on-conflict-do-update` at CG-S1 (`tests/dml_forms_test.cpp`).
  Owner: CG (`instructions/v3.4.0/workorder-cg-on-conflict-do-update.md`).
- **KG-171. `ON CONFLICT DO UPDATE`'s unique-index re-read has no forced-interleaving
  cell** (CG-S0 reading 1b): the arm reads its holder again under the
  holder's `X`, and a holder moved off the key between the check and the
  `X` takes the insert arm. No cell puts a writer in that gap - it lies
  inside one statement - so the re-read is covered by reading only.
- **KG-172. Under READ COMMITTED inside an explicit transaction, `ON CONFLICT DO
  UPDATE`'s arm reads at the statement's view**, not one minted after the
  holder's `X`: a holder committed by another session after the statement
  began is refused `TxnConflict` (retryable) where PostgreSQL would update
  it. A refusal, never a wrong row; in autocommit each arm row takes a new
  view. Re-minting a view inside a statement is a decision the order did
  not take. Verified on `cg-on-conflict-do-update` at CG-S1's review.
- **KG-173. `sys.relation_stats` counts `ON CONFLICT DO UPDATE`'s updated rows as
  inserts**: the statement finishes as an `INSERT` and hands the one count,
  inserted plus updated, to the insert column. Observability only. *(FE-S4 on `wf-fe`: closed: updated rows are `updates` (`sys-views.md` §7a).)*
- **KG-174. An `UPDATE` that walks its relation costs more server CPU since
  CG-S1** (`6775aec1` against `v3.4.3`). Sources:
  `bench/v3.4.3/results-cg-close-v3.4.3-8-g6775aec1.md` and the attribution
  run `bench/v3.4.6/results-cg-slow-mode-v3.4.6-3-g1011c2f3.md`.
  - **At 10,000 rows it is bimodal.** `UPDATE u SET v = x WHERE name =
    '...'` costs a median of about 825 us of server CPU per statement in
    two runs of three, against about 762 us in the rest and in the
    `v3.4.3` runs (about +8 %, about 6 ns per walked row).
  - **At 1,000 rows it is in 19 runs of 20**: a median of 110 us against
    100.5 us (+9.5 %). The exception sat at `v3.4.3`'s level in a run
    whose 10,000-row walk was slow, so the mode is not fixed per server
    process.
  - **Ruled out by the attribution run**, made on a quiet host with the
    server pinned:
    - the host: the slow mode follows the binary (13 of 20 runs on
      `6775aec1`, 0 of 10 on `v3.4.3`, interleaved within seconds); no
      build or test process ran, run-queue wait is 3-6 us in both modes,
      and the SMT sibling is at most 2.4 % busy in 12 of the 13 slow runs.
      The CPU-time column alone could not exclude a slower CPU;
    - the close's phase-order confound: B's binary through A's phases is
      slow in 7 of 10 runs.
  - **The point `UPDATE` and `INSERT` are within 5 % of `v3.4.3`.**
  - **Open:** why it switches off in some 10,000-row runs (an
    address-dependent state chosen per relation is the candidate), and which code in
    the walk pays it. CG-S1 split `UpdateInner` into its parse and
    `UpdateParsed`, so the compiled walk can differ though its loop and
    `apply` are unchanged.
  - **Next:** a sampler profile, an ASLR-off arm, an `objdump` diff of the
    walk. Measured on the binaries of `f44846ef` and `6775aec1`, with the
    harness at `1011c2f3`; the engine at `1011c2f3`, which has changed the
    dispatcher and index maintenance since `6775aec1`, is not measured.
- **KG-175. Each `ON CONFLICT DO UPDATE` arm row re-runs `UpdateParsed`'s statement
  setup** (resolution, `InitTableAccess`, `CompileAssignments`): with the
  arbiter's lock and lookup, about 5 us a row over a point `UPDATE` at
  `6775aec1`'s close; the setup's own share is not measured. Compiling the
  assignments once per statement, `EXCLUDED` as a per-row slot, is the cut
  if it matters.
- **KG-176. An `ON CONFLICT DO UPDATE` wait after its first write is a refusal**
  (CG-S0 reading 1): a later row meeting an open writer of its key, its
  unique value or its parent is refused `TxnConflict` once an earlier row
  of the statement is written, as any `INSERT` is - only a statement that
  wrote nothing is waited for and run again.

## The query layer and the DML forms (BU)

Verified on `worktree-bu-basic-query-surface-s4` at `a13ceb49`
(`instructions/v3.3.0/workorder-bu-basic-query-surface.md` §6, the review
rows of BU-S4 to S8). Each is a refusal or a cost, never a wrong answer.

- **KG-177. The query grammar's refusals by name reach no client** (BU-Q9): when it
  refuses a statement too, the native refusal is the reply, so `OVER`,
  `NATURAL JOIN`, `DISTINCT ON` and `NULLS FIRST` answer the native parse's
  "expected ..." (`InvalidArgument`) rather than `NotImplemented` by name;
  `WITH` and `LIKE ... ESCAPE` happen to be refused by name natively.
- **KG-178. A statement opening with `(`** - `(SELECT ...) UNION ...` - is routed by
  the dispatcher as an unknown command and reaches neither grammar.
- **KG-179. An aggregate reading an enclosing query's column inside a subquery** is
  refused "an aggregate is not allowed here" where PostgreSQL answers the
  mixed form; the pure-outer form is refused rightly, by the wrong message.
- **KG-180. A lone `NULL` is `varchar`** (BU-Q11): `HAVING NULL`, `WHERE NULL`,
  `SELECT NULL UNION SELECT 1` and `INSERT ... SELECT NULL` into a non-text
  column are refused; `CAST` is the spelling. Likewise a bare `5` from an
  `INSERT ... SELECT` source into an `int32` column.
- **KG-181. `UPDATE ... FROM` reads its `FROM` row only in its WHERE**: a SET value
  or a RETURNING item naming it is refused `NotImplemented`. One relation
  after `FROM` or `USING`; a comma then a `LEFT` or inner join whose `ON`
  reads a relation before the comma is answered where PostgreSQL refuses it.
- **KG-182. Costs measured at BU's close, not cut:** a layer statement holds every
  relation's rows it walks (bounded by `sort_max_rows`), copies each row per
  evaluation stage, returns a cached subquery result by value per outer row,
  and probes `IN (subquery)` linearly; `UPDATE ... FROM`'s EXISTS carries the
  target's own conjuncts, so even a point update walks the target.
- **KG-184. `ON CONFLICT`'s pre-check** keeps the units it took across a wait and
  re-run inside an explicit transaction, and takes a key's unit before the
  foreign-key parent's - the reverse of the row path, a cycle the deadlock
  detector breaks; `DmlFormsTest` has no lock table, so its wait has no cell.

## The advisory optimizer, in the background (CA)

Verified on `worktree-bz-background-advisory-optimizer` at `954abc20`
(`instructions/v3.4.0/workorder-ca-background-advisory-optimizer.md` §7).

- **KG-185. The advisory work still runs on the statement.** Trail recording, replay's
  directory walk and the access statistics are written by the statement that
  executed, as §1.1 of the order reads them; the access statistics are a
  memory add to the core's own part since DA, where they were page 11's
  exclusive hold. Narrowed by
  CF-S1b (on `cf-waystone-premise` at `46c632aa`): the Waystone half runs
  only for a shape an operator opted in. CA did not move
  them: CA-S0 measured them at 0.2-0.6 % of sampled server CPU on scenarios 1-4,
  and switching all three keys off moved no throughput outside noise
  (`bench/v3.2.0/results-ca-s0-premise-*.md`). The order's note, drain, steward and
  published route table (CA-R2..R4) are not built. Neither is the base-fetch hint
  (CA-S3).
- **KG-187. A pinned floor still costs a latched lookup per writer, per statement.** A
  memo removes the per-row cost (`txn.md` §4.4). Lowering the idle burn's
  threshold so the floor would follow was measured and reverted: it added
  nothing on scenarios 1-4 (candidate C2, `results-ca-r1-*`).
- **KG-188. Scenario 2's `--verify` reports 8-12 % failed I1 checks in every arm,
  the base included**, and 13-28 of 400 at `v3.1.0-30`. Nobody has determined
  whether this is the driver's read skew or an invariant slip in the engine.

## The Waystone opt-in (CF)

Verified on `cf-waystone-premise` at `46c632aa`
(`instructions/v3.4.0/workorder-cf-waystone-premise.md` §8.6; owner
`docs/spec/waystone-concpets.md` §4a-§4e). What Branch O closed is restated
in the entries above (the point-read recording cost, the registration scan,
the claim's deepening trap, the leak per mount); these are what it leaves.

- **KG-189. Warm-up after every mount.** Trails are unlogged and discarded at every
  mount (CF-O-Q2 (a)), so after any restart, clean or not, an opted instance
  records again on its second execution on one core and replays only from
  its third. The opt-in survives; its trails do not.
- **KG-190. An opt-in lapses at a `kFingerprintVersion` bump.** An opted row of the
  old version records nothing, keeps no root and reads `waystone = 0`; the
  mount logs `INFO [waystone] <n> opt-ins lapsed at fingerprint version <v>` while
  no current row of its `fetch_id` is opted. Nothing carries the bit
  forward, since that would need stored text (CF-O-Q12 (a)): the operator
  re-issues `WAYSTONE ON`.
- **KG-191. The refill: a whole-chain scan of `sys.patterns` per core per schema
  word move, while anything is opted.** Every core drops its opted map at a
  word move and refills it at its next opted-candidate `SELECT`. The word
  moves on DDL, on a clustered or index root growth (which DML causes, on
  every core but the growing one), on a `CABIN AUTO` create or drop, on a
  catalog-writing resolve and on an opt-in, so it is not "per DDL". Bounded
  by the rows ever opted; not measured.
- **KG-192. An opt-in is a shape under what it bound** (DI-S3, superblock 38;
  verified on `di-shape-identity` at DI-S3's commit): the row carries the
  binding, a committed `DROP TABLE` ends the opt-ins naming the relation,
  and two bindings of one text keep two directories. What is left:
  - **A dispatcher with a transaction manager and no log never sees a
    drop commit** (`EndDdlScopeById` reads the commit's LSN), so there the
    opt-in outlives the drop until a mount; no server is built that way.
  - **An ended row stays**, its bit and root cleared, naming a dropped oid:
    one 178-byte row a dropped relation's opt-in, never reclaimed.
  - **A renamed relation's opt-in is inert, not ended**: its text no longer
    compiles, and the row waits for `OFF <fetch_id>`.
  - **`OFF <select>` over an example that binds only part of its
    relations** (a join whose second relation is gone) names a binding no
    row has and answers `unchanged`.
  - **A `SELECT` over more than 16 distinct relations cannot be opted in**
    (`NotImplemented`).
- **KG-193. The opted path's own costs are left as built** (CF-O-Q13 (a)): every
  re-record takes the directory page exclusive, which dirties it
  (`src/stats/waystone_dir.cpp`, `LookupOrCreateWaystonePage`'s `Get`), and
  every replayed statement builds `TrailReplay::Build`'s per-statement step
  map (`src/exec/trail_replay.cpp`). CF-S0 measured no cost there to
  remove. CF-S2's close prices the opted path whole: `scanprobe` opted is
  level with the engine before O, which recorded it anyway (-0.3 % server
  CPU, inside the spread; `bench/v3.4.0/results-cf-s2-close-v3.4.0-9-g46c632aa.md`).
- **KG-194. The mount's per-opted-row directory create is unmeasured.** Each opted
  row costs the mount, before the listener binds, one device read of the new
  page's id and, on an id the device still holds, a zero write and a sync on
  the data-sync thread, plus one logged overwrite. The cursor restarts at
  128 at a clean mount, so the zero-write arm is the common one after a run
  that reclaimed pages.
- **KG-195. Measured at CF-S2's close, at `cores = 1`** (`v3.4.0-9-g46c632aa`,
  `bench/v3.4.0/results-cf-s2-close-v3.4.0-9-g46c632aa.md`): the steady
  state. With nothing opted, the lookup cells land on CF-S0's arm C (both
  keys off). An opted `scanprobe` keeps its gain, and another shape's opt-in
  costs the rest nothing measurable. **Still unmeasured:**
  - the refill under a moving word, and the mount's added cost. The harness
    has no cell for either: the refill needs root growth during a read cell,
    and the mount cost needs many opted rows.
  - a cold pool and a size sweep.
  - `cores > 1` beyond the one `scanprobe` cell the close ran (the results
    file).

## Catalog chains past the old ceiling

Verified on `worktree-fix-catalog-page-ceiling` at `0e539d46`, 2026-10-18;
every entry re-read at `bf289a82`.
Since superblock 31 every page a catalog chain grows onto comes from the
general supply and the reserved range 17..127 is deleted (`catalog.md` CT5,
`crosscore.md` CC12 CR3). The operator ruled "$!recommended" on 2026-10-18,
taking CLA's recommendation on each of the change's nine decisions; D4 and
D9 were to record these costs and fix nothing, and the rest are costs the
change's stages found and left.

- **KG-196. A cold `sys.tables` walk can spend an `INSERT`'s no-refuse window.**
  (D4.) A grown catalog page is an ordinary evictable frame (`eviction.md`
  EV3). An `INSERT` opens its `NoRefuseWindow` (`command_dispatcher.cpp`
  :8830) before `AdmitExplicitRowId` (:8895) or `AllocateRowId` (:8922)
  walks `sys.tables` from its root to the relation's row, so every cold page
  of that walk faults inside the window and spends one frame of its
  64-frame share (`page_store.hpp`'s `kWindowFrames`), which is never
  returned (`DevicePageStore::ReserveFrame`). A walk past 64 cold pages, on
  a pool that is full with nothing reclaimable, reaches `FailStop` instead
  of a `ResourceExhausted` refusal. That needs a `sys.tables` chain of more
  than 64 pages, about 3,900 relations (61 `sys.tables` rows per page),
  cold, with a full pool. Not
  reproduced. Moving the first row-id call ahead of `NoRefuseWindow::Open`,
  or memoising each relation's `sys.tables` row address (which also removes
  the O(chain) walk per `INSERT`), would close it; the second was CLA's
  proposed follow-up. **No owner.**
- **KG-197. `WAYSTONE ON` scans the whole of `sys.patterns` under page 9's
  exclusive hold.** Restated on `cf-waystone-premise` at `46c632aa`, re-read
  at `bf289a82` (a committed `DROP TABLE`'s `Catalog::EndPatternsNaming`,
  DI-S3 `6bedc13f`, walks it whole under the same hold too); the
  statement-path registration scan this entry named (D9.) is gone with
  `Catalog::RegisterPattern` (CF-S1b), so no `SELECT` scans or writes the
  chain. `Catalog::SetPatternWaystone` holds the root exclusive across the
  call: `ON` walks the chain for a current row and, finding none, inserts
  through a second walk; `OFF` walks it whole, since it clears every row of
  the `fetch_id` of any version. Each costs O(pages) with every other core's
  `WAYSTONE` waiting behind it, and the chain only grows: `OFF` keeps its
  row, no row is ever retired, and a fingerprint version bump leaves the old
  rows in place. On a superblock-33 volume the chain holds only the shapes
  ever opted, so its length is what operators opted, not what traffic
  repeated. The gated cells, `AMountClearsEveryWaystoneRootOfALongPatternChain`
  (1,500 opted rows) and, with `KDS_TEST_LARGE_CATALOG` set,
  `CatalogPageCeilingTest.AMountClearsEveryWaystoneRootOfAPatternChainPastTheOldBound`
  (17,000 past 128 pages, 212 s at CF-S1b), build their chains through it.
  **No owner.**
- **KG-198. Every mount dirties every `sys.patterns` page.** Narrowed by CF-S1b
  (on `cf-waystone-premise` at `46c632aa`): on a superblock-33 volume the
  chain holds only the rows ever opted. The advisory discard
  (`server::DiscardAdvisoryState`, run at every mount) renews every opted
  row's root and clears every other in one `kWrite` pass,
  `Catalog::RenewPatternDirectories`' second, whose walk fetches each page
  exclusive, and an exclusive fetch marks the frame dirty (`device_page_store.hpp`, "Get() marks the
  frame dirty"), so the mount's completion checkpoint writes the whole
  chain back whether a row changed or not. A shared walk plus an upgrade
  would cost a second fetch per page that holds a directory; nobody has
  measured either. **No owner.**
- **KG-199. The delete-mark purge walks the whole catalog with no yield.**
  `Catalog::RetireDeleteMarks` visits every page of every catalog chain
  exclusive (`kWrite`) in one call on core 0's 50 ms tick
  (`CommandDispatcher::SweepSettledDeleteMarks`, gated on the mark count
  and the settlement's progress), so its cost is the whole catalog's size,
  which the old 128-step bound used to cap. Performance only: what it
  retires is correct. DT read it and built nothing (DT-Q6 (b)): it is a
  tick's call, no statement, and has no session a `BuildRun` is built on.
  **No owner.**
- **KG-201. The sim's restore with `skip_recovery` runs no advisory discard.**
  `SimInstance::CreateFromBackup` leaves the discard to `Boot`, which runs
  it only when it runs recovery, so a restored image booted with
  `skip_recovery` keeps its Waystone roots (its access statistics start
  empty at every boot since DA, being the boot's dispatcher's memory),
  and since CF-S1b skips the directory renewal too; it sets the opted count
  by `RecountOptedPatterns` instead (on `cf-waystone-premise` at
  `46c632aa`).
  Before the change `CreateFromBackup` discarded after `Boot` whatever the
  option said. A restore that skips recovery ships in no configuration;
  only the harness can build one. **No owner.**

## The plan clause (FO)

Verified at FO-S1 on `wf-fo`.

- **A declined clause is said in `ANALYZE` alone.** FO-Q2 (a) asks for an
  `S_NOTICE` in the reply; `wire::FrameKind::kNotice` is declared and no
  path emits one, so a plain execution whose clause was declined answers
  its rows with no word of it. `plan_source` reads `clause_declined` only
  where no other source ran; otherwise the source that ran.
- **No clause in a subquery, beside a subquery predicate, on `FOR UPDATE`,
  or on a query-layer statement** (FO-R8's second sentence, FO-Q6, FO-Q7
  (b)): each refused `NotImplemented`. A query-layer statement that fails
  the native parse before the clause is refused by that parse's own error,
  not by the clause's.
- **Level 2's forms do not steer the ladder** (FO-S2): a form is met by
  the arm the class's ladder chose, so `TUPLE_KEY (RANGE)` beside a key
  equality is declined, not taken as a range. `ORDER (a, *)`'s rest is the
  other sources' order with the prefix moved ahead, not a search entered
  with the prefix fixed. With an
  `ORDER BY ... LIMIT` the ordered walk is the index arm the ladder takes,
  so `INDEX (PROBE)` there is declined. An index named `order`, `access`,
  `build`, `trail` or `variant` cannot be named by an `INDEX` pin.
- **The four byte-for-byte contract suites** (waystone, index, cabin,
  inner-build) carry no clause cell; `tests/plan_clause_test.cpp` compares
  eight clauses' rows with the unclaused statement's under every
  `join_order`.

## The join planner (CB)

- **KG-202. An aggregated join's `SUM` can overflow in one join order and not in
  another.** Read at CB-S2's review on `worktree-cb-join-planner`: the int64
  accumulator checks every partial sum (`src/exec/aggregate.cpp`, the
  `SUM` fold), so for one set of rows `MAX, 1, -1` refuses `OutOfRange`
  where `MAX, -1, 1` does not. Since CB-S2 the join planner chooses the
  order rows reach the fold, and a catalog change (`CREATE INDEX`, a Cabin)
  can change it, so the same statement over the same rows can move between
  an answer and a refusal. Never a wrong answer. Owned by
  `docs/spec/aggregate.md`.

- **KG-203. A reordered plan's `ANALYZE` numbers steps one way and columns
  another.** A step line prints the step's id, its relation's written
  position (CB-Q3), while a `ColumnRef` prints `up:slot.col` with `slot` the
  execution position (`src/exec/plan_printer.cpp`). Correct, and easy to
  misread on a `reordered=1` plan. Owned by `docs/spec/parser-v2.md` I12. *(FE-S1 on `wf-fe`: stated as built in `parser-v2.md` I12; the gap stands.)*

- **KG-204. The planner prices a relation at `kAssumedRelationRows` until its prior
  is published.** Since CC-S3 a relation's prior replaces the constant
  (`docs/spec/plan-stats.md`), but a mount after a crash, or a restore,
  starts empty (a clean shutdown's priors are kept, CY-S1a `59dcf2af`,
  `plan-stats.md` §8): until
  the steward's first publish - a second after a planned statement first
  meets the relation - the plan is data-free. Owned by `plan-stats.md`.

- **KG-205. A join subset no run measured is estimated from priors and constant
  selectivities.** `card(T)` exists only for the prefixes of orders that
  ran; another order's prefix is priced from the relations' priors, the
  literal constants and `1 / rows` per join key, which can be wrong by
  orders of magnitude for a skewed join. The 10 % switch margin and the
  build's quarter-cap guard bound how far a wrong estimate moves a plan,
  not whether it does. Owned by `plan-stats.md`.

- **KG-206. The prior samples at most four root children and their leaves**, so a
  wide root's subtrees and a tree whose leaf fill varies a great deal
  (mid-splits beside full appended leaves) are estimated from a small
  sample; above height 2 the stratified estimate has no unit test of its
  own (it needs about 130,000 rows). Verified at the stratified prior's
  commit on `worktree-cc-stats-planner`; CC's close re-measures it against
  true counts. Owned by `plan-stats.md` PS1.

- **KG-207. A relation created and loaded after mount runs some join plans 12-30 %
  slower than one restored from a copy of the same data**, on the opening
  binary as well: found at CC's close on scenario 2's customer-statement
  (`bench/v3.2.0/results-cc-close-v3.2.0-184-gc547ef14.md`), cause not
  diagnosed. Not the planner's: both binaries show it with the order
  forced. It makes the 200,000-cargo flip measure +7-10 % on such servers
  where it measures -4.6 to +4.1 % on clean ones, and the close's clean
  -44.7 % at 10,000 cargos was not reproduced by the re-measure at
  `1a9168d3` (-28.8 % on both binaries,
  `bench/v3.2.0/results-cc-close-prior-v3.2.0-186-g1a9168d3.md`) - the estimate's saving
  (`switch=0.68`) is not realised at that size, since a walk rejecting rows
  on their bytes is cheaper per row than the model's walk. Owned by
  `docs/spec/eviction.md` until diagnosed.
  FM-S1 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s1-v3.5.3-259-g19e06ba24.md`): not reproduced in the form run - a join over relations loaded in the run, timed again after a restart of the same file, reads 0.79 to 1.23 times round by round over 10 rounds, no direction, a spread that does not exclude 12 %; a restored copy, the entry's arm, not run.

- **KG-208. A block of more than four relations is ordered greedily from priors
  alone**: it keys no posterior, so no observed cardinality reaches it.
  Owned by `parser-v2.md` I12.

- **KG-209. Which kind serves a step is still chosen by rank, not by statistics.**
  An index is taken ahead of a walk however unselective its key
  (`index.md` IX9's crossover); CC-Q1 (a) put statistics into the order
  only. Owned by `index.md` §9. Measured by PLAN-AE-001 (`6fbb56436` to
  `909786a7b`, `bench/v3.7.9/results-plan-ae-001-s*`), in memory, `cores = 1`:
  - **no `LIMIT`**: the walk is the faster above 3.5 to 6.3 % of a narrow
    btree's rows, and a value on 95 % runs 2.7 to 4.5 times slower by the
    index;
  - **a plain `LIMIT`**: closed over an index pinned whole by PLAN-AG-001-S1,
    whose step stops (`index.md` IX8d): 16 µs on a value of 95 %, the walk's
    own, where it was 4,754. Over a partial prefix or a range the
    index still collects every entry first;
  - **a join**: a literal's index outranks the join key's at equal prefix
    length (`index.md` §8a), 1.2 to 88 times slower where each column has an
    index of its own, the joined relation is filtered too and the value is on
    1 % of the rows or more.
  A plan's pin or a `WHEN` variant is the remedy without a build, and so since
  PLAN-AG-001 is a pin with `CAP n`, which gives the index up at the run (IX8e), and
  `INDEX (SKIP)`, which enters one the ladder cannot (IX8f); the engine chooses neither.
  `ADVISE PLAN` proposes a pin for one relation without a `LIMIT` since
  PLAN-AE-002-S4 (`plan-stats.md` §12); the ladder is as it was. No advice pins
  an arm in a join, the third case above, or weighs a second index.

## The `sys` views and the statistics stores (BO)

Verified on `bo-relation-stats-checkpoints` at `86d1fe1a` (BO-S7). Owned by
`docs/spec/sys-views.md`.

- **KG-210. Six refusals over a view name no byte**: aggregation (AG12), a
  subquery predicate and a column-to-column comparison (`HandleCatalogView`),
  a join and `ANALYZE` over a view, and an unknown `sys.<name>`
  (`SelectBody`, both `command_dispatcher.cpp`) answer a bare `ERR`, against
  the rule that every refusal carries the offending token's byte. The
  boolean-conjunct and function-call refusals beside them do carry it.
- **KG-211. `SHOW PAGE` names every page that is not a btree page `HEAP`**
  (`PageSlotsView`, `src/server/sys_views.cpp`): an anchor, var-heap, map
  or undo page is labelled `HEAP` and its contents read as heap slots. A
  diagnostic's mislabel, not an answer; the page type byte is the
  authority, and the view's `page_type` should spell it. *(FE-S4 on `wf-fe`: closed: the type byte is spelled, slots read only of a slotted page (`sys-views.md` §7a).)*
- **KG-212. A view's read costs the writer of a latched part the records that meet
  its copy**, never a wait (DL-S2): a record tries its part's latch and is
  dropped and counted where a reader holds it (`sys.meta`'s `*_busy`
  fields). Bounded by the part (4096 shapes, 4096 waits, 1024 runs, an ASH
  ring). Measured at DL's close (`bench/v3.4.17/results-dl-close-v3.4.17-11-g30e169df.md`,
  `storm8`, on a host that was not quiet): one session reading
  `sys.statement_stats`, `sys.relation_stats` and `sys.meta` in a loop
  beside 16 point-`SELECT` clients at `cores` 8 cost 254 dropped
  `sys.statement_stats` records in 1.03 million statements (0.00025 a
  statement) and 38 `stats_ring` waits, all of them the reader's; **what it
  does to the described statements' tail is not resolved** (DL-Q9's bar,
  M3): every p99 of that run was 4-6 ms in both arms, the host's. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-213. DL-Q4's two words are unpriced** (DL-S6): the buffer pool's hit count
  (`device_page_store.cpp`, `hits_.Add()`) and `CapturedPlans::CountServed`
  are one word every core writes on a statement's path. DL's close measured
  each against the same binary with it skipped and found nothing above the
  floor (+0.26 us and -1.02 us a statement, inside 4.5 us and 8.3 us of a
  contended host's spread), so they stay as they are; a quiet re-run of
  `pool8x` and `join8ix` (the archive's `dl_close.py`) is what prices them. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-214. A shape past a part's 4,096 statement shapes loses its record, every
  time** (`sys.statement_stats`, `kShapesPerCore`): at 6,000 live shapes DL's
  close found B dropping 0.28-0.30 of `sys.statement_stats` records, counted
  in `statement_stats_dropped`. A bound, as designed, and now reached: with
  the eviction cliff gone (DL-S1) a statement reaches it at 20,902 a second
  where it used to stall first. *(FE-S3 on `wf-fe`: stated as built in `sys-views.md` §6.1, "The bounds, as built"; the gap stands.)*
- **KG-215. An in-process restart keeps the statistics stores**: they are
  process-wide, so the sim harness's restart (`sim/`) and a test's second
  instance in one process see the rows the first wrote. A real restart
  empties them. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*

### What a statement shape costs (DF-S1)

Verified on `da-q8-memory-bound-key` (branch
`worktree-df-statistics-coverage`) at `ee89842e`. Owned by
`docs/spec/sys-views.md` §6.1-§6.1b.

- **KG-217. A write's read cost is in no column.** `rows_examined` and `pages` are
  NULL for an `UPDATE` and a `DELETE` - their walk is the dispatcher's and
  counts nothing - and for a query-layer `SELECT`, whose walks are not
  summed; a subquery's chain is counted nowhere. `page_reads` and the time
  split do cover them. *(FE-S1 on `wf-fe`: closed for `UPDATE`, `DELETE` and the locking read, which count their row walk; the query layer and a subquery chain stated (`sys-views.md` §6.1).)*
- **KG-218. The cost columns cost a point read +0.44 us of server CPU** at
  `cores = 1` (+0.27 to +0.54;
  `bench/v3.4.13/results-cx-close-bisect-v3.4.13-1-g11f72ce9.md`), kept on
  the operator's word of 2026-11-19 and **not attributed**: folding the
  session's sample where a wait is booked recovered nothing
  (`bench/v3.4.13/results-df-close-remedy-v3.4.13-15-g9f588fa2.md`). Their
  share of an index-served read and of a write is not measured, nor
  anything at `cores` above 1.
- **KG-219. `sys.statement_stats` and `sys.statement_histogram` copy every shape
  under each part's latch**, and a shape is 624 bytes, from 184: the delay
  the records a read's copy drops (above) grew with it, unmeasured. *(FE-S3 on `wf-fe`: stated as built in `sys-views.md` §6.1, "The bounds, as built"; the gap stands.)*
- **KG-220. `sys.refusal_stats` assumes one writer a core** and checks nothing: two
  threads recording as one core lose counts. Its bound, 64 codes, is
  asserted against the wire registry's last entry as it stands, not against
  a count, which the registry does not have. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-221. No cell** empties the stores across a process restart or a restore
  (an in-process restart keeps them, above), counts a deadlock's victim in
  `conflicts`, or reads `rows` under a KWP `max_rows`; the two-core cell has
  not run under `tsan`.

### Transactions and the read horizon (DF-S2)

Verified on `da-q8-memory-bound-key` (branch
`worktree-df-statistics-coverage`) at the commit that adds this section.
Owned by `docs/spec/sys-views.md` §6.1c, §6.6 and §7.

- **KG-222. A view's age is its minter's statement head, not a clock read at the
  mint.** `read_horizon_age_us` and `view_age_us` overstate a view's age by
  the time from the statement's head to the mint: its parse and its
  catalog revalidation. The waits a statement takes before it runs - the
  commit ceiling, its core's run queue - are before the head, and a re-run
  after a lock wait takes a new one. No clock is read on a statement's path
  for the stamp; a KWP load chunk, which is no staged statement, reads one a
  chunk. A statement resumed after a park mints, if it mints then, under
  the head of whichever statement its core staged last. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-223. The horizon's three fields are not one snapshot.** Each core publishes
  its bound and its stamp in two stores, and a reader pairs them unguarded:
  a core in the middle of a mint answers the bound it lowered with the
  stamp its slot held before, `none` where it held no view. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-224. A reader of the fields reads its own view** where nothing older is
  held: no `SELECT` can see `none` for the horizon's LSN or its core. The
  age reads `none` on an instance with no clock. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-225. A view the engine holds outside a session has no row in
  `sys.session_state`**: a declaration build's lock-holder transaction is
  in the horizon's fields and in no session's `view_age_us`, and a session
  the listener has not run a statement for has no row at all. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-226. The counts assume one writer a core** and check nothing, as
  `sys.refusal_stats` does. `commits` is counted by the transaction
  manager, so a fixture's manager that names no core counts into core 0. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-227. Measured with DF-S3 and DF-S4, not apart**: the three stages cost a
  tuple key `SELECT` +0.07 us of server CPU at `cores = 1` and a write
  nothing the floor shows
  (`bench/v3.4.13/results-df-close-final-v3.4.13-17-gc16b4fc2.md`); a knob
  run could attribute none of it to the stamps or to the session's words
  alone. `cores` above 1 did not resolve.
- **KG-228. `wait_aborts` takes a statement whose descent noted a stale path**
  and which then failed, having written nothing, for another reason: the
  site tests the note, not the refusal's code, and such a statement is not
  run again. Read, not reproduced. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-229. No cell** drives a failed `COMMIT`, a parked `strict` commit whose sync
  never comes, a load stream's failed chunk or a structural re-run into
  `aborts` and `wait_aborts`, or reads a load chunk's stamp; the two-core
  cells have not run under `tsan`;
  and no cell checks that a process restart or a restore empties the store
  (an in-process restart keeps it, as it keeps the BO stores above).

### Index and relation usage (DF-S3)

Verified on `da-q8-memory-bound-key` (branch
`worktree-df-statistics-coverage`) at the commit that adds this section.
Owned by `docs/spec/sys-views.md` §6.2a and §6.2b.

- **KG-230. `sys.access_stats` has no `rows_examined` and `rows_matched`.** DF's
  part C names them. The format event that stood in the way went with DA-S1,
  which moved the store to memory, but DA changes nothing that is counted
  (its §6, DA-R1), so it did not add them either. **No owner.** (Re-read on
  `da-access-stats-memory-resident` at DA-S1.) *(FE-S1 on `wf-fe`: closed: `rows_examined` and `rows_matched` a shape (`sys-views.md` §6.2d).)*
- **KG-231. An index a write's `WHERE` subquery reads through is counted nowhere**:
  that chain's counters are dropped where it runs. An index that reads 0
  is therefore not proven unused by the count alone; neither is a unique
  index, nor a foreign key's. *(FE-S1 on `wf-fe`: stated as built in `sys-views.md` §6.1; the gap stands.)*
- **KG-232. `lock_deadlocks` is not every deadlock**: the two paths that write no
  `sys.lock_waits` row (a victim whose slot had flipped, an online build's
  drain) are in no column. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-233. `last_used` is a statement's head, not the run's own instant**, and a
  statement resumed after a park stamps the head of whichever statement its
  core staged last. An index whose slot in the dispatcher's eight-slot cache
  another index took pays the part's latch and a lookup at its next read.
  No cell puts two indexes in one slot, or swaps the store under a cache. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-234. An index-served read pays +0.18 us of server CPU** for DF-S2..S4 at
  `cores = 1`, +0.11 us over a tuple key read's share
  (`bench/v3.4.13/results-df-close-final-v3.4.13-17-gc16b4fc2.md`): what is
  left of the fold after its latch, lookup and clock read went (-0.18 us),
  the per-seek counter and the wider per-step counters, not told apart.
- **KG-235. No cell** counts an index step under an outer step (one walk a row of
  the outer), a sub-chain's or a hoisted step's, or a step that named an
  index and walked its relation instead (`indexes = off`, an index dropped
  under a compiled chain); the two-core cell has not run under `tsan`.

### Space (DF-S4)

Verified on `da-q8-memory-bound-key` (branch
`worktree-df-statistics-coverage`) at the commit that adds this section.
Owned by `docs/spec/sys-views.md` §6.2c and `docs/spec/plan-stats.md` §6.

- **KG-236. `est_delete_marked` exists only for a relation the steward seeds**: one
  a searched join block named, or whose prior a clean shutdown carried. A
  relation read and written by single-relation statements alone reads NULL
  for good. Nothing gathers it on request; `GATHER STATISTICS` counts live
  rows and does not fill it. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-237. It is a sample of at most four leaves** above height 1, scaled by the
  prior's leaf count: deletes clustered in leaves the sample missed read 0,
  and ones clustered in a sampled leaf read many times their number. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-238. An append is counted nowhere**, so `leaf_divisions` says nothing of how
  fast a tree grows; `leaves` does. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-239. The count is taken under the divided leaf's exclusive hold**: no latch
  since DL-S2 (`f511df53`), but a core's first division of any tree
  allocates under that hold (DF-Q22 (a)). Not measured. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-240. `est_delete_marked` can be older than the relation's last seed**: a
  seed that read no leaf keeps the estimate the one before it made. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-241. `leaf_divisions` and `leaf_compactions` are the process's**, not the
  instance's: an in-process restart keeps them, as it keeps the BO stores. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-242. No cell** samples a tree of height 2 or more for delete-marked rows,
  counts a division on a second core, drives a division that fails, or
  reaches the store's bound.

### A row is one binding's (DI-S1)

Verified on `di-shape-identity` (branch `worktree-di-shape-identity`) at
DI-S1's commit. Owned by `docs/spec/sys-views.md` §6.1, §6.1a and
`include/kds/stats/statement_binding.hpp`.

- **KG-243. A `SELECT` the native grammar does not parse has no fetch id.** A parse
  that stops in the middle answers no fingerprint (`parser.hpp`), so a set
  operation and every other form only the query layer reads is kind
  `SELECT` at `fetch_id = 0`. Since DI-S1 that is one row a binding, so no
  row sums statements over different relations; it still sums every such
  text over the same relations, and its `shape_text` is the first one
  seen. Giving such a statement its own fetch id is not built. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-244. A statement refused part way through its bind is the row of what it
  had declared by then**, not the row its text has once it binds whole: a
  join whose second relation does not exist is counted under its first. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-245. More than 16 distinct relations are not told apart**: one `over` row a
  shape. *(FE-S3 on `wf-fe`: stated as built in `sys-views.md` §6.1, "The bounds, as built"; the gap stands.)*
- **KG-246. A dropped relation's rows stay until a restart** and count against
  the part's 4,096 (DI-Q7 (c)): a workload that drops and creates relations
  fills a part with rows no call can reach, and the shapes after them are
  dropped and counted. A reclaim was built at DI-S1 and taken out at the
  close: run where a part needs room - a statement's own record - it
  scanned the part and read the catalog on that statement's path, which
  `rules.md` §3a forbids. A reclaim off the statement's path is not built. *(FE-S3 on `wf-fe`: closed: the rows go when the relation's reclaim finishes, on core 0's tick (`sys-views.md` §6.1).)*
- **KG-247. DI's cost on a write is not resolved.** At the close
  (`bench/v3.4.15/results-di-close-v3.4.15-12-g871845e4.md`) no cell was
  slower outside its own spread, the point reads were level, and a keyed
  `INSERT` and the FK insert read about 0.4 us dearer at `cores = 1` in
  10 and 9 of 12 lifetimes - inside the spread, on a host with no counter
  to place it. Not chased.
- **KG-248. A shape's slot grew to 768 bytes from 624 and its key to 168 from 24**,
  so the copy a view read makes under each part's latch grew with them
  (above), unmeasured. *(FE-S3 on `wf-fe`: stated as built in `sys-views.md` §6.1, "The bounds, as built"; the gap stands.)*
- **KG-249. `sys.ash`'s `fingerprint` is the text's** (DI-Q9 (a)): a reader who
  joins a sample to `sys.statement_stats` by it meets every binding's row. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-250. No cell** drives `ResolveNames`' second resolve through a statement
  (the rewind is pinned on the binding alone), or a refused commit's and a
  refused page wait's rebuilt reply carrying the binding; the walk's
  rebuilt reply is pinned on the two-core rig.

### The Cabin controller's signal is a candidate's (DI-S2)

Verified on `di-shape-identity` (branch `worktree-di-shape-identity`) at
DI-S2's commit. Owned by `docs/spec/cabin-controller.md` PO7c.

- **KG-251. A candidate is a relation and a column position, not a column.**
  Nothing tells the signals of a `DROP COLUMN`, so a position `ADD COLUMN`
  reuses after `PURGE DROPPED COLUMNS` inherits the dropped column's
  decayed heat until it decays. Found at DI-S0; not a text identity and
  not fixed by DI.
- **KG-252. A fingerprint whose candidacy moves between two columns of one
  relation is two signals**: the old one decays where it was overwritten
  whole before DI-S2. No decision is priced with more heat than before the
  move.
- **KG-253. One fingerprint is now as many signals as the relations it targets,
  plus one for its executions with no candidacy, under the same 4,096
  cap** (`kMaxTrackedFingerprints`, `[PROPOSED]`, unmeasured): 41 texts
  under 100 namespaces pass it where 41 entries stood before. Past the cap
  the fold evicts the coldest to admit a hotter newcomer, in one pass a
  part on the controller's tick (DL-S1, `18664808`), not on a statement's
  path. The eviction rule is unchanged; its reach is what moved.
- **KG-254. A dropped relation's signals are not forgotten at the drop**: they
  name an oid no statement can bind again, decay, and are evicted when the
  table is full.

## Wait events and ASH (CJ)

Verified on `cj-wait-events-ash` at the milestone's close
(`instructions/v3.4.0/workorder-cj-wait-events-ash.md` §8).

- **KG-255. `sys.ash` never shows ON_CPU** (CJ-Q12). The sampler runs between polls, so a
  task that is using CPU reads RUNNABLE; the exact figure is `sys.wait_stats`'
  `cpu.on_cpu`. Weaker than Oracle's ASH for CPU attribution. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
  *(FZ-S2 on `wf-fz` at `ce67483ff`: RUNNABLE is the run queue, sampled
  between polls, and reads it larger than `sched.run_queue` does - 0.31 of
  `commit.wal_flush`'s samples against 0.08 of its time at 4 cores and 32
  terminals; the event, not ASH, measures the queue.)*
- **KG-256. `ash_capture_arg_hash` does nothing outside its unit test.** The only hash
  the engine has, `fingerprint->arg_hash`, is taken after a KWP bind is
  substituted into the text, so it covers bind values, which WD11 forbids
  recording. Publishing it waits for the operator's ruling (a hash of a
  low-entropy value can be reversed). *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-257. Records not filled**: `trx_id`, `step_id`, `origin_session` and the
  cross-core flag are always 0 and `sys.ash` does not show them. `xcore.*`,
  `res.eviction_retry` and `sysio.writeback` have no booking site; several
  events have unfilled parameters (`docs/spec/wait-events.md` marks each). *(FE-S2 on `wf-fe`: stated as built in `wait-events.md`, "What the events do not cover"; the gap stands.)*
- **KG-258. An unscoped park** on a core that is not strict is counted
  (`unscoped_parks`), booked to no event, and leaves the task WAITING on
  `cpu.on_cpu`. *(FE-S2 on `wf-fe`: stated as built in `wait-events.md`, "What the events do not cover"; the gap stands.)*
- **KG-259. A reactor's idle block is not capped at the next sample time**, so a batch can
  read as late by up to `max_idle_block_ms` (10 ms), which at the 100 ms minimum
  interval is exactly the late threshold. *(FE-S2 on `wf-fe`: closed: the idle block ends at the next ASH batch (`wait-events.md`, "What the events do not cover").)*
- **KG-260. `session_id`** is a private counter, not the KWP handshake id; a session's
  rows in `sys.session_waits` do not join to a client-visible id. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-261. The settings are process-wide** (`SET ASH`, the `ash_*` keys): two instances
  in one process share one kill switch. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-262. A `sys` view answers no aggregate** (AG12), so a panel counts client-side.
  KDS Studio is not in this tree; `tools/ash_panel.sql` is the data contract. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-475. `sim/`'s one-core loop drives no core runtime.** The multi-core harness
  (`ckdbs-sim-mc`, EC) turns `CoreRuntime`s with strict wait scopes on, so in
  a Debug build I2 is asserted over its corpus too; its statements are the
  narrow set `sim/README.md` lists.
- **KG-264. S4**, the Cabin controller's wait signal (WE13, `[EXPERIMENTAL]`), is counted
  and shown in the snapshot and read by no decision. *(FE-S2 on `wf-fe`: stated as built in `wait-events.md`, "What the events do not cover"; the gap stands.)*

## Streamed replies (CE)

Verified on `ce-streaming-reply` at `9e568b44` (CE-S1..S4); the first
bullet re-verified on `dj-connections-sessions-cursors` over `56855c48`
(DJ-S4). Owned by
`docs/spec/protocol.md` §7; the order is
`instructions/v3.4.0/workorder-ce-streaming-reply.md`.

- **KG-265. A parked walk is bounded by the lifetime ceiling's value, 60 s by
  default** (DJ-S4; it was bounded only by its socket). Until then a client
  that stops reading holds the walk's read view (the purge horizon), its
  borrow (every DDL taking the relation `X` waits, refused `TxnConflict` at
  the 1 s fault net) and its core's reader-lease slot. Its consequences
  within that bound:
  - **an explicit transaction outlives the ceiling for as long as its
    statement runs** (CE-A7): `ExpireOverdueTransactions` skips a
    connection with a statement running, and the park's own bound counts
    from the park's start or the client's last taken byte, not the
    transaction's - so a client that reads slowly holds the walk without
    bound unless `statement_ceiling_ms` is set (FB-S1), which cancels the
    statement at that ceiling however the client reads;
  - **the cancel says "cancelled by request"**: the client is not told the
    ceiling ended it; the server log says so;
  - **4,096 parked walks fill their core's reader-lease slots** (256
    before FB-S1)
    (`txn::kMaxRegisteredReaders`, `sched.md` §3), and a further walk's
    head on that core is refused `OutOfSpace` until one ends.
- **KG-266. Only a walk longer than one slice streams.** Rows leave at the walk's
  slice boundaries (64 pages) and only once a 64 KiB batch has sealed, so a
  reply whose walk ends inside its first slice - the scenarios' shapes of
  1,000 rows or fewer (`bar-range`, `model-join`, `books-by-genre`; of the
  measured many-row shapes only `symbol-history` and the filtered walk
  cross a boundary) - is sent at completion as before. CE-S0 bounds what
  streaming can hide at 5-12 % of the wall time of a statement of 10,000
  rows or more on the scenario client
  (`bench/v3.3.0/results-ce-s0-premise-v3.3.0-50-g1f57f37b.md`).
- **KG-267. A cancel of a parked walk is read on its core's next poll.** Since
  FB-S2 a hit in the instance's cancel registry kicks every core after
  setting the flag (`CancelRegistry::Cancel`), so that poll is not held
  back by an idle block (`max_idle_block_ms`); what is left is the poll
  itself, which runs only on the kick's wake. Cells:
  `StreamingReplyTest.ACancelOverTheWireEndsAParkedWalk`
  (`C_CANCEL` over the wire against a parked walk) and
  `CancelRegistryTest.AHitKicksEveryCoreAfterItsFlagAndAMissKicksNone`, on
  `wf-fb`. A statement ceiling's ask (`statement_ceiling_ms`) is set on
  the walk's own core and is read at its next poll as before.
- **KG-268. The two park cells assume the host's send buffer** (`tcp_wmem`'s
  maximum, 4 MiB here) is well under their 12.8 MB reply; on a host tuned
  above it the walk ends without parking and the cells fail.
- **KG-269. What `ce_streaming_reply_test.cpp` does not cover**: the keepalive user
  timeout ending a park and the horizon held while parked (both CE-S4
  asked for; the hangup cell covers the closing path and the borrow's
  release); a join, an index or Cabin fallback walk, or `LIMIT` streaming;
  and CE-S1's byte-identical reply for every shape that does not stream -
  only the capped portal has a cell.

## `READ ONLY` transactions (CS)

Verified on `cs-read-only-transaction` at `adbea55b` (CS-S1, CS-S2). Owned
by `docs/spec/txn.md` §1 ("The access mode"); the order is
`instructions/v3.4.0/workorder-cs-read-only-transaction.md`.

- **KG-270. A `READ ONLY` transaction holds a reader-lease slot for its whole
  life**, idle time included, and shares the core's 4,096 (256 before
  FB-S1) with every suspended `SELECT` walk (CS-R6, CS-Q5 (a)). 4,096 idle read-only
  transactions on one core refuse that core's next walk head and next
  `BEGIN READ ONLY` `OutOfSpace` until one ends - at the latest at the 60 s
  lifetime ceiling. No measurement has shown starvation; none was taken.
- **KG-271. Only the declared form is cheap.** An undeclared `BEGIN` that only reads
  still draws an id, logs `TXN_BEGIN`/`TXN_COMMIT` and, under `strict`,
  syncs at `COMMIT` (CS-S0: `bench/v3.4.11/results-cs-s0-premise-v3.4.11-3-gbbaff33a.md`).
  Lazy id assignment is not built; its census is
  `docs/pending/lazy-id-assignment-census.md` (CS-Q9). FB-Q4 left it there
  (CLA's proposal, adopted under auto gate): a `READ ONLY` transaction is
  the cheap form, now askable over KWP by `C_TXN_BEGIN`'s access byte
  (FB-S4).
- **KG-273. The refusal is on the routing token, not the parse.** An admitted verb
  that a later grammar let carry a write (a data-modifying `WITH`, say)
  would pass the head gate. `BeginWrite`'s second line refuses it there,
  but only on a route that opens a write scope.
- **KG-274. What the cells do not cover**: a read-only transaction across a
  session move. None can happen: the placer moves only a session with no
  transaction. Also uncovered: `C_CANCEL` of a walk inside one, and a
  `READ COMMITTED` read-only transaction whose lease is re-pointed while
  another core's undo purge runs. The retire cells
  (`tests/tombstone_retire_test.cpp`) cover the tombstone retire's horizon
  gate, not the undo purge's.

## Plan statistics (CY)

- **KG-275. Relation priors and managed objects are kept across a clean shutdown
  only.** Verified at CY-S1b on `cy-managed-statistics`. After a crash or a
  restore `sys.statistics` is empty: the planner prices every relation at
  `kAssumedRelationRows` until the steward's first publish, as before CY-S1
  (`docs/spec/plan-stats.md` PS16), and every gathered, imported, pending or
  locked object and its history is gone - `EXPORT`/`IMPORT` is how a model
  is carried across either. Posteriors and decline facts are never kept.
  Owned by `plan-stats.md` §8, §9.

- **KG-276. A `GATHER` is behind OLTP by its slicing only.** Verified at CY-S1b on
  `cy-managed-statistics`. Its walk yields every 16 leaves and holds the
  relation's `IS` a slice at a time (PS20), but it stays on the session's
  core - a session moves only at a transaction head (BL-S3), so it is not
  put on a batch core unless the session declared `SET PRIORITY
  background` first - and its page reads come through the buffer pool, so a
  gather of a cold relation larger than the pool turns the pool over (CY-R10
  asks a page budget that does not). Its pace (CY-Q31 (a), 16 leaves per
  2 ms at most) is a floor and not a period: nothing wakes the park at its
  deadline, so on an idle core a slice waits for the reactor's idle-block
  ceiling (10 ms) and a gather runs at about a fifth of its ceiling; the
  fix is a scheduler timer the dispatcher has no handle to arm. No cell runs
  the paced branch - every gather fixture has no clock - so it is covered by
  CY-S5's measurement alone. Owned by `plan-stats.md` §9.

- **KG-277. A column statistic orders a join and picks no arm, and there is no
  column-group one**: `exec::EstimateChain` prices by columns since PLAN-AE-002-S3
  (`plan-stats.md` §11), two columns as independent, and the access ladder is still
  by rank (KG-209); CY-S3 is not built; and **no `ADVISE PLAN ... USING PENDING`**
  (CY-Q30 (a)): a pending version's effect on a plan is not shown before it
  is published. Owned by `plan-stats.md` §9. `PLAN-AE-001` measured
  the premise (2026-12-30): a skewed column does cost a plan, one shape
  wanting two arms, and a join's captured order losing at 10 of 53 cells, 1.2
  to 11 times without a `LIMIT`, where one index holds the join key and the
  filter. Under `fixed` the first value's count, once folded, also fixes the
  order for every later value, up to 147 times slower for another one
  (`bench/v3.7.9/results-plan-ae-001-s2-v3.7.9-55-gc848e5ab5.md`); whether a
  capture leaves that count out is the operator's. The arm, and a join's order by
  value, are advised since PLAN-AE-002-S4 (`plan-stats.md` §12) and applied by nobody but a plan.
  **An instance that is never quiet gets no column statistic**: a gather runs only
  beside sessions that pause (PS28), which is the operator's rank and not a defect;
  its figures are then the constants of before.

- **KG-278. The shutdown's write is covered by hand-driven cells only.** Every
  restart cell calls `Expeditor::WriteRelationPriors` itself, then the
  clean stop's checkpoint; none runs `RunUntilStopped` to its tail, so
  removing the call there would pass the suite. No cell crashes a device
  between the shutdown's page writes and its map write - the damaged-chain
  cells build that state on the in-memory store, and one tears the head on
  a file. The simulation harness's shutdown does not call the write, so
  the corpus does not exercise the relation. Owned by `plan-stats.md` §8.

- **KG-279. The closing mark is a count, not a checksum.** A chain that mixes
  pages of two shutdowns and still reads whole needs a cut-off page handed
  back to the chain and a power loss between two of its page writes; it
  would seed stale priors, which price an order and never change a row.
  Owned by `plan-stats.md` PS16.

## Captured plans (CX)

- **KG-280. A compile of a captured shape can wait for the captured-plan table's
  latch** (`plan_table`), which another core's compile or core 0's
  `system` task holds: 0.0147 waits a statement, 0.09 us, on DL's close's
  `join8i` at `cores` 8 on `30e169df`, the same with `CountServed` skipped
  (`bench/v3.4.17/results-dl-close-v3.4.17-11-g30e169df.md`). Before DL-Q18
  the latch was counted as `stats_ring`, which is where A's 0.0142 waits on
  that cell are (CLA's reading of the relabel; the results file does not
  isolate it). A plan table is not a statistic (DL-Q0 (a)), so `rules.md`
  §3a does not reach it; whether a compile may wait for it is CX's.

- **KG-281. A capture is lost if the instance crashes within about a second of
  it.** Verified at CX-S1a on `cx-plan-change-option`. A capture is in
  memory at the compile and written to `sys.plans` by core 0's `system`
  task, once a second (CX-Q14 (a): a statement writes no log). A crash in
  between loses it, and the shape is captured again at its next compile,
  from the statistics of that run - so it may run one order before the
  crash and another after. The row is logged but its write is not synced
  on its own: it is durable with the next commit's sync or the next
  checkpoint, so under an instance that only reads, the window is the
  checkpoint interval. `captured_pending` counts what is waiting. Owned
  by `parser-v2.md` I12.

- **KG-282. A captured plan has no state of its own.** `DISABLED` is not built
  for one, and `INVALID` (CX-Q16) only as DI-S4 derives it - a rename of a
  relation, or of a column written by its binding, read off the row. A
  captured order that stops compiling for another reason
  is declined statement by statement and counted, its row unchanged, and
  the only acts on it are `DROP PLAN` and a `CREATE PLAN` over its shape
  (`ALTER PLAN` on a captured row is refused `NotImplemented`). Verified
  at CX-S1b on `cx-plan-change-option`. Owned by
  `instructions/v3.4.0/workorder-cx-managed-plans.md`.

- **KG-283. An administrator's plan is checked against one statement, once.**
  Verified at CX-S1b on `cx-plan-change-option`. `CREATE PLAN` compiles
  each variant's order for the statement as written, with the example's
  literals; another binding of the shape can still meet a variant that
  does not fit it (a `LIMIT` that no longer bounds an added sort is the
  case with a cell), and that statement runs its written order, counted in
  `plan_declined`. **`ALTER PLAN ... REPLACE VARIANT` compiles nothing**:
  the row holds the shape and no literal, so the new order is checked only
  as a permutation of the plan's bindings and the rule only against the
  argument count. A replaced order that fits no statement is declined at
  every compile and visible only there. Owned by `parser-v2.md` I12.

- **KG-284. A declined variant marks nothing.** CX-Q4 (b) reads "mark it
  `INVALID` and run the default plan". Built: the statement runs its
  **written** order - not the shape's captured order or the search - the
  decline is counted and named by `ANALYZE` and `sys.statement_stats`
  (`admin_declined`), and the row's state does not move, because a decline
  can be one binding's (CX-Q26's reasoning). `invalid` is derived: a
  relation the plan names is gone, or its fetch id is another fingerprint
  version's. A plan every statement declines therefore reads `enabled`.
  Owned by `parser-v2.md` I12.

- **KG-285. Plan DDL does not wait for plan DDL.** `CREATE PLAN`, `ALTER PLAN` and
  `DROP PLAN` take one claim for the instance and a second one meanwhile
  is refused `TxnConflict` at once, where every other DDL waits up to the
  lock family's fault net. And they hold their relations' `IS` by a
  non-queueing ask: beside a `DROP TABLE` that holds the `X` they are
  refused `TxnConflict` rather than waiting for its decide. No cell runs
  plan DDL from two cores. Owned by `exec/admin_plans.hpp`.

- **KG-286. Every `ALTER PLAN` leaves its old row's text in `sys.plans`' var-heap
  until the next mount's sweep**, as a dropped declaration's does: an
  `ALTER` is a new row and the old one's removal, so an agent that tunes a
  plan's thresholds in a loop grows the var-heap through the run. Not
  measured. Owned by `exec/plan_catalog.hpp`.

- **KG-287. A multi-variant plan lexes a write's text a second time at every
  compile**, to read its arguments (`parser::ArgumentsOf`, `FindWritePlan`).
  A `SELECT` reads them off its own parse (EM's C3, verified on
  `em-front-end-reuse` at `aa8eaebbc`), a statement from a kept parse reads
  its bind's (EA-S2), and a one-variant plan reads none. The write's lex is
  not measured. And while any plan is enabled, every top-level join
  block's compile on every core probes the administrator's table - one
  partition latch - a tuple key chain's included, which the captured table
  is never asked of (CX-R6 as amended in the stage log). Neither is
  measured on its own; CX's close found an enabled join plan's probe miss
  unresolvable (`a32528a4`,
  `bench/v3.4.12/results-cx-close-v3.4.12-115-ga32528a4.md`, P1). Owned by
  `exec/admin_plans.hpp`.

- **KG-288. A block run in an order other than its written one compiles twice,
  and only a key-descent chain is kept across executions.** Verified at CX-S6 (`29401d0f`) on
  `cx-plan-change-option` (`bench/v3.4.12/results-cx-s6-compile-share-v3.4.12-112-g9712f5f0.md`
  §7). `CompileBlock` compiles the written order first - its refusal is
  the statement's and it is the decline's fallback - and then the order in
  force, so a captured order or a plan's variant that is not the written
  one pays two compiles: 5.3 µs against 2.5 µs for a three-relation join
  in release, in-process; a two-variant plan pays 4.2 µs against 1.6 µs,
  the second lex included. **S6 built no compiled-chain cache** (CX-Q37
  (a)), and in the server the plan cells are where that costs: the
  server's own `exec::Compile`, the most a cache could remove, is 5.7 %
  (`cores = 1`) and 6.3 % (`cores = 2`) of a two-variant plan's client p50
  and 5.3 % of a one-relation plan's at `cores = 2`, against 2.8 % to 4.1 %
  for every plain shape; against the server's own time every cell is over
  5 % (§8 of that file, a spike). Skipping the first compile is not built
  and is not free: the written order's refusal is the statement's. Owned
  by `instructions/v3.4.0/workorder-cx-managed-plans.md`.
  **Re-read at EU-S0** (`fe3cc190f`,
  `bench/v3.5.1/results-eu-s0-premise-v3.5.1-128-gfe3cc190f.md`): the
  second compile is 0.4 % at most of any statement kind's server CPU, but
  about 16 % of scenario 3's `s3_loans JOIN s3_users ... WHERE
  s3_users.id = ?` (4.00 µs of `compile_us` on 8.05 µs) and 9 % of
  scenario 1's `r JOIN m ... WHERE r.model_id = ?` (estimates from the
  call counts). EU's P1 was dropped on its obligation, not its figure: the
  written chain also feeds the descent skip and `written_sorted`, so a cut
  must derive both from the order in force
  (`workorder-eu-prepared-chain-reuse.md` §10, G0). **What EU built** is
  P3-K: a named statement's chain of tuple key descents alone is kept and
  rebound (`exec/kept_chain.hpp`, `protocol.md` §5); every other shape -
  a list, a range, an index, a Cabin, a join walked or built, a function
  or boolean residual, an embedded key, a non-`int64` slot -
  still compiles at every execution.

- **KG-290. A kept parse is materialized at every execution.** Verified at EU-S0
  (`fe3cc190f`, `bench/v3.5.1/results-eu-s0-premise-v3.5.1-128-gfe3cc190f.md`).
  `BoundStatement::Materialize` copies the kept AST and fills its holes
  for every execution of a named statement: 0.10 to 0.68 µs a call, 4.4 %
  to 11.3 % of a call's server CPU in scenario 5 at one core (update 11.3 %,
  delete 6.5 %, insert 5.9 %, select 4.4 %). **A `SELECT` served its kept
  chain copies none** (`SelectBody` reads its relations and its clause off
  the kept parse); one that compiles still does. **Narrowed at `5810b65b2`**:
  an `UPDATE`'s SET expressions and an `INSERT` without `ON CONFLICT DO
  UPDATE` are read from the kept parse in place, and a template's `UPDATE`
  fills the copy its core made before (`BoundStatement::FillUpdate`), but
  for one with arithmetic, a boolean tree or a subquery in its `WHERE`;
  every other form is still copied, and the figures above are from before
  all three. Not cut in EU (EU-Q9 (a)):
  a cut is EA's structure and its obligation EA-R1's (`[quiet-wrong]`).
  Owned by `instructions/v3.5.0/workorder-ea-prepared-statement-reuse.md`.

- **KG-291. With the cabin controller on and no plan naming its Cabins, the
  controller accelerates nothing.** Verified at CX-S3b on
  `cx-plan-change-option`. Since CX-Q6 (a) a controller-made Cabin is read
  through only by a statement whose administrator's plan names it
  (`cabin-controller.md` PO11), so a `cabin_optimizer = on` that used to
  turn a hot filter scan into a Cabin probe on its own now builds the
  Cabin and leaves the scan: someone - a DBA, an agent - has to issue
  `CREATE PLAN ... ACCESS <relation> CABIN (<column>)` for each shape that
  should read through it, and nothing proposes that plan (`ADVISE PLAN`,
  CX-S7, proposes an order, or one relation's walk). An unnamed Cabin is probed by no statement's step, so it
  observes no value, HEAL never fires for it, and an EXTEND - which a
  foreign key reverse check's misses on a child's Cabin can still
  trigger - finds nothing sighted to seed; it holds
  a `sys.cabins` row and a budget page while its fingerprint stays hot.
  An instance that ran with the controller on before this stage loses
  the serve at the upgrade, with no refusal: the statements walk. And a
  DROP a plan RESTRICTs is decided again at every tick while its
  condition holds - each one a skipped action, a `drops_restricted` count
  and a decision-log record - since the decision core is not told why it
  did not land; noise, not a wrong state. Owned by
  `docs/spec/cabin-controller.md`.

- **KG-292. A one-relation plan puts every one-relation `SELECT` through the plan
  table, a point read included.** Verified at CX-S3b on
  `cx-plan-change-option`. While at least one enabled plan is for a
  statement over one relation, every top-level one-relation `SELECT` with
  a fetch id probes the administrator's table - one partition latch - and
  a statement the plan governs is compiled twice, unpinned and pinned.
  With none enabled the cost is one relaxed load. CX-R6's "zero cost for
  the unmanaged point path" therefore holds only while no one-relation
  plan is enabled. Measured at CX's close (`a32528a4`,
  `bench/v3.4.12/results-cx-close-v3.4.12-115-ga32528a4.md`): +0.17 to
  +0.25 µs of server CPU on a point read against a control's +0.06 to
  +0.11 µs, 0.5 % to 1 % of its throughput; an enabled join plan costs it
  nothing resolvable. Owned by `exec/admin_plans.hpp`.

- **KG-293. Point statements are 1.2 % to 2.0 % slower at CX's close than where
  CX opened, and the cost is DF-S1's.** Measured at `a32528a4` on
  `cx-plan-change-option` against `8b584cf6`, `cores = 1`
  (`bench/v3.4.12/results-cx-close-v3.4.12-115-ga32528a4.md`): a point
  read and a two- and three-relation tuple key join spend +0.4 to +0.8 µs
  more server CPU, under `fixed` and `planned` alike, above the noise
  floor in two runs; join blocks are unchanged. Bisected at `25aaa62a`
  (`bench/v3.4.13/results-cx-close-bisect-v3.4.13-1-g11f72ce9.md`,
  `raft-marks-2026-11-19.md` §3): it enters at DF-S1 (`58d258a3..ee89842e`),
  CX-S0..S3a at zero, CX-S3b to the close and CY summing to nothing; DF-S1
  kept with its cost (`raft-marks-2026-11-19.md` §4). Owned by
  `instructions/v3.4.0/workorder-cx-managed-plans.md`.

- **KG-294. A named Cabin pin is by the column's name, and its drop RESTRICT has
  a window.** Verified at CX-S3b on `cx-plan-change-option`. `ACCESS t
  CABIN (c)` stores `c` as written: after `ALTER TABLE ... RENAME COLUMN`
  the pin names no column and the RESTRICT no longer finds the Cabin, so
  it can be dropped under the enabled plan. No statement is moved by that:
  a pin is met only on a column the statement writes, so a statement of
  the plan's shape names the old column and no longer compiles, and the
  new spelling is another shape (the entry below). Only a variant `REPLACE
  VARIANT` gave a pin on a column its statement does not write - it checks
  the Cabin exists, not that the pin is met - is declined statement by
  statement (counted, `plan_declined`), before the rename as after. A column Cabin's `DROP
  CABIN` and the controller's DROP hold no relation lock, so a `CREATE
  PLAN` naming the Cabin that lands between their check and the row's
  removal is not seen: its variant is declined (CX-Q4 (b)), no result
  changes. An expression or predicate Cabin cannot be named
  (`NotImplemented`) and its drop is not RESTRICTed. Not reached by a
  cell: a pinned `CABIN` arm on an expression, predicate or cover Cabin;
  plan DDL racing a Cabin's drop; a one-relation plan under a streamed
  `SELECT` or across a restart. Owned by
  `instructions/v3.4.0/workorder-cx-managed-plans.md`.

- **KG-295. A plan a rename put out of reach reads `invalid`, where the rename is
  established from its row** (DI-S4, `exec::PlanRowCanMatch`; verified on
  `di-shape-identity` at DI-S4's commit): a renamed relation, and a renamed
  column the statement writes by its binding (`b.col`). It then restricts
  no `DROP TABLE`. **Not established, so read as before** (DI-R9): a
  renamed column the statement writes **unqualified** - the plan reads
  `enabled`, still RESTRICTs, and matches nothing; a statement stored cut
  short; a captured order that stops compiling for any reason but those
  two. Nothing is written at the rename: the state is derived at each read
  of `sys.plans` and at the drop's RESTRICT, and the plan stays in the
  administrator's table and in the captured table, where no statement
  reaches it. A rename back puts it in force again. Also not established:
  **a statement the native grammar does not read with its literals as
  `0`** - any `LIKE`, whose pattern must be a string - and **a dropped
  column**, since a `DROP COLUMN` undecided would read as a rename. And
  what the derived state costs:
  - **`invalid` hides `enabled` and `disabled`** while the rename stands.
  - **A rename back after the drop's check orphans the plan**: over
    `(t, u)` with `u` renamed away, `DROP TABLE t` is let through; a
    `RENAME` of `u` back before the drop decides puts the plan in force
    over a relation about to be gone, where it then reads `invalid` for
    the gone relation. `CREATE PLAN` could not do that before DI-S4 - it
    waits for the drop's `X`.
  - **A pinned index's `DROP INDEX` and a named Cabin's drop are still
    restricted** by a plan that can match nothing.
  Owned by `parser-v2.md` I12.

- **KG-296. What CX-S1b's cells do not reach.** A variant whose order does not
  compile for a statement (the decline has one cell, by the sort rule); a
  `CREATE PLAN` or `ALTER PLAN` refused because a `DROP TABLE` holds a
  relation's `X`, and a `CREATE PLAN` that meets a drop committed between
  its compile and its hold (`HoldPlanRelations` and the catalog check
  after it are read, not run: the rig's lock table is not driven from two
  sessions there, and the existence check reads this core's catalog memo,
  whose refresh inside a statement was not verified); `ReplaceAdminPlan`'s failure between its insert and its removal
  (the state it leaves is built by hand in a cell, and a mount's handling
  of it pinned); a plan over more than 16 relations (`Unsupported`); a
  mount that meets an administrator's row of another fingerprint version
  (no second version exists to write one). The simulation harness's
  instance neither loads nor makes plans. Owned by
  `tests/admin_plans_test.cpp`.

- **KG-297. A row naming a dropped relation can outlive the drop until the next
  mount.** The persisting task removes such rows in the step after the
  drop commits; if that step's scan or its delete fails, the oids it took
  are not asked again in the run and the rows stay, inert - an oid is
  never reissued - until a mount removes them. **And a removed row's text
  stays in the relation's var-heap until the next mount's sweep**, as a
  dropped declaration's does: here the removal is the engine's, so a
  workload that creates, joins and drops relations grows `sys.plans`'
  var-heap through the run. A dispatcher with no log
  (a test rig) forgets nothing at a drop inside a transaction, its commit
  naming no LSN - in the captured table or the administrator's. Owned by
  `exec/plan_catalog.hpp`.

- **KG-298. A mount refuses on a `sys.plans` it cannot scan or cannot delete
  from**, as it does for any logged catalog relation, although the state
  lost would cost only a recapture. A row it can scan and cannot read is
  skipped. Not ruled on by the operator. Owned by `exec/plan_catalog.hpp`.

- **KG-299. The persisting task's failure path has no cell.** A step whose insert
  fails puts the rest back on the queue; the table's own cell pins the
  requeue, and no cell makes `InsertDeclaration` fail under the step. No
  cell runs the step on its `system` tick or at the shutdown tail - every
  cell calls `Expeditor::PersistCapturedPlans` itself - so removing either
  call would pass the suite. The writeback run's pin allowance has no cell
  of its own: four simulation cells abort without it. The simulation harness's instance neither
  loads nor persists plans. Owned by `exec/plan_catalog.hpp`.

- **KG-300. A shape whose relation never gets a prior is searched at every
  compile, with no memo.** A capture waits for every relation of the block
  to have a published prior; until then the block is searched as under
  `planned` and, by CX-Q3, without the order memo, so each compile pays up
  to 24 compiles of the block. The steward seeds a wanted relation within
  its next steps, so the window is seconds - but a relation whose seed
  keeps being discarded (a page whose type or owner does not match) keeps
  its shapes there for good, and a shape first compiled while a DDL is
  held open stays there until it closes, both counted in
  `capture_deferred`. Not measured.
  Owned by `parser-v2.md` I12.

- **KG-301. Four of the capture's paths have no cell that reaches them through a
  compile.** A captured order that does not compile for a statement (no
  statement that produces it was found; the other cause of
  `capture_declined`, a sort a larger `LIMIT` no longer bounds, has its
  cell), a block of more than 16 relations (the unkeyed path is reached by
  a missing fetch id only), a compile that loses the install to another
  core between its search and its capture, and one that loses the table's
  last free slot there: the table's own cells pin first-install-wins and
  the ceiling, and the compile's handling of each answer is read, not run.
  No cell runs two reactors' statements under `fixed`, and the simulation
  harness's instance runs `planned`, a bare dispatcher's value. Owned by
  `parser-v2.md` I12.

- **KG-302. A capture can be made by a compile the statement then discards.**
  `ResolveNames` compiles once unfiltered and, if a DDL opened meanwhile,
  again under a minted view; the first pass may capture before its answer
  is thrown away, so the order was priced against a catalog that may hold
  an uncommitted DDL's rows - an index that rolls back, say. Oids are never
  reissued and every order returns the same rows, so no result is at risk;
  the shape keeps an order chosen in that window until a restart. Owned by
  `parser-v2.md` I12.

- **KG-303. A shape running uncaptured is visible only in aggregate.** `SHOW
  META` counts deferred, unkeyed, over-ceiling and declined blocks for the
  instance and `ANALYZE` names the reason for one statement; no view lists
  the shapes. Owned by `instructions/v3.4.0/workorder-cx-managed-plans.md`
  CX-R11. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*

## Key sets (CU)

Verified on `cu-key-set-access` at `04d9afe9` (CU-S3b); the measured
numbers at `70a307ea` (CU-S4, the close). Owned by `docs/spec/parser-v2.md` I10; the order is
`instructions/v3.4.0/workorder-cu-key-set-access.md`.

- **KG-304. A Cabin set is served only when every value is already observed, and
  a list observes nothing** (`cabin.md` §4e). `sym IN ('a', 'b')` walks
  until single-value statements have banked both sets, and walks again
  whenever one is dropped. An expression or predicate Cabin, and a
  correlated list, take no set.
- **KG-305. A list on a join's inner relation is a filter wherever the join key
  enters that relation by an index or a Cabin** (CU-Q13, `index.md` §9).
  `o.user_id = u.id AND o.status IN ('open', 'held')` enters `(user_id)`
  per outer row as before and filters by the list; an index on
  `(user_id, status)` is entered by its leading column only. A correlated
  probe carrying a list on a later prefix column is not built.
- **KG-306. An index set displaces a literal Cabin probe and a strict tuple key
  range**, as a single index probe does (`index.md` §9: an index ahead of
  the Cabin). `sym = 'a' AND v IN (1, 2)` with a Cabin on `sym` and an
  index on `v` took the Cabin before CU and takes `(v)` by set now.
- **KG-307. A list that misses is counted against its Cabin and can never be the
  statement that ends the miss.** Each run adds a `cabin_misses` and, on a
  managed Cabin, a coverage miss the controller reads toward EXTEND
  (`cabin-controller.md`); the walk's pages count toward that Cabin's
  benefit; and a shape that was a filter scan before CU-S2
  (`sym IN (...) AND region = 'x'`) now names `sym`'s Cabin as its
  candidate, so the controller no longer prices a Cabin on `region` from
  it.
- **KG-308. Two declines have no cell**: a set step whose bounds do not match its
  index's entry width (`RunIndexStep` walks; no compile produces one), and
  a Cabin set asked while a recording of one of its values is in flight
  (the value reads as unobserved and the step walks).
- **KG-309. One list an index probe.** `a IN (...) AND b IN (...)` on an index
  over `(a, b)` enters it by one list and filters by the other; no cross
  product of the two is formed.
- **KG-310. A list that reaches a longer prefix displaces a single probe** (IX9).
  With indexes on `(v)` and `(g, v)`, `v = 50 AND g IN (0, 2)` enters
  `(g, v)` once per value of `g`, where before CU it entered `(v)` once.
  The longest-prefix rule is unchanged; a long list makes it cost more
  descents than the probe it replaced. At one equality prefix length a
  list never displaces a single equality (CU-Q10).
- **KG-311. No item an index's key encoder refuses was found to construct**, so
  the rule that such an item declines the list for that index
  (`IndexChoiceOver`) has no cell. Coercion refuses a literal its column
  cannot hold before the encoder is asked.
- **KG-312. A write whose `WHERE` holds a subquery walks its relation twice,
  whatever key the clause names** (CU-S3b). `UPDATE` and `DELETE ...
  WHERE id = 1 AND v = 3` and `... WHERE id IN (1, 2) AND v = 3` descend;
  `... WHERE id = 1 AND v IN (SELECT ...)` reads every row in a
  collection pass and then visits every slot of every leaf under a write
  latch (`WriteWalk::CollectTargets`), because a write evaluates no
  subquery under the leaf it holds exclusive. Keying either pass is
  deferred on the operator's word of 2026-11-17
  (`docs/pending/keyed-write-beside-a-subquery.md`).
- **KG-313. A write over a bound on the tuple key reads its window since DU-S1**
  ("A write found by a key (DU)", below): a btree's walk has an end, and
  a heap's window is a range of its Keystone index.
- **KG-314. A list on a relation the write only reads** (`UPDATE ... FROM`,
  `DELETE ... USING`, a subquery, `INSERT ... SELECT`) is keyed.
- **KG-315. A write finds its rows through an index since DU-S2, and through no
  Cabin**: `UPDATE ... WHERE owner IN (1, 9)` reads `owner`'s index for
  its rows ("A write found by a key (DU)", below). A Cabin set is
  authoritative only for values observed and a write observes nothing
  (DU-Q0), so a write's `WHERE` on a cabined column with no index walks.
- **KG-316. A write by list gives its core back every slice of descents** (DT,
  verified at the merge of DT and DU; `sched.md` §3), and reads a descent
  whose page would wait where it stands. It takes a
  row unit per row written and no window, so a list naming more rows than
  `max_locks_per_txn` admits is refused at the cap, as the walk of it was;
  a bound on the tuple key beside the list declares a window, and the
  list is then written under it.
- **KG-317. What CU-S3's cells do not cover**: a write by list while another
  core's writer divides the leaf a descent lands in (the descent and the
  row function are the point write's, whose cells cover it); a descent
  that declines on a `DELETE` (the cell fails a fetch under an `UPDATE`,
  and the loop is one function for both); and a list write resumed after
  its walk took over from a declined descent. **CU-S3b adds none of its
  own for** UPDATE's unique-key round (BX-R4) under a list beside a
  conjunct, which is the bare list's loop and has that cell.
- **KG-318. The shape is exact.** `id IN (1, 2) OR id = 3`,
  `(id = 1 OR id = 2) OR id = 3` and a list mixed with
  another column are not keyed and walk. A `NOT` is read first
  (`parser-v2.md` I10): `NOT (id NOT IN (1, 2))` is the list and is keyed. A client that wants the set
  writes one flat list.
- **KG-319. A set is taken at every relation size** (CU-Q3 (a)), and on a small
  relation the walk it replaces is cheaper. Measured at the close
  (`bench/v3.4.11/results-cu-close-v3.4.11-40-g70a307ea.md`):
  on the tuple key a set is slower at 1 and 10 rows from 64 values up (the
  10-row 64-value cell inside its spread), by up to 1.1 ms of server CPU
  per statement at 4,096 values, and faster at 100 rows; on an index it is
  slower at 1 and 10 rows from 4 values up (the 1-row 64-value cell inside
  its spread) and
  at 100 rows from 64 values up, by up to about 3.6 ms (100 rows, 4,096
  values; CU-S0 estimated 3.7 ms). At 1,000 rows a set is faster in every
  cell measured.
- **KG-320. A statement driven by a set never yields, takes no cancel and
  streams no row before its end** (CU-Q8 (a)). It is run inline, like one
  driven by a single descent, and a set on an inner step runs whole per
  outer row. For a one-step statement CU-S0's estimate for the largest set
  the grammar admits, 4,096 values, is 1.6 to 4.2 ms of descents on top of
  about 4 ms for parsing the list, which the walk also spent before its
  first slice. **For a join the bound is the values times the rest of the
  chain**: each value's row runs every later step before the next descent,
  so a set of 4,096 rows over an inner step that walks 100,000 rows (one
  with a boolean conjunct, which takes no build) holds its core for about
  4,096 walks. Before CU the same statement's driver was a walk, which
  yielded and took a cancel every 64 of its own pages and sent its rows at
  those boundaries (CE), so the worst case lost its yields, though they
  were already as far apart as the matches in 64 pages. `exec::Budget`
  bounds both. CU-Q8 (a) was marked on the one-step bound; the join bound
  was found by CU-S1's review. **Measured at the close, one step**: a
  4,096-value set holds its core for 8.3 ms of server CPU on the tuple key
  over 100,000 rows and 20.0 ms on an index, the list's own 4.5 to 5.3 ms
  included (`bench/v3.4.11/results-cu-close-v3.4.11-40-g70a307ea.md`).
  The join bound is not measured.
- **KG-321. What the close did not measure** (CU-S4): a Cabin set; a set on a
  join's inner step; `cores` above 1 or a second session, so the leaf
  holds a keyed write no longer takes have no number beside them; a
  `DELETE` by key or by list on its own (it is measured with the `INSERT`
  that feeds it). The overhead off the set's shape is "none found", not
  "none": the largest cost the run does not exclude (the pooled delta
  plus two standard errors) is 0.2 to 4.8 % of a statement's server CPU,
  4.8 % on a tuple key lookup, and 3.0 % on the statements that reach
  CU-R5's per-row tests (a boolean conjunct on a walked step, a recorded
  and replayed trail).
  FM-S4 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s4-v3.5.3-262-g2e1731e78.md`): a `DELETE` by the tuple key measured on its own at one core - 0.83 and 1.05 times the `UPDATE` by the same key; by a list of ten keys 2.03 and 2.16 times one point `UPDATE`. The Cabin set, a join's inner step and `cores` above 1 still unmeasured.
- **KG-322. Each list length is its own statement shape.** The fingerprint hashes
  the token stream, so `IN (1, 2)` and `IN (1, 2, 3)` have different
  `fetch_id`s and their own rows in `sys.statement_stats`,
  `sys.access_stats` and the plan statistics. CU did not change this; a
  client that sends lists of many lengths fills those stores faster than
  one that sends a few. *(FE-S3 on `wf-fe`: stated as built in `sys-views.md` §6.1, "The bounds, as built"; the gap stands.)*
- **KG-323. The Cabin controller no longer sees a filter beside a list.**
  `id IN (...) AND sym = 'x'` was a filter scan and a Cabin candidate for
  `sym`; its step is a lookup now and feeds no candidate, as `id = 5 AND
  sym = 'x'` never did.
- **KG-324. What the cells do not cover**: a set read while a writer on another
  core divides the leaf it descends to (the descent and `AcceptTupleAt`
  are the single lookup's, whose cells cover it); a KWP portal read with
  `max_rows` over a set-driven statement; and whether a recorded trail
  holds no entry for a set step, which is pinned only through
  `IsTrailReplayable(const Step&)` and the absence of `replays=`.
- **KG-550. An index union on pages in no cache costs up to twice its walk and
  holds its core** (verified at `8535cc11f`; owner `docs/spec/index.md` §8b). Each
  tuple key it resolves misses a page and waits for it where it is read, as any
  index step's resolve does, where the kernel reads ahead for the walk it stands
  for, and the walk parks at the disk queue. Measured on the host's NVMe
  (`bench/v3.7.10/results-plan-ad-001-s3-v3.7.10-46-g8535cc11f.md`): 4,000 scattered
  keys of 1,000,000 rows take 147 ms against the walk's 73, and a point read
  beside it on the core reads a p99 of 4.7 ms against 1.1, its longest 19.5 ms, its
  session completing an eighth of the reads. The loss begins near 500 keys on 200,000 rows and 2,000 on 1,000,000, under the cap
  of 4,096, which the resident case set and which bounds the loss: a relation of
  several million cold rows walks for longer (estimate). **These figures predate the window** (`page.md` §12.1, on by default
  since IO-AF-001's close), under which the union asks for its rows' pages ahead; they have not been read again. A statement is kept off the union by
  `PLAN (ACCESS t SCAN)`. Of the two cures named, for every index step, the
  misses issued ahead are built (that window); a resolve that parks, which frees the core, is not.

- **KG-552. An `EXISTS` that no row passes reads slower by a step that stops, its pages in
  no cache** (verified at `524facce4`; owner `docs/spec/index.md` IX8d). Nine outer rows over
  2,000 inner entries each, half a key, the file dropped from the page cache and a pool of 512
  frames: 34.4 ms against 28.9 for the whole collection, 1.18 to 1.21 in each of four loads
  (`bench/v3.7.11/results-plan-ag-001-s5-v3.7.11-35-g524facce4.md`, `DEV-ASIS`). With the file
  in the page cache the two are level (1.005), and where a tenth of the rows pass the step
  takes 0.04 of the collection. The cause is unverified; by reading, three passes each sort
  their own rows, so the pages are read in three runs and not in one.

## A write found by a key (DU)

Verified on `du-keyed-write` at `0babe36e6` (DU-S3, the closing code; on
`main` by `5f9b6546`); the measured numbers at the same commit (DU-S4). Owned by `docs/spec/index.md`
§9a and `docs/spec/parser-v2.md` I10; the order is
`instructions/v3.5.0/workorder-du-keyed-write.md`.

- **KG-325. The arm is taken by rank and never by a count, and past a share of the
  relation the index arm costs more than the walk it replaced.**
  Measured at the close (`bench/v3.5.0/results-du-close-v3.4.17-155-g0babe36e6.md`,
  `cores = 1`, server CPU a statement): the walk costs 33 ns a row of the
  relation, once, and the index arm 0.30-0.34 µs more than the walk a row
  written, so the arm stops paying where a statement writes about 1 row in
  9 to 11 of its relation. At 1,000,000 rows the arm is ahead in every
  cell measured - 481x at 10 rows, 2.7x at 10,000, 10.4 % at 50,000, 1 row
  in 20. At 100,000 rows it is level at 10,000 rows, 1 in 10 (-3.6 %,
  inside the 4.5 % floor), and **11.2 % slower at 50,000, 1 in 2: 113.7 ms
  against the walk's 102.3 ms**. Computed, not measured: at the bound of
  65,536 entries the arm costs about 16 ms more than the walk of a
  100,000-row relation, and is still ahead of the walk of a 1,000,000-row
  one. The same write under a plan pinning its shape to `SCAN` is level
  with the walk before DU (+0.8 % and +1.9 %).
  What bounds it: a first collection past `max_locks_per_txn` entries
  (65,536) is not written from, and an administrator's plan pins a shape
  to `SCAN`. Nothing prices the arm - the read ladder prices none of its
  index arms either (`index.md` IX9).
- **KG-327. A wait is forgone for a version put on the page after the collection
  passed its entry** (`index.md` §9a, `txn.md` §5): a walk that reached
  that row would wait on its writer, and under `READ COMMITTED` a
  statement that had written nothing would then run again and write it.
  The collecting statement neither waits nor writes it. Both are answers
  the level allows; no cell drives the race - it needs a writer stopped
  between its page write and its index append, which nothing in the suite
  can place.
- **KG-328. A collection is held in memory whole**: 8 bytes a tuple key, up to
  `max_locks_per_txn` keys and one more for a first collection - a vector
  grown by doubling, so about 1 MiB at the default - and unbounded for a
  resume's, which reads its range to the end.
- **KG-329. A held row's resume collects again.** A statement parked on a held row
  reads its index range again when it is taken up, and its use of the
  index is counted once; a statement run again whole - one refused having
  written nothing - counts its use again. `ANALYZE` of a write resumed so
  names the arm the resume took and that collection's `keys=`. **A pause's
  resume collects nothing** (DT): the loop goes on from the collection it
  paused with, and `ANALYZE` names that one.
- **KG-330. DU and DT were joined at a merge, and the joined tree was not
  measured** (the merge of `worktree-dt-write-path-yield` onto `5f9b6546`;
  reviewed, the suite run). DU's close measured the arms with no pause and
  DT's close the pause with no arm. Unmeasured: what a pause every 64
  descents costs an indexed write - each resume parses and compiles the
  statement again and finds its place in the carried collection - and
  whether the arm still stops paying at the same share of the relation.
  The collection a paused loop carries stays on the session until the
  statement ends: 8 bytes a key, to `max_locks_per_txn` keys for a first
  collection and unbounded for one a held row's resume read whole. An arm
  chosen at the first run is kept across a pause whatever `indexes` or a
  plan became in between; across a held row's park it is chosen again
  (the entry on a write's plan, below). **A row another writer moves onto
  the key and commits during a pause is not in the carried collection**,
  as it is in none an unpaused run makes; a held row's resume, collecting
  again, names it. **A planned write's `plan_served` counts every run**:
  a statement that pauses seven times is served eight (the review of the
  merge; whether the statement statistics count a resume too was not
  checked).
- **KG-331. A collection's read error is the statement's**: an index page that
  cannot be read refuses the write, where its walk, which reads no index,
  would have answered. DR-S3a's unique-key run has refused the same way
  since it landed.
- **KG-332. A write whose `WHERE` holds a subquery takes no arm and no bound**
  (DU-Q5 (a)), as before: its collection pass and its write walk visit the
  whole relation (`docs/pending/keyed-write-beside-a-subquery.md`).
- **KG-334. A one-sided or strict range on an indexed column is no index range**,
  read or write (`BoundsOnColumn` reads `>=` and `<=`): `owner > 5` walks.
- **KG-335. A write's plan is narrower than a read's**: no `AS SEARCHED`, no
  `ADVISE PLAN`, no plan for a statement whose `WHERE` holds a subquery or
  whose `SET` value is a subquery, none for a locking read, and no `CABIN`
  pin. A plan altered or dropped between a write's park and its resume
  changes the arm the resume takes: where that is another key arm the
  statement goes on by key, where it is the walk a btree's statement is
  taken up at its key and a heap's is refused `TxnConflict` and run
  again.
- **KG-336. `ANALYZE` of a write names the arm that answered and nothing of its
  cost**: no pages, no entries scanned, no DB-time line, and for a
  statement that fell from an arm to the walk on a declined descent, the
  walk alone. `ANALYZE` of an `INSERT` and of a locking read are refused. *(FE-S1 on `wf-fe`: closed in part: `ANALYZE` of a write prints `examined rows= pages=`; no DB-time line and no entries scanned (`parser-v2.md`).)*
- **KG-337. Bytes a refusal names under `ANALYZE` are counted from the statement's
  first word**, for a write as for a `SELECT`. *(FE-S1 on `wf-fe`: stated as built in `parser-v2.md`, DU-S3's paragraph, already the contract; the gap stands.)*
- **KG-338. What DU's cells do not cover**: the index arm at `cores > 1` under
  load (one cell drives two dispatchers by hand); a KWP cell for `ANALYZE`
  of a write with a bound parameter (run by hand at DU-S3); a write's plan
  across a restart (the row's reload is the `SELECT` plans' path, with no
  write-specific cell); the simulator's oracle for a ranged write (it
  draws writes by `v = <n>` over an index, and none by a range).

## Ordered walks (CV)

Verified on `cv-ordered-index-walk` over `3ff0b377` (CV-S1). Owned by
`docs/spec/parser-v2.md` I11; the order is
`instructions/v3.4.0/workorder-cv-ordered-index-walk.md`.

- **KG-339. A root growth on another core makes the rest of a reverse walk pay
  hops**: the statement's memo names the root it bound, so each later step
  descends from that root into what is now the left subtree and moves
  right, under the leaf's hold, to the leaf it wants - one hop per leaf of
  the subtree's right part, per step. Correct (the rig cell grows a level
  under the walk), not measured; a LIMIT keeps it short, and a filter that
  matches nothing walks it whole.
- **KG-466. A reverse walk parks at a read that would wait, once a step.**
  Since FA-S2 its descent to each leaf is made under the miss-refusal arm
  and a page the device cannot hand over at once goes to the page reader
  while the walk is parked (`RunReverseWalkStep`, `page.md` §12) - KG-340's
  blocking read, 26.8 ms to 30.4 ms on the reactor in FA-S0's cold cell at
  `eec5268ae` where the forward walk's read, which left, held it 2.5 ms.
  Measured at `8c1b97995`: the probe beside it waits a median 68 µs to 218
  µs where it waited 91 ms to 657 ms. Verified on
  `fa-what-still-stops-a-core` at `8c1b97995`.
  **Left**: the descent after a park reads where it stands, so a step that
  misses an inner page and then its leaf blocks for the second (no cell
  reaches a park for an inner page: they stay resident); a reverse walk that
  is not the statement's outermost, or run where it cannot park, reads as
  before; and the ordered index walks' leaf and row fetches are blocking
  reads still.
- **KG-341. A reverse walk makes one descent per leaf** (CV-Q1 (a)): no left
  sibling link exists, so each step left is a seek from the last leaf's
  `min_key`. The join planner prices an elided chain at the rows its LIMIT
  lets out and does not add those descents.
- **KG-342. The reverse walks are priced without their descents**: CV §2 asked
  `EstimateChain` to add one descent per leaf for a reverse walk (O2, O3);
  it adds none, pricing an elided chain at the rows its LIMIT lets out, as
  a forward one. And a reverse run's `pages_fetched` counts the leaf it
  reads, not those its move right passes over.
- **KG-343. `ORDER BY <tuple key> DESC` without a `LIMIT` is still a sort**
  (CV-Q2 (a)), and so is one over a key set, a build or a Cabin arm, and
  one over an index probe that pins its index only in part, a range on an
  index, or a unique index pinned whole. An index probe pinning a
  non-unique index whole is the ordered walk since PLAN-AA-001 (`index.md`
  IX9); without a `LIMIT` it is still IX8a's collection and the sort.
- **KG-344. An ordered index step's decline holds every match** (CV-S2, `index.md`
  IX8c): under `indexes = off`, or an index gone under the chain, the walk
  collects each matching row's key and tuple key, sorts them and resolves
  each one - memory in the matches, as IX8a's collection, and a descent per
  row where the walk would have emitted in place. Bounded by nothing but
  `exec::Budget`, which it charges twice for each row (the walk's decode
  and the resolve's), so under `indexes = off` a budget is met at about
  half the rows `plain` reaches - a refusal that depends on the switch.
- **KG-345. An ordered index walk resolves entry by entry**: a row its prefix
  admits and a residual rejects still costs its descent, so `WHERE user_id
  = ? AND kind = ? ORDER BY created_at LIMIT 20` over `(user_id,
  created_at)` can resolve every one of the user's entries to find 20 of a
  rare kind - no more than IX8a's step resolves, and the order no sort. Its
  index leaf reads are blocking reads, as every index step's are. Narrowed by
  PLAN-AG-001-S2 (`index.md` IX7a): a conjunct on a column of the index's key is tested on
  the entry and costs no descent, so an index over `(user_id, created_at, kind)` drops the
  others unresolved; a column in no key and no `COVERING` list is as it was.
- **KG-346. A reverse walk across many leaves is not measured**: CV's close
  (`bench/v3.4.15/results-cv-close-v3.4.15-5-g7d11ba44.md`) measured
  `LIMIT 20` windows, served from one to a few leaves, where the descent
  per leaf does not show; what it costs over hundreds of leaves - a
  filter that rejects most rows, a deep `OFFSET` - is not known.
  FM-S1 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s1-v3.5.3-259-g19e06ba24.md`): measured - a filtered walk keeping no row over 100,000 rows (705 leaves) takes 18.3 ms of `ANALYZE` DB time in reverse against 15.0 ms forward (+20 % to +22 %, 59 of 60 interleaved pairs; the null 4.6 %), about 4.3 to 4.7 us a leaf on that host; not located. A deep `OFFSET` not run.

## Locking reads (DC)

Verified on `dc-select-for-update` at `7e18598d` (DC's close). Owned by
`docs/spec/txn.md` §5 ("A locking read") and `docs/spec/parser-v2.md` I11a;
the order is `instructions/v3.4.0/workorder-dc-select-for-update.md`.

- **KG-347. `FOR UPDATE` takes `U`, which is PostgreSQL's `FOR NO KEY UPDATE`**
  (DC-Q1 (a), `[quiet-wrong]` for a client that assumes the other). A
  foreign key child's `INSERT` naming a locked parent proceeds and commits
  while the claim stands, so a count of the parent's children taken under
  the lock is stale with no refusal, and the holder's later `DELETE` of the
  parent can be refused RESTRICT. No strength that keeps a key share out
  is built: `X` under this spelling is DC-Q1 (b), and `FOR SHARE`, `FOR KEY
  SHARE` and the spelling `FOR NO KEY UPDATE` are refused by name.
  **EX-S5**: restated, no change (EX-Q3 (a), adopted under auto gate, not
  the operator's mark); `txn.md` §5, "A locking read", states it and
  `LockingReadTest.AForeignKeyChildPassesTheClaimAndTheHoldersDeleteIsThenRefused`
  pins it.
- **KG-348. A locking read finds its rows by the write's arms and no others**
  (DC-Q0 (a); DU): the tuple key, a list on it, a unique key named whole,
  a bound on the tuple key, an index its `WHERE` enters, an `OR` whose
  every branch has one of these (PLAN-AD-001-S2). Any other
  predicate - a Cabin's column, a `WHERE` holding a subquery - walks the
  whole relation, and every arm runs without yielding its core and
  without reading the cancel flag: the write walk's gaps ("A write found
  by a key (DU)", "Statement scheduling"), inherited whole. A
  cancel or a closed connection is seen at the session's next frame.
  DC-Q0 (b), the step chain with a claim at its driving step, is not
  built.
- **KG-349. A `READ COMMITTED` locking read can be refused in the window between
  its view and its claim** (DC-Q3 (a), DC-Q4 (a)): a row whose newest
  version committed inside it is `TxnConflict`, the transaction is failed
  and the row's unit stays held until the `ROLLBACK`, so the client
  retries the whole transaction. There is no re-read loop; CR
  (`workorder-cr-read-committed-rerun.md`, written and not opened) is the
  order that would re-run it. Measured once, not a bound: eight sessions
  on one row at `cores = 4` had 2.70 % of their locking reads refused so
  (`bench/v3.4.13/results-dc-close-v3.4.13-14-gcd80d31d.md`).
- **KG-350. A wake is not a grant** for a locking read either ("Locks", above):
  under sustained contention on one row a waiter can be re-run into a
  third session's claim until the 1 s fault net refuses it, which fails
  its transaction.
- **KG-351. A range on the tuple key, and a read with no `WHERE`, declare a
  window held to the decide** (DC-Q8 (a)): the relation's fence counter
  stays raised for the transaction's length, not a statement's, so every
  writer of the relation pays the all-partition probe for that long, and a
  `WHERE`-less locking read holds every writer of the relation out until
  it decides.
- **KG-352. Nothing bounds the reply of an uncapped portal** (DC-Q12 (a)): every
  row is encoded before the statement ends - none leaves while it runs
  (DC-R4) - and a KWP session holds the sealed batches in memory, as it
  does for a write's `RETURNING`. A capped portal is bounded at
  `kMaxPortalHeldBytes` (DJ-S4); an uncapped one is not. A row-unit read stops at the
  lock cap's 65,536 rows; a window's is unbounded.
- **KG-353. Rows are claimed that are not returned, and nothing gives one back
  before the decide**: every key of a declared window; a row an earlier
  run claimed that the re-run no longer matches; a row refused after its
  unit was granted. There is no unlock statement and no lock timeout
  setting.
- **KG-354. Not built, refused by name**: autocommit (DC-Q7 (a)); `NOWAIT`, `SKIP
  LOCKED`, `OF <relation>` (DC-Q6 (a)); `ORDER BY`, `LIMIT`, `OFFSET` -
  the job-queue shape, DC-Q5 (b) - a join, an aggregate, expressions in the
  select list and every query-layer form.
- **KG-355. `sys.statement_stats` counts a locking read's calls, time and rows and
  not what it examined**: `rows_examined` and `pages` are NULL for its
  shape, the write walk counting neither. *(FE-S1 on `wf-fe`: closed: the locking read counts its walk (`sys-views.md` §6.1).)*
- **KG-356. A point `SELECT` without the clause reads 0.10 to 0.13 us slower at
  DC's close than at its opening**, about 0.5 % of its server CPU, inside
  the 0.3 us floor between two servers of one binary and with an interval
  that barely clears zero: a cost of that size is neither shown nor
  excluded, and the host has no PMU to separate it from a binary's layout
  (`bench/v3.4.13/results-dc-close-v3.4.13-16-g7e18598d.md`).
- **KG-357. What the cells do not cover**: a locking read under `tsan` (the
  `bs-nightly` build runs the same cells; no `tsan` run was made for DC); a
  capped KWP portal (`max_rows`) over a locking read's rows, which is the
  session's code for any described reply; a locking read whose leaf
  another core divides between its claim pass and its emit pass (the emit
  descends by key, as a write's `RETURNING` does); a cancel while a
  locking read is parked on a held row, which the wait does not read.

## Advisory locks (TXN-AC-001)

Verified on `wf-txn-ac-001` at `9243e9461` (the order's close). Owned by
`docs/spec/txn.md` §5a; the order is
`instructions/v3.7.0/workorder-txn-ac-001-an-advisory-lock.md`, the figures
`bench/v3.7.11/results-txn-ac-001-close-v3.7.11-75-g9243e9461.md`.

- **KG-555. What an advisory lock leaves open.** None is a wrong answer known:
  - **A session can be refused for as long as the key is crowded.** A refused ask
    loses its place, so where the sessions that ask take longer than the bound
    together, some never get the key: with 50 ms of work, 32 sessions and the
    default 1,000 ms, at least 6 finished nothing in 10 s in each of three rounds,
    at the key's full throughput. `SELECT ... FOR UPDATE` starves too at the 1 s
    fault net, less evenly. By the code, not measured, overlapping `SHARED` holders can
    keep an `EXCLUSIVE` ask out past any bound. The manual's rule is a `WAIT` longer than the whole queue
    (`manual/client/client.md` §5); nothing in the engine keeps a place (KG-065).
  - **A cycle through the second of several `SHARED` holders** is found when the
    first lets go, or at the bound: a waiter's edge names one holder.
  - **No cell covers** a release that lands as the bound is reached, under
    `lock_wake = first` (S3's fix), nor the four write-skew shapes of
    `manual/sql/sql.md` §5 under an advisory lock, which rest on H2's cells.
  - **The lock's own price at 32 sessions on one key with no work under it is not
    known.** The cells read 18 to 59 % of `FOR UPDATE`'s and swung by three times
    between rounds, in round trips that wait for no lock too. At equal round trips
    `FOR UPDATE` was the slower in three pairs of three, so the lock is not
    suspected; the host's idle CPUs are, and that is not shown. What would settle
    it is the cell with the deep idle states off, which needs root.
  - The cost to a client that sends none is read on tmpfs only, and a loss inside
    C01's and C02's spread is not excluded.

## The online index build (CI)

Verified on `worktree-online-index-build` at `614864c4` (CI-S1, CI-S2).
Owned by `docs/spec/index.md` §10.3. The order is
`instructions/v3.4.0/workorder-ci-online-index-build.md`.

- **KG-358. The backfill's skip of a row retired under it has no test**
  (CI-S4's review): a delete-marked row whose deleter every reader sees,
  copied before its retire released its spilled values, fails its decode, and
  is skipped as one no reader reaches - or read again, if its deleter was in
  flight at the copy. Without the skip the build was refused, never wrong.
  Showing it needs the same seam CI-R7 does. **Neither has the re-read of a
  row whose head writer's spill - the head version's or an older one's it
  wrote - a rollback released under the copy** (the audit's G24, verified
  at `030b5bd9`): the same seam, and a writer on another core rolling back
  between the copy and the decode. Without it the build was refused
  `NotFound`, never wrong.
- **KG-360. A writer transaction open past the fault net refuses the build.** The
  drain's wait is the lock family's 1 s net, restarted each time a writer it
  waits on decides. A transaction granted the relation's `IX` before the
  announce and open longer than that refuses the build `TxnConflict`, after
  H3 - which spends an index oid, owes a root page until the reclaimer
  frees it, and moves the schema word twice. Today's `X` build is refused by
  the same writer.
- **KG-361. A build holds every core's undo for its length.** Its in-flight id holds
  the floor, so no undo page with a later writer is recycled and the commit
  window keeps every entry above it until the build decides. The view is
  re-minted per slice, which frees the horizon's consumers only. The
  lifetime ceiling never ends an online build: autocommit is not bounded.
- **KG-362. Every core pays the open-DDL resolution for a build's length.** The
  build counts as an open DDL instance-wide, so every statement head on
  every core resolves names under a minted view and bypasses the shared
  name cache until it decides (`ddl_open_at_head_`). Under the `X` build the
  relation's own writers were parked instead.
- **KG-363. A refusal between H2 and H3 leaks the root page**: the image is logged
  and no slot names it yet. A crash there leaks it too.
- **KG-364. The drain draws one wait-for edge**, to the front of its set. A cycle
  through another member is found once the front decides, or by the net.
- **KG-365. A stream of online builds can keep an `X`-taker waiting**, since a
  waiting `X` has no queue position (`lock_table.cpp`), as writers already
  can.

## Access statistics in memory (DA)

Verified on `da-access-stats-memory-resident` at DA-S1
(`instructions/v3.4.0/workorder-da-access-stats-memory-resident.md`; owner
`docs/spec/sys-views.md` §6.2d, `docs/spec/heap-and-tuple.md` §7).

- **KG-367. A forget orders the writes, not the statements** (DA-R5): a `SELECT`
  whose borrow was refused and that records after an `ADD COLUMN`'s forget
  can re-admit the reused position's shape, as page 11's hold allowed. *(FE-S3 on `wf-fe`: stated as built in `sys-views.md` §6.1, "The bounds, as built"; the gap stands.)*
- **KG-368. A part's bound is per core**: a schema whose shapes pass 4,096 a core
  drops on the cores that run them and keeps counting the known ones; the
  merged view may then hold more than 4,096 rows. `access_stats_dropped` says
  how many were lost; the key raises the bound. *(FE-S3 on `wf-fe`: stated as built in `sys-views.md` §6.1, "The bounds, as built"; the gap stands.)*
- **KG-369. A dropped relation's shapes stay until a restart** and count against
  their cores' bounds, as they stayed until a mount before. *(FE-S3 on `wf-fe`: closed: the shapes go when the relation's reclaim finishes (`sys-views.md` §6.1).)*

## Connections and sessions (DJ)

Verified on `dj-connections-sessions-cursors` at `69d754ae` (DJ-S1). Owned by
`docs/spec/protocol.md` §10; the order is
`instructions/v3.5.0/workorder-dj-connections-sessions-cursors.md`.

- **KG-370. `max_connections` bounds sessions, not sockets.** A connection that has
  not finished its handshake holds no seat - so that a `C_CANCEL` is never
  refused (DJ-R2) and a peer with no credentials cannot fill the cap - and
  nothing counts or caps such connections. Each holds a descriptor, its
  accept's state and at most the 4 KiB pre-auth inbox, and is ended only by
  keepalive once its peer is gone or by `idle_session_timeout_s` where that
  is set; with the key at `0` a live peer that never says hello stays. A
  descriptor limit is the host's, not the engine's. Where such peers reach
  it, listeners back off and the log rolls on descriptors it kept
  (`protocol.md` §10, `wal.md` §5.2), but new clients wait and a log that
  outlasts its sixteen without a reclaim still stops. A cap or a handshake
  deadline for them is the operator's to choose (AUDIT_001 07-1).
- **KG-371. A refused session has paid for its handshake**, TLS and SCRAM included:
  the refusal is a KWP frame, given where the handshake ends. DJ-S0 priced a
  plain connect, statement and close at about 68 us of its core.
- **KG-372. The idle close tells best effort.** The refusal is written and the
  socket closed in one pass: a client that writes before it next reads may
  be answered by a reset, and a connection inside its TLS handshake, or one
  whose send buffer is full, is closed with no frame. A client is owed the
  close, not the reason.
- **KG-373. The idle timeout is loose by a quarter**: the sweep ticks every eighth
  of it, so a connection is closed between the timeout and one and a quarter
  times it after its last statement ended.
- **KG-374. A debug text session is closed by the timeout and counted nowhere**:
  `idle_session_closes` is the default port's.
- **KG-375. Two of the three keys are boot keys** (DJ-Q7 (a)): since FB-S4
  an `admin` raises or lowers the cap for the run with `SET MAX_CONNECTIONS`
  (FB-Q5 (a); cell `ConnectionLimitsTest.AnAdminRaisesTheCapOfAFullServerWithoutARestart`,
  on `wf-fb`), but `reserved_admin_connections` and `idle_session_timeout_s`
  are read at boot only, and the reserve is in force only beside a cap set
  at boot - a cap first set by `SET` on a server booted without one has no
  reserve.
- **KG-376. No per-role, per-user or per-address limit** stands beside the reserve.
  Named and not built (FB-Q5 (a), CLA's proposal adopted under auto gate).
- **KG-377. What `connection_limits_test.cpp` and the two `expeditor_test.cpp`
  cells do not cover**: a seat given back by keepalive's reap (the read
  error path a hangup takes, which is covered); D19's fallback listener; a
  session under TLS or real SCRAM (a gate that admits on one line stands in);
  more than two cores, where "both listeners were asked" is the kernel's
  spread over eight attempts and not a guarantee; and the clock-jump cells
  rest on one tick running between two jumps, 100 ms against a 10 ms idle
  block - a loaded host can fail one, not hang it. No mutation named in a
  cell's comment was run.

## Assertion reservations (CK, CL)

Verified on `ck-assertion-commit-settle` at `291cc251`. A crash loser's
reservations are given back at the mount, and a failed commit - always behind
a stopped log (CL-S0) - is given back by the next one (`assertion.md` §6.2,
§7); what that leaves:

- **KG-379. An abort's unwind refused part-way stops the instance's log** (CL-Q7 (b)):
  a page read error on a Bound Cabin page, or a directory refusal, during a
  `ROLLBACK` or a statement's abort is a fail-stop until a restart, where it
  used to leave the total wrong. Availability for correctness, as a refused
  log write already was.
- **KG-380. The sim checks a loser only after a restart**: its `a0` writes inside
  explicit transactions are judged `kUnknown` at the statement (the oracle's
  committed rows are not what the assertion reads there) and checked by the
  after-restart re-summation alone.
- **KG-381. A reservation under `kBootstrapXid`** - a dispatcher with no transaction
  manager - is never given back at a mount: that id writes no `TXN_COMMIT`, so
  the mount cannot tell its statements apart and treats it as committed. No
  production configuration reaches it.
- **KG-382. A checkpoint's `ASSERT_PENDING` list is as long as the open reservations,
  and is written under the registry's one directory latch.** Undecided
  transactions holding R reservations in all (`pending_` and `aborting_`)
  cost every checkpoint they span R records, appended under that latch -
  with any ring-full flush or segment-roll sync the appends incur - so every
  assertion's admissions and reservations, on every core, wait for them.
  Nothing bounds R but the transactions' size: not `AssertionSnapshotFits`
  (groups only), not `max_locks_per_txn` (a bulk write declares one coarse
  unit), and an autocommit statement or a KWP load has no lifetime ceiling.
  Seen in `AssertionRaceTest.EverySnapshotEqualsTheFoldOfTheRecordsBeforeIt`
  at `8751ec2f` (800 open reservations against a back-to-back snapshot loop,
  killed past 80 minutes); the cell now commits each row, as the dispatcher
  does. Not measured on a server.
- **KG-544. An `UPDATE` whose `GROUP BY` value only the encode refuses leaves an
  empty group.** Two values do: an over-long `char(n)`, read on `wf-type-ab-001`
  over `7807d9c15` (the refused statement moved `sys.assertions` from 1 reserved
  and 0 aborted to 3 and 2), and a computed NULL in a `NOT NULL` column, read in
  the source and run by no cell. Older than TYPE-AB-001, whose S1 and S4 reviews
  found them. `CoerceLiteralToColumn` checks neither, so `KeyFor` keys the row
  and it is reserved before the encode refuses it; the abort takes the entries
  back and leaves the group, as any rolled-back row's. An `INSERT` encodes
  first. No bound reads wrong: an empty group counts no row. The cost is one
  group a distinct refused key, in the directory and in every snapshot. Owner:
  `docs/spec/assertion.md`.

## Decisions the revision has not taken

- **KG-384. AR0's D1-D16: what is taken.** `workorder-al-m0-single-wal.md` took D3,
  D4, D14 and D15 for M0's scope; only D15 was stamped (AL-R8, 2026-09-03).
  D3 was built against AR0's proposal - every core appends under one latch
  with one writer thread, not (a) a dedicated log core - and was ratified
  2026-09-28 with AR0-5-R's R10 (`raft-marks-2026-09-28.md` §7). AR0-M and
  the later marks take D1(b), D2(a), D7, D8, D9(a) and D11; the rest await
  the operator's word. The three AR0 marks `[quiet-wrong]` - D7, D8, D9 -
  are all marked by the operator (AR0-M8, AR0-M3, AR0-M4;
  `raft-marks-2026-09-29.md` §3). **Eight are unmarked: D4, D5, D6, D10,
  D12, D13, D14 and D16**, listed with what the tree does for each in
  `instructions/v3.5.0/raft-marks-2026-11-30.md` §21 (EW-S4, re-read over
  `c74582497`; nothing marked there). Owner: `ar0-architecture-revision.md` §5.

- **KG-385. AR0 §6's prerequisite is answered only for the engine AR0 replaces.**
  AR0-V1 answers RW-C1 attribution from three v2.x results files at
  `1769487` (94-98 % of unattributed reactor wall time in the WAL drain's
  `fdatasync`); the v3 number - AL-S8's `fdatasync`-share cell - was not
  run. Of the prerequisite's three parts, D6's is moot (its setting is
  deleted), D10's holds (weight 0 by D18) and the M0 baseline part is open
  (`instructions/v3.5.0/raft-marks-2026-11-30.md` §21, EW-S4; re-read, not
  re-measured). Owner: `instructions/v3.0.0/ar0-architecture-revision.md` §6
  and AR0-V1.

## Power cuts (BS-S4)

Verified on `bs-test-hardening` from `5d58f3ca`
(`instructions/v3.4.0/workorder-bs-test-hardening.md` BS-S4, BS-A8, BS-A9).

- **KG-386. A torn page of a logged class is healed; four tears are still refused**
  (DB, verified on `db-torn-page-healing` at `c802fac9`,
  `instructions/v3.4.0/workorder-db-torn-page-healing.md`). Since DB a page
  a power cut tore at a sector boundary is healed at the mount from the
  image its first write fetch after a fault-in or a writeback logged, or
  from its `PAGE_INIT` (`wal.md` §10), and the sim fails a run that refuses
  one (DB-Q6). Still refused - the mount, the reclaim or the integrity sweep
  naming `Corruption` - and lost to the instance until a restore:
  - **page 0 and the two map regions** (DB-Q3): read before recovery, never
    imaged, so a tear refuses the mount; no second copy exists;
  - **a page of an unlogged class** (`sys.statistics`, and a fenced index
    build's tree before its `LogBuiltTree`), whose content no record
    describes (read on `wf-ey` at `757ea674a`, EY-S0: at the mount a torn
    `sys.statistics` page is cut from its chain, or its head made again
    empty, not refused - `Catalog::DiscardUnloggedChain`; the reclaim's
    and the integrity sweep's reads of it were not re-read);
  - **a tear of the mount's own write**: images are off through the mount
    (DB-R2), so a page redo or the mount wrote back and a crash tore before
    the completion checkpoint is refused when its last image is below the
    scan start;
  - **a headerless page** - a Waystone directory page - carries no
    checksum, so a tear there is served, and only invariant 9's
    fall-through stands between it and an answer.

  Over `scripts/bs/io_sweep.py --kinds power-loss-at-page-write --ops 300`
  at `c802fac9`, seeds 1-5 and 20260826003, page writes 1-14 in both modes
  and both phases: 28 tears, 23 healed, 1 refused (a mount-phase tear), 4
  left nothing a read reached; no run failed.
- **KG-387. Unverified: an index job's `ANCHOR_SLOT_REMOVE` beside a `DROP TABLE`
  reclaim** (`[source-read]`, found at DB-S0 on `db-torn-page-healing` at
  `734484ca`). The index job removes a slot from a relation's anchor page
  (`src/catalog/catalog.cpp:990`) while a concurrent `DROP TABLE` of that
  relation may free the anchor's page (`src/server/page_reclaim.cpp:122-127`);
  read, not reproduced, and independent of DB.
- **KG-388. The simulated cuts are narrower than a disk's.** The log is cut as a
  suffix of its unsynced run, never scattered; the page device keeps one
  pending image a page, so a page written twice since its sync persists as
  its latest image or not at all; and a page past the durable capacity is
  lost with the growth. A disk can do each of these differently. The
  scattered log cut is one the engine answers since the audit's G4 - the
  open zeroes what lies past the tail (`wal.md` §4.2) - but the sim cannot
  produce it; `WalStreamTest.AnIntactRecordAboveAHoleIsNeverReadBackIntoTheStream`
  plants the image by hand (verified at `cbe61e87`).

## The audit's logic defects (G27-G42)

Verified on `worktree-audit-g27-g42-fixes` at `ef0e3664`
(`docs/pending/whole-engine-audit-second-run-twelve-slices.md` §12). What
the thirteen fixes leave, each `[source-read]` unless marked.

- **KG-389. A `CREATE TABLE` of tens of thousands of columns is refused late.**
  `RowLayout::Build` now refuses a row past a page before its width sum can
  wrap (G29), which bounds a relation near 8,100 columns - but the
  dispatcher's and the catalog's two column-name checks run first, each
  comparing every pair, unyielding: at the 65,538 columns one 1.3 MB
  statement can spell that is about 2 x 10^9 comparisons apiece before the
  refusal. No column-count cap is stated or checked ahead of them. Traced by
  the audit's verifier, not run.
- **KG-390. The Cabin controller parks a candidate on a failed catalog read it
  cannot tell from a permanent refusal.** `CreateCabin` now returns its
  duplicate scan's failure (G40). `cabin_optimizer_exec.cpp` retries on
  `ResourceExhausted` and treats `NotFound` as permanent, and the store can
  answer `NotFound` for a page of a damaged chain; that candidate is parked
  until the controller is reset. Read by the step's reviewer.
- **KG-391. A volume that already holds a truncated name is not repaired.** Two
  relations, or two indexes, created under one 64-byte-or-longer spelling
  before G27/G28 keep their two rows under one stored name; the 63-byte
  prefix reaches one (`LookupIndexByName`: the larger oid; a relation: the
  first in scan order), and dropping by it twice removes both.
- **KG-392. No cell covers a restore's unreadable archive or unreadable archived
  segment** (`IoError`, G41's two other answers): the cells have a missing
  archive and an existing empty one. A cell would need a directory the test
  cannot search, which a test run as root can.
- **KG-393. `IsPinnedClassFrame` takes the map latch for every Bound Cabin frame it
  is asked about, on a volume with a Waystone directory** (G34): once per
  frame per sweep visit, under the frame table's latch, for frames the sweep
  never evicts. Free where no pattern is opted in. Not measured. Re-read
  at `bf289a82`, after DO.

## The heap as data pages (DN)

Verified on worktree `dn-dd-s4-into-dn-s2` at `bc8c9d97` (DN-S2, DN-S3).

- **KG-395. A heap's one-row INSERT costs about 15 % more than a btree twin's**
  (about 3.7 us of server CPU at 1K rows, `cores = 1`; DN's close,
  `bench/v3.5.0/results-dn-close-v3.5.0-48-g9c061907.md`): the Keystone
  index every heap maintains. A key read through it is 5-10 % dearer, an
  UPDATE by key 4 %. The 20-50 us btree cells' control spread (-20 % to
  +45 %) leaves a few percent there unresolved.
  FM-S3 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s3-v3.5.3-261-gf7d1a2687.md`): the sign reproduced on DN's twin, interleaved on one server - a heap INSERT +25 % and +39 % of `cpu_us` (8 of 8 rounds each), about twice DN's figure in proportion, logging 839.8 bytes a row against the btree's 563.1 (the Keystone index's entry); the key read and the UPDATE by key inside their rounds. Its CPU beyond the record not located.

- **KG-396. A heap's Keystone bounded at one end, with no order to stop it, is a
  walk** (EB-S1, verified on `eb-key-forms-in-the-executor` over
  `e2dec50f7`): `WHERE keyidentity > 2`
  alone resolves no entry through the Keystone index, because a range open
  at one end would resolve entry after entry where the walk reads in page
  order. A window bounded at both ends, strict or inclusive, is the index's
  range, and `ORDER BY keyidentity [DESC] LIMIT n` walks the index from the
  bound (`index.md` IX9).
- **KG-397. A heap's planner prior counts its deleted rows until they are
  released** (ER-S1, verified on `er-grouped-join-over-a-walked-heap` over
  `96b22d48f`): the prior is its Keystone index's entries
  (`plan-stats.md` PS1), and a deleted row keeps its entry until its slot
  is released. A heap that
  deletes most of what it inserts is priced high until the release catches
  up; `GATHER STATISTICS` counts a heap exactly and its published object is
  used.
- **KG-398. A new join shape is priced blind for about 10 ms** (ER-S1, the same
  tree): until the early steward step (PS4a) seeds its relations' priors,
  each is priced at `kAssumedRelationRows`, and a compile in that window
  may run the written order; under `join_order = fixed` the shape is not
  captured until every prior is published, so the blind order is never
  kept.
- **KG-399. The query layer refuses `keyidentity`.** A statement the native path
  declines (a set operation, a derived table, an outer join) answers
  `unknown column 'keyidentity'`: the layer's walk emits no hidden column.
  A refusal, never a wrong answer.
- **KG-400. Partly filled pages are abandoned at each restart.** The placement hints
  are memory only (DN-Q23): after a restart a core fills from the head and
  up to `cores` partly filled pages wait for a release to find their free
  slots, never their free space.
- **KG-401. The release is slow and walks whole.** 16 pages or leaves a 50 ms tick:
  each job walks the relation and every index, so a large heap frees its
  slots long after a delete, and longer by the number of relations owed, which
  step in turn; each job's candidate set is uncapped; a slot pinned by
  a leaf's first entry (DD-Q3 (a)) is collected, purged and verified again by
  every job, forever (DM's U2b would lift it).
- **KG-546. A queue's consumed index leaves stay in a heap's Keystone index.** A
  purge keeps each leaf's first entry (DD-Q3 (a)) and frees no leaf, so every
  leaf a queue has consumed stands until a `REINDEX`. A locking window
  (`ORDER BY <key> LIMIT n FOR UPDATE`) crosses them once and starts past them
  afterwards (`heap-and-tuple.md` §3.1b, the dead head). What stays: the
  space; the first window after a mount; and an unlocked `ORDER BY <key> LIMIT
  n`, which still reads one index page and one heap page for each. What is
  missing: an index leaf that can be emptied and unlinked, which reopens DD-Q3
  and DD-R4 (`[quiet-wrong]`, the operator's).
- **KG-404. The retire's `[quiet-wrong]` horizon premise is load-bearing on every heap
  `DELETE`**: the release retires a hidden-Keystone heap's tombstone once
  `ResolvedForEveryReader` passes its deleter, unasked and on any core's
  rows - every view that can see a superseded row must stay registered with
  the horizon (`heap-and-tuple.md` §4.1c). **Measured by EX-S3** on `wf-ex`
  at `ce82d7090`: the gate without its horizon half
  (`src/exec/heap_release.cpp:114`, `!ResolvedForEveryReader(deleter)`
  removed) fails one of 84 release, purge and heap cells,
  `HeapRowidTest.ATombstoneTheReleaseHadToDeferIsReleasedLater`, whose
  reader is a `REPEATABLE READ` transaction. **The autocommit half is held
  since FU-S2** (`wf-fu`, over `b81e6bc41`):
  `FuPremiseTest.AnAutocommitWalkParkedBetweenPagesKeepsTheTombstonesAheadOfItFromTheRelease`
  (`tests/fu_premise_cells_test.cpp`, one thread) fails with the lease
  dropped in `AutocommitSnapshot` - the release retires 100 tombstones under
  the walk, which counts 500 rows of the 600 its view sees, with no error.
  **What stays**: the premise is a rule on every reader. The cells hold an
  autocommit view's lease (`AutocommitSnapshot`) and a `REPEATABLE READ`
  transaction's view; no cell holds a `READ ONLY` transaction's session-held
  lease (`BeginReadOnly`, `RefreshReader`) or a `READ COMMITTED` statement's
  re-minted view, and a reader added later that does not register its view
  is caught by none until it has its own. FU-S2's fixture would hold the
  `READ ONLY` lease the same way; FU's scope did not name it.
- **KG-405. A take-back's unlogged index entry can name a freed slot after a
  crash** (predates DN, E5): DN-R3's Keystone check at the slot makes it a
  miss.

## Index entry purge (DD)

Verified on worktree `dd-index-entry-purge` at `b8880f9b` (DD-S2,
2026-11-20); re-read at `bf289a82`, after DN-S2's slot release.

- **KG-406. Nothing drives it on a btree unless `index_purge_driver` is on, and
  the key is off by default** (DW, below): with it off `PURGE INDEX` runs
  when an administrator runs it (DD-Q4 (a)). A heap's indexes are purged
  unasked by its slot release for the rows it deleted (DD-S4 option (b),
  `raft-marks-2026-11-21.md` §6; built in DN-S2, verified at `bc8c9d97`,
  `heap-and-tuple.md` §3.1b).
- **KG-407. An index purge of a retired row's entry is about eight times dearer an
  entry** (DD's close, `bench/v3.4.17/dd-close-v3.4.17-3-gb8880f9b.md`:
  about 20 us against 2.4 us): the judge's lookup of a retired key lands
  on a leaf whose retired slots keep their directory entries until the
  leaf is compacted or divided (KG-060). Not isolated; a slice is
  16 leaves, so the most a writer on its core waits is one slice.
- **KG-408. A leaf's first entry is never removed** (`index.md` IX2c), so a dead
  first entry survives every purge; on a DN heap that would be one slot a
  leaf of each index never freed. DM's U2b (a bound kept on the page) is
  what would lift it.
- **KG-409. Spilled covered churn under one key is never purged**
  (`SameOwedEntry`'s spilled-cell rule, DD-S0's finding).
- **KG-410. A DDL on another core is not queued for by the purge**: its relation
  `X` is granted only in the gap between one slice's release and the next
  slice's `IX`, so a long `PURGE INDEX` can hold it to the lock family's
  fault net and a retryable refusal. Neither a pace between slices nor a
  `HolderProgress` registration is built.
- **KG-411. Not tested**: a divide forced between a leaf's copy and its removal,
  and two `PURGE INDEX` runs of one index on two cores at once; the
  descent's coverage check and the tuple unit are what make both safe.
- **KG-412. The simulator draws it on one seed in four with a lock table**; the
  other three answer it with the refusal by name.


## The unasked index purge (DW)

Verified on worktree `dw-btree-purge-driver` at `f85aa3042` (DW-S4,
2026-11-27). The contract is `docs/spec/index.md` §2.3; the figures are
`bench/v3.5.0/results-dw-close-v3.4.17-185-gf85aa3042.md`, measured on a
host other tenants shared, each comparison interleaved with its control.

- **KG-413. It is off by default** (`index_purge_driver`, DW-Q3 (a)), and whether
  it should be on is the operator's: with it off every entry above this
  section about a btree's dead entries and a moved key's stands as it
  did.
- **KG-414. What it costs where it works** `[measured]`: 10 % to 12 % of server
  CPU a statement on a delete-heavy and a key-moving mix at about 45,000
  statements a second over 50,000 rows (3.2 % to 3.9 % of one core by the
  CPU difference, which the first close,
  `bench/v3.5.0/results-dw-close-v3.4.17-183-g0c2092df8.md` §4.3, read as
  a lower bound beside an estimate by entries read about twice it), for
  an index held at 59,001 and 64,366 entries where off it reached 2.8 and
  5.3 million, and a point read at 1.05 and 1.21 of a clean index's cost
  against 28 and 5.2 times (the probe's own floor in that run is about
  1.4). Per statement, with no pass running, the key costs nothing this
  harness resolves (on over off 0.999, the control's spread 1 % to 2 %).
  **Throughput is not resolved**: on over off read 0.965 to 1.034 with no
  repeated cell, and the first close's two stall-free pairs read a 5 % to
  6 % loss at a client-bound 40,000 to 47,000 statements a second.
- **KG-415. A row that goes back and forth between a few values pays for
  nothing** `[measured]`: off, such an index stands at one entry a value
  a row (100,000 for 50,000 rows flipping between two) and a probe of a
  live key costs the same; on, the driver removes the entry the next
  flip appends again - 60 passes in 120 s, 2.47 million entries removed,
  7.2 % of server CPU a statement, 81,634 entries at the end. The count
  cannot know an entry will be wanted back. Where the values recur
  across rows - a status - the purge does shorten the value's run, by at
  most the rows not holding it; that case was not measured.
- **KG-416. A slice is 16 leaves on core 0's reactor, and a statement of that
  core waits it out** (DW-R2's bound, not less): statements over 1 ms
  rose by 15 to 21 a pass at `cores = 1` (1,973 against 129 in 120 s on
  the delete-heavy mix), p99 not at all. The p99.9 rose too, by 12 us to
  50 us, and neither close attributes it: the slices' statements are
  under 0.1 % of the total. The remedy named and not built: fewer leaves
  a slice on a faster tick. The heap's slot release has the same slice.
- **KG-417. One pass at a time, first queued first walked, 320 leaves a second
  at most**: a relation's pass waits for every pass queued before it, and
  a churn that kills more entries than that walks is outrun. A relation
  is offered again only at the first 1 s offer after its pass ends, so a
  pass that outlasts one offer leaves up to a second unwalked before the
  next (`index.md` §2.3, `[source-read]`). None of it was
  measured; the mixes above killed 23,000 to 42,000 entries a second on
  one index and were held.
- **KG-418. An older view makes a pass fruitless, and nothing backs off**: a
  reader held for an hour over a churning relation is a pass every
  threshold of writes that removes nothing, each threshold a fifth of
  what the last such pass kept - the entries the view holds included - so
  each comes once the tree has grown by about a fifth, and walks all of
  it.
- **KG-419. Its state is memory's, and so is its signal's**: after a restart the
  dead entries a relation already holds buy nothing, and wait for new
  writes to reach the threshold - **which a restart resets to the floor**:
  a relation's first pass of a boot is bought by 4,096 writes whatever its
  size, and walks every entry of every index.
- **KG-420. A rolled-back `INSERT`'s dead entries are in no count** (they go with
  the next pass something else buys), **and one dead entry is counted and
  never purged** (`index.md` IX2a): a spilled covered value changed to
  another of the same length.
- **KG-421. A heap's first pass may be bought by its deletes**, which its slot
  release purges for anyway: the driver reads a relation's kind at that
  pass and counts no heap delete after it.
- **KG-423. A leaf's first entry stays** (`index.md` IX2c, DW-Q5 (a)): one dead
  entry a leaf survives every pass, so a tree a churn widened keeps more
  of them than its rebuild would have leaves.
- **KG-424. `sys.meta`'s `index_purge` section is core 0's**: a session the
  placer moved to another core reads none, and `key_updates` is no
  column of any view, so nothing shows what a relation has counted
  toward its next pass. *(FE-S5 on `wf-fe`: stated as built in `sys-views.md` §7a, "Identity and scope"; the gap stands.)*
- **KG-425. Not explained** `[measured]`: at `cores = 2` the pass rate fell from
  one a second to one every two after the first 20 s to 40 s, in both
  closes. A candidate, not verified: a relation is not offered while its
  own pass runs, so a pass that takes more than the 1 s between offers
  waits for the offer after next, and the two-core passes read more
  entries (107,814 to 123,304 against 73,005 to 92,292). And stalls of
  0.29 s to 1.03 s met six of ten cells, the driver's arm and the other
  alike, on a host this session did not have to itself.
  FM-S5 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s5-v3.5.3-263-g096a5c12e.md`): not reproduced on a 4-CPU PRoot host - DW's `D-rec-2c` mix with the driver on ran 13 passes in 120 s, one or two between samples 7 to 12 s apart from the first on (each reading about 60,000 entries), no fall; the rate starts at one in about nine seconds there, so the entry's fall from one a second cannot show. Standing.
- **KG-426. Not tested**: a pass ended by a refusal part-way (it would take a
  fault harness); the driver under TSan; a pass against a writer at
  saturation (the close's client bound every cell, the server 29 % to
  38 % busy); a heap in the close's mixes, a reader holding an old view
  across one, `strict` durability, and any size but 50,000 rows. **The
  simulator draws it on
  seeds 7 mod 8, and no committed seed is one**: the sweep that ran it -
  108 runs on six such seeds, all passing - was by hand.

## Views (DP)

Verified on worktree `sync-stale-records`, branch `worktree-dp-view`, at
`78a32c4f` (DP-S3, 2026-11-22). The contract is `docs/spec/view.md`.

- **KG-427. A non-absorbable view folds its whole body on every read** (DP-Q2,
  DP-R6): nothing of the reader is pushed into it, so a filter on one group
  of a `GROUP BY` view still folds every group. A product limit, said by the
  create's warning and `sys.views.absorbable`; not a defect.
- **KG-428. `ANALYZE` does not mark which conjuncts came from a view** (DP-Q19 (a)):
  an absorbed relation's step is named by its view's path (`o AS v.o`), and
  its conjuncts read as the block's own. *(FE-S1 on `wf-fe`: stated as built in `view.md`; the gap stands.)*
- **KG-429. A body's refusal at `CREATE VIEW` carries the body's own byte**, counted
  from the body's start - the message says so - not the statement's.
- **KG-430. A plan made through a view is never judged out of reach by a rename**
  (`exec::PlanRowCanMatch` establishes nothing for a key with views): such a
  plan does not read `invalid` after a rename its statement names, and it
  keeps RESTRICTing - the conservative answer, never a wrong one.
- **KG-431. A view's column dependencies are by name, a superset** (DP-Q16): every
  column of a relation the body reads whose name the body's text writes, as
  an identifier anywhere - so a column that shares its name with an alias or
  another relation's column is RESTRICTed too. Refuses more, never less.
- **KG-432. The posterior statistics key and the `planned` memo key carry the base
  relations only**: a statement through a view and its hand-written
  expansion have distinct fetch ids, so they never share, but a view dropped
  and created again over the same relations shares the old body's
  posteriors under its text. Advisory; no plan moves (the captured and
  administrator's keys carry the view, DP-R4).
- **KG-433. Not tested on two cores**: a `CREATE VIEW` racing another core's `DROP
  TABLE` or `DROP VIEW` of what it reads (the `IS` against the `X`, DP-Q22
  (b)), and an unfiltered RESTRICT scan meeting another core's half-written
  view (skipped, DP-S1's C4).

## A primary key over the Keystone (DR)

Verified on worktree `dq-cabin-miss-build`, branch `worktree-dr-primary-key`,
at `e9df68d0` for what the tree did before DR (DR-S0's census, the order's
§1.8, `bench/v3.5.0/results-dr-s0-premise-v3.5.0-114-ge9df68d02.md`) and at
`e0d86ec6` for what DR built and what it costs
(`bench/v3.5.0/results-dr-close-v3.5.0-124-ge0d86ec62.md`,
`bench/v3.5.0/results-dr-close-v3.5.0-123-g824acfbed.md`). The contract is `docs/spec/heap-and-tuple.md` §3.1b; the order is
`instructions/v3.5.0/workorder-dr-primary-key-over-keystone.md`.

- **KG-434. A relation whose key is one `int64` first column executes tests for
  the other key forms** (DR-R9, the operator's rule, says none; DR-Q25):
  one compare of the key form a row inserted; one test a walked step
  compiled; one test an `UPDATE`'s assignment compiled; one byte a conjunct
  read where a block is asked whether its values admit a row
  (KEY-AB-001-S2; read at that order's close, no loss found at `b2e06c69e` within KG-554's limit,
  `bench/v3.7.11/results-key-ab-001-close-v3.7.11-57-gb2e06c69e.md`); on a write
  not by the tuple key, the keyed write's tests and its loop over the
  relation's indexes. Measured at DR's close, when an
  index step tested a hashed key's home as well (gone, KEY-AB-001-S3): 13 of 14 phases inside the
  same-binary control over 15 server lifetimes, the one outside a saving.
  Removing the tests needs the forms dispatched apart (a separate access
  kind, a separate issue path), which nothing built. No cell compares
  such a relation's chains with the commit DR opened from.
- **KG-554. KEY-AB-001's close is read inside the noise between builds, and C01 and C02
  were not run on its closing commit** (`b2e06c69e`; the results file above, §2
  and §4). Three runs of `keys` each read one cell outside the opening commit's
  spread, each on another build, and the fourth none; an `int64` key's
  cells moved by up to 2.2 points between the last two builds, whose difference is not on
  its path. So a loss under about 2 % is not excluded. C01 and C02 read no loss two code
  commits earlier, at `11895e699`. What would settle it: an opening-commit arm
  built with its functions placed otherwise, and C01 and C02 on the closing commit. **The instrument exists since PLAN-AF-001-S5**,
  `tools/relinked_keys.py`: both commits' objects linked in ten random orders. There one file each read -1.2 to -4.5 % and ten orders each
  -1.1 to +0.9 % (`bench/v3.7.11/archive/plan-af-001-s5/`). KEY-AB-001's own two commits were not read by it.
- **KG-435. The cost the close found on a multi-row load was offset, not found.**
  Seven builds read a load dearer by 0.08 us to 0.34 us a row on
  relations with no key of their own; an insert's catalog scan now
  passes other relations' rows over undecoded and the load reads level
  or cheaper. What the milestone added to that decode does not account
  for the cost, and no instruction was counted (`perf` is absent on the
  host).
- **KG-436. The btree's walked `UPDATE` reads 5.9 % cheaper than at the commit DR
  opened from**, in 15 of 15 rounds, and nothing in DR accounts for it.
- **KG-437. A page by key keeps its cost beside a conjunct on another column**
  (EB-S1, verified on `eb-key-forms-in-the-executor` over `e2dec50f7`):
  `WHERE k >= x ORDER BY k LIMIT n` is a range of the tuple key's leaves
  from `x` on a btree, and the Keystone index or any index walked from `x`
  on a heap or an index key (DR-Q17's shapes,
  `bench/v3.5.0/results-eb-s0-premise-v3.4.17-225-gb761306e0.md`). Beside
  another conjunct it is not: on an index key the sort stays, because the
  walk would resolve entry after entry at random to find its rows
  (`index.md` IX9, CV-Q3 (a)); on a btree's tuple key an equality on an
  unindexed column is a filter scan from the head, which the open range,
  at the last rank, does not displace (the operator's ruling (a) of
  2026-10-15). An index bounded at one end with no `ORDER BY` is no range.
- **KG-438. A moved key's old entry is purged only beside a retired slot, unless
  `index_purge_driver` is on** (DR-Q18): an `UPDATE` of a key column appends an entry and leaves the old
  one, which a reader's residual drops and the unique check passes over.
  The heap's slot release purges its indexes only when it collected a
  retired slot, so a relation whose keys move and whose rows are never
  deleted keeps every old entry: space, and a longer run for the value's
  next holder. `PURGE INDEX $pkey_<oid>` takes them out when asked
  (DR-Q21; `primary_key_test.cpp`).
  **Unasked, only where `index_purge_driver` is on** (DW-S2, verified at
  `0c2092df8`; at `f85aa3042` the driver counts the updates that appended
  an entry, `key_updates`, and walks a heap, `index.md` §2.3); the key is
  off by default, and with it off nothing runs it.
- **KG-439. `ON CONFLICT DO NOTHING` on the tuple key skips a row whose key is held
  before the row's own refusals are asked** (found by EB-S4's review,
  verified on `eb-key-forms-in-the-executor` over `88164d7fb`; not EB's
  change): `INSERT INTO t VALUES (1, NULL) ON CONFLICT DO NOTHING` into a
  `NOT NULL` column, or a value of the wrong type, answers `rows=0` where
  key 1 is held and is refused where it is free. PostgreSQL 18 refuses the
  row before it asks the arbiter. The tuple key arm decides every row up
  front (BU-Q18), before the row is encoded; a row that names a
  `keyidentity` an embedded key does not encode to is refused either way
  (EB-S4). A refusal turned into a skip, never a wrong row written.
- **KG-440. A point read costs about 1 % more server CPU since EB** (EB-Q11 (a),
  `bench/v3.5.0/results-eb-close-v3.4.17-234-g4ab5d55d5.md`, measured at
  `4ab5d55d5`): +1.1 % on a heap's and an embedded key's, +1.2 % on a hashed
  key's, +0.3 % on a btree's tuple key - 0.02 to 0.10 us of 6.5 to 8 us -
  and writes inside noise. Not located (no profiler on the host). What was
  located is gone: `Step`'s size (48 bytes cost about 2 %) and the whole-key
  arms' work on a literal read.
- **KG-441. A string key's cost grows with the keys sharing its first 32 bytes**
  (DR-Q3 (a)): 0.25 us a key of the run on a read and 0.66 us on an insert,
  1.0 ms and 2.7 ms at a run of 4,096. A limit, stated in the spec.
  FM-S4 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s4-v3.5.3-262-g2e1731e78.md`): the insert reproduced - +0.43/+0.48 ms over distinct keys at a run of 256 and +2.56/+2.71 ms at 2,048 (6 of 6 rounds), a slope of about 1.2 us a key of the run on that host; a read by the whole key showed no growth outside its null (the candidate, not checked: the hashed home answering first). The insert not located.
- **KG-442. A write by a unique key is not measured above one core**, nor with two
  sessions racing one key: its units are the walk's, and the cells are the
  equivalence and the sim's.
  FM-S3 (`wf-fm`, `5bb512ce6`, `bench/v3.5.3/results-fm-s3-v3.5.3-261-gf7d1a2687.md`): its answers checked at `cores = 2` - two sessions racing one unique key, 8 rounds of 300 pairs: every committed increment in the row (4,720) and exactly one insert of each value standing; the sessions' cores not recorded, so a race across two cores is not shown; no cost taken.
- **KG-449. A descending prefix of an embedded key is sorted** (EB-Q8 (a); EB-S3,
  verified on `eb-key-forms-in-the-executor` over `78f98354b`): the key's
  columns in key order all ascending, whole or a prefix, are elided, and the
  whole key all descending is the reverse walk under a `LIMIT` over a walk,
  a filter scan or a range, but `ORDER BY a DESC LIMIT n` on a key `(a, b)`
  keeps its top-N,
  because the reverse walk would return its ties by descending `b` where
  the sort returns them ascending. So do mixed directions, the key's
  columns out of key order, and a column past the key.
- **KG-450. An embedded key's literal prefix with a join on a column past the key
  is a range per outer row** (EB-S2 narrowed it; verified on
  `eb-key-forms-in-the-executor` over `cf3f5bb87`). Where every key column
  is pinned - by literals and the outer row together, `... JOIN e ON e.b =
  o.x WHERE e.a = 1` on a key `(a, b)` - the step descends by the id the
  outer row's values encode to. Where only a prefix is pinned, the tuple key
  range of the literal prefix still ranks ahead of a correlated index probe
  and the statement-local build, and is walked once per outer row; answers
  are right, the cost is not measured.
- **KG-453. An embedded relation's `next_id` is its highest key's id plus one**,
  and `SHOW BUDGET` reads it as ids issued: a named key moves the mark, as
  on any btree, and here every row names its key. *(FE-S4 on `wf-fe`: stated as built in `sys-views.md` §7a; the gap stands.)*
- **KG-454. `WAYSTONE ON` over a read by an embedded key is refused
  `Unsupported`**: the opt-in asks for a tuple key equality in the
  statement, and an embedded key's lookup is derived from its columns'.
  No trail is recorded for such a shape.
- **KG-455. Not tested**: a KWP load into a btree whose key is embedded;
  a park and a resume through a key loop after its first descent declined
  on a heap, the case `WriteWalk::WriteByKeys`' guard is for - the decline
  itself is `KeySetWriteHoldTest`'s, the park after it needs a failed
  fetch and a second session together.

## Templated transactions (FQ)

Verified on `wf-fq` at FQ-S3 (`instructions/v3.6.0/workorder-fq-templated-transaction.md`,
`docs/spec/template.md`).

- **KG-483. A template's statements are compiled at every call.** The
  instance keeps a template's definition and each statement's parse
  (`template.md` §6, FQ-S2, FQ-S3), so a call after the first reads no
  `sys.templates` row and parses no statement whose parse is kept; it still
  compiles every statement. Neither a statement's borrows nor a compiled
  form is kept - a statement's plan is fixed and stored since GB-S3
  (KG-497), as a clause its compile reads at each call - and **any DDL on
  the instance empties the table**, kept parses with it: its key is the
  schema word, not a template's own row. The table holds 1,024 definitions
  at most and no setting moves that. A statement the kept parse's rules
  keep none for (a query grammar form), and a call's statement holding a
  `NULL`, `TRUE` or `FALSE` argument, parse their text at each call.
- **KG-490. The compiled forms FQ-S3's measurement put over its line are
  not built.** In the server, of a call's CPU
  (`bench/v3.5.3/results-fq-s3-premise-v3.5.3-194-g71f1088df.md`): the
  compile is 12.6 % to 21.9 % for a point read, an index read and a join on
  a key, and 7.7 % for a keyed update - over FQ-Q4's 5 % line - and 4.4 %
  and 4.1 % for an index update and a keyed delete, under it; an `INSERT`'s
  has no separable entry. **Kept since, once a core** (`template.md` §6): a
  point read's chain and a keyed update's `WHERE`. An index read, a join
  other than of descents alone and a `DELETE` still compile at every call.
- **KG-491. What carriage and the guard do not take** (GB-S2, `wf-gb`,
  verified at the stage's commit; `template.md` §4a; TMPL-AA-001 on
  `tmpl-aa-001-delivery-as-one-call`). **Since TMPL-AA-001** a body carries
  a window's first row, binds nothing under `OPTIONAL` and skips what reads
  the name, computes a compared key from its integers and carries an
  `UPDATE`'s `SUM`; what those forms do not take: an `OPTIONAL` over a
  name a `CHECK` or the last `SELECT` reads (refused at registration); a
  decimal name inside arithmetic, and a fold the registration placeholders
  overflow or divide by zero (both left to the call, refused there); a
  computed value in a `SET`'s key position or a select list (the `SET`
  value grammar's own); `SUM` over a decimal column, any other aggregate,
  and `SUM` beside another `RETURNING` item. **Registration defers every
  fold refusal**, not only those its placeholders cause: a body whose
  arithmetic is literals alone (`id = 1 / 0`) or holds a string or `NULL`
  operand registers and is refused at every call. **A decimal parameter in
  a non-locking `SELECT`'s arithmetic** fails the kept bind and is answered
  by the statement's text through the query layer, where a carried decimal
  name is refused. A body carries values
  from a locking read's row and from an `UPDATE`'s or an `INSERT`'s
  `RETURNING`, and `CHECK` guards the call. Not built, each refused by
  name: **a nullable, `bool` or `uint64` carried column** (a kept parse's
  hole takes no typed `NULL`); a carried expression or `*`; a carrying
  `DELETE`; carriage through a view, beside `ON CONFLICT`, from an `INSERT
  ... SELECT` or from a write holding a subquery; a `CHECK` that reads a
  row or a `bool` parameter; `IN`, `BETWEEN` and `LIKE` in a `CHECK`, which
  a `SET` value's grammar does not read. **A statement that reads a carried
  name is refused at a call given a `NULL`, `TRUE` or `FALSE` argument**:
  those send a statement to its text (KG-483), and a carried value is
  bound into a kept parse only. **GB-R2's one-row proof is of the schema at
  `CREATE TEMPLATE`**, and since GB-S3 the unique index it rests on is held
  in place by the template (`template.md` §3): its `DROP INDEX` is refused.
  A call that still meets two rows - a row a crash or an older build left -
  is refused there (`Unsupported`, rolled back). **`RETURNING ... INTO` still pays `RETURNING`'s
  repeat**: the write's statement is parsed, bound and described again and
  its row read back by key (`WithReturning`); the kept form of a keyed
  update is GB-S4's. **A decimal parameter given an integer argument**
  (`CALL t(5)` for `decimal(18,2)`) is admitted by the call and by a
  `CHECK`, and refused by a `VALUES` value's encode of a bare `5` into a
  decimal column (KG-484's first item), so the same call can pass its guard
  and fail a later statement, rolled back. **A carried `decimal(p,0)` read
  where an integer is typed registers and is refused at every call**: a
  carried decimal's placeholder is spelled at its column's scale (`0.00`),
  as every call binds it, so a use no call gets past is refused at `CREATE
  TEMPLATE` - but a scale of 0 spells no point, the placeholder lexes as an
  integer, and the call's value is a bare numeric (the stage's review).
  CN-11's O10 (control flow) is
  unmarked.
- **KG-548. A template whose `SELECT` compares a NULL argument answers or refuses by
  whether a plan was stored** (PLAN-AC-001-S4's review, one template of 2,300).
  `SELECT x.id FROM h AS x JOIN h AS u ON x.k = u.id WHERE x.z >= 2 AND x.k >= $a + 1
  AND x.k < $b`, called with `$a` NULL, read `NOT_IMPLEMENTED ... this operand is
  NULL` on the server at `726dd41d9`, which had stored a plan, and no rows on the
  one at `85090b95e`, which had stored none. On a fresh server the two binaries
  answer alike, so it is not that order's. Inferred, unverified: the servers' statistics
  differed at `CREATE TEMPLATE`, and the query layer does not take the call's
  stored clause. A refusal, never a wrong row. The check is one template
  registered with and without a stored plan in one build.
- **KG-497. What a template's stored plan does not cover** (GB-S3, `wf-gb`,
  verified at the stage's commit; `template.md` §4b). A statement's plan is
  fixed at `CREATE TEMPLATE` and moved only by `ALTER TEMPLATE ... REPLAN`.
  **Stored for a narrow set**: a write its `WHERE` names by one tuple key,
  a key list or a unique key whole, and a native `SELECT`. **Not stored,
  and planned at each call**: an `INSERT`; a locking or carrying read
  (FO-Q7: `FOR UPDATE` takes no clause); a write found by a tuple key
  window, an index's run or the walk, whose rank the call's values enter;
  a write holding a subquery; a `SELECT` the query layer answers; a
  `SELECT` whose chain reads through a controller-made Cabin; and **a write
  found by a primary key's own index** (`$pkey_<oid>`, a heap's): the plan
  grammar reads no such name, the clause does not compile, and none is
  stored. **A derived plan is the search at one
  moment**: registered over empty relations it is priced on the model's
  constants, and nothing derives it again when a prior is published, an
  index is created or `join_order` moves - `REPLAN` is the operator's.
  **Nor when a build reads the text better**: a template registered before
  PLAN-AC-001-S1 with `NOT (v != $a)` keeps the walk it stored, and a
  captured join order likewise until `DROP PLAN`.
  **A derived `SELECT` plan is searched with a placeholder in each hole**
  (`0`, an empty string, a date), so an arm a call's value would choose
  otherwise is not the one stored; the clause is not `STRICT`, so a value
  no arm of its class meets is declined, never refused. **A write's stored
  clause is resolved at every execution** (`StatementWritePlan`: a variant
  built and its names checked per call) and its pin asked by the walk; the
  cost is not measured - it is in the milestone's close measurement, and
  the kept form of a keyed write is GB-S4's. **An agent's route is not
  built**: `ALTER TEMPLATE` is `admin`'s, is not a lever of the `plan`
  capability and writes no `sys.lever_log` row (GB-S6). **A crash between
  the new row's write and the old row's removal leaves two rows of a
  name**; the newest is the template and the older is removed by the next
  `REPLAN` or `DROP TEMPLATE`, by nothing else. **The index hold is by
  name**: no cell drops an index through a path other than `DROP INDEX`
  and `REINDEX INDEX`, and a `DROP TABLE` is the relation's RESTRICT.
  **Template DDL refuses where it could wait**: `CREATE`, `ALTER` and `DROP
  TEMPLATE` take the plan DDL's claim try-only, so one that meets another
  template's or plan's DDL is refused `TxnConflict` and is the client's to
  retry, and a deployment that registers many templates beside plan work
  sees refusals a queue would not give. **A clause on a `SELECT` the query
  layer answers is refused, not carried**: such a statement runs with no
  clause at all (FO-Q6), so an agent has nothing to set on it. **No
  concurrent cell**: a call racing a `REPLAN` is GB-S7's.
- **KG-484. What registration's compile leaves to the call.** Since GB-S1
  (`wf-gb`, verified at the stage's commit) `CREATE TEMPLATE` binds and
  compiles every statement with a placeholder of each parameter's declared
  type, and an unknown relation or column and a mistyped expression are
  refused there (`template.md` §2). Still the call's, so a template that
  can never be called can still register: a bare literal's type against its
  column (`SET n = $s` with a string parameter and an integer column, a
  `VALUES` value - the row's encode); a `SELECT` the query layer answers
  (grouping, an outer join, a set operation); an `INSERT ... SELECT`'s
  read; the `SET` list of an `UPDATE` holding a subquery; an `ON CONFLICT`
  clause; a write naming a view; a plan clause that does not fit. No wrong
  answer follows: the call is refused and rolled back - but **a `float64`
  parameter or carried name bare against a decimal or a string column is
  taken as its digits**, unasked (TYPE-AA-001-S2; `types.md` §2d), and so is a
  `bytea` one as its hexadecimal (§2f), whose bare `LENGTH` in a statement is
  the digits' and in a `CHECK` the bytes' (TYPE-AA-001-S4). **A placeholder's
  value could refuse a body a call would run** wherever a compile reads a
  literal's value: the stage's review found one (a decimal placeholder with
  a fraction against a column of scale 0; the placeholder is now the
  integer `0`), and no cell searches for another. `HoldsInnerSelect` reads
  tokens, not the parse, so an `UPDATE` whose `WHERE` alone holds a
  subquery has its `SET` list left to the call too.
- **KG-485. What a template's RESTRICT still takes by text, and what its
  hold does not cover.** Since GB-S1 a bound body holds its relations by
  oid and registration holds each in `IS` to its row's install
  (`template.md` §2, §3). A row from before GB-S1, and a body with a
  statement left to the call (KG-484's list), is held by its text as well:
  a column or an alias spelled like another relation of the namespace
  holds that relation too. **A body's names are still resolved at each
  call**: RESTRICT and the refusal of an `invalid` template keep a bound
  name on its oid, but no call compares what it binds with the row's head -
  that is the kept form's key (GB-R9, GB-S4). **The hold has no concurrent
  cell**: no test runs a `DROP TABLE` against a registration on two cores;
  the cells are the by-oid refusal and the `invalid` row.
- **KG-486. A body statement's refusal that is later run again is not in
  `sys.statement_stats` as that statement's.** A body statement that ends
  is recorded by its handler's own statistics (access statistics, relation
  statistics, Waystone, the Cabin controller's signal) as any statement
  is; the per-shape row of `sys.statement_stats` is written for the `CALL`
  alone, under fetch id 0 and its text, so a body statement's calls and
  cost are not separable there.
- **KG-487. A `CALL`'s text argument cannot hold a quote.** The lexer's
  string literal has no escape, so none can be written in the `CALL`'s
  text; and over KWP `C_BIND` substitutes a `CALL`'s values into its text,
  where a text value holding a quote binds only into a kept parse
  (`protocol.md` §5), which a `CALL` has none of. Either is a refusal.
- **KG-489. A call's lock waits share the one statement's fault net.** The
  1 s net (`lock_wait_fault_net_ms`) is counted from the call's first wait
  across every body statement (`template.md` §4), so a call whose
  statements wait in turn is refused `TxnConflict` sooner than the same
  statements sent one by one. And a body's last `SELECT` runs to its end
  without a yield: a long walk there holds its core as a write's read pass
  does (`sched.md` §3).
- **KG-488. The simulation harness registers and calls no template.** The
  crash cells are `tests/template_crash_test.cpp`'s - a `CREATE TEMPLATE`, a
  `CALL` and a `DROP TEMPLATE` each cut after every record and mounted -
  and its one two-core cell runs the cores in turn from one thread; `sim/`'s
  seeded crash loop and no concurrent two-core run exercise a template.
- **KG-526. `call_yields_to_durable_commit` is built and switched off;
  its A/B is read once, server-side, by a switch.** Verified on `wf-sched-aa-001` at `ec120358e`
  (SCHED-AA-001-S4, `template.md` §4). The form that met the order's bar
  was a spike's (S3,
  `bench/v3.6.16/results-sched-aa-001-s3-v3.6.16-9-gf7791bcb8.md`:
  NewOrder's server-side p50 `d` -7.61 % and -6.77 % at C02, two of five
  transaction types read by arm, the throughput not read), which paused
  for a stamp of the WAL writer's kick; the build asks whether a parked
  commit of the core is durable and yields at most once a body statement.
  SCHED-AA-001-Q4 keeps the key off until an A/B of off against on in one
  build repeats the gain with no regression (read once, below). Not asked about: a checkpoint's parks on the log, a lock's
  wake, an arrival (S3 refuted the form that paused for any kick). No cell
  for: the key on started reactors (EN's cells are not extended), the
  claim-first guard, a body statement parked mid-walk at the boundary; and
  the simulator calls no template (KG-488). At the
  default the build adds, by reading and unmeasured, one branch before a
  body statement, a bool read and a branch where a commit parks and one
  at its resume (`ParkedCommit`, an object in the commit's coroutine
  frame), and one tally slot a core. The order's H6 (no kick lost, no
  answer changed) is read at the default by the full suite; with the key
  on, only by SCHED-AA-002-S3's lost-kick counter (below): the stage's
  seven hand-turned rig cells run the key, and none counts a wait that
  ends at a timer where a kick was owed.
  **The setting's A/B is read once since** (SCHED-AA-002-S3, verified on
  `wf-sched-aa-002` at `05c8d4ed3`,
  `bench/v3.6.17/results-sched-aa-002-s3-v3.6.17-16-g6ba92e15c.md`):
  `DEV-GATED`, C02, one gated rep of 40 alternating 20 s windows, the
  key turned by a spike's flag file each core polls rather than at boot.
  On against off: NewOrder's server p50 -8.60 % (outside ±3.47 %, 0 of 10
  blocks up), `COMMIT`'s -4.35 % (outside); no type's server p50 or p99 the
  other way outside its spread; the driver's total throughput -2.57 %
  inside ±3.35 %, 3 of 10 blocks up; the mean run-queue wait +10.9 % and
  the commit's wait on the log sync +7.56 %, both outside; 0 lost kicks
  over 2,077 timeout-ended durable resumes. Its H7 holds as read only with
  "throughput" read as the instance's total: Payment's, StockLevel's and
  the explicit NewOrder's own rates fall outside their spreads by under
  0.5 point. So the key stays, off by default (SCHED-AA-002-Q4 (a));
  turning the default on is the operator's word, and is still unread by
  what SCHED-AA-001-Q4 names: the percentiles are the server's, not the
  client's by arm, of one rep, of the build plus a switch and not the
  build as it boots, and the length a call holds its rows is not read.
  **Still owned by no order and recorded here**: the overhead A/B of
  SCHED-AA-001's opening commit against its closing one, the simulator's
  corpus on the build, the cells named above, and a client-side reading
  by arm (SCHED-AA-002-Q6 (a)).

- **KG-494. The reference client drops a `BEGIN`'s access mode.** Verified
  on `wf-fr` at `3bac0000e` (FR-S5's run). `tools/ckdbs_cli.py:196-203`
  turns a statement that begins `BEGIN ` into a `C_TXN_BEGIN` frame and
  answers `BEGIN` itself, so `BEGIN READ WRITE` from a `readonly` user is
  not refused there: the session is in a `READ ONLY` transaction and its
  next write says so. The server's own refusal of the text statement is
  pinned (`PlanCapabilityTest`, `ReadOnlyTxnTest`); the gap is the tool's.
- **KG-495. What bounds a holder of the `plan` capability, and what does
  not** (FR, `parser-v2.md` I12; verified at `3bac0000e`). The two bounds'
  figures (`plan_holder_max_plans` 64, `plan_holder_ddl_per_minute` 60)
  are provisional: no measurement set either. The rate's window reads the
  wall clock. An administrator's `DISABLE` of a holder's plan can be undone
  by its owner, and a dropped plan made again (FR-Q9 (c)): what binds is
  the administrator's own plan for the shape, `DROP PLANS OF`, and the
  users file. An unreadable holder's row is neither counted nor lapsed, and
  the two rows a crashed `ALTER` leaves count twice until a mount.
  `sys.statement_stats` names a served holder's plan under the plan source
  `admin`; `sys.plans.origin` says whose it is. `ADVISE PLAN` is charged to
  no one and bounded by nothing but its statement's own cost. No per-relation
  grant exists: a holder may plan any statement it can name.
- **KG-496. A log append at `relaxed` can stall its statement off the CPU
  for tens of milliseconds or more, and ASH reads the session `RUNNABLE` through it.**
  Verified on `wf-gb` at `4cefe2534` (GB-S0,
  `bench/v3.5.3/results-gb-s0-premise-v3.5.3-256-g4cefe2534.md` §6): one
  core, one client, in 32 of 80 arms a call's `rdtsc` span was over 1.3 times
  its thread CPU, the largest holding 1.07 s inside one statement's
  `wal_append` over 3,000 calls, in fewer than 30 of
  them. The cause is not established: the segment
  roll's sync of the segment it leaves, under the stream latch (`wal.md`
  §6), and the cadence checkpoint are the candidates; a `sys.wait_stats`
  delta and the stream's roll count per cell would tell them apart. A
  blocked call on the statement's own stack is inside no `WaitScope`, so
  no wait view counts it.
- **KG-492. What FR's record and FR's tests do not cover** (verified at
  `3bac0000e`). `sys.lever_log` is memory only - a restart empties it, and
  the durable copy is the server's log at Info under the operator's
  retention. A plan statement refused before it is routed (no capability, a
  `READ ONLY` transaction, the archive's gate) is no row. Whether a plan
  handler's `TxnConflict` can be re-run by `StructuralRerunDue`, recording
  twice, is unverified; the check is whether `StageStatement` clears the
  structural note before a plan DDL. No cell parses the two config keys or
  runs two cores' dispatchers against one holder's window; no cell cuts a
  holder's `ALTER PLAN` at a crash or reads an unreadable holder's row; and
  `tools/fr_agent_proof.py`, which carries the gate, SCRAM and the config
  to a live server, is run by hand and is in no suite.

## The test process

- **KG-549. A multi-core rig leaves its thread named another core** (verified at
  `85090b95e`). `CurrentCore()` is a thread's own, and after `TemplateCarriageRigTest`
  the test's main thread reads 1. A one-core fixture run next in the same process
  (`kds_tests --gtest_filter='TemplateCarriageRigTest.TwoCalls*:ConstantNullWriteTest.False*'`)
  aborts on `WalManager`'s "core 1 ran core 0's owning sync". `ctest` runs each cell
  in a process of its own and passes. No engine code is at fault: `Scheduler::RunOnce`
  names the thread it runs on, and the rig drives its reactors by hand. A fixture that calls `SetCurrentCore(0)`, as
  `checkpoint_roll_park_test.cpp` does, would not meet it.

## Extensions (FP)

Verified on `wf-fp` at FP-S3 (`instructions/v3.6.0/workorder-fp-extension-interface.md`).

- **KG-467. A `DROP EXTENSION` racing a `CREATE VIEW` (or `CREATE PLAN`) that names
  the extension can both succeed.** The drop's RESTRICT scan of stored texts
  takes no claim the view's create also takes, so a view committed between
  the scan and the delete names a dropped extension. The result is a
  refusal, not a wrong answer: every statement reading the view is refused
  `Unsupported` "extension '<x>' is not created" until the extension is
  created again. Two concurrent `CREATE EXTENSION`s are not this gap:
  `InsertDeclaration` checks the name under the root page's exclusive hold.
- **KG-468. An extension function is admitted in a native WHERE comparison only.**
  A `SET` value and a query-layer expression refuse it `NotImplemented`, so
  a `SELECT` only the query layer answers (`DISTINCT`, an outer join, ...)
  with an extension call in its WHERE is refused whole.
- **KG-469. A module swapped under a stored object** - the same name and version,
  another behaviour, after a rebuild - is not detected (the order's §8): a
  module's version is its supplier's word.
- **KG-470. A Cabin keyed by an unavailable extension refuses its relation's every
  write** (FP-Q8, `extension.md` §4b), including writes the Cabin would not
  have witnessed (a `DELETE`): the refusal is per relation, not per row. It is
  decided where the memo is loaded, so a module that returns inside one
  process (a test's seam) is seen at the next memo load. A false
  `kImmutable` on a supplied key function returns wrong rows with no check
  (FP-R3, FP-Q4); only the module's contract suite (FP-S6) guards it.
- **KG-471. An unavailable extension is not shown by `sys.views`.** A view naming one
  has no validity column; reading it is refused `Unsupported` "unavailable"
  at compile (`extension.md` §4a). A test that hides a module
  (`ext::ScopedLinkedOverrideForTest`) leaves `LinkedExtensions()` itself
  unfiltered; the views and `FindLinkedExtension` honour it.
