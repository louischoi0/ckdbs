# 32 - hunt: crash schedules (every multi-record operation cut after each record)

Worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Source reading only; nothing was built or run.

## Coverage

Read whole or nearly so: `src/txn/recovery_undo.cpp`, `row_compensation.cpp`, `varheap_release.cpp`, `undo_log.cpp`,
`owed_values.cpp`, `src/wal/redo.cpp`, `analysis.cpp`, `high_water.cpp`, `src/server/mount_recovery.cpp`,
`page_reclaim.cpp`, `standby_replay.cpp`, `src/exec/heap_release.cpp`, `tombstone_retire.cpp`, `wal_row_log.cpp`,
`index_purge.cpp`, `index_maintain.cpp`, `purge_key.cpp`, `varheap_sweep.cpp`, `convert_column.cpp`,
`clean_dropped.cpp`, `assertion_recover.cpp`, `assertion_replay.cpp`, `src/storage/varheap_reuse.cpp`.
Read in part, at the append sites and their callers: `src/server/command_dispatcher.cpp` (insert, update, delete,
insert-over, spill log, split log, index build run, column runs, background drivers), `src/exec/index_ddl.cpp`
(`Finish`), `src/storage/index/index_tree.cpp` (insert, parent securing, entry removal), `src/storage/btree/btree.cpp`
(unlink), `src/storage/device_page_store.cpp` (claims, free list, `FreePage`), `src/wal/checkpointer.cpp`,
`src/catalog/catalog.cpp` (column rows, row ids, roots), `src/txn/manager.cpp`, `backup.cpp`, `restore.cpp`, `expeditor.cpp`.

Not read: the byte movement of an index divide after its parents are held (`index_tree.cpp` 470-686),
`DropAssertion` in `assertion_catalog.cpp`, `kwp_load_server.cpp` beyond its calls (it enters through
`CommandDispatcher::ExecuteInsert`, line 574, so its rows take the insert path read here), and `assertion_build.cpp` past line 300.

## Findings

### 32-1. A crash between a spill's undo record and the PAGE_INIT of a var-heap page grown onto a freed btree leaf makes every later mount refuse
Lens: risk (a mount that refuses)
Severity: high
Confidence: high on the code path, every link read; not reproduced
Where: `src/txn/varheap_release.cpp:36-45` (the decision), reached from `src/txn/recovery_undo.cpp:54-60`;
the record order at `src/server/command_dispatcher.cpp:11042-11044`; the page source at `src/storage/varheap.cpp:578`,
`src/storage/device_page_store.cpp:1690-1726` and `src/exec/tombstone_retire.cpp:405`.
Scenario:
1. Relation A is a btree. Its rows in leaf P are deleted, the tombstones are retired, and P is unlinked
   (`unlink_emptied_leaves` is on by default, `include/kds/server/expeditor.hpp:474`). A checkpoint passes P's
   `page_lsn`, so the device holds P as a removed `kBtreeLeaf`. Retiring a slot marks it dead and keeps the directory
   (`src/storage/heap/heap_page.cpp:368-383`), so P's `nr_slots` is 1 or more.
2. `FreePendingLeaves` frees P. `FreePage` clears the map bit in memory only (`device_page_store.cpp:1913-1919`), and no
   map write follows: the one caller of `PersistMaps` is `src/server/page_reclaim.cpp:490`. Until the next checkpoint
   the device's map still reads P as allocated.
3. Transaction L inserts or updates a row of relation B with a spilled value, and B's var-heap tail is full. Growth
   takes its page from the free list, lowest id first, and gets P.
4. `SpillLogFor` appends the undo record naming (P, slot 0), then `LogSpill` appends P's PAGE_INIT, the old tail's image
   and the VARHEAP_APPEND. The process or the host stops with the log's readable end between the first and the second.
   Any other session's sync can end there, and so can a log write cut by a power loss.
5. At mount P reads as allocated and as A's removed leaf. L is a loser. `ReleaseVarHeapSlot` treats only a missing
   page and `slot >= PageSlotCount` as "never redone". A btree leaf keeps `nr_slots` at the offset a var-heap page does
   (`varheap.cpp:226-229` states this), so slot 0 passes the bound and `PageRelease` answers
   `Corruption: var-heap release names page type ...`. Undo fails and the mount refuses. Nothing it read changes, so
   every retry refuses too, and no statement can reach the volume to repair it.
