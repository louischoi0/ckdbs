# 13-rows-index-fk - findings

Tree: worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Every claim is
source-read; no build, test or server was run, and no time was measured.
`cd` is `src/server/command_dispatcher.cpp`.

## Coverage

Read in full: all 34 files of the slice (the headers and sources of
`clean_dropped`, `embedded_key`, `fk_check`, `heap_release`, `heap_store`,
`index_ddl`, `index_key`, `index_maintain`, `index_purge`,
`index_purge_driver`, `purge_key`, `row_codec`, `tombstone_retire`,
`tuple_verify`, `type_literals`, `varheap_sweep`, `wal_row_log`).
Read in part outside it, where a claim needed it: `cd` (INSERT, UPDATE, DELETE
checks, the release steps, the unique check), `expeditor.cpp` (the ticks),
`step_vm.cpp` (covered filter, ordered run), `index_tree.cpp` (removal, seeks),
`heap_page.cpp`, `varheap.cpp`, `varheap_release.cpp`, `log_page_image.hpp`,
`kwp_load_server.cpp`, `kwp_session.cpp`, `set_expr.cpp`, `catalog.cpp`
(`CheckIndexDef`), `base/{interval,float64,uuid}.hpp`.
Mechanical dead list: the slice's only function there is
`HeapSpace::SetDeadRun`, a test seam. No dead component was found in the slice.

## Findings

No quiet-wrong finding survived refutation in this slice.

### 13-1. Every 50 ms core 0 fetches the page of every unlinked btree leaf that waits for the redo start, although the entry already holds an LSN that answers
Lens: perf, scaling
Severity: medium
Confidence: high for the mechanism; the cost is not measured
Where:
- `src/exec/tombstone_retire.cpp:373-404` (`FreePendingLeaves`: `GetForRead` of each pending page, then `page_lsn >= durable_redo_start` keeps it)
- `src/server/expeditor.cpp:2880-2893` (called on each 50 ms tick), `:2013-2017`
- `include/kds/exec/tombstone_retire.hpp:132-147` (`PendingLeaf::unlink_lsn`, which the free never reads)
- `src/exec/tombstone_retire.cpp:196-202` (`Pend`: a linear `erase_if` per unlinked leaf)

Scenario:
1. `unlink_emptied_leaves` is on by default. A bulk `DELETE` empties many leaves; the driver unlinks up to 16 a tick, so up to 320 a second.
2. A leaf is freed only once the durable redo start passes its `page_lsn`. `known-gaps.md` (lines 1019-1032, the checkpoint cadence) puts that start about 135 s back at eight cores and the 15,000 ms default. By those two figures the list can hold about 43,000 leaves (320 x 135; derived, not measured). Under an open backup the bound is pinned at the backup's start (`backup.cpp:580`), so the list grows for the backup's length.
3. Once gates 1, 2 and 5 pass, each tick fetches each of those pages, reads its LSN and keeps the entry: about 43,000 fetches every 50 ms in the case above. The list is also copied whole twice a tick.
4. Each fetch is a use of a dead page's frame, which argues against its eviction. Where the pool is smaller than the list and the working set, evicted ones are faulted back in on core 0's reactor.

Paid: per pending leaf per tick, on core 0, whatever the statement load.
Checked: `unlink_lsn` is the LSN `LogBtreeUnlink` stamped on the page (`log_page_image.hpp:153-169`), and a page's LSN does not go down, so `unlink_lsn >= durable_redo_start` implies the page test fails. Gate 4 may be asked later: a page not yet freeable is kept either way, except a page already freed or reused, which is then dropped some ticks later. A claimed entry needs the page look as now. Not recorded in `known-gaps.md`, `bugs/` or `docs/pending/`; `heap-and-tuple.md` §4.1e describes the gates, not their cost.
Proposal: before the fetch, `if (!leaf.claimed && leaf.unlink_lsn >= durable_redo_start) keep`. Trade-off: an entry whose page a reclaim took stays listed until the bound passes, which the `claimed` exception covers. `Pend`'s replace rule wants a set keyed by page if the list stays long.

### 13-2. An UPDATE of a heap always decodes the whole row and fetches every spilled value, because the heap's own Keystone index counts as a hook
Lens: perf
Severity: medium
Confidence: high
Where:
- `cd:19977-19978` (`hooked = witnessed || !ta.indexes.empty()`), `:20463-20485` (`whole_row` decodes under `hook_mask` and resolves spills), `:20548-20554` (`previous = row`), `:20562-20563` (`UniqueKeysOf`), `:20666` (`MaintainIndexes`)
- `src/exec/index_maintain.cpp:184-211` (the key is encoded and the covered cells copied before "nothing moved" is known)

