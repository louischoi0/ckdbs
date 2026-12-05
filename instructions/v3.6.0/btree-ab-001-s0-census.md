# BTREE-AB-001-S0 - the census: who reads a leaf chain, who places a row in a leaf, who descends; and H1 by a spike

[measured] [verified] Taken on worktree `wf-btree-ab-001` at `b11d63b7a`
(`v3.6.12-19-gb11d63b7a`), workflow mode, auto gate (runner run
1796462031074). Source lines are `[source-read]` at `b11d63b7a`. The
spike is `bench/btree_ab_001_s0_dead_leaf_spike.cpp`, built in
`build-release` (`-DKDS_BUILD_BENCH=ON`) and run under
`orchestration/bin/mlock measure`, granted at once (no wait), pinned to
CPU 2 (`taskset -c 2`), 2026-12-05 09:17:50 to 09:18:22 UTC
(18:17:50 to 18:18:22 KST). Build and run together: under 2 minutes of the
stage's 25. Method: an in-process spike, no device (`DEV-*` names a device
method and none applies); CLA's proposal, adopted under auto gate (order R5).

Inside this file `S1`, `Q2`, `H1` are `BTREE-AB-001-S1`, `-Q2`, `-H1`.

## 0. What S0 found

1. **H1 holds** `[measured]`. Over leaves whose every slot is retired by
   the engine's own retire, the walk costs 720 to 791 ns a leaf in-process;
   the fetch (`BtreeFetchLeaf`, the slot count, the right link) is 19 to 46
   ns of it, **2.5 to 6.2 %**, and the slot loop **93.8 to 97.5 %**. A
   one-pass directory scan - F1's predicate - costs 58 to 87 ns a leaf, 7.6
   to 11.7 % of the walk (section 4).
2. **The in-process walk is a third of C02's figure** `[measured]`,
   `[assumed]`. 0.72 to 0.79 us a leaf here against 2.03 to 2.28 us in the
   record. The 1.3 to 1.5 us gap is unmeasured; its candidates are the
   cell's eight cores sharing the frame table and the page latch, and the
   slice yields every 64 pages (`include/kds/exec/step_vm.hpp:358`), during
   which other statements run on the reactor and the walk's wall time runs
   on. A 6,346-leaf chain (51 MB, past the 36 MB last-level cache) read the
   same per-leaf cost as a 1,013-leaf one, so the CPU cache is not the gap.
3. **F1's saving, bounded** `[derived]`. A passed leaf costs F1's scan
   (which includes the fetch) plus the walk's per-page bookkeeping (the
   cycle guard, the fetch note), so F1 saves at most the walk less the
   scan: 0.65 to 0.72 us a leaf here, **28 to 36 % of C02's 2.03 to
   2.28 us** if none of the gap is the slot loop, and up to about 96 % if
   all of it is. The bookkeeping F1 keeps is not measured apart; it sits
   inside the "slot loop" column of section 4. The record's model reads p90 26 to 36 s (a pass) at -36 % a
   leaf and 54 to 63 s at -20 %, both at today's rate; the low bound sits
   between them. F1 leaves the slice's page count as it is (the record
   rejected not counting dead leaves, §4.4 DLV-3), so the yields a walk
   takes do not fall.
4. **A precedent for F1 exists on the write side** `[source-read]`. A
   write walk already looks at a leaf under a shared hold and passes it when
   no slot is wanted (`LeafProbe`,
   `include/kds/server/command_dispatcher.hpp:2390-2402`,
   `LookAtLeaf`, `src/server/command_dispatcher.cpp:12077-12101`). F1 is
   the read walk's counterpart with a narrower predicate (no slot keyed),
   decided under the hold the slot loop would take.
