# 24-stats - findings

Read at `08b0c1efe` (`v3.7.12`) on worktree `audit-whole-engine`. Everything
here is `[source-read]`; nothing was built, run or measured.
Abbreviations: `cs.cpp` = `src/stats/cabin_store.cpp`, `vm.cpp` =
`src/exec/step_vm.cpp`, `cd.cpp` = `src/server/command_dispatcher.cpp`.

## Coverage

- All 48 files of `slices/24-stats.txt`, each read in full.
- Followed outside the slice: `vm.cpp:995-1400, 2897-3060, 3770-4040`;
  `src/exec/cabin_optimizer_exec.cpp:1-478`; `src/exec/fk_check.cpp:120-185`;
  `src/exec/cabin_ddl.cpp:185-300`; `src/catalog/catalog.cpp:3876-4041`;
  `src/txn/manager.cpp:100-175`; the Cabin, trail and statistics call sites in
  `cd.cpp`.
- Specs: `docs/spec/cabin.md` in part (§4a, §5, §6, §8);
  `sys-views.md`, `cabin-controller.md` and `waystone-concpets.md` only at the
  passages the findings touch. **Not read**: `plan-stats.md`,
  `wait-events.md` and `docs/rules/rules.md` §3a, except through the code
  comments that cite them. A contradiction between those three and the code
  could be missed here.

## Findings

### 24-1. `DROP CABIN` beside a recording walk lets the walk bank a set missing a committed row, and a statement compiled before the drop is then served that set
Lens: quiet-wrong
Severity: high
Confidence: high for the SELECT route (every link read, not reproduced); medium for the foreign-key route
Where: `cs.cpp:523-534` (`Forget` erases the announce marks), `cs.cpp:288-370` (`Commit` with no mark and no set banks the walk's matches), `cd.cpp:8083-8092, 8120-8156` (`HandleCabin`, `RunCabinDdl`: a column Cabin's DROP takes no relation lock, then calls `Forget`), `src/exec/cabin_optimizer_exec.cpp:467-476` (the controller's drop, same calls), `vm.cpp:1241-1245, 1358-1361, 1146-1151`
Scenario: `t(c)` carries a column Cabin; `cores` > 1.
1. Core 1, statement W (autocommit) probes `c = K`. It announces K, passes the banking gate (`AnyUnresolved` false, `CommitCeiling` equal to its snapshot) and starts its walk, which yields between slices.
2. Core 2 inserts row R with `c = K`. The hook appends R to the announced set. It commits. R is invisible to W, so W's walk does not collect it.
3. Core 3, statement S - a join whose inner step is `t.c = outer.x`, compiled with the Cabin - takes its snapshot. R is visible to S.
4. `DROP CABIN ON t(c)` runs. `Discard` erases the announced set, R's entry included, and sets the mark false. `Forget` then erases the mark.
5. W finishes. `Commit` finds no mark and no set, so it takes the un-announced arm and banks its own matches, without R, stamped with W's snapshot.
6. S reaches an outer row with `x = K`. `Find` passes, because S's snapshot is at or above `banked_lsn`, and the set is served as authoritative. R is missing from S's answer, with no error.
The foreign key's reverse check has the same exposure: `CheckNoChildReferences` clears a parent from a `Find` (`src/exec/fk_check.cpp:155-163`). A multi-row parent `DELETE` still holding the old memo could delete a parent whose child is R, and that damage persists. Medium, because whether another statement's `Revalidate` on that core changes what `InitTableAccess` answers mid-statement was not followed.
Checked:
- `Discard`'s own comment (`cs.cpp:504-508`) says erasing the mark "would let the commit take the un-announced arm and bank the walk's matches"; `cd.cpp:17147-17150` avoids `Forget` for the same reason. `Forget`'s comment says the late bank "is the same answer a probe compiled before the DROP already gets". That holds only if no write was appended between the announce and the drop.
- KG-082 records the orphan set and says the statement epoch covers the stale memo. It does not: `include/kds/server/statement_epoch.hpp:5-14` gates page reclaim and is asked by no Cabin probe.
- H98's verifier noted that this arm is reached after `Forget` and called it deliberate. It did not look at the lost append.
- `RunCabinStep` asks the store before the statement's build map (`vm.cpp:1146-1164`), and the step carries its `cabin_id`, so S does reach the set.
- An expression or predicate Cabin's DROP takes the relation `X` and is not exposed this way.
Proposal: have `Forget` keep the marks as `Discard` leaves them (false); `Commit` and `CancelRecording` already erase them. Also make `Commit` refuse a key with no mark, since both engine callers announce first. Trade-off: a mark outlives its Cabin until its walk ends (bounded by the walks in flight), and the `cabin_store_test.cpp` cells that commit without announcing must announce. A wider fix also has `BeginRecording` refuse a dropped `cabin_id`, which ends KG-082's orphan set; it costs a small set of dropped ids.

### 24-2. Serving a Cabin set takes the partition's latch once per entry, and one Cabin's whole state is one latch
Lens: scaling
Severity: medium
Confidence: high for the count of acquisitions; the throughput effect is unmeasured
Where: `cs.cpp:104-112` (`CabinSet::At`), `vm.cpp:2920-2925` (called per entry), `cs.cpp:114-125` (`Heal`), `cs.cpp:548-555` (`NoteWrite`), `include/kds/stats/cabin_store.hpp:624-632` (`PartitionOf` by `cabin_id` alone)
Scenario: a probe of a set of N entries takes the latch 1 + N times, plus one `shared_ptr` count up and down on a control block every reader shares. Every core probing the same Cabin, whatever the value, takes the same latch. So does every INSERT and every key-changing UPDATE on the relation, under its leaf's exclusive hold (`cs.cpp:555-558, 587-588`: one hash probe per Cabin per write, under the write's page hold). A hot Cabin on 8 cores therefore serialises its readers on one line, N times a statement, and lengthens writers' leaf holds. The default cap is 4,096 entries a set.
Checked: the per-entry latch is deliberate for the race with a heal (comment at `cs.cpp:106-109`); the reason does not need one acquisition per entry. Not found in `known-gaps.md` or `docs/pending/`.
Proposal: copy the entries out in one hold (or in fixed chunks) into the runner's scratch, as `serve_scratch_` already does for locations; second, partition by the whole key rather than by `cabin_id`. Trade-off: a copy of 24 bytes an entry and a longer single hold; partitioning by key makes `Discard`, `Forget` and `InfoFor` visit 16 latches and the per-Cabin value cap a shared counter.