Scenario: `CREATE TABLE q (...) HEAP` with two `varchar` columns whose values spill, no secondary index, no Cabin. `UPDATE q SET n = n + 1 WHERE keyidentity = 5`. A heap's Keystone index is in `ta.indexes`, so `hooked` is true. The row is decoded whole, both spilled values are fetched from var-heap pages and copied into strings, the row is copied to `previous`, and the Keystone key is encoded - to conclude that an in-place UPDATE, which cannot change column 0 (`cd:20507-20516`), moved nothing. A btree with any secondary index pays the same when the SET list names none of its columns.
Paid: per updated row (weight 25); one or more page fetches per spilled value, those fetches under the row's leaf hold.
Checked: `hook_mask` leaves out vectors only (`cd:20005-20013`). With no hook the same statement decodes only `set_read_mask`, so the narrow path exists and is used on a plain btree. Findings 04-4 (copies per row) and 14-6 (an assertion's decode) are beside this one; neither names the Keystone index or the spill fetches. Not recorded in `known-gaps.md`; KG-395 measured a heap's UPDATE by key 4 % dearer without spilled columns.
Proposal: once per statement, keep only the indexes whose key or covered columns meet the assigned columns (the Keystone index never does), and build the decode mask from those indexes, the Cabins' columns and `set_read_mask`. Pass that index list to `UniqueKeysOf` and `MaintainIndexes`. Trade-off: the mask becomes a correctness input - a hook that reads a column left out meets `kUndecoded`, which is refused `Corruption`, so an omission is loud.

### 13-3. The heap slot release judges every entry of every index, though it knows which slots it wants
Lens: perf
Severity: medium
Confidence: high for the work done; its share of core 0 is not measured
Where:
- `src/exec/heap_release.cpp:153-162` (`Purge` runs `RelationIndexPurge` with no reference to `candidates_`)
- `src/exec/index_purge.cpp:56-84` (per row named on a leaf: a tuple `U`, `OwedIndexEntries`, which reads and decodes the row, resolves its spills and encodes its entries)
- `src/exec/index_ddl.cpp:1135-1162`

Scenario: a heap of N rows with K indexes, one committed `DELETE`. The job's candidate set holds one rowid. The purge then takes the tuple unit of, reads, decodes and re-encodes each of the N rows once per index, 16 leaves a tick on core 0, and removes K entries. Every entry carries its rowid (`index.md` IX1), so an entry whose rowid is not a candidate could be passed over by a set lookup.
A live row's unit is also held in `U` while its leaf is judged, so a writer of an untouched row can be refused or made to wait by another row's delete.
Paid: per release job, and under steady deletes a job is always running.
Checked: the release needs only candidates' entries gone; `Verify` proves it again by a walk of every index, so a filter cannot free a named slot. `index.md` §2 states the release purges "for the rows it deleted". KG-401 records that the release is slow and walks whole, and KG-407 the cost of an entry (about 2.4 us a live one); neither names the filter.
Proposal: pass the candidate set to `PurgeCopiedLeaf` and judge only entries naming one. Trade-off: today the pass also removes, as a side effect, the dead entries of moved keys on live rows (`heap-and-tuple.md` §3.1b, "a moved key's old entry"). With the filter those would wait for `PURGE INDEX` or the unasked driver, so a heap with churning keys may want a full pass now and then.

### 13-4. A parent DELETE or key UPDATE walks the whole child relation even when the foreign-key column has a secondary index
Lens: perf
Severity: medium
Confidence: high that no index is consulted; medium that one could serve the check (argued, not built)
Where: `src/exec/fk_check.cpp:279-441` (a Cabin, else `BtreeVisit` of the child), `:70-91` (`ForeignKeyValue`), `cd:10107-10120`
Scenario: child of 400,000 rows with `CREATE INDEX c_p ON child (parent_id)`. `DELETE FROM parent WHERE id = 7`, no child of 7. The check reads all 400,000 rows, under the parent leaf's exclusive hold and with no yield. The index holds the answer in one descent and is not asked. A Cabin answers only for a value it has observed, and the reverse check records nothing into it (F6), so a parent nobody queried by still walks.
Within the walk, `ForeignKeyValue` decodes every column of each child row, copying its strings, to read one inline integer; `DecodeColumnsInto` with one bit would do.
Paid: per deleted parent row, per child row.
Checked: KG-087 records the walk and its size (10.8 to 12.1 ms a parent over that child) and names a Cabin as the remedy; F6 (`foreign-keys.md`) settles the Cabin's place. Neither mentions a secondary index, and `foreign-keys.md` has no line that refuses one. The index's entries are a superset of every version a reader can reach, a moved row's old entry included, since the purge keeps what an undecided head writer's undo is owed (`index_ddl.cpp:314-328`).
Proposal: two steps. First, decode the one column. Second, where an index leads with the foreign-key column and is not building, probe its run and judge each row by the walk's own rules, a moved row through its undo. Trade-off: the second adds a second source for a `[quiet-wrong]` verdict and needs its own proof (a unique index, a building index, an entry left by a crash); the first is local.

### 13-5. All heaps' placement goes through one mutex, and freed slots are handed out lowest first, so every core's inserts meet on one page
Lens: scaling
Severity: medium
Confidence: high for the code; the contention is not measured
Where: `src/exec/heap_store.cpp:23-49` (`FillingOf`, `SetFilling`, `TakeFree`), `:65-69` (`NoteDead`), `:147-160` (`NoteInserted`), `:398-412` (the free slot is tried first); `include/kds/exec/heap_store.hpp:144,153`
Scenario:
1. Each heap INSERT takes `HeapSpace::mu_` three times (`TakeFree`, `FillingOf`, `NoteInserted`; twice where a freed slot is taken), and each heap DELETE once. The mutex is the instance's, so two heaps that share nothing meet there.
2. A queue-shaped heap frees slots all the time. `TakeFree` returns `free.begin()`, the lowest rowid. N cores inserting at once are given neighbouring slots of one page and queue on its exclusive latch, which a placement keeps through index maintenance, the undo append and the log append (`cd:13810-13889`). The per-core filling pages, built to avoid this, are not reached while any freed slot exists.

Paid: per heap INSERT and DELETE.
Checked: `NoteInserted` takes the mutex before it tests `windowed`, so a heap that no locking window reads pays it too. `crosscore.md` and `known-gaps.md` do not mention `HeapSpace`. Finding 21-5 is the same shape in the var-heap reuse table, a different structure.
Proposal: hand a core the freed slots of a whole page at a time and keep them in its `Filling`; keep `windowed` in an atomic read before the mutex; give each relation its own latch. Trade-off: slots handed to an idle core wait there until it inserts or the next release finds them again, and `windowed` needs the ordering `NoteInserted` gets from the mutex today (`[quiet-wrong]`: a missed note hides a row from a locking window).

### 13-6. A release job that fails is run again at once, without end, and writes a warning each time
Lens: risk
Severity: low
Confidence: high
Where: `cd:14302-14308` (`NoteDead` after a failed step), `src/server/expeditor.cpp:2865-2874` (the tick and its `Warn`), `src/exec/heap_release.cpp:92-96,199-206`
Scenario: one page of a heap or one leaf of its indexes reads as `Corruption`. A DELETE queues the relation. The job walks to the damaged page, fails and is queued again; the next tick starts a new job from the first page. On a small relation that is up to 20 warnings a second for the server's life, and no slot of that heap is ever freed. A job that is only deferred by an open reader restarts in the same way, with no warning.
Checked: nothing counts failures or backs off. The btree twin waits `kRetrySteps` (1 s) for a leaf it could not finish (`tombstone_retire.hpp:91-93`). KG-401 covers the slowness, not the retry.
Proposal: a relation whose job failed or deferred is due again after a delay that grows to some seconds, and a repeated failure of one code is logged once. Trade-off: a deferred slot is freed later by that delay.

### 13-7. The set of freed heap slots has no bound
Lens: risk
Severity: low
Confidence: high
Where: `include/kds/exec/heap_store.hpp:144` (`std::set<std::uint64_t> free`), `src/exec/heap_release.cpp:102-105,249`
Scenario: a `DELETE` of 50 million rows from a heap that then takes few inserts. The release puts one tree node a slot in `free`, outside the buffer pool's budget, and they stay until inserts use them. The neighbouring structures are capped (`kMaxDeadKeys`, `kMaxDeadHeads`, `RetireQueue::kMaxNotes`).
Checked: KG-401 records that each job's candidate set is uncapped, which is the same growth for the job's length; `free` is the lasting one and is not named. The set is a hint: a slot not in it is found by the next release's collect.
Proposal: keep page ids with a free count, or cap the set and let a later collect refill it. Trade-off: with a cap, slots past it wait for a job, and only a new DELETE queues one.

### 13-8. An INSERT parses its date, timestamp and decimal literals again for every index that uses them
Lens: perf
Severity: low
Confidence: high
Where: `src/exec/index_maintain.cpp:30-58` (`ValueFor` copies the `AstValue` and calls `CoerceLiteralToColumn`), `:120-140`, `:200-206`; `cd:22415-22432`; `src/exec/row_codec.cpp:910-980`
Scenario: a table with a unique index on `(day, amount)` and a second index on `day`. One inserted row parses `day` in the unique check, in the row encode and once per index, and copies the literal's strings each time. The load stream adds to it: it renders a binary decimal to text (`kwp_load_server.cpp:97-104`) so that the encode parses it back.
Paid: per row, per index key column (INSERT, weight 20).
Checked: an integer or string key column costs the copy only. The UPDATE path coerces values already in storage form, which is a copy and no parse. Not recorded.
Proposal: coerce the body once, before the unique check, and give every later reader the coerced row. Trade-off: the coerced value must keep its byte offset for refusals, and the decimal's precision check must stay on the one coercion, because a value already in storage form is not checked for precision again (`row_codec.cpp:950-958`).

### 13-9. The mount's var-heap sweep writes a log record for each slot that is already released, at every mount
Lens: perf
Severity: low
Confidence: high
Where: `src/exec/varheap_sweep.cpp:45-63`, `src/txn/varheap_release.cpp:41-56`, `src/storage/varheap.cpp:249-253`
Scenario: a server whose declaration relations once held long texts that were dropped. Each mount finds their slots unreferenced and calls `ReleaseVarHeapSlot`. `PageRelease` answers OK without a change for a released slot, and the caller still appends `VARHEAP_RELEASE` and stamps the page, which dirties it.
Paid: per dead slot of the swept system relations, per mount.
Checked: the sweep's comment states that it counts attempts and not bytes; the repeated record is not mentioned. `freed` (`varheap_release.cpp:43-45`) already tells whether the slot held a value.
Proposal: in the sweep, pass over a slot whose `PageRead` answers `NotFound`. Trade-off: none found; the record of the first release, or the page image, already carries the state.

## Recorded and still open

- KG-401: the heap release walks the relation and every index whole, and its candidate set is uncapped.
- KG-406, KG-408, KG-546: a btree's dead entries stay unless asked for, and a leaf's first entry always stays.
- KG-409: spilled covered churn under one key is never purged.
- KG-086: a purge or the release can be refused through a recycled undo record (retryable).
- KG-051: the foreign-key reverse check can answer `TxnConflict` after four overtaken rounds.
- KG-087: the reverse check never yields and runs under the parent leaf's hold.
- KG-400: partly filled heap pages are abandoned at a restart.
- 21-4 and 21-6 (this audit): `FindFreeSlot` per heap insert, and the locator cache's memory; read here too and not repeated.

## Checked and sound

- Key encodings keep order: signed integers, dates and timestamps, uint64, bool, both decimals, uuid, float64 (no NaN, -0 made 0). Interval and vector are refused as keys.
- A string key's 32-byte cut only widens a probe; equality is decided on full values, the unique check's included.
- "Did not move" means equal covered bytes for every type but a spilled cell, so the purge cannot remove the one entry a row has; intervals are equal only field by field (`interval.hpp`).
- A stale spill pointer in a covered cell is never followed (`step_vm.cpp:2367-2377`), so reuse of that slot cannot drop a row.
- Decimal precision: SET (exact type identity), `INSERT ... SELECT` (`ValueInRange`), the load stream and binds (as text) each settle it before a value in storage form reaches the encoder.
- Heap slot reuse: a building index defers the free, and a reader holding an old entry checks the Keystone at the slot.
- Dead heads of a locking window: every row placement goes through `InsertOneRow`, which notes the key after its entry is in.
- The online backfill and the purge's judge cannot have a superseded value released under them: the release waits out open DDL and every running unit.
- PURGE DROPPED COLUMNS cannot interleave with an UPDATE carrying the old cell: the page stays held from copy to overwrite.
- `rowid_hints` is one core's (the catalog memo is per core), so its lazy creation is no race.