5. **One trap for F1** `[source-read]`. The walk's tail pruning is checked
   per slot (`src/exec/step_vm.cpp:2576-2579`: `min_key > range_high` stops
   the walk). A leaf passed before its first slot is visited is never
   pruned, so a bounded walk past its range would keep passing dead leaves
   until a live one or the chain's end. F1 must ask the prune before it
   passes a leaf. The same leaf's `pages_fetched` count (`:2567-2570`) is
   also taken at the first slot and is to be kept for a passed leaf, since
   it was fetched. A leaf with no slots (`slot_count() == 0`) is neither
   pruned nor counted today either; S1's fix covers both.

## 1. Every reader of a btree leaf chain (`next_page_id` followed)

| reader | where | access | what F2/F3 would change |
|---|---|---|---|
| the `SELECT` range walk, forward | `src/exec/step_vm.cpp:2645-2659` (`visit_leaf`), `:2738-2811` (page loop, slice, park) | shared, `kScan` outermost / `kRead` nested | F1, F2's only reader by the order |
| its head seek | `src/exec/step_vm.cpp:2679-2694` -> `BtreeSeekLeaf` (`src/storage/btree/btree.cpp:1423-1427`); resume at a named page (`:2671-2677`) | descent, no coverage check | a parked walk resumes at a page it names with no pin (F2: an entry for that page; F3: the page unlinked) |
| the reverse walk | `src/exec/step_vm.cpp:2909` -> `BtreeFetchLeafAtOrBelow` (`btree.cpp:1475-1493`) | one descent a leaf, then rightward coverage hops | none; a descent per leaf, dead leaves on the left are passed by key |
| the write walk (`UPDATE`/`DELETE` by range) | `CommandDispatcher::WalkBtreeLeaves`, `src/server/command_dispatcher.cpp:12106-12305` -> `BtreeVisitLeafPage` (`btree.cpp:1507-1527`); `LookAtLeaf` probe `:12087-12101` | shared look, then exclusive | outside F2 (`SELECT` only); F3 changes its chain |
| keyed-slot visit from a key | `VisitKeyedSlotsFrom`, `src/server/command_dispatcher.cpp:19891-19893` -> `BtreeVisitFrom` (`btree.cpp:1458-1473`) | shared | F3 |
| foreign-key child scan | `src/exec/fk_check.cpp:348` -> `BtreeVisit` (`btree.cpp:1449-1456`) | shared | F3 |
| a descent's move right | `LeafStillCoversKey` and `HopRight`, `btree.cpp:106-140`; `BtreeLookup`'s hops `:1378-1401`; `BtreeFetchLeafAtOrBelow` `:1488-1491` | shared sibling read; hop in the caller's mode | F3: a hop onto an unlinked leaf |
| leftmost-leaf walks | `include/kds/exec/leaf_cursor.hpp:24`, `src/exec/cabin_optimizer_exec.cpp:169`, `src/stats/plan_stats.cpp:1014-1037` (sampling), `BtreeLeafCount` (`btree.cpp:1543-1560`, `src/server/sys_views.cpp:940`) | shared | F3 (counts change); F2 none |
| DDL and check builds | `src/exec/index_ddl.cpp:521-591` (backfill, high water), `src/exec/assertion_build.cpp:232`, `src/exec/assertion_recover.cpp:86`, `src/exec/transition.cpp:336` | shared | F3 |
| the retire driver's seek | `src/exec/tombstone_retire.cpp:197-227` (`BtreeSeekLeaf`, then the leaf shared, then exclusive) | descent | F3: the driver is the unlinker |
| loser undo at mount | `RecoveryUndo::CompensateOnLeaf`, `src/txn/recovery_undo.cpp:205-222` (rightward until `min_key` passes the key) | exclusive, single-threaded | F3 |
| volume census, page reclaim | `src/server/volume_census.cpp:266`, `src/server/page_reclaim.cpp:350-365` | shared / at drop | F3: an unlinked page is unreachable allocated (record §4.4) |

`IsWalkLeafPage` (`btree.cpp:47-59`) lets the walk primitives read a
heap's `kHeapData` chain as one level; F2 must refuse that type, as the
order states.