### 24-3. Re-recording an unchanged Waystone trail takes the pattern's directory root exclusive and dirties it on every execution
Lens: perf
Severity: medium (opted shapes only)
Confidence: high
Where: `src/stats/waystone_dir.cpp:87` (`store.Get` on every level, before it is known whether the child exists), `src/stats/trail_store.cpp:88` (called before the unchanged-trail comparison at `:106`), `src/storage/device_page_store.cpp:1963-1965` (`GetUnpinned` resolves with `mark_dirty=true`), `include/kds/storage/page_store.hpp:314-320` (`Get` is `kExclusive`), `cd.cpp:16563-16568, 16708`
Scenario: a shape with `WAYSTONE ON` runs hot. Each execution past the second sighting calls `WriteTrail`, whose first step write-fetches the directory root although the child is there. All instances of the shape on all cores serialise on that page's exclusive hold, and the page is dirty again after every writeback. `WriteTrail`'s comment (`trail_store.cpp:93-105`) says the comparison exists so that the steady state dirties nothing; the directory walk defeats it.
Checked: depth is always 1 in production, so this is one page per pattern. KG-044 records a different defect of the same function (two cores colliding on a missing child).
Proposal: call `LookupWaystonePage` (shared, `GetForRead`) first and go to the creating walk only when it answers `kInvalidPageId`. Trade-off: one more shared fetch at the first recording of each instance.

### 24-4. Past 4,096 relations written on a core, the planner's refresh and the index purge driver stop seeing new relations
Lens: risk
Severity: low
Confidence: high for the mechanism; low for how often an instance reaches it
Where: `include/kds/stats/relation_stats.hpp:55-60` (the bound counts dropped relations), `src/stats/managed_statistics.cpp:62, 73, 264`, `src/stats/column_statistics.cpp:179, 210, 746`, `cd.cpp:7727, 14594-14599` (`QueueIndexPurges` offers from the same counters)
Scenario: a service that creates and drops a table per job writes its 4,097th relation on a core. That core's counts for it are dropped, and for every later one. `Written` stays at 0 or under-counts, so `IsStale` stays false: a published engine statistic is not refreshed, a failed gather is not retried, and the purge driver (where on) is never offered the relation. Plans then run on old figures until a restart. No answer changes.
Checked: `sys-views.md` (§ on `sys.relation_stats`) records the bound and that the **view** under-counts, with `relation_stats_dropped` as the sign. It does not say these three consumers read the same counters.
Proposal: release a part's entry when its relation's drop is reclaimed, by the owning core at its next record; or keep a per-relation write counter outside the bounded part for the consumers that act on it. Trade-off: the first needs a tombstone state in `CounterTable`'s insert-only protocol. At the least, state the consequence in the spec.