The serial history exists: L never happened. The outcome is a refusal, not a wrong answer.
A standby is more exposed: it does not replay frees (`docs/spec/standby.md` section 6), so P stays allocated there
however late it is promoted, and only step 4's cut is needed.
Checked:
- The comment at `recovery_undo.cpp:62-71` names this exact cut and means it to be harmless. It is, for a page never
  allocated before and for one whose cleared bit reached the device; a reused page is the case it misses.
- `docs/inflight/bugs/mount-undo-refuses-a-stale-page-of-another-class.md` records the heap arm (open) and the btree arm
  (fixed for inserts). It does not name the var-heap arm, and its "What a fix needs" speaks of the row arms. A heap
  insert that meets a freed btree leaf goes to `CompensateOnLeaf` and is answered as done, so of the arms that can meet
  an unlinked leaf this is the one left refusing.
- No guard upstream: `UnitStamps` and the durable-end gate protect P's former users, not its next owner. A dropped
  relation's pages do not reach it on a primary, because `page_reclaim.cpp:490` makes their cleared bits durable.
- A spill into an existing page is sound at the same cut: a new slot is past the directory, a refilled slot is already
  released, and a handed-over slot holds a value nothing names.
- Not found under `known-gaps.md`, `docs/pending/` or the other slices' findings (grep for the record kind and the message).
Proposal: in `ReleaseVarHeapSlot`'s recovery use, answer `kNothingToRelease` when the page is not `kVarHeap` or its
owner is not the record's relation. It is safe where no var-heap page is freed before its writers' ends are durable:
a redone append then always reads as its own class. Trade-off: a damaged undo pointer would also read as done, where
today it refuses; keeping the live rollback's refusal (`src/txn/manager.cpp`, `Compensate`) limits that to recovery.
Alternative: append the growth's PAGE_INIT ahead of the undo record, which costs one leaked page on a cut and no check.
A test needs a log cut at that one record boundary over a store with a freed leaf on its free list.

## Recorded and still open

- Heap arm of undo over a reused page of another class, and the unchecked owner on the btree arm: `docs/inflight/bugs/mount-undo-refuses-a-stale-page-of-another-class.md`.
- A mount refused after a failed log sync, undo finding no leaf for a row: `docs/inflight/bugs/mount-undo-finds-no-leaf-for-a-row-after-io-faults.md`.
- Pages of a `CREATE` that did not stand, leaked by a second crash: `docs/inflight/known-gaps.md` KG-074.
- Frees are not replayed on a standby, so its file keeps the pages: `docs/spec/standby.md` section 6.

## Checked and sound

- Row insert, update, delete: every cut leaves at most an index entry or a value no row names. A heap entry is checked against key and rowid. UPDATE is one record. Bulk and KWP load rows take the same path.
- Insert over a tombstone and its compensation: the loser stays the slot's writer until the last record, so a second undo finds and finishes it.
- Rollback cut part-way, and undo run twice: compensations are idempotent. A statement's spills released mid-transaction stay named by its undo chain, but the slot is offered again only after that transaction ends.
- Leaf divide, index divide, root growth, leaf unlink: one record each, root anchor included. Parents are held and pages claimed before any write.
- Tombstone retire, heap slot release, index purge, `PURGE DROPPED COLUMNS`, column type change: each waits for a decided writer and logs under the page hold; a cut leaks a spill at worst.
- Online index build: root imaged before the row names it, and the building flag and row belong to one transaction, so a loser's index vanishes. `REINDEX` and unique builds image the whole tree before the catalog row.
- DROP TABLE and reclaim: children first, maps synced, background writers hold the relation's `IX`, so no record names a page after the drop commits (06-2 is the exception, reported there).
- Assertions: a loser's reservation is given back again if a second crash precedes the completion checkpoint, because the rule is "not a winner", not "not aborted".
- High-water marks: trx ids, row ids and oids are durable or logged ahead of first use. Undo page recycling logs its PAGE_INIT after every old writer's end.
- Checkpoint redo start, pages dirtied during it, active-transaction list, pending-leaf list, backup's bound on frees, standby restart point: each cut read leaves redo starting at or below the oldest record needed.