## 2. Every door a row enters a btree leaf by

| door | where | hold |
|---|---|---|
| an insert at its sort position | `PlaceUnderHold` -> `InsertTupleAt`, `btree.cpp:1139-1195` (`:1188`) | the descent's exclusive leaf |
| an insert over a tombstone (K1) | `btree.cpp:1167-1181`: a delete-marked, still keyed slot handed back, its next version written by the caller | same |
| compaction then insert | `CompactLeafAndInsert`, `btree.cpp:807-880` (`:864` rebuilds the leaf) | same |
| a divide | `SplitLeafAndInsert`, `btree.cpp:916-1053` (`:1017`); the new right half is linked after the leaf | the leaf and its parents exclusive |
| an append split | `btree.cpp:1256-1344`: a new leaf in front of the right sibling | same |
| redo | `src/wal/redo.cpp:353` (`InsertTupleAt` at the logged slot); `:115-146` -> `RedoWriteTuple` (`src/storage/heap/heap_page.cpp:477-517`), which refuses a retired slot `Corruption` (`:505-508`) and reuses a free one on a data page only (`:501-504`); page images (`BTREE_SPLIT`, full and packed) | mount, single-threaded |

A key `UPDATE` (K2) moves its row through `BtreeInsert`
(`src/server/command_dispatcher.cpp:11604`), so it enters by the first
door. `OverwriteTuple`, `DeleteMark` and `ClearDeleteMark`
(`src/storage/heap/heap_page.cpp:262-343`) act on a keyed slot only, and a
failed insert's take-back (`UnInsertTuple`, `RestoreTombstone`,
`src/server/command_dispatcher.cpp:11844-11870`) only on a slot the same
statement just filled;
`RetireSlot` (`:360-375`) refuses a slot already dead and nothing clears
`kSlotFlagDead` on a btree leaf (`ReuseSlot` and `FreeSlot` are a data
page's, `RefuseOffDataPage`, `:379-388`). So **a dead slot of a btree
leaf is never made keyed again**: a leaf goes from no keyed slot to one only
by the doors above, each under the leaf's exclusive hold - which is the
lemma F2's proof (R2) rests on, and which F1 does not need.

## 3. Every descent consumer (a key to a leaf)

| consumer | where |
|---|---|
| a lookup by key (row fetch, index resolve, a keyed `UPDATE`/`DELETE`, `SELECT ... FOR UPDATE`) | `exec::LocateRow`, `src/exec/heap_store.cpp:188-191` -> `BtreeLookup` (`btree.cpp:1370-1415`) |
| the foreign-key forward check | `src/exec/fk_check.cpp:101` -> `LocateRow` |
| dropped-column purge | `src/exec/clean_dropped.cpp:48` -> `LocateRow(kWrite)` |
| index backfill's row resolve | `src/exec/index_ddl.cpp:278` -> `BtreeLookup` |
| an insert | `BtreeInsert`, `btree.cpp:1124-1135`, from `command_dispatcher.cpp:11604` |
| a walk's head seek, the write walk's seek and resume, `VisitKeyedSlotsFrom`, the high-water seek | `BtreeSeekLeaf` from `step_vm.cpp:2680`, `command_dispatcher.cpp:12132-12135`, `:19891`, `index_ddl.cpp:572` |
| the reverse walk | `BtreeFetchLeafAtOrBelow`, `step_vm.cpp:2909` |
| the retire driver | `tombstone_retire.cpp:197` |

Each is F3's `[quiet-wrong]` surface (a stale parent routes to an unlinked
leaf, which moves right while the row lives left). None reads F2's table
by the order's design.

## 4. H1: the spike `[measured]`