### 24-5. Recording a trail formats whatever page the directory slot names, without checking that it is a Waystone page
Lens: risk
Severity: low (needs a damaged directory page first; the consequence is an unlogged overwrite of live data)
Confidence: medium
Where: `src/stats/trail_store.cpp:111-130` (the occupant test only consults `TrailDisplacesOnCollision`, then formats), `include/kds/stats/waystone_dir.hpp:70-72`, `src/stats/waystone_dir.cpp:31-35` (`LoadDirChild` rejects only 0)
Scenario: a directory page is headerless and carries no checksum, so a damaged child id is not detected when the page is read back after eviction. A `SELECT` of the opted shape then write-fetches the page that id names - a heap leaf, say - and formats it as a trail. The page class is unlogged, so redo does not restore it from this change.
Checked: the reader side is safe (`WaystonePageHolds`, then the replay re-validates by Keystone id). The header comment's "the header check turns into a miss" is true of reads only. Each mount renews the directories, so the exposure is damage within one run. `known-gaps.md:5905` records that a torn headerless page is served and that only invariant 9 stands behind it; it does not mention the writer. `src/server/volume_census.cpp:193` already applies the missing test (`kWaystone` or `kInvalid`).
Proposal: refuse the recording when the target's raw type is neither `kInvalid` nor `kWaystone`, and count it. Trade-off: one byte compared per rewritten trail.

### 24-6. A budget swap admits a CREATE without checking that the victim made enough room
Lens: risk
Severity: low (controller off by default; the budget is a pricing proxy)
Confidence: high
Where: `src/stats/cabin_optimizer.cpp:389-434`, `docs/spec/cabin-controller.md` PO6
Scenario: `page_budget` 1,024 is full, held by ACTIVE Cabins of 1 page each and one large one. A candidate with an estimate of 500 beats the weakest incumbent, which holds 1 page. `Decide` drops that one and sets the candidate BUILDING at 500. `pages_committed()` is then 499 over the budget, and nothing later brings it back.
Checked: PO6 allows an over-budget CREATE "only in exchange for dropping the lowest-net-benefit ACTIVE Cabin", so one victim is the written rule; PO10 also names a budget invariant, which this breaks.
Proposal: admit only if the estimate fits after the victim's pages are returned, else wait. Trade-off: a large candidate can wait forever behind many small ones unless several victims are allowed in one pass.

