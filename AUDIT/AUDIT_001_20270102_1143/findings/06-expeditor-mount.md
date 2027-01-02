# 06-expeditor-mount

Tree: `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Read only: nothing was built, run or edited.
Every scenario below is reasoned from the code, none was reproduced.

## Coverage

Every line of the fourteen files of `slices/06-expeditor-mount.txt` was read: `superblock`,
`superblock_checkpoint_anchor`, `core_runtime`, `expeditor`, `mount_recovery`, `page_reclaim`,
`volume_census` (`.hpp` and `.cpp` each). Outside the slice, in part: `exec/tombstone_retire.cpp`,
`storage/btree/btree.cpp` (the unlink), `storage/device_page_store.cpp` (free, maps, sync),
`storage/data_syncer.cpp`, `exec/heap_store.cpp` (growth), `exec/plan_catalog.cpp`,
`catalog/catalog.cpp` (the unlogged chain, oid issue), `bootstrap/bootstrap.cpp`, and the
dispatcher's background steps.

## Findings

### 06-1. A crash loser's reclaim job takes, by owner oid, the unlinked leaves of the live relation that was issued the same oid, and then frees that relation's live leaves to the right

Lens: quiet-wrong
Severity: critical
Confidence: high for the code path; medium for how often the window is open (not reproduced)
Where:
- `src/server/page_reclaim.cpp:328-334` - the anchor visit pushes `pending_leaves_of_(job.oid)`, for every job with `index_oid == 0`, `undone_create` included.
- `src/server/expeditor.cpp` `SetPendingLeaves` -> `RetireQueue::ClaimPagesOf`, `src/exec/tombstone_retire.cpp:209-218` - the selection is `leaf.oid != oid`, by owner.
- `src/server/page_reclaim.cpp:358-378` - a leaf whose type and owner match is taken, and its `next_page_id` is walked as a leaf of the same tree.
- `src/storage/btree/btree.cpp:1884-1889` - an unlinked leaf keeps its right link, which names a live leaf.
- `docs/spec/drop-table.md` DT1 - "The walk is from the roots the create named, by links, never by owner `[quiet-wrong]`": the contract this breaks.

Scenario:
1. Before a crash: a large relation B is dropped and its reclaim is pending; `CREATE TABLE a` (oid X) is uncommitted, its records durable.
2. The mount's undo retires `a`'s row. `CollectAtMount` queues B's job first and X's `undone_create` job behind it (`page_reclaim.cpp:29-41`). X is burned and has no row, so `HighestIssuedUserOid` does not see it.
3. The next `CREATE TABLE` is issued X. `tests/volume_census_test.cpp` `ACrashLosersReclaimSparesARelationThatTookItsOid` asserts exactly this.
4. The new relation deletes every row of a leaf L. The retire tick unlinks L (`unlink_emptied_leaves` is on by default) and L pends, usually until a later checkpoint moves the redo start past its `page_lsn`.
5. X's job reaches the front. Its anchor visit reads the loser's own anchor, which passes, and then claims L. L is a `kBtreeLeaf` owned by X: taken. L's right link names R, a live leaf owned by X: taken. So is every leaf to the right of R.
6. `FreeSome` frees them all. Committed rows are lost, the tree's parents name free pages, and those ids are handed to other relations. L itself is freed without its own gates (stamps, durability, redo start).

Window: `Step` is FIFO at 64 page visits per 50 ms tick, a walk and a free each, so a job behind a dropped relation of N pages starts after about N/640 s at best (arithmetic from `kReclaimBatchPages` and `kReclaimIntervalNs`, not measured). With no job ahead the window is one tick or so, and the scenario is not practical.

Lesser effects of the same identity error, on the same job: `DropIndexJobsOfRelationJobs` (`:124-140`) drops the live relation's orphaned-index jobs until the next mount; `on_relation_reclaimed_(X)` (`:221-225`) forgets the live relation's access and statement statistics; `reuse->Forget(X)` (`:465-468`) drops its var-heap reuse notes.

Checked: the existing test does not cover it, since it deletes nothing and so unlinks no leaf. The gate does not help: it is a redo-start test on the loser's records. No owner or type check separates the two relations, as both carry X. `Visit` does not test `removed()`. An in-run undone create is safe, because `oid_sequence` never goes back within a run. Not recorded in `known-gaps.md`, `bugs/` or `pending/`.

Proposal: for an `undone_create` job found by a mount, skip `pending_leaves_of_`, the index-job drop, `Forget` and the reclaimed hook. The loser's own unlinked leaves are already in `recovery_.pending_leaves`, and `FreePendingLeaves` frees them. Trade-off: they wait for that list's gates. Independently, the walk should not follow the right link of a leaf marked `removed()` unless the tree walk proves it is the job's. Alternative: seed `oid_sequence` above every oid in `recovery_.undone_creates`, which removes the reissue for this mount; it does not cover a crash in the next mount before the reclaim ran. Add a cell: the existing test with a delete of one leaf's keys and a retire step before `SettleReclaim`.

### 06-2. A dropped heap's data pages are freed from the head of a chain that only the head reaches, so a stop part-way leaks every page not yet freed

Lens: risk (space leak)
Severity: medium
Confidence: high
Where:
- `src/server/page_reclaim.cpp:362-378` - heap data pages all go to `levels[0]` in walk order, reached by `next_page_id` from the anchor's clustered root.
- `src/server/page_reclaim.cpp:448-451` - the level is planned in that order, with one map sync after its last page.
- `src/server/page_reclaim.cpp:274-283` - on a re-drive, a free page means "there is nothing below it to find".
- `src/exec/heap_store.cpp:425-475` - a growth links its new pages by `next_page_id` only.

Scenario: a heap of 100,000 pages is dropped. Its frees take about 1,560 ticks. Part-way, any checkpoint publish writes the maps (`DevicePageStore::Flush` -> `FlushMaps`) with the head's bit clear. The server then stops, cleanly or not. The next mount re-drives the tombstone: the head is `NotFound`, the visit returns true, nothing is pushed, the index trees and the var-heap chain are freed, then the anchor, and the tombstone is cleared. The remaining data pages stay allocated for good. If the head's id was reused meanwhile, the visit is a `Skip` with the same end.

Checked: the var-heap chain has the right order (tail first, a sync a page, BF-Q18 (c)); the heap arrived later (DN) and took the btree-leaf path, where parents make the order safe. `FreePage` clears the bit in the resident region at once, and nothing holds a map write back until the level's sync. `known-gaps.md` KG-074 lists the leak classes and this is not among them; `drop-table.md` says chains are freed tail-first, which a heap's is not. The volume census would count the pages; nothing frees them.

Proposal: plan a heap's data pages as a chain, tail first, with the grouped syncs of 06-3. Trade-off: one map sync per group where there is one per level today.

### 06-3. Reclaiming a var-heap chain blocks core 0's reactor on one data-file sync per page, up to 64 in one step

Lens: perf
Severity: medium
Confidence: high for the code; the cost is not measured
Where: `src/server/page_reclaim.cpp:455-459` (a sync per page), `:489-494` (`PersistMaps` in the step), `src/storage/data_syncer.cpp:89-97` (`SyncNow` waits on a condition variable on the calling thread), `include/kds/server/page_reclaim.hpp:80-84` (the header states "a chain step can be 64 fsyncs").

Scenario: `DROP TABLE` of a relation with a large var-heap chain. Each 50 ms tick, core 0 runs up to 64 consecutive syncs of the data file on its reactor. Each also pushes whatever dirty data the page cache holds for that file. Every session on core 0 waits for the whole step, and every peer that needs core 0's tick (the transaction-id lead, KG-463) waits too. The cost is paid per dropped page, by foreground statements on core 0.

Checked: BF-Q18 (c) and the work order accept a sync per page; they state the cost per step and not that it blocks the reactor. It is not in `known-gaps.md`. The dropped relation's walk is also synchronous: `GetForRead` at `:274` reads the device on the reactor.

Proposal: group consecutive tail pages of one map region and sync once per group. All their bits lie in one 8 KiB map page, which reaches the device whole, or torn and then refuses the mount whatever the order, so a crash cannot clear a bit nearer the head while keeping one nearer the tail. This holds for map writes made by a checkpoint too, since a region is copied under the map latch - but only if the free order within the group stays tail first. Further: issue the sync as `data_sync_.Request()` and resume at a later tick once `Result` answers, as the checkpoint's map halves do. Trade-off: a reclaim takes more ticks; a little more state in `Job`.

### 06-4. The mount's volume census claims every live relation's pending unlinked leaves for a reclaim that does not exist, so they are never freed in that run

Lens: risk (space leak for the run)
Severity: low
Confidence: high
Where: `src/server/volume_census.cpp:148` (`ReachFrom`), `src/server/page_reclaim.cpp:328-334` (not conditioned on `job.census`), `src/exec/tombstone_retire.cpp:209-218` (`claimed = true`), `:400-404` ("the reclaim's to free: kept until it is gone").

Scenario: `volume_census_at_mount = on`, `cores > 1`, and a crash left unlinked leaves. The mount's own free runs while the fold is in its warm-up, so a leaf whose `page_lsn` is at or above the old anchor is "left for the grace". The census then walks each live relation and marks those leaves claimed. Core 0's tick from then on only asks whether each page is gone. They stay allocated, and listed in every checkpoint's begin record, until the relation is dropped or the server restarts.

Checked: nothing clears `claimed`. At `cores = 1` the mount's free normally takes them first. The census is off by default. A walk documented as freeing nothing changes state.

Proposal: a listing that does not claim for `job.census`, with `ClaimPagesOf` kept for a real job. Trade-off: none found.

### 06-5. One large reclaim holds up every later one, and its walk keeps every page id in memory

Lens: scaling
Severity: low
Confidence: high for the order; medium for its importance
Where: `src/server/page_reclaim.cpp:196` and `:205` (`return Status::OK()` when the budget runs out mid-job), `:262-269` (`seen`), `:448-451` (`levels`, `plan`), `include/kds/server/page_reclaim.hpp:84`.

Scenario: a 10,000,000-page relation is dropped, then a small one. The small one waits for the whole of the first, which at 64 units per 50 ms and two units a page is about 4.3 hours by arithmetic. Space a workload of create and drop needs back is not returned, and the id sets of the large job live for that time. The pace is a constant whatever the device or the idle time of core 0. It also lengthens the window of 06-1.

Checked: KG-078 records the wait for checkpoints, not the pace or the order. A `kDeferred` free ends the step in the same way, so one held frame of the first job also stops the later ones for that step.

Proposal: give each ready job a share of the step's budget, and scale the batch by a time bound (as `StepOwedRelease` does) rather than a page count. Trade-off: several jobs' id sets live at once.

### 06-6. Background work of the whole instance runs on core 0's reactor with synchronous page reads and syncs

Lens: scaling
Severity: low
Confidence: medium (the sites were read; no cost was measured)
Where: the `SubmitEvery` sites in `src/server/expeditor.cpp:2849` (reclaim), `:2865` (heap release, dead heap keys), `:2880` (tombstone retire, owed values, unlinked leaves), `:2907-2908` (index purge), `:2921-2948` (plan statistics, plan persist), `:2984` (the free reserve, the dirty-queue drain, the transaction-id lead).

Scenario: the work is proportional to the writes of all cores, and one core pays it. With more cores, more deletes and updates produce more tombstones, superseded values and dirty evictions, while the steps' budgets (pages or milliseconds a tick) stay fixed. Either the backlog grows, or core 0's sessions see the steps as pauses.

Checked: parts are recorded: KG-416 (a slice on core 0), KG-463 (the lead depends on core 0's tick). No entry states the sum, or that a step's page miss is a synchronous read on the reactor where a `SELECT`'s miss is handed to the page reader.

Proposal: measure first: core 0's poll time by step at 1, 4 and 8 cores under an update-heavy load. If it shows, let each core retire and release what its own statements noted; the relation `IX` each step already takes makes those steps safe on any core. Trade-off: per-core queues, and the unit-stamp wiring (`SetUnitStamps`, core 0 only today) on every core.

### 06-7. A relation's statistics that a busy latch kept are forgotten only when another reclaim job exists

Lens: risk
Severity: low
Confidence: high
Where: `src/server/page_reclaim.cpp:149-150` and `:223-225` (`forgets_owed_`), `src/server/expeditor.cpp:2852` (the tick returns when `pending == 0`).

Scenario: the last pending job finishes while the statement-statistics latch is busy. The oid goes to `forgets_owed_`, `pending` becomes 0, and no tick calls `Step` again. The dropped relation's rows stay in `sys.statement_stats` until another drop or a restart.

Checked: the retry is only inside `Step`, and `ReclaimStep` has the one caller in the served path. No answer changes beyond the statistics view.

Proposal: count an owed forget in the tick's predicate. Trade-off: none found.

### 06-8. The un-shared half of `CoreRuntime` is carried in the server for test fixtures only

Lens: dead
Severity: low
Confidence: high for the store arm; medium for the others
Where: `src/server/core_runtime.cpp:153-171`, `:190`, `:222` (`owned_store_`), and the "a fixture's shape" arms at `:269`, `:305`, `:332`, `:373`; `src/server/expeditor.cpp:2600-2635` always passes `shared_store`, `locks` and, with Cabins on, `cabins_store`.

Scenario: none in a server. The cost is a second assembly of store, latch and residency limit that must be kept equal to `Expeditor::Open`'s and is exercised only by tests, so those tests check a shape no server has.

Checked: `CoreRuntime::Open`'s callers are `expeditor.cpp`, `sim/mc_instance.cpp` and tests. Names in `mechanical-dead-candidates.md` for this slice (`SetReclaimCutForTest`, `reclaim_counters`, `statement_epochs`, `trx_id_lead`, `PageReclaimer::jobs`, `restore_owed`) are test seams and not dead weight. `SuperBlock::wal_anchor_count` is maintained and read by tests only; removing it is a format matter and saves nothing.

Proposal: have the fixtures build the shared objects and pass them, as `tests/two_core_rig.hpp`'s users could, then require `shared_store`. Trade-off: edits to several test files for no change in behaviour.

## Recorded and still open

- H19 and H74 (`docs/pending/v3-4-and-architecture-audit.md`): with `wal_drain_interval_us = 0` a peer runs no idle-block burn and no early carve (`src/server/core_runtime.cpp:451-458`), where core 0's ride a fixed 50 ms tick (`src/server/expeditor.cpp:3000-3005`). Still true at this commit. It is the one drift with an effect that the comparison of the two wirings found.
- KG-386: a torn page 0 or map page refuses the mount, and no second copy exists. Page 0 is rewritten in place by every checkpoint publish and every raise of the transaction-id ceiling, so the exposure is per checkpoint. A second superblock copy at a fixed id, written alternately, would close the page 0 half; it is a format move.
- KG-074, KG-075, KG-077, KG-078, KG-079: each read as still true.
- KG-076 and `drop-table.md` DT1 say a reclaim found at a mount waits, above one core, for every core's first checkpoint, and with `checkpoint_interval_ms = 0` for a clean shutdown. A peer publishes its completion checkpoint inside `CoreRuntime::Open` (`src/server/core_runtime.cpp:384-400`), so the fold appears complete before the listeners open and the text appears stale. Confidence medium, by reading only.
- KG-387: not re-examined.

## Checked and sound

- Anchor publish: pages are synced before page 0 is encoded, the fold keeps the mount anchor until every core has published, and the durable redo start moves only after a successful sync.
- Page 0's image is changed only under `superblock_latch_`; the sync is outside it.
- Shutdown order: workers joined, listeners detached (their rollbacks logged), priors and captured plans written, final sync, then the checkpoint. The captured-plan loop ends, since a failed step returns an error and a good one shrinks the queue.
- The heap release, dead-key purge, tombstone retire and owed-value release hold the relation's `IX` and re-resolve it, so none logs a dropped relation's page after the drop's commit.
- `DiscardUnloggedChain` checks type and owner before it re-formats a page, so a `sys.statistics` link to a reused page is cut and not followed.
- The cabin optimizer's cooldown product saturates (`src/stats/cabin_optimizer.cpp:86-91`).
- `sys.meta` on a peer reads only superblock fields that are fixed at mount, so its copy is not stale.
- The transaction-id ceiling is persisted before an id above the old one is issued.