`bench/btree_ab_001_s0_dead_leaf_spike.cpp`: one `DevicePageStore` over a
`MemoryPageDevice` (every page resident), one thread, no log. A btree
relation `(id int64, a int64, b int64)`, 165.8 to 166.0 slots a leaf (C02's
`oc_new_order` reads about 168); every row but the highest deleted in one
statement and every leaf passed to `exec::RetireLeafTombstones` (168,000
and 1,053,360 slots retired). The walk is
`SELECT id FROM dl WHERE id >= 1 ORDER BY id LIMIT 1` through
`CommandDispatcher::Dispatch`, less the same over a one-row relation (2.55
to 2.69 us), divided by the leaves; `fetch` and `scan` walk the same chain
directly. Medians of 31 (first block) or 21 passes; three processes a row.
`armed 9` arms the page latch for nine pinners (`SetLatchArmed`), the
threads still one. Raw output: `/tmp/btab-spike.log`, `/tmp/btab-spike2.log`
(scratch, not kept); the figures below are all of it.

| chain | latch | walk ns a leaf | fetch ns (share) | slot loop ns (share) | F1 scan ns (share of walk) |
|---|---|---|---|---|---|
| 1,013 leaves | off | 740.3 / 719.5 / 764.0 | 21.1 (2.8 %) / 25.2 (3.5 %) / 19.4 (2.5 %) | 719.2 / 694.3 / 744.6 (96.5 to 97.5 %) | 58.5 / 64.3 / 57.8 (7.6 to 8.9 %) |
| 1,013 leaves | 9 | 727.4 / 790.9 / 747.9 | 45.4 (6.2 %) / 41.0 (5.2 %) / 40.5 (5.4 %) | 682.1 / 749.9 / 707.4 (93.8 to 94.8 %) | 79.1 / 67.6 / 65.5 (8.6 to 10.9 %) |
| 6,346 leaves | off | 745.7 / 725.1 / 749.3 | 20.8 (2.8 %) / 25.2 (3.5 %) / 20.9 (2.8 %) | 724.8 / 699.9 / 728.4 (96.5 to 97.2 %) | 65.8 / 69.9 / 64.3 (8.6 to 9.6 %) |
| 6,346 leaves | 9 | 788.6 / 791.4 / 744.4 | 40.5 (5.1 %) / 40.6 (5.1 %) / 45.9 (6.2 %) | 748.1 / 750.8 / 698.5 (93.8 to 94.9 %) | 72.4 / 73.1 / 87.0 (9.2 to 11.7 %) |

**Verdict: H1 holds**: the fetch is 2.5 to 6.2 % of a dead leaf's walk,
far under the half the order's refutation names. The slot loop's 4.1 to
4.5 ns a retired slot is the per-slot visitor (`visit_slot` and
`AcceptTupleAt`'s set-up before `TryReadTupleIn` answers `kRetired`,
`step_vm.cpp:2560-2636`, `:3045-3060`), as the record's DLV-3 reading
stated. **Not measured**: a page fault, more than one core, the frame
table under eight cores' traffic, the slice's yields, the C02 cell itself;
so the in-process 0.72 to 0.79 us is not C02's 2.03 to 2.28 us, and how
much of the difference F1 removes is open (section 0 item 3). S1's own
reading of the walk at C02, or the close's A/B (Q4), answers it.

## 5. What S1 needs from S0

- F1 in `visit_leaf` (`step_vm.cpp:2645-2659`), under the leaf's own hold,
  before the slot loop: if no slot of the leaf is keyed, ask the tail prune
  first (section 0 item 5), count the page as fetched, and return the right
  link. Q2 (a) marked under auto gate (order §3).
- Behind a setting that defaults to today's walk (R4). No existing setting
  reaches the walk (record §4.4, "An existing `kds.conf` setting: none
  reaches the walk"), so a new one is not a second name.
- The heap walk (`kHeapData`) is result-identical under the same reading;
  whether F1 covers it is S1's to state.
- Tests: a walk over dead leaves answering as before, with the setting on
  and off; a bounded walk past its range over dead leaves stopping where it
  stopped before (section 0 item 5); a parked walk resumed past a dead leaf.