### 24-7. The Cabin controller is the largest component here that could be removed
Lens: dead (used, but a removal candidate; the operator's decision)
Severity: low
Confidence: high for the facts; the worth is a judgement
Where: `src/stats/cabin_optimizer.cpp`, `src/stats/optimizer_signals.cpp`, `src/exec/cabin_optimizer_exec.cpp` and their headers with `include/kds/stats/decay.hpp`: 2,507 lines by `wc -l`, without the view, the configuration keys and the tests
Scenario: it is off by default, and by PO11 (`cabin-controller.md:86`) a Cabin it makes serves no statement's step unless an administrator's plan names that Cabin. Such a Cabin "observes no value, sights none for an EXTEND", and holds a catalog row and a budget page. A DBA who names a Cabin in a plan can equally issue `CREATE CABIN`. What is left is a recommendation engine. It also owns 24-6, H15, KG-054, KG-162 and the decay bug.
Checked: the foreign key's reverse check is the one unprompted reader, and it finds nothing observed in a Cabin no statement probes.
Proposal: remove it, or reduce it to a report naming candidate columns (signals kept, `Decide`'s actions, the executor and the build dropped). Trade-off: auto-created Cabins end, and `CABIN AUTO` becomes a synonym for undeclared.

### 24-8. Dead symbols and write-only state in the slice
Lens: dead
Severity: low
Confidence: high (each grepped across `src`, `include` and, where stated, `tests`)
Where and what:
- Test-only: `ColumnStatistics::Results` (`column_statistics.cpp:496`), `PlanStats::Current` (`plan_stats.cpp:871`).
- No caller found in `src` or `include`: `CabinStore::observed_value_count` (`cs.cpp:216`), `PlanStatsSnapshot::Managed` (`plan_stats.cpp:374`), `FindWaitEvent` (`wait_event.hpp:173`), `kAshCrossCore` (`ash_record.hpp:49`), `GrowPatternDirectory` (`waystone_dir.cpp:127`; KG-045).
- Wait events with no recording site: `kXcoreStepResponse`, `kXcoreCredit` (`wait_event.hpp:93-94`), and the class `kConcurrency` (`:33`, commented as reserved).
- Written and read by no decision: the S4 wait samples (`OptimizerSignals::NoteWaitSample` to `snapshot.waits`, `optimizer_signals.cpp:230, 389-391`; the sampler pays for them while the controller is on, and PO7c says nothing decides on them); `SnapshotFingerprint::pages_log2` (`optimizer_signals.cpp:385`, read by tests only).
- On-page fields with no consumer: `WaystoneHeader::use_count` (always 0), `recorded_ts`, `next_page_id` (always terminal; only the census follows it).
Scenario: none of these is a defect.
Checked: `ResetForTest`, `*LatchForTest` and `PublishForTest` are test seams and are left out. The other wait events asked about (`kIoVarHeapRead`, `kIoScanRingRead`, `kSchedRunQueue`, `kResTxnSlot`, `kAppHorizonWait`, `kAppAssertionReservation`) all have sites.
Proposal: delete the first two groups and S4. Trade-off: test cells to re-point; wait-event numbers and the trail page's layout are visible in views and on disk, so those two are better left until something else moves them.

## Recorded and still open

- KG-044 - two cores recording one pattern can strand a trail page (`waystone_dir.cpp:79-125`).
- KG-045 - nothing deepens a Waystone directory.
- KG-046 - a Cabin builds rarely on a busy instance.
- KG-047 - a join whose misses are all recording touches walks once per outer row.
- KG-054 - the controller's seeded build stops core 0.
- KG-075 - `WAYSTONE OFF` and `DROP TABLE` leave Waystone pages allocated until a mount.
- KG-082 - the orphan Cabin set; its stated cover does not hold, see 24-1.
- `bugs/decay-lost-under-frequent-touches.md` - still true of `decay.hpp`.
- H15 - a policy-refused CREATE parks in BUILDING and charges the page budget (`cabin_optimizer_exec.cpp:310-317`).
- H30 - `ManagedStatistics::forgotten_` gains one oid per dropped relation (`managed_statistics.cpp:188`).
- H35 - per-core parts share cache lines; `StatementStats::Part` and `PerCoreRing::Part` still carry no `alignas(64)`, where `CabinStore::StatsPart` does.
- H64 - `kKinds` (`statement_stats.cpp:14-20`) still lacks `GATHER`, `PUBLISH`, `ADVISE` and others; now has `LOCK`, `UNLOCK`, `WARM`.
- H98, H104 - `Commit`'s un-announced arm, and `Unobserve` with no production caller; 24-1 raises H98 from dead code to a wrong answer.

## Checked and sound

- Banking gate order: announce, then `AnyUnresolved`, then `CommitCeiling`; `Begin` publishes its id before it returns, and the mint's bit covers the rest.
- Every exit of `WalkAndRecord` ends the announce; a stopped, failed or miss-refused walk banks nothing; the recording test runs before the residual.
- `banked_lsn` keeps a set from a reader whose snapshot predates it, the foreign key's check included.
- The write hook coerces through the same function as the probe; INSERT and UPDATE are its only callers; the entry cap un-observes and poisons the mark.
- `Rebuild` checks storage identity and keeps the tail appended after the handle was taken.
- A column `CREATE CABIN` without the relation `X`: the gate declines while a writer is undecided, and a writer's first intention re-checks its memo.
- Serving: duplicates are dropped, each location is verified twice, a miss re-descends, and the whole residual is applied.
- A trail of another shape: refused by the `{fetch_id, arg_hash}` header, a directory per opted row, and re-validation by Keystone id.
- `AccessStats`' generation protocol, `CounterTable`'s insert-only claim and the rings' try-latch: no torn read or wait found.
- `ColumnStatistics`' stream reader checks its bounds before each read.
