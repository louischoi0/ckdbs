# Pending: the whole-engine audit's second run - twelve slices read, fifteen findings verified, the verification left short

Status: **PENDING** - G1-G15 are fixed or applied since 2026-11-14 on the
operator's word (section 8, `instructions/v3.4.0/raft-marks-2026-11-14.md`);
G16-G20 survived a verification resumed on 2026-11-14 and are fixed since
(section 9); G21 and G23-G26 survived its next pass on 2026-11-15 and are
fixed since (section 10), whose review raised two questions for the
operator (G26-R, G21-R); **the last 37 were verified on 2026-11-17 at
`102d4450` - 31 survived, 1 is moot, 5 are refuted (section 11) - and
thirteen of the fifteen surviving logic defects are fixed since (section
12); G31 and G39 wait for a ruling, each deferred by the operator into an
entry of its own (`archiver-stalls-on-a-hole-among-leftover-segments.md`,
`well-known-name-refusal-in-create-namespace.md`); nine of the eleven
dead-code survivors are removed since 2026-11-20 (section 13), and G44, G47
and the five duplication survivors are not taken up**; 15 slices are still
unread. The rest decides nothing, opens no stage, licenses no code.
Raised: 2026-11-13, in conversation with the operator; recorded 2026-11-14.
Read at: `0b98bc4f` (`v3.4.8-11-g0b98bc4f`), on worktree `audit-core12-slices`.
Every `path:line` below is at that commit.
Related: `docs/pending/whole-engine-audit-unverified-findings.md` (the first
run: the dispatcher and the expeditor, F1-F32; its "27 slices are unread" is
now 15, and this entry is the twelve between); `docs/inflight/known-gaps.md`
(every finder was told to leave out what it records, and G65 is refuted as
one of its entries); `docs/inflight/README.md` (its rule - "verified against
the code, at a named commit, or it does not go in" - is why nothing here is
under `docs/inflight/bugs/`).

**Where the 66 findings stand.**

| Findings | Outcome |
|---|---|
| G1 to G15 | **survived** every verifier assigned to them: five logic defects (G1-G5), five dead code (G6-G10), five duplication (G11-G15). **All fifteen taken up on 2026-11-14** (section 8) |
| G16 to G20 | **survived** both verifiers of a resumed pass on 2026-11-14, read at `6a3ce231`, and **fixed** the same day (section 9) |
| G21, G23 to G26 | **survived** both verifiers of the next resumed pass on 2026-11-15, read at `030b5bd9`, and **fixed** the same day (section 10) |
| G27 to G64 | **verified** on 2026-11-17, read at `102d4450` (section 11). **Fixed the same day** (section 12): G27-G30, G33-G38, G40-G42. **Removed on 2026-11-20** (section 13): the dead code of G43, G45, G46, G48, G49, G51, G52, G54 and G55. **Not taken up**: G31 and G39 (a ruling each), the dead code of G44 and G47 (a ruling each), and every duplication survivor (G56, G58, G62-G64). 31 **survived**, some in part or narrowed (G27-G31, G33-G49, G51, G52, G54-G56, G58, G62-G64); G32 is **moot**, closed by G1's fix; G50, G53, G57, G60 and G61 are **refuted**. G22 is G4's defect and G59 is G14's change, both resolved since (section 8) |
| G65, G66 | **refuted**: G65 is already in `known-gaps.md`, G66 is not worth the change |

**What bounds that.** Nothing was built, run or changed: every finder and
every verifier read the tree and grepped it, and every claim below,
survived or not, is `[source-read]`. "Survived" means one or two readers told
to refute it could not; it is not a reproduction, and no cell was written.
The verification is short by 74 of its 99 verifiers, all lost to the
account's usage limit (section 2), so the 49 unjudged findings are one
reader's claim each, as every finding of the first run was when it was
written. The finder's severity and confidence on each entry are the
finder's own.

## 1. What prompted it

`[operator]` On 2026-11-13: *"of the 33 slices the audit could not get to
(expeditor), of the 26, I want to handle 12 in total"*. CLA counted the
first run's unread slices at 27 (23 slice finders and 4 sweeps) and asked
which twelve and how deep. The operator chose the twelve CLA proposed as the
durability and correctness core - `txn-locks`, `txn-mvcc-undo`, `wal-write`,
`wal-recover`, `storage-pool`, `storage-trees`, `storage-pages`,
`exec-rows-index`, `exec-assertion`, `catalog-1`, `catalog-2`,
`superblock-backup` - and "find, then adversarially verify" over "find only"
and over "find, verify and fix". On 2026-11-14, with the verification cut
short: *"for now record the work so far, commit it and push with no
verify"*.

## 2. What ran, and what did not

- **The tree.** A new worktree, `audit-core12-slices`, at `0b98bc4f` - the
  head of `origin/main` then, F1-F25's fixes included. It was made apart
  from `audit-lean-and-correct` because two other sessions were editing that
  one (F15 and F26-F32 in one, F4 in the other); what they changed after
  `0b98bc4f` is not in the tree read here, and touches the dispatcher and the
  expeditor only.
- **The method.** The first run's workflow, cut to these twelve slices:
  one finder per slice, the slice files and its rules as the first run gave
  them (at most six findings, bugs first, each with a failure scenario traced
  through lines, a behaviour-preserving fix for anything not a bug, and
  nothing `known-gaps.md`, `docs/inflight/bugs/` or the first run's entry
  already records). Then, per finding, verifiers told to refute it and to
  answer "refuted" when in doubt: a logic defect by two, one tracing the
  code path and one asking whether the behaviour is intended or known (spec,
  `known-gaps.md`, a test that pins it, the work order behind the lines);
  dead code by one asking whether it is really dead; duplication and
  complexity by one asking whether the change is behaviour-preserving and
  worth it. A finding survives only if every verifier assigned to it
  answered and none refuted it.
- **Finders: 12 of 12 returned**, 66 findings between them. What each says
  it read, did not reach, and checked and found sound is section 3, in its
  own words.
- **Verifiers: 25 of 99 returned.** The first pass, on 2026-11-13, lost 78
  to the five-hour usage limit; a resume on the same day reran those 78 from
  the cached finders and lost 74 to the model's weekly limit. The 25 that
  returned are behind G1-G15, G21, G24, G65 and G66.
- **The slices not read: 15.** `net-session`, `wire-auth-load`,
  `server-runtime`, `parser-1`, `parser-2`, `exec-vm`, `exec-compiler`,
  `exec-expr-query`, `exec-cabin-transition`, `stats-rest`, `sched-base`, and
  the four sweeps (`sweep-dead-upper`, `sweep-dead-lower`, `sweep-vestigial`,
  `sweep-config-hygiene`). The absence of a finding for any of them says
  nothing about it.
- **Overlap seen, not merged.** G14 and G59 name the same duplication
  (`WalStream::ScanTail` against `ScanLog`), from two slices; G52 and G54 both
  name `Catalog::FindIndexesForTable`; G27 and G28 are one truncated-name
  defect met from two doors. Each is kept as its finder wrote it.

## 3. What each finder says it read

In its own words. A finder reports at most six findings; what it saw and
left out is in its note and nowhere else.

- `txn-locks`: All at 0b98bc4f in worktree audit-core12-slices. No new bug found in this slice; four dead/duplication findings. READ IN FULL: src/txn/lock_table.cpp, include/kds/txn/lock_table.hpp, include/kds/txn/holder_progress.hpp, src/txn/manager.cpp, include/kds/txn/manager.hpp. CONSULTED (callers and contracts only): - src/server/command_dispatcher.cpp: write-block wait 380-500, AwaitRelationLock 610-755, IndexBuildRun::Drain 2655-2785, WaitForChildRowWriter 4843-4885, FinishDeferredCommits 1160-1185, RowLocatorForRollback/LocateByTupleKey 7901-7960, CommitLocal/RollbackLocal 10871-11000, BorrowRelationForDdl/TakeLockWait/BorrowChain 11250-11420, DeclaredWriteBorrow, AbortOwnedScope tail. - include/kds/server/read_borrow.hpp, page_latch.hpp header, PageStore::Get/StampPageLsn, btree.cpp BtreeLookup, instance_visibility.cpp BeginCommit/EndCommit, recovery_undo.cpp RollBackOne tail, wal/analysis.cpp outcomes. - docs/spec/txn.md §4 and §6, docs/inflight/known-gaps.md (Locks, pool, online build), docs/pending/whole-engine-audit-unverified-findings.md, and the closed bug file via `git show d83bd502^:docs/inflight/bugs/a-fetch-refused-after-a-page-write-leaves-the-mutation-half-done.md`. NOT REACHED: test bodies (grepped for symbols only), InstanceVisibility/TrxIdSequence/UndoLog internals, WalManager::StageStrictCommit, DescendTo's write-coverage rule. CHECKED AND FOUND SOUND: - Fence counter: raised before publish, lowered after removal, on every exit (covered, cap, in-latch refusal, verify unwind, Release, ReleaseIf). - Publish-then-verify ordering for tuple-under-fence and fence-over-tuple; S/U/X upgrade cases under a foreign fence. - Wake registration under the observing latch, slot reuse on a same-key re-ask, the grant's waiter erase, DropWake by slot, TakeLockWait's same-slot guard; no leaked registration found in the callers read. - IntentionWriters re-arm; entries are never erased while a waiter is registered. - NoteWaitFor's walk bound and edge replacement; ClearWaitFor's unlatched count gate. - HolderProgress's seqlock read across slot reuse (count not reset, but keyed by never-reused ids). - Commit / CommitDeferred / FinishCommitBody / Abort ordering (marker, window entry, retire, schema word, borrows); Snapshot()'s exclusion of a staged deferred commit. - MintReadView's lower-then-read; reader bitmap register/unregister. - Compensate's identity check and re-entrant exclusive hold across StampPageLsn. SEEN, NOT REPORTED (already recorded): Abort appends TXN_ABORT and retires the id after a failed compensation, so recovery classes it kAborted and skips undo. This is the closed bug file's first group, and known-gaps cites it under the pool entries. Also not reported: the unqueued X-taker, the Holds linear scan and the Release O(n^2) (known-gaps).
- `txn-mvcc-undo`: All at 0b98bc4f in worktree audit-core12-slices; nothing built or run, every finding is from reading. Read in full: src/txn/{instance_visibility,visibility,undo_page,undo_log,recovery_undo,trx_id,varheap_release}.cpp and include/kds/txn/{instance_visibility,visibility,read_view,undo_page,undo_log,recovery_undo,trx_id,varheap_release}.hpp. Consulted for contracts only: src/txn/manager.cpp (mint, Begin, FinishCommitBody, Compensate, Abort, PublishCoreBounds, AppendUndo, ResolvedForEveryReader), manager.hpp horizon-source install, src/wal/recovery.cpp undo phase, src/wal/redo.cpp ApplyUndoWrite, btree.cpp SearchLeaf and root growth, heap_page.cpp ClearDeleteMark/RetireSlot, device_page_store.cpp FaultIn/FreePage/WriteBack/PersistPage, expeditor.cpp PersistTrxIdCeiling, lock_table.cpp cap, command_dispatcher.cpp undo-append sites and DeclaredWriteBorrow, exec/index_ddl.cpp backfill walk, step_vm.cpp memo use, docs/spec/txn.md sections 1, 3.6, 3.7, known-gaps.md and the pending audit file (grepped per finding). Not reached: the tests themselves beyond names and one cell; redo's PAGE_INIT arm for undo pages; lock_table and manager as a whole (outside the slice). Checked and found sound: - In-flight table publish/retire against the descending scan. - BeginCommit/EndCommit markers with several open bounds, SnapshotCeiling's read order, Reclaim's bound against an unpublished mint and pending markers. - LookupCommit/Visible double floor read; FloorCandidate's pair ordering. - TrxIdSequence carve, carve-ahead and burn monotonicity, and durable-before-issued through the page-0 frame and writeback claims. - The undo purge bound (max writer below the floor), the reclaimed arm's log-before-wipe order under the exclusive page hold. - UndoPageWriteAt idempotence; RecoveryUndo's leaf re-find, identity check and re-run idempotence; ReleaseVarHeapSlot's outcomes; VisibilityMemo's soundness for a registered view. Finding 2 touches a bound txn.md section 3.7 states; I report it because the spec gives it as a damage guard and the code's stated premise for it is false.
- `wal-write`: Worktree audit-core12-slices at 0b98bc4f; nothing built or run, every claim is from reading plus grep over src include tests sim fuzz tools. Read in full: src/wal/stream.cpp, manager.cpp, writer.cpp, record.cpp, payload.cpp, log_device.cpp; include/kds/wal/stream.hpp, manager.hpp, writer.hpp, record.hpp, payload.hpp, log_device.hpp, durability.hpp, log_anchor_update.hpp, log_page_init.hpp. Consulted only (to verify findings): src/wal/log_scanner.cpp and log_scanner.hpp (ScanLog body and contract), file_log_device.cpp Open and the sync sites, memory_log_device.cpp Crash, checkpointer.cpp Start/Step/Complete, src/server/mount_recovery.cpp, expeditor.cpp 936-1000, device_page_store.cpp AwaitWalGate/FlushPages, txn/manager.cpp CommitDeferred, the dispatcher's durable park and SHOW META lines, sim/faults.hpp, docs/spec/wal.md sections 4, 6, 10-13, docs/inflight/known-gaps.md (WAL section), docs/pending/whole-engine-audit-unverified-findings.md (dispatcher and expeditor only, nothing in this slice). Not reached: file_log_device.cpp and memory_log_device.cpp beyond those excerpts, analysis/redo/recovery/high_water, the tests' bodies (grepped for coverage only). Checked and found sound: the unlatched Flush claim/fail-stop ordering against FlushLocked, rolls and DetachBelow; ring never spanning a segment; seal by PAD versus short zero tail against the scanner's rule; Sync/roll/writer watermark publication (snapshot rule, max publish, strict IsDurable); writer wait/wake predicates, failure stickiness and the kick fence; WalWriter and WalManager member construction/destruction order; usable_payload_bytes arithmetic; every payload decoder's bounds checks; segment header codec. Seen and not reported: the ring-full fail-stop after 4 drains (spec'd in wal.md 6-5, known gap); a parked committer made durable by a roll or inline sync gets no kick (bounded by the 10 ms idle block); the CHECKPOINT_BEGIN ring ceiling (checkpointer's, counted by BI-S1); PAGE_INIT's 12-byte legacy form (spec'd); WalStream::Seal(), WalManager::Flush() and WalWriter::last_failure() have no production caller outside their own class but tests lean on them; DecodeHeapDeleteUnmark open-codes CheckTxnId under a comment that misdescribes it.
- `wal-recover`: All paths are in worktree `audit-core12-slices` at `0b98bc4f` (v3.4.8-11-g0b98bc4f). Read-only; nothing built or run, so every finding is from reading. READ IN FULL: src/wal/checkpointer.cpp, file_log_device.cpp, memory_log_device.cpp, redo.cpp, analysis.cpp, log_scanner.cpp, recovery.cpp, high_water.cpp, log_device.cpp; include/kds/wal/checkpointer.hpp, file_log_device.hpp, memory_log_device.hpp, redo.hpp, analysis.hpp, log_scanner.hpp, recovery.hpp, high_water.hpp, log_device.hpp. CONSULTED (parts only, to trace callers and callees): src/wal/stream.cpp (Open, StartSegment, ScanTail, Seal, AppendLocked, Flush), src/wal/manager.cpp (AppendThrough's drain loop) and manager.hpp, src/wal/record.cpp (DecodeRecord, RecordReader), payload.hpp sizes, src/txn/manager.cpp (Snapshot, Commit, Abort), src/txn/recovery_undo.cpp (RollBack), src/server/mount_recovery.cpp, superblock_checkpoint_anchor.cpp, restore.cpp (CutLogAt, target cut), storage/page_store_checkpoint_target.hpp, device_page_store.cpp (ClaimNamedIdLocked, CreateOverTorn), memory_page_device.cpp (CrashPersisting), exec/assertion_check.cpp (VisitSnapshots, CommitTxn, AbortTxn), sim/loop.cpp, sim/instance.cpp, sim/faults.hpp, docs/spec/wal.md §4, §8-12, page.md §10, assertion.md §7 (snapshot run), docs/inflight/known-gaps.md, docs/pending/whole-engine-audit-unverified-findings.md, commits cfb284f8 and 7ba8407d. NOT REACHED: src/wal/writer.cpp, payload.cpp codecs, DevicePageStore's WriteBackPages defer path, BufferPoolCheckpointTarget, assertion_recover.cpp's own scan, the test files beyond grep and the cells cited. CHECKED AND FOUND SOUND: the checkpoint's order (BEGIN, steps, END durable, publish) on both the synchronous and the task path, including a resumed run and Abandon; the window between the dirty-table snapshot and BEGIN (closed by the publish writing every page dirty then); LogBegin's cut arithmetic and the highest-page-id keep; CheckpointGate's rotation; the deferred-commit exclusion in the active table; analysis's outcome rules (no downgrade, ASSERT_PENDING, undo head); the anchor's durable-point check against every scan-end shape (PAD seal, seal by exhaustion, sealed last segment, empty next segment); redo's floor and its early return; RaiseHighWater's bounds; FileLogDevice's creation (temp name, header sync, no-replace rename, directory sync, sticky failure), Open's leftover and gap rules, detach and reclaim, descriptor lifetime under Sync; signals are taken by signalfd, so the un-retried EINTR calls are not reachable. Dropped as spec-stated or known: PAGE_INIT not healing a torn page (page.md §10), torn pages refused (known-gaps), every sync covering every segment (known-gaps), the park-before-generation read (known-gaps).
- `storage-pool`: On worktree `audit-core12-slices` at `0b98bc4f` (v3.4.8-11-g0b98bc4f); nothing built or run, every finding is from reading plus grep over src include tests sim fuzz tools. READ IN FULL: src/storage/device_page_store.cpp (all 3049 lines), include/kds/storage/device_page_store.hpp (1750), page_store.hpp (873), page_latch.hpp, data_syncer.{hpp,cpp}, page_write_fence.{hpp,cpp}, in_memory_page_store.{hpp,cpp}, page_store_checkpoint_target.hpp. CONSULTED for contracts only: docs/spec/page.md sections 5-6, docs/spec/eviction.md sections 1-3.3, known-gaps.md and the pending audit file (grepped per finding), src/storage/page_device.cpp + file/memory device WritePageRun, wal/checkpointer.cpp's use of WritePages/WriteHeaderlessMaps/WriteFreeMaps, varheap.cpp's tail-hint use, waystone_dir.cpp child layout, expeditor's writeback tick, base/current_core.hpp, tests/map_write_order_test.cpp and eviction_test.cpp cells. NOT TRACED to the bottom: redo's PAGE_INIT handling of a reused id's dead image, FilePageDevice's fence call sites beyond WriteAt, page_mgr's BufferPool, callers' compliance with the "no flush under a page latch" and "no park under a pin" rules. CHECKED AND FOUND SOUND (not reported): the loading-set fault protocol and LoadingGuard; fetch-and-pin under one hold; the writeback claim / dirty-generation / stamped_since_copy clean; FreePage's one-hold erase-and-clear and its deferrals; free-list pop/skip and ReleaseClaim; headerless claim masking and the staged map halves including stage_lost_; slot/capacity arithmetic (TakeSlotLocked cannot run off chunks_); no-refuse window accounting; DataSyncer ticket ordering and lost-wakeup freedom; PageWriteFence's Dekker pair; page latch word transitions; var-heap tail hint against root reuse. BELOW THE BAR, not reported: after a cut between a flush's sync and its free-map write, the headerless-map page's own free bit is never set again (LoadRegionIfPresent installs the map, EnsureHeaderlessMap then skips the claim), leaving allocated_pages() one low per affected region; Flush() re-implements DirtyPageIds(); FlushMaps/WriteFreeMaps return counts no caller reads; several accessors are test-only seams (EvictColdFrames, IsPinnedClass, pages_freed/pages_reused, PageLatch::HasSharedHolders/IsHeldExclusiveBy).
- `storage-trees`: Worktree audit-core12-slices at 0b98bc4f (v3.4.8-11-g0b98bc4f). Nothing was built or run; every finding is from reading plus grep over src include tests sim fuzz tools. READ IN FULL: include/kds/storage/btree/btree.hpp, btree_page.hpp; src/storage/btree/btree.cpp (all 1379 lines), btree_page.cpp; include/kds/storage/index/index_page.hpp, index_tree.hpp; src/storage/index/index_page.cpp, index_tree.cpp; include/kds/storage/insert_placement.hpp; include/kds/storage/visit.hpp. CONSULTED ONLY (as far as a claim needed): heap_page.hpp/.cpp (InsertTupleAt, DeleteMark, slot and tuple headers, CreateEmptyAs, kMaxTuplePayloadSize), page_header FormatPage, page_store.hpp (PageRef, PageClaims, UnlatchedPin, PinAllowance), step_vm.cpp 2005-2080, exec/leaf_cursor.hpp, command_dispatcher.cpp 5555-5580 and 7425-7450, index_maintain.cpp 150-360, sys_views.cpp 555-705, index_ddl.cpp 520-570, row_layout.cpp 135-160, exec/budget.hpp, varheap.cpp's two bound sites, heap-and-tuple.md 3.1 and 4.1, sys-views.md 6.2, known-gaps.md and the pending audit file (grepped per finding). NOT REACHED: redo of BTREE_SPLIT / BTREE_INSERT / INDEX_INSERT and recovery undo's re-find (callers of SearchLeaf), the DevicePageStore implementations of ClaimNew / PinUnlatched / PinAllowance, and test bodies beyond grep. CHECKED AND FOUND SOUND: SearchLeaf's binary search over retired slots; DescendTo's coverage check and restart bound in both trees; FetchParent / SecureParents (bottom-up holds, re-descent only above what is held, no latch cycle with LeafStillCoversKey); PagesToCreate against the pages each split path actually creates; kMaxStructuralChanges and kMaxIndexChanges (both 33) against the worst-case Record count; right-split versus divide in PromoteSeparator and the root's grown-over mark surviving every rebuild; DivideInternalNode's median push-up; the leaf cut choice and FitOneLeaf's capacity formula; CompactLeafAndInsert keeping delete marks, min_key, link and epoch; index leaf and internal SplitInto at the two-entry minimum; duplicate-entry detection; seek-without-coverage being directional in both trees; member destruction order of holds, allowance and anchor. SEEN AND NOT REPORTED: the fewer-than-two-tuples OutOfSpace is stated in heap-and-tuple.md:191; sys.tables walking every leaf is stated in sys-views.md:175; btree InternalView has no nr_entries bound check, unlike the index views (reachable only through damage that passes the checksum); IndexInsert's header says OutOfSpace for a bad layout where the code returns InvalidArgument (comment only); PlaceUnderHold is a forward-declared helper with one caller. Outside the slice and not traced: src/storage/varheap.cpp:19 keeps its own 2^20 chain bound, which the append's walk from the root (no tail hint, e.g. after a restart) and ChainLength spend - the same class as finding 1.
- `storage-pages`: All claims are of worktree `audit-core12-slices` at `0b98bc4f` (v3.4.8-11-g0b98bc4f); read-only, nothing built or run. READ IN FULL: src/storage/heap/{heap_page,heap_chain}.cpp, include/kds/storage/heap/{heap_page,heap_chain}.hpp, varheap.{cpp,hpp}, tagged_cell.{cpp,hpp}, keystone.{cpp,hpp}, free_map.{cpp,hpp}, page_mgr/page_mgr.{cpp,hpp}, page_mgr/checkpoint_target.hpp, page_header.{cpp,hpp}, anchor_page.{cpp,hpp}, page_device.{cpp,hpp}, file_page_device.{cpp,hpp}, memory_page_device.{cpp,hpp}, crc32c.{cpp,hpp}, log_page_image.hpp, page_bytes.hpp. CONSULTED ONLY (callers/callees, to trace the findings): page_store.hpp (PageRef, tail-hint table), visit.hpp, src/wal/redo.cpp appliers and the page_lsn gate, src/exec/wal_row_log.cpp, src/exec/declaration_relation.cpp, row_codec spill path, assertion_catalog.cpp / transition.cpp / cabin_ddl.cpp id allocation and insert, catalog.cpp InsertRow and AllocateRowId, varheap_sweep.{hpp,cpp} head, heap-and-tuple.md section 3.1, page.md growth lines, known-gaps.md and the pending audit file by grep (no overlap found with the findings below). NOT REACHED: device_page_store (outside the slice) beyond grep; test bodies beyond names and call sites; sim/ and fuzz/ beyond grep. CHECKED AND FOUND SOUND: heap page slot arithmetic (InsertTupleAt/UnInsertTuple/TryReadTupleIn bounds, BF-R10 check); heap chain tail-held-as-tail walk and link-last growth; var-heap append/read/release bounds, the shared-then-exclusive tail re-check, and the hint's type+owner backstop (it also covers per-core hint tables after a reclaim reuses a root id); tagged-cell codec; Keystone encode/decode; free-map bit math and region placement; anchor entry-count checked redundancy and slot removal; CRC32C chaining and the page checksum's skipped field; FilePageDevice grow serialisation and capacity publish order; MemoryPageDevice tear/power-cut model; LogBtreeSplit's copied-page stamp tolerance. CONSIDERED, NOT REPORTED: (a) FilePageDevice::Open refuses a size that is not a whole number of pages - a failed or interrupted posix_fallocate on ext4 may leave one, but page.md states the refusal as intended and the kernel behaviour is not traceable in-tree; (b) the same 2^20-page walk bound as finding 1 gates btree leaf walks in other slices (btree.cpp:1298, step_vm.cpp:2027, command_dispatcher.cpp:7441) - a relation over 8 GiB cannot be scanned; worth the owning slice's attention; (c) comment/code mismatches on refusal codes (EncodeInlineCell documents Unsupported and returns OutOfSpace; ChainAppend documents Unsupported and returns NotImplemented) - comment prose; (d) PlaceOnTail's duplicate scan `continue`s past a Corruption from ReadTuple. Findings 2 and 3 have their defect site partly in src/exec/declaration_relation.cpp (the only production caller of heap::ChainInsert); they are reported here because they are violations of this slice's contracts (the var-heap's dense-slot redo rule and the heap chain's ascending-id premise).
- `exec-rows-index`: All paths are in worktree `audit-core12-slices` at `0b98bc4f`; nothing was built or run. READ IN FULL (every line of both files): row_codec, aggregate, index_ddl, index_maintain, index_key, fk_check, wal_row_log, tuple_verify, purge_key, clean_dropped, varheap_sweep, catalog_spills (src/exec/*.cpp and include/kds/exec/*.hpp). CONSULTED ONLY (callers and callees, for contracts): - command_dispatcher.cpp: the index DDL driver (~3015-3165), the insert unique-check order (~6985-7100), UniqueKeysOf / CheckUniqueKeys / CheckUniqueKeyLatest, InsertSelectRows, the PURGE DROPPED COLUMNS driver (~12575-12700), SpillLogFor, CheckForeignKeyOnWrite. - txn/manager.cpp Compensate, txn/varheap_release.{hpp,cpp}, storage/varheap.cpp Fetch/PageRead, heap_page.cpp OverwriteTuple/DeleteMark, tagged_cell.cpp DecodeCell, catalog.cpp FindIndexByName/ListIndexes, schema.hpp null-bit helpers, declaration_relation.cpp, step_vm.cpp CoveredRowSurvives and the probe key encode, step_compiler.cpp probe encode, sys_views.cpp:560-570. - Docs: index.md §10.3, aggregate.md AG-M, workorder-ci-online-index-build.md (CI-R7, §3.5 A1/A2, S4 review), known-gaps.md (index backfill and online build sections), the pending audit file's headings. NOT REACHED: LeafCursor, IndexInsert / IndexSeekLeaf / IndexVisitFrom internals, BtreeHoldTombstone / BtreeLookup internals, txn::CheckVisibility / ResolveThroughUndo / UndoLog::Walk internals, CabinStore. Tests were located by grep, not read. CHECKED AND FOUND SOUND: - EncodeOneValue trusting a kDecimal's precision: every non-stored source is range-checked by its caller (INSERT..SELECT ValueInRange, KWP load sends text, SET evaluator). - The scan kernel compares in the decoder's domain for every arm. - AVG half-even rounding and overflow bounds; DISTINCT / group-key encoding. - Purge and clean: retire/overwrite-then-release order, delete-mark kept (slot flag untouched by OverwriteTuple), a zeroed cell decodes as kNull so RowSpills never double-releases. - Mount sweep's referenced-set soundness. - CheckUniqueKey from a stale root (walk lands left and covers), self/own-pending handling. - HighWaterKey's min_key bound and the backfill's leaf-id resume under IS. - FK reverse check's moved-row and Cabin-exhausted paths. SEEN AND DELIBERATELY NOT REPORTED: - Aggregator::Merge is test-only, but aggregate.md states AG-M as an invariant. - Aggregator's private 3-argument constructor is unused (3 lines). - VerifyOutcome's five miss values are never distinguished by any caller. - SweepChain re-releases and re-logs already-tombstoned slots at every mount (the header acknowledges the count semantics). - purge_key.cpp:40-60 and clean_dropped.cpp:101-121 repeat one release loop. - AppendVersion decodes and resolves every column where only key columns are read (folded into finding 1's fix).
- `exec-assertion`: Worktree audit-core12-slices at 0b98bc4f, read-only; nothing built or run, every finding is from reading plus grep over src include tests sim fuzz tools. Read in full: src/exec/assertion_check.cpp, assertion_catalog.cpp, assertion_recover.cpp, assertion_build.cpp, assertion_replay.cpp, assertion_violation.cpp and all six headers in include/kds/exec. Also read in full as callees/callers: src/exec/bound_cabin.cpp, src/wal/checkpointer.cpp 55-200 (CutRun, LogAssertionSnapshot, pending list), src/server/mount_recovery.cpp 180-381 (ResumeAssertionsAfterRecovery, CheckpointAfterRecovery), CoerceLiteralToColumn and the decode arms in src/exec/row_codec.cpp. Consulted only: the dispatcher's five enforcer call sites (insert admit/reserve, update, delete, commit/abort), expeditor.cpp 1225-1300 and core_runtime.cpp 318-345 (mount order), cabin_bound_page.cpp Append/Write/MarkOrphaned, page_store.hpp Get/GetForRead, visit.hpp, superblock.hpp version notes, docs/spec/assertion.md sections 5, 6.2, 7, known-gaps.md assertion entries, the CK work order's CK-Q3/Q4, test names in tests/assertion_*_test.cpp. Not reached: declaration_relation.hpp helpers behind ScanDeclarations/InsertDeclaration, LeafCursor, the WAL analysis that produces undecided_txns, BoundCabinPage beyond the three operations above, bound_cabin.hpp comments. Checked and found sound: group-key identity across INSERT literal, decoded UPDATE/DELETE rows and the build's backfill (date, timestamp, decimal, char, uint64 above INT64_MAX); DELETE and UPDATE hand whole decoded rows with spills resolved; hold lifecycle on every exit of AdmitInsert/ReserveInsert/AdmitAndReserveUpdate; the stated latch order (chain, cabin page, directory, WAL) at every site; AdmitGroupLocked's chunk bound against CutRun's greedy cut; AdoptLogged before the catalog row; CL's owed bookkeeping (ASSERT_PENDING accepted only right after the base, erased by ASSERT_ROLLBACK, pending set dropped only after the commit record); the unlogged mount compensation's idempotence, since the completion checkpoint runs after the resume and flushes every dirty page; ADD COLUMN never shifts a cached column position. Seen and not reported (lower value or outside the six): the LiveAssertion shell is filled field by field twice (assertion_catalog.cpp 350-362 and 446-458) and the AggFunc to BoundAggregate mapping appears four times (assertion_catalog.cpp 300, 354, 450; assertion_build.cpp 176); IsAssertionRecord is defined twice with one list (src/wal/redo.cpp:30, src/exec/assertion_replay.cpp:210); the ROLLBACK-shaped payload is encoded twice (assertion_check.cpp 944-957, wal/checkpointer.cpp 154-165); ReserverOnLocked does not read aborting_, so an admission racing another core's abort mid-unwind gets a final refusal instead of a wait; ReserveDelete does not ask unenforceable_ per row as the other three entry points do (harmless: the evicted cabin is rebuilt by DROP and CREATE); Refuse renders an INSERT's group value as written while UPDATE renders the stored form.
- `catalog-1`: Worktree audit-core12-slices at 0b98bc4f; nothing built or run, every claim is from reading plus grep over src include tests sim fuzz tools. Read in full: src/catalog/catalog.cpp lines 1-2244 (ScanAll, ForFirstRow, the LogCat*/…Logged helpers, OverwriteForDdl, ReportPlacedRow, InsertRow, InitWellKnownObjects, Bootstrap, BootstrapDeclarations, HighestIssuedUserOid, PendingReclaims, OwedIndexTrees, RemoveIndexSlot, ClearPendingRoots, GenerateUserOid, BumpVersion/BumpWord/Revalidate, RetireDeleteMarks and both sweeps, the Insert*Row doors, anchor-root helpers, CreateTable, GetSysTableRow, FindTableOidByName, CheckObjects/CheckNameFree/CheckNamespaceLive/CheckNamespaceEmpty, RenameTable, RenameColumn, ChooseAddPosition/AddColumnPosition/AddColumn, DropColumn, RewriteColumnRow, MarkColumnsSlotClean, FindNamespaceOidByName, NamespaceSpelling, ResolveRelation) and include/kds/catalog/catalog.hpp (all 1589 lines). Consulted only as far as the findings needed: catalog.cpp 2245-2600 (CreateNamespace, DropNamespace, DropTable, ScanSchemaFromColumns), CheckIndexDef, CreateIndex, DropIndex; heap_chain.cpp ChainVisit/ChainVisitOnePage, visit.hpp ResolveVisit, wal/redo.cpp ApplyDeleteMark, log_page_init.hpp, well_known.hpp (kCatalogRoots, oid constants), rows.hpp SysColumnRow, oid.cpp SetName, bootstrap.cpp, core_runtime.cpp:228, expeditor.cpp catalog wiring, page_reclaim.cpp CollectAtMount, the dispatcher's CREATE TABLE / ColumnRowOf / ExistingRelationReply / NoteCatalogRowChanges and the ADD/DROP COLUMN, DROP TABLE, DROP NAMESPACE, PURGE DROPPED COLUMNS call sites, parser ParseQualifiedName and the lexer's identifier scan, docs/spec/catalog.md CT6-CT7, page.md §2a, drop-table.md DT2, ddl-transactional.md §3, known-gaps.md (grepped per finding) and the pending audit file. Not read: catalog.cpp past 2600 except the functions named above, catalog_cache.hpp, sys_object_registry.cpp, the PageStore latch implementation (same-core re-entrancy of an exclusive hold followed by a shared fetch was taken from the code's own comments), heap_page.cpp, TransactionManager::MintCheckView/ResolvedForEveryReader (taken at their declared contracts). Checked and found sound, so not reported: the oid seed's CAS/fetch_add race (GenerateUserOid); reissue of a burned or dropped-table column oid after a restart (page.md §2a states it and the reclaim's root walk is why it is safe; advisory state is discarded at every mount); ResettleMarks' delta arithmetic against concurrent marks and rollbacks (can overshoot, self-corrects, cannot strand); BumpWord's adopt-only-if-current rule and Revalidate; InsertRow's growth ordering (row before link, tail held across CreateNew and the link) and ReportPlacedRow's two failure arms; page-latch order between sys.objects' root and sys.columns' root (no holder of page 6 takes a sys.columns page; AddColumn's first-use oid seed reads page 6 shared under page 5 with no reverse path); CreateTable/CreateNamespace/DropNamespace membership check under page 6; RenameTable and RenameColumn interleaved with transactional overwrites of the same row (rollback restores the prior image, the rename is documented as not undone); AddColumn's reuse path (oid kept, generation + 1, layout built before the write); the dispatcher registering partial `written`/`changed` lists before reading the Status; OwedIndexTrees being mount-only as its header requires; RetireDeleteMarks over the three declaration relations (their rows are retired, never delete-marked, so the sweep meets none). Smaller items seen and not given a slot: CreateTable returns without `note(ref)` when an Insert*Row fails after its row was reported (only reachable through a link failure that fail-stops the log); DropTable's sweep leaves CatalogRowChange::rel_oid 0 where DropIndex sets it (other slice, read only by a RowLocator that catalog rows never reach); ScanAll's two defaulted parameters are never defaulted by any caller; CheckNamedRowIdSpellable is declared in the header with no caller outside catalog.cpp; header comments at 46-49, 568 and 1403 describe retired behaviour (comment prose).
- `catalog-2`: Worktree audit-core12-slices at 0b98bc4f; nothing built or run, every claim is from reading and grep. Read in full: src/catalog/catalog.cpp 2147-4329; catalog_cache.cpp/.hpp; rows.cpp/.hpp; schema.cpp/.hpp; row_layout.cpp; keystone_budget.cpp/.hpp; foreign_key.cpp/.hpp; oid.cpp/.hpp; sys_object_registry.cpp/.hpp; instance_words.hpp; well_known.hpp; src/bootstrap/bootstrap.cpp and include/kds/bootstrap/bootstrap.hpp. Consulted only: catalog.cpp 40-680, 1200-1225, 1330-1400, 1520-1760 (ScanAll, ForFirstRow, the logging helpers, InsertRow, InitWellKnownObjects, CheckNameFree family, CheckRenameName, CreateTable's head); catalog.hpp 97-230, 560-940, 1040-1340; command_dispatcher.cpp around 3745-3770, 4768-4830, 4915-5135, 5270-5340, 7590-7660, 7891-7930, 12918-12945; exec/index_ddl.cpp 780-925; txn/recovery_undo.cpp 58-200; server/restore.cpp DiscardAdvisoryState; sim/instance.cpp 100-130; parser ParseTypeArgument; row_codec.cpp cell spans; ddl-transactional.md §5, catalog.md CT7 nesting, known-gaps Foreign keys, the pending audit file. Not reached: catalog.hpp 1-96, 230-560, 940-1040, 1340-1589; catalog.cpp 680-1200, 1760-2146 (the other catalog slice). In-process Abort and the lock table were taken at their documented contracts. Checked and found sound: CatalogCache Pin/Unpin/Invalidate generations; ScanAll's delete-mark rule as CheckIndexNameFree, FindIndexByName and DropIndex use it; SetPatternWaystone's count moves and RenewPatternDirectories' two passes; DiscardAccessStats' cut logic; page 7 nested under page 9 (stated in catalog.md); AdmitExplicitRowId at the maximum key (stated in heap-and-tuple.md); the row codecs against their offset constants; BudgetOf's clamps; bootstrap's fresh/existing branch. Caveats on the findings: finding 1 contradicts a sentence in ddl-transactional.md (the row "stays"), so the fix is a contract change; the first audit's dispatcher-2 dropped the same row as "stated" without tracing the parent's refusals. Finding 2's CREATE TABLE half sits in the other catalog slice's lines. Smaller items not reported: DropTable's sweep (2443-2482) and DropIndex (4176-4200) repeat one retire-or-delete-mark sequence that could sit beside OverwriteForDdl; InitTableAccess 2680-2693 re-spells CheckAnchorOf (337-347) with the same message; MutatePatternRow is a std::function helper with one caller; CreateIndex leaves where->oid unset when InsertRow fails after logging, unlike InsertCabinRow; DropTable's non-transactional retire arm is reached only by tests (stated, BF-Q12 (a)); CatalogCache::Stats is read only by tests.
- `superblock-backup`: All paths at 0b98bc4f in worktree audit-core12-slices; nothing built or run. READ IN FULL: src/server/superblock.cpp, superblock_checkpoint_anchor.cpp, backup.cpp, backup_manifest.cpp, restore.cpp, wal_archive.cpp and include/kds/server/superblock.hpp, superblock_checkpoint_anchor.hpp, backup.hpp, backup_manifest.hpp, restore.hpp, wal_archive.hpp. CONSULTED (callers/callees only): - src/server/expeditor.cpp 900-1075, 1225-1330, 1400-1408 and the member order in expeditor.hpp - src/server/main.cpp 300-470 (restore/verify flags) - command_dispatcher.cpp HandleBackup and ArchiveRefusal - src/wal/file_log_device.cpp OpenImpl/DetachBelow/lowest_segment/ReclaimDetached, log_device.hpp contract - src/wal/log_scanner.cpp (whole), RecordReader::Next - WalStream::DetachBelow/AppendAndSeal, WalManager::RecycleBelow - checkpointer.cpp run task's Encode/Commit - DevicePageStore::MapImages, free_map.hpp helper signatures - docs/spec/backup.md (whole), instructions/v3.0.0/br-s0-census.md, known-gaps.md BR section, the pending audit file's F-list - test names in tests/backup_archive_test.cpp, backup_restore_test.cpp, file_log_device_test.cpp:398 NOT READ: storage::PageWriteFence / ReadPageRunFenced, FilePageDevice, wal analysis/redo (the stop refusal, CreateAt), Catalog::RenewPatternDirectories / DiscardAccessStats, tools/kds_backup.py, sim/instance.cpp's restore path, test bodies. CHECKED AND FOUND SOUND: - BackupControl's state machine: Start/Copy/Stop/Abort/Expire races, worker joins, the mu_ -> stream latch order, the STOP retry's stop_lsn_/stop_capacity_ handling, D read and pin in one hold, ReclaimBound's monotonic argument. - Tail copy before BACKUP_END, maps after it. - The manifest's render/parse/closing CRC, CopyFileDurably's tmp+fsync+rename. - WalkDataFile's verify/forget logic against the maps (headerless pages are never freed, device_page_store.cpp:1665). - LayOutRestore's PITR copy/scan/cut arithmetic, including a target in a sealed gap and a target equal to the stop. - SuperBlock Encode/Decode offsets. - The anchor fold: warm-up, encoded floor, D only after a synced image, the Encode/Commit halves, restore discharge. NOT REPORTED: - MountAnchorOf / wal_anchors() is already in known-gaps.md:227. - With `--restore-target latest`, an all-zero record header mid-segment in an archived segment ends the scan cleanly (stopped_early false), so restore.cpp:489's damage check misses it. It needs storage damage aligned on a record boundary; finding 3's fix (require the scan to reach last_segment) closes it too. - backup.md B9a says the layout checks pages before it marks anything; PrepareRestoredVolume marks first, as restore.hpp says. Harmless, since the temporary file is removed on failure. - WalArchiver::Kick / next_segment and BackupControl::active are referenced only by tests; trivial.

## 4. The findings that survived (15)

Each was read a second time by a verifier told to refute it and to answer
"refuted" when in doubt: a logic defect by two (one tracing the code path,
one asking whether the behaviour is intended or known), anything else by one.
A finding is here only if every verifier answered and none refuted it.
Grouped by kind, then by the finder's own severity. The `G` numbers are this
document's.

### 4.1 Logic defects (5)

#### G1. WalStream::Open publishes the scanned tail as durable without syncing it, so a mount writes data pages ahead of an unsynced log

`src/wal/stream.cpp:84` - finder's severity **high**, finder's confidence **medium**, slice `wal-write`

Symbols: `WalStream::Open`, `WalStream::ScanTail`, `WalDurability::IsDurable`, `DevicePageStore::AwaitWalGate`, `CheckpointAfterRecovery`

**Claim.** Open sets durable_lsn_ = append_lsn() after ScanTail, on the comment "whatever is already on the device is durable by definition". After a process crash (SIGKILL, abort, OOM) the tail it scanned sits in the OS page cache, pwritten but never fdatasync'ed. FileLogDevice::Open syncs nothing. The store's WAL gate then reads IsDurable(page_lsn) as true for every replayed page, and the mount's completion checkpoint writes and syncs those pages before the first log sync.

**Evidence as the finder read it.** stream.cpp:77-84 (ScanTail, then durable_lsn_.store(append_lsn())); file_log_device.cpp:217-321 opens segments with no fsync; expeditor.cpp:950 and 991 (WalManager::Open, then SetWalGate, both before recovery); device_page_store.cpp:1861 `if (highest == kNoLsn || gate->IsDurable(highest)) return OK`; mount_recovery.cpp:345-354 FlushPages(every replayed dirty page) before the run; checkpointer.cpp:353 the first log sync is EnsureDurable(end_lsn) in Complete(). MemoryLogDevice::Crash drops all unsynced bytes, so the sim cannot produce this state.

**Failure scenario.** Run 1 flushes records R1..Rn (pwrite, no sync yet) and is SIGKILLed; the OS survives. Mount 2 scans R1..Rn from the page cache and redoes them; with no loser to compensate, FlushPages passes the gate with no sync and writes and syncs the pages to the data file. Power is lost before Complete()'s log sync. Mount 3's log ends before R1 while the data file holds R1..Rn's page changes with page_lsn past the log end: partial transactions that nothing can redo or undo, and new records reissue LSNs at or below those page_lsns, so a later redo skips them at the page_lsn gate.

**Fix as the finder proposed it.** In WalStream::Open's non-empty branch, sync the device after ScanTail and before the store: `if (Status s = device->Sync(); !s.ok()) return s;`. One fdatasync per mount. Update the comment at stream.cpp:82-83. Add a MemoryLogDevice cell: write unsynced bytes, reopen without Crash(), assert the device saw a Sync before durable_lsn() covers them. Existing coverage: tests/wal_stream_test.cpp (ReopenResumesAtTheDurableEnd), tests/page_mgr_wal_gate_test.cpp, tests/wal_recovery_test.cpp.

**Verifier, lens `codepath`: survived** (confidence high, risk of the fix low). Not refuted; traced at 0b98bc4f. `WalStream::Open` publishes `durable_lsn_ = append_lsn()` after `ScanTail` with no device sync (src/wal/stream.cpp:77-84), against its own guarantee (include/kds/wal/stream.hpp:138). `FileLogDevice::OpenImpl` syncs nothing (file_log_device.cpp:213-321) and `ReadAt` is a `pread` (:545), so a SIGKILLed run's unsynced tail is scanned from page cache. Nothing syncs the log before pages go out: `RecoverCore` has no sync (src/wal/recovery.cpp:34-112); `AwaitWalGate` passes on `IsDurable` (device_page_store.cpp:1861); the mount flushes and data-syncs every replayed page (mount_recovery.cpp:345-354, device_page_store.cpp:2380) before `Complete()`'s first log sync (checkpointer.cpp:353). Drain-mode writeback during redo widens the window (expeditor.cpp:1038-1043). Redo has no page_lsn-past-log-end check (redo.cpp:452). Only a loser's CLR forces an earlier sync. It needs a double fault (process crash, then power loss during the next mount), so severity is nearer medium than high.

**Fix as that verifier refined it.** In src/wal/stream.cpp, `WalStream::Open`, non-empty branch only (the `else` at lines 77-81): after `ScanTail(device->end_segment() - 1)` returns OK, add `if (Status s = device->Sync(); !s.ok()) return s;` before the `durable_lsn_.store` at line 84. Call the device directly, not `SyncDevice()`: Open is single-threaded, and a failed sync should refuse the open rather than fail-stop a stream nobody holds. The empty branch needs nothing, because `StartSegment(0)` syncs its header at creation. Rewrite the comment at lines 82-83 to say: the scanned bytes may be a killed process's unsynced writes still in the OS cache, so they are synced before the watermark claims them. `FileLogDevice::SyncTimed` already fdatasyncs every live segment, so the cost is one pass per mount. No on-disk or wire change. `OpenReadOnly` devices (src/server/restore.cpp:289) never reach `WalStream::Open`; the only src caller is expeditor.cpp:950. Also correct the comment at src/server/expeditor.cpp:1038-1041 ("the log it replays is durable") to cite the open's sync as the reason. New test in tests/wal_stream_test.cpp on `MemoryLogDevice`: append and `Flush()` with no `Sync()`, destroy the stream, reopen without `Crash()`, record `durable_lsn()`, then `device->Crash()` and reopen again; expect `append_lsn()` to equal the recorded value. Before the fix the records vanish while the first reopen claimed them durable. Add a second cell: `FailNextSync` armed before the reopen makes `Open` return the error. Not verified by this read-only pass: the extra Sync op at every non-empty open shifts `skip` counts for `FailNextSync` users (sim/faults.cpp:170, 18 sites in tests), and a sync fault landing on it becomes a refused mount. Run the full suite and the sim corpus after the change.

**Verifier, lens `intent`: survived** (confidence medium, risk of the fix low). Not refuted; nothing shows intent. src/wal/stream.cpp:82-84 publishes durable_lsn_ = append_lsn() with no sync (unchanged since 2abeae46, the first stream layer; no work order chose it). FileLogDevice::OpenImpl (src/wal/file_log_device.cpp:213-321) syncs nothing and segments are opened without O_DSYNC (:167). That contradicts include/kds/wal/stream.hpp:137-139 ("durable_lsn() never claims more than the device has actually synced") and docs/spec/wal.md:129 (§8-1). The gate passes on the stale claim (src/storage/device_page_store.cpp:1861); the mount flushes and data-syncs replayed pages (src/server/mount_recovery.cpp:345-354) before the first log sync (src/wal/checkpointer.cpp:353). src/server/expeditor.cpp:1038-1041 assumes "the log it replays is durable". Absent from known-gaps.md, docs/pending and docs/inflight/bugs; no test pins it (tests/wal_stream_test.cpp:407-429 syncs before reopening). Finder imprecision: MemoryLogDevice::Crash(keep_bytes) leaves the kept bytes unsynced (src/wal/memory_log_device.cpp:204-262). Window is narrow: process crash, then power loss mid-mount.

**Fix as that verifier refined it.** In src/wal/stream.cpp, WalStream::Open, non-empty branch (lines 77-81): after ScanTail succeeds, add `if (Status s = device->Sync(); !s.ok()) return s;`. Call the device directly, not SyncDevice, so sync_totals_ and the roll statistics are untouched; Open is single-threaded. Leave the empty-device branch alone: StartSegment(0) already creates a synced header. Replace the comment at lines 82-83 with the true statement: the scanned tail may be only in the OS page cache after a process crash, so it is synced before durable_lsn_ claims it. Add the same sentence to Open's contract in include/kds/wal/stream.hpp:240-248. No change is needed at src/server/expeditor.cpp:1038-1041; its premise becomes true. No on-disk or wire change. Cost: one fdatasync per live segment per mount. New cell in tests/wal_stream_test.cpp: append and Flush without Sync, call device_->Crash(device_->UnsyncedBytes()) to keep everything unsynced, reopen, expect device_->UnsyncedBytes() == 0 and durable_lsn() == append_lsn(); then device_->Crash(), reopen again, and expect the same append_lsn. Add a second cell: FailNextSync armed before Open makes Open return the error. Check when applying (nothing was built or run here): sim/faults.cpp's kLogFailSync sweep gains one sync point per mount, so its N-th-sync numbering shifts and a mount can now be refused at Open; any test that reads MemoryLogDevice::trace() after a reopen sees one extra kSync.

**Tests the verifiers name.** `sim/faults.cpp`, `sim/instance.cpp`, `sim/loop.cpp`, `tests/file_log_device_test.cpp`, `tests/insert_wal_test.cpp`, `tests/map_write_order_test.cpp`, `tests/memory_log_device_test.cpp`, `tests/mount_recovery_test.cpp`, `tests/page_mgr_wal_gate_test.cpp`, `tests/peer_writeback_gate_rig_test.cpp`, `tests/sim_loop_test.cpp`, `tests/wal_golden_log_test.cpp`, `tests/wal_manager_test.cpp`, `tests/wal_recovery_test.cpp`, `tests/wal_shared_stream_test.cpp`, `tests/wal_stream_test.cpp`, `tests/wal_writer_test.cpp`

#### G2. Var-heap chain walk is capped at 2^20 pages, but the tail hint lets a chain grow past it: after a restart every spilling write to that relation is refused Corruption

`src/storage/varheap.cpp:340` - finder's severity **high**, finder's confidence **high**, slice `storage-pages`

Symbols: `varheap::ChainAppend`, `varheap::ChainLength`, `kMaxChainPages`, `PageStore::VarHeapTailHint`

**Claim.** ChainAppend bounds its walk at a private kMaxChainPages = 1<<20 (8 GiB). With the BN-R8 tail hint an append never walks from the root, so nothing stops a chain exceeding 2^20 pages - and chains only grow (an UPDATE's superseded spill is never released, no page is reformatted). The hint is in-memory (page_store.hpp:634) and one of 1,024 hashed slots, so a restart or a slot collision sends the next append to the root, where the bound reads a legal chain as a cycle.

**Evidence as the finder read it.** varheap.cpp:19 `inline constexpr std::uint32_t kMaxChainPages = 1u << 20;`; varheap.cpp:339-343 `if (steps >= kMaxChainPages) return Status::Corruption(... "exceeds the maximum length; the links may form a cycle")`; varheap.cpp:332-337 walk starts at root when `VarHeapTailHint(root)` is invalid; page_store.hpp:613-634 hint table is a zero-initialised in-memory array, `SetVarHeapTailHint` called only from varheap.cpp (grep); varheap.cpp:376 hint written only on a successful append; known-gaps.md:1055 'A spilled value an UPDATE re-assigns is still never released'.

**Failure scenario.** Relation with a 2 KB spilled column (4 values/page) takes 4.2 M inserts+updates: chain passes 2^20 pages, appends still fine via the hint. Restart (or another root hashing to the same hint slot). Next INSERT/UPDATE that spills: hint invalid -> walk from root -> 1,048,576 GetForRead hops -> Corruption. The hint is never set, so every later spilling write re-reads 8 GiB and fails the same way; the relation is permanently unwritable for long values.

**Fix as the finder proposed it.** Bound the walk by what no acyclic chain can exceed, the page-id space: replace the private constant with `kMaxPageCount` in ChainAppend and ChainLength (cycle guard kept, legal chains never refused). exec/varheap_sweep.cpp:26 owes the same bound. Tests: tests/varheap_test.cpp (VarHeapChainTest hint cells) cover the walk; none covers a chain past the bound.

**Verifier, lens `codepath`: survived** (confidence high, risk of the fix low). Not refuted; traced in worktree `audit-core12-slices` at `0b98bc4f`. `ChainAppend` refuses `Corruption` once `steps >= kMaxChainPages` (src/storage/varheap.cpp:19, :339-343). A hinted start (:332-336) makes the walk one or two hops, and growth (:393-411) checks no length, so a chain passes 2^20 pages unhindered. The hint table is a zero-initialised in-memory array, 1,024 hashed slots (include/kds/storage/page_store.hpp:613-634), written only at varheap.cpp:292, :376, :411. After a restart or a slot collision the walk starts at the root and fails at hop 2^20; :376 is never reached, so every spilling INSERT/UPDATE fails (src/exec/row_codec.cpp:245-247). No caller guard, mount walk or test catches it; neither known-gaps.md nor heap-and-tuple.md §3.4 states a var-heap cap (line 56 bounds catalog chains only). Default inline width is 64 (include/kds/storage/tagged_cell.hpp:73), so 8 GiB of spill is realistic. Finder's 4.2 M figure and "8 GiB re-read per failure" hold.

**Fix as that verifier refined it.** In src/storage/varheap.cpp only: 1. Delete the private `kMaxChainPages = 1u << 20` and its comment (lines 16-19). 2. In `ChainAppend` (line 340) and `ChainLength` (line 447), bound the loop by `kMaxPageCount` (include/kds/base/common.hpp:30, 2^31). No acyclic chain can hold more pages than the id space, so a legal chain is never refused and a cycle still terminates. Both counters are `std::uint32_t` and 2^31 fits. 3. Reword the two messages to say the walk exceeded the page-id space, so the links are cyclic. Leave `kMaxPageWalkLength` (include/kds/storage/visit.hpp:55) alone: the catalog chains, btree and index walks share it, and heap-and-tuple.md line 56 states it for catalog chains. Finder imprecision: src/exec/varheap_sweep.cpp:26 does not need the change. `SweepChain` walks only catalog relations' chains (`kVarHeapCatalogRelations`), which cannot realistically reach 2^20 pages. Cost to state in the comment: a real cycle now takes up to 2^31 hops to be refused instead of 2^20. If that is unacceptable, add a Brent check in the same loops (remember the page id at each power-of-two step; meeting it again is `Corruption`), which catches a cycle within about twice its length. Docs: one sentence in docs/spec/heap-and-tuple.md §3.4 that a var-heap chain is bounded only by the page-id space. Tests: the true bound cannot be reached in a cell (8 GiB of pages). Add one `VarHeapChainTest` cell that links a tail back to the root by hand and expects `Corruption` only if the Brent check is taken.

**Verifier, lens `intent`: survived** (confidence high, risk of the fix low). Not refuted at 0b98bc4f. src/storage/varheap.cpp:19 is a private 2^20 cap and :340 refuses Corruption. The hint is memory-only (include/kds/storage/page_store.hpp:613-634) and set only at varheap.cpp:292/376/411, so after a restart or slot collision the walk starts at the root (:332-337). Its sole production caller is src/exec/row_codec.cpp:245. Intent: a cycle guard, never a capacity rule. varheap.cpp:15-18 says so; docs/spec/catalog.md:161-164 says "a long chain is not a fault"; include/kds/storage/visit.hpp:50-52 assumes 8 GiB is "far above any real relation". No spec, known-gaps entry, pending finding (F1-F32) or test states or pins an 8 GiB var-heap ceiling. src/server/page_reclaim.cpp:386-396 walks the chain uncapped. BN's review (workorder-bn-opt-read-update-path.md:586-588) considered only a chain of exactly 2^20 pages. Chains only grow (known-gaps.md:1055). The fix touches no disk or wire format.

**Fix as that verifier refined it.** In src/storage/varheap.cpp only: 1. Delete the private `kMaxChainPages` (line 19) and bound both loops by `kMaxPageCount` (include/kds/base/common.hpp:30), which no acyclic chain can exceed: ChainAppend line 340 and ChainLength line 447. ChainLength has no production caller (tests only); change it for consistency. 2. Recommended alongside, because 2^31 hops on a real cycle is minutes on a reactor with the caller's leaf held (the guard's stated purpose is "fails rather than hangs"): add Brent's cycle check to ChainAppend's walk. Keep a `mark` page id and a power-of-two lap counter; return the existing Corruption when `tail_id == mark`; move `mark` to `tail_id` each time the lap doubles; reset both on the hint-to-root fallback (line 351-353). This catches a cycle in about 3x its length and never refuses a legal chain. Reword the comment at lines 15-18. Finder corrections: - Leave src/exec/varheap_sweep.cpp:26 alone. It walks only the three catalog relations in include/kds/exec/catalog_spills.hpp:44-48, whose walk budget is spec-stated (docs/spec/catalog.md:161). - Before BN-R8 the same cap refused at 2^20+1 pages without a restart; the hint only deferred it. Not fixed by this change: after a restart the first spilling write per relation still walks the whole chain from the root. Test to add in tests/varheap_test.cpp: link a chain's tail back to its root and expect Corruption (pins the cycle guard). A chain longer than 2^20 pages cannot be built in a unit test without a seam. Separate matter, not part of this fix and one that does need the operator: the same 2^20 budget (`storage::kMaxPageWalkLength`) caps every user-relation leaf walk at 8 GiB of leaves (src/exec/step_vm.cpp:2027, include/kds/exec/leaf_cursor.hpp:40, src/storage/btree/btree.cpp:1298 and :1364, src/storage/index/index_tree.cpp:599 and :657).

**Tests the verifiers name.** `sim/integrity.cpp`, `tests/fixed_length_tuple_test.cpp`, `tests/insert_log_crash_rig_test.cpp`, `tests/insert_wal_test.cpp`, `tests/varheap_test.cpp`

#### G3. A declaration insert that fails after its spill leaves an unlogged var-heap slot; the next logged append then names slot k+1 and redo refuses the mount

`src/exec/declaration_relation.cpp:217` - finder's severity **high**, finder's confidence **medium**, slice `storage-pages`

Symbols: `exec::InsertDeclaration`, `exec::VarHeapSink`, `varheap::PageWriteAt`, `exec::LogChainInsert`

**Claim.** Var-heap redo requires dense slots (PageWriteAt: slot > nr_slots is Corruption). The dispatcher honours that by logging each spill at its append (on_append). InsertDeclaration - the path for sys.assertions, sys.transitions, sys.cabin_exprs - collects spills in `appended` and logs them only inside LogChainInsert. If EncodeRow's second spill or heap::ChainInsert fails, it returns with slot k appended in memory and no VARHEAP_APPEND. The defect site is the caller; the contract broken is this slice's.

**Evidence as the finder read it.** declaration_relation.cpp:207-215 sink with `appended = &spills`, no on_append; :217-219 `if (!placed.ok()) return placed.status();` before :222 LogChainInsert; row_codec.cpp:245-256 ChainAppend then push to `appended`; varheap.cpp:150-154 `if (slot > h.nr_slots) return Status::Corruption("redo names var-heap slot ...")`; redo.cpp:190-195 ApplyVarHeapAppend -> PageWriteAt, redo.cpp:456-460 a failed apply fails redo. Triggers: ChainInsert's OutOfRange (next finding), CreateNew refused at chain growth (heap_chain.cpp:116-117).

**Failure scenario.** CREATE ASSERTION a fails in ChainInsert after its source text spilled to var-heap page P slot k (unlogged). Client retries; the retry appends slot k+1 on P and logs VARHEAP_APPEND{P, k+1}; commit is durable. Crash before the 5 s checkpoint writes P back: disk P holds k slots, redo applies slot k+1 -> PageWriteAt Corruption -> recovery fails, the volume does not mount. The mount sweep cannot help; it runs after redo.

**Fix as the finder proposed it.** In InsertDeclaration, on any failure after EncodeRow started, log what was appended before returning: `if (!payload.ok() || !placed.ok()) { if (Status s = LogSpills(wal, store, spills, wal::kNoTxnId, rel.oid); !s.ok()) return s; return <the failure>; }`. The root page is still held, so records land in slot order; the unreferenced value is what the mount sweep already collects. Tests: tests/assertion_crash_test.cpp, transition_crash_test.cpp, wal_redo_test.cpp (VarHeapWriteAtTest) - none cuts after a failed insert.

**Verifier, lens `codepath`: survived** (confidence medium, risk of the fix low). Not refuted, by reading only at 0b98bc4f (worktree audit-core12-slices); nothing built or run. InsertDeclaration collects spills (declaration_relation.cpp:212, the only `appended` user) and returns at :215/:219 before LogChainInsert (:222). EncodeRow has already appended slot k (row_codec.cpp:245-256); the default cell inlines 61 bytes (tagged_cell.hpp:120), so declaration text usually spills. Nothing else logs or releases it; no first-touch page image exists. A later insert logs VARHEAP_APPEND{P,k+1} (wal_row_log.cpp:57-66); redo on disk P with k slots hits varheap.cpp:150 and fails (redo.cpp:456). Triggers are real: ChainInsert's OutOfRange is a documented gap (known-gaps.md:406-420, heap_chain.cpp:68), and no NoRefuseWindow covers declaration inserts (only command_dispatcher.cpp:7130, 10421), so pool-full CreateNew/Get refusals reach heap_chain.cpp:116. Window: until P's next writeback (5 s cadence, expeditor.hpp:201). The consequence is in neither known-gaps.md nor F1-F32.

**Fix as that verifier refined it.** Log each spill at its append, under the var-heap page's hold, as every user-row path does (AT-S21), rather than the finder's log-on-failure branch. The finder's branch can itself be refused (LogFullPageImage re-fetches a released page under the same pool pressure that caused the failure), and its `!payload.ok() || !placed.ok()` condition reads `placed` before it exists. In src/exec/declaration_relation.cpp, InsertDeclaration: 1. Delete `std::vector<AppendedSpill> spills;` and `sink.appended = &spills;`. 2. Before EncodeRow, add: `const std::function<Status(const AppendedSpill&)> log_spill = [&](const AppendedSpill& spill) { return LogSpill(wal, store, spill, wal::kNoTxnId, rel.oid); };` `sink.on_append = &log_spill;` and `#include <functional>`. 3. Pass an empty spill vector (`{}`) as LogChainInsert's last argument. Effect: no failure after EncodeRow can leave an unlogged slot, created page or link. A value logged for a row that then fails is unreferenced, which the mount sweep already collects for these three relations (catalog_spills.hpp kVarHeapCatalogRelations). Appends to each declaration var-heap are serialized by the root page hold, so records land in slot order. On success the records are the same. The only order change is when the heap chain grows: VARHEAP_APPEND now precedes the heap PAGE_INIT and tail image instead of following them. They name different pages and all still precede HEAP_INSERT, so redo is unaffected. Comment updates: wal_row_log.hpp (LogChainInsert no longer carries the spills), varheap_sweep.hpp:20 and catalog_spills.hpp:31-38 ("logs its spills through LogChainInsert"), and the InsertDeclaration body. Add a test in tests/assertion_crash_test.cpp or tests/transition_crash_test.cpp: an insert with a spilling source_text whose ChainInsert fails (id below the tail's min_key), then a successful spilling insert, then a crash with no writeback; the remount must succeed. Optionally remove LogChainInsert's `spills` parameter, since InsertDeclaration is its only caller.

**Verifier, lens `intent`: survived** (confidence high, risk of the fix low). In worktree audit-core12-slices at 0b98bc4f, read only, nothing built or run: the defect is real and not intended. src/exec/declaration_relation.cpp:207-219 collects spills in `appended` and returns on an EncodeRow or ChainInsert failure before :222 logs them. row_codec.cpp:245-256 has already written the var-heap slot. The next append logs slot k+1; varheap.cpp:150-154 and redo.cpp:190-195 then refuse the mount. Reachable triggers after the spill: heap_chain.cpp:68-74 OutOfRange (ids issued before the root hold, assertion_catalog.cpp:292, transition.cpp:429), :116-117 CreateNew refused (no no-refuse window), :96 duplicate key. The engine already ruled on this class for DML: command_dispatcher.cpp:5397-5403 and docs/spec/wal.md:187 ("A spill is logged even when its undo record fails"). The declaration sink dates from a19db5b5 and was never revisited. No test pins the current behaviour; known-gaps.md:68-72 wrongly classes DDL as refusing before its first write. The fix adds existing record kinds on a failure path only.

**Fix as that verifier refined it.** File src/exec/declaration_relation.cpp, function exec::InsertDeclaration only. The success path's log stays byte-identical. Replace the two early returns at :216 and :219 with a shared failure exit that logs whatever was appended, still under the root-page hold `names`: // A spill appended before a failure is logged all the same (wal.md §11): // the var-heap page is already written, and left unlogged the next // append's VARHEAP_APPEND names a slot or page redo never built. const auto fail = [&](const Status& why) -> Status { if (Status s = LogSpills(wal, store, spills, wal::kNoTxnId, rel.oid); !s.ok()) return s; return why; }; auto payload = EncodeRow(...); if (!payload.ok()) return fail(payload.status()); auto placed = heap::ChainInsert(...); if (!placed.ok()) return fail(placed.status()); Corrections to the finder: - LogSpills is already null-WAL safe (wal_row_log.cpp:24), so no extra guard is needed. - The same exit covers the worse variant the finder did not name: a failed spill that created and linked a new var-heap page. LogSpill emits its PAGE_INIT and the link's page image. - The root hold serialises every appender to these three chains, so the records land in slot order. - The orphan value is collected by the existing mount sweep (SweepUnownedSpills over kVarHeapCatalogRelations). Alternative not recommended as the minimal change: set `sink.on_append` to a LogSpill lambda. It matches AT-S21's log-under-the-page-hold rule but reorders the success-path records. Docs: add one sentence to docs/spec/wal.md §11 beside "A spill is logged even when its undo record fails", and correct known-gaps.md:68-72. New test (tests/transition_catalog_test.cpp or tests/assertion_recover_test.cpp): insert a declaration with a spilled source_text; call InsertTransition with a fresh name, a long text and a duplicate id, so ChainInsert returns AlreadyExists after the spill; insert a third valid spilled declaration; crash with no writeback; the mount must succeed and the sweep must report the orphan slot.

**Tests the verifiers name.** `tests/assertion_catalog_test.cpp`, `tests/assertion_crash_test.cpp`, `tests/assertion_publish_rig_test.cpp`, `tests/assertion_recover_test.cpp`, `tests/cabin_expr_test.cpp`, `tests/catalog_name_race_test.cpp`, `tests/core_runtime_test.cpp`, `tests/transition_catalog_test.cpp`, `tests/transition_crash_test.cpp`, `tests/varheap_test.cpp`, `tests/wal_golden_log_test.cpp`, `tests/wal_redo_test.cpp`

#### G4. The tail past the resume point is never zeroed at open, so intact records of a lost run can be read as part of the stream

`src/wal/stream.cpp:222` - finder's severity **medium**, finder's confidence **low**, slice `wal-write`

Symbols: `WalStream::ScanTail`, `RecordReader::Next`, `ScanLog`

**Claim.** ScanTail resumes at the first record that does not decode and leaves every byte after it as it was. A record is accepted on CRC plus `lsn == position` alone (no previous-record link, no run epoch), so a previous run's intact record sitting above a hole is valid again the moment new appends end exactly at its start. Segment bodies are pre-zeroed and appended to by buffered pwrite, so a power cut can keep a later 4 KiB block and lose an earlier one. The sim states it does not model this (memory_log_device.cpp:225-229).

**Evidence as the finder read it.** stream.cpp:209-226 (walk, resume = end, no write to the device); record.cpp:188-199 (a zeroed header is a clean end, not even stopped_early); record.cpp:209-215 (the only identity check is header.lsn == base_lsn + cursor); log_scanner.cpp:142-155 applies the same walk at recovery; grep for a tail zeroing or truncation in src/wal finds none (the only log WriteAt callers are stream.cpp:459 and 489).

**Failure scenario.** Run 1 flushes X=[a,b) then Y=[b,c), unsynced; power is lost with Y's blocks written back and X's not. Mount 2 sees zeroes at a and resumes there. A client retries the same statements, so run 2's records have run 1's sizes and its record boundaries land on b. Run 2 crashes with its durable end at b. Mount 3 reads run 2's [a,b) and then run 1's Y: stale HEAP/BTREE inserts and a stale TXN_COMMIT are redone over run 2's state, giving wrong rows or a mount refused Corruption by BTREE_INSERT's strict placement check.

**Fix as the finder proposed it.** In ScanTail, when the segment is not sealed, look for a non-zero byte in the already-read body after `end`; if there is one, memset that range in the buffer, WriteAt it back at OffsetOf(end), and let the open-time sync (previous finding) make it durable before the first append. No format change; a clean tail costs one memory scan of a buffer already in hand. Add a wal_stream_test cell that plants an intact record above a zeroed gap and reopens. Existing coverage: tests/wal_stream_test.cpp ReopenStopsBeforeATornRecord, tests/wal_log_scanner_test.cpp.

**Verifier, lens `codepath`: survived** (confidence medium, risk of the fix medium). Not refuted; no guard found. ScanTail (src/wal/stream.cpp:209-226) only sets cursors and Open (stream.cpp:73-84) resumes in place; the only log writes are stream.cpp:459 and 489. RecordReader::Next (src/wal/record.cpp:190-215) accepts on total_len, CRC and lsn==position, and a zeroed header is a clean end. ScanLog repeats the walk (src/wal/log_scanner.cpp:142-155), and redo's page_lsn gate passes stale LSNs. Segments are pre-zeroed and written by buffered pwrite (src/wal/file_log_device.cpp:136-160, 513-515), so background writeback can persist later pages while a re-dirtied tail page is lost. The tree guards the same hazard only for PITR (src/server/restore.cpp:100-126, CutLogAt). sim/faults.hpp:21-29 and src/wal/memory_log_device.cpp:225-229 call a hole unrealistic; that is a test-scope premise, not a spec rule (docs/spec/wal.md:84). Needs a second run ending exactly on a stale boundary: rare, but silent.

**Fix as that verifier refined it.** In WalStream::ScanTail (src/wal/stream.cpp), after the record walk and only when `!sealed`: 1. Compute `keep = (end - (start_lsn + kSegmentHeaderSize)) + kRecordHeaderSize` as an index into `body`. If `keep >= body_bytes`, do nothing. 2. Find the last non-zero byte of `body[keep, body_bytes)`. If there is none, do nothing, so a clean tail costs one memory scan and no I/O. 3. Otherwise memset `body[keep, last+1)` to zero, call `device_->WriteAt(segment_no, kSegmentHeaderSize + keep, body.subspan(keep, last + 1 - keep))`, then `device_->Sync()`. Return either failure from ScanTail so Open fails. The sync must precede the first append; without it a power cut could persist run 2's first pages and not the zeroes. Correction to the finder: do not zero from `end` itself. Keeping the 32 header bytes at `end` leaves a torn record still non-decoding, so `ScanLog`'s `stopped_early` and SHOW META's `recovery_torn_tail` (src/server/mount_recovery.cpp:40) keep reporting it; zeroing from `end` would make that meter always 0, because analysis scans after WalStream::Open. The kept bytes are safe: every record is at least 32 bytes, so no later record boundary can fall inside (end, end+32), and the first append overwrites them. Leave a sealed segment untouched (nothing after a PAD is ever read). No format change. Add to tests/wal_stream_test.cpp: append R1 and sync; append R2 and R3 and sync; zero R2's bytes on the device; reopen and expect `append_lsn == lsn(R2)`; append one record of R2's size and sync; reopen and expect `append_lsn == lsn(R3)` and `ScanLogToEnd` to count 2 records. Add one sentence to docs/spec/wal.md §4.2 stating that open zeroes the unsealed tail past the first non-decoding record's header.

**Verifier, lens `intent`: survived** (confidence medium, risk of the fix low, **the operator's to rule on**). Mechanism holds at 0b98bc4f: ScanTail (src/wal/stream.cpp:209-226) and ScanLog (src/wal/log_scanner.cpp:142-160) accept a record on CRC plus lsn==position only (src/wal/record.cpp:199-215); nothing in src/wal rewrites the tail (only WriteAt callers are stream.cpp:459,489). Restore already zeroes and syncs for this hazard (src/server/restore.cpp:96-119, CutLogAt). No test pins an untouched tail. Intent: the hole image is deliberately unmodelled, not accepted as correct: src/wal/memory_log_device.cpp:225-229, sim/faults.hpp:20-29, and docs/inflight/known-gaps.md:1939-1943 ("never scattered ... A disk can do each of these differently") record a coverage gap only; wal.md §4.2 (docs/spec/wal.md:84) does not decide it. Needs a non-prefix power cut plus a second stop exactly on a stale record start, so rare. The finder's fix as written erases the torn record before analysis (stream opens at src/server/expeditor.cpp:950, recovery after), zeroing recovery_torn_tail (src/server/mount_recovery.cpp:40).

**Fix as that verifier refined it.** In WalStream::ScanTail (src/wal/stream.cpp:187-227), after the walk and only when `!sealed`: 1. Let scrub_from = (end - (start_lsn + kSegmentHeaderSize)) + min(kRecordHeaderSize, bytes remaining). Starting one header past `end`, not at `end` as the finder wrote, keeps the torn header that analysis reads later, so `recovery_torn_tail` (src/server/mount_recovery.cpp:40, printed at src/server/command_dispatcher.cpp:2174) is unchanged. Appends overwrite from `end` anyway. Alternative: zero from `end` and carry `reader.stopped_early()` on the stream into MountRecovery::torn_tail. 2. Search body[scrub_from..] for the last non-zero byte. If there is none, do nothing: a clean tail gets no write and no sync, so existing write/sync counts in tests hold. 3. Otherwise memset body[scrub_from..last_nonzero] to zero and `device_->WriteAt(segment_no, kSegmentHeaderSize + scrub_from, that span)`, then `device_->Sync()`, returning any failure as the Open status. The sync is required before the first append; otherwise the same non-prefix cut can keep run 2's appends and lose the zeroes. No format, record or superblock change. ScanLog stays read-only (restore opens its device read-only, src/server/restore.cpp:289). Add to tests/wal_stream_test.cpp: sync record 1; plant an intact encoded record with the correct lsn above a zeroed gap in the device; reopen; expect append_lsn at the gap; append a record that ends exactly at the planted record's start; sync; reopen; expect the stream to end there. Add the matching ScanLog cell in tests/wal_log_scanner_test.cpp. Update the documents with it: one sentence in docs/spec/wal.md §4.2, the comments at src/wal/memory_log_device.cpp:225-229 and sim/faults.hpp:20-29, and docs/inflight/known-gaps.md:1939-1943 (the sim still cannot produce the image). Operator decision needed first: whether the engine owes recovery from a scattered log cut (BS scoped it out by argument), and whether a mount may write the log tail before recovery has succeeded (include/kds/wal/file_log_device.hpp:72-76, "a refused mount leaves its log whole").

**Tests the verifiers name.** `sim/instance.cpp`, `sim/loop.cpp`, `tests/backup_archive_test.cpp`, `tests/file_log_device_test.cpp`, `tests/memory_log_device_test.cpp`, `tests/recovery_undo_test.cpp`, `tests/sim_loop_test.cpp`, `tests/wal_analysis_test.cpp`, `tests/wal_log_scanner_test.cpp`, `tests/wal_manager_test.cpp`, `tests/wal_record_test.cpp`, `tests/wal_shared_stream_test.cpp`, `tests/wal_stream_test.cpp`

#### G5. wal_mean_group_batch divides group commits by batches that also hold staged strict commits

`src/wal/manager.cpp:456` - finder's severity **low**, finder's confidence **high**, slice `wal-write`

Symbols: `WalManager::StageStrictCommit`, `WalManager::ResolveBatches`, `WalStats::mean_group_batch_size`

**Claim.** StageStrictCommit (a `strict` commit above one core, BA-S7) joins the pending batch (++pending_group_commits_) but counts as strict_commits, not group_commits. ResolveBatches bumps group_batches for that batch and feeds its size into group_batch_max/min. mean_group_batch_size() is group_commits / group_batches, so the numerator leaves out members the denominator counts.

**Evidence as the finder read it.** manager.cpp:441-445 (kGroup: ++pending, ++stats_.group_commits); manager.cpp:456-463 (StageStrictCommit: ++pending, ++stats_.strict_commits only); manager.cpp:282-296 (ResolveBatches: ++group_batches, max/min from pending); manager.hpp:165-169 (mean = group_commits / group_batches); txn/manager.cpp:350 (CommitDeferred calls StageStrictCommit); command_dispatcher.cpp:1969-1972 prints wal_mean_group_batch, whose comment calls 1.000 "the cliff". No test asserts the mean after a StageStrictCommit.

**Failure scenario.** A four-core instance with every session at `strict`: 1,000 commits resolve in 100 batches. SHOW META prints wal_group_commits=0 wal_group_batches=100 wal_mean_group_batch=0.000 wal_group_batch_max=14. With half the sessions at `group` the mean reads about half the true batch size and can fall below 1.000, which no real batch mean can, so an operator reads batching as collapsed when it is not.

**Fix as the finder proposed it.** Add `std::uint64_t batched_commits` to WalStats, add `stats_.batched_commits += pending_group_commits_` in ResolveBatches beside the max/min update, and compute mean_group_batch_size() as batched_commits / group_batches. group_commits and strict_commits keep their meanings. Extend tests/wal_manager_test.cpp (the kCommitters batch cell at line 157) with a StageStrictCommit batch; tests/wal_shared_stream_test.cpp and tests/insert_wal_test.cpp cover the surrounding counters.

**Verifier, lens `codepath`: survived** (confidence high, risk of the fix low). Confirmed by trace at 0b98bc4f. `DefersCommit` (src/server/command_dispatcher.cpp:1159-1163) is true for every non-DDL `strict` commit that may park above one core. `CommitLocal` (:10881-10882) and the autocommit path (:11846-11847) then call `CommitDeferred`, which calls `StageStrictCommit` (src/txn/manager.cpp:350). That bumps `pending_group_commits_` and `strict_commits` only (src/wal/manager.cpp:456-463). `ResolveBatches` (:282-296) bumps `group_batches` and max/min from that pending count. The mean is `group_commits / group_batches` (include/kds/wal/manager.hpp:165-169), so an all-strict core prints `wal_mean_group_batch=0.000` with nonzero batches and max. No guard intervenes. "Counted as strict" is deliberate (manager.hpp:292-298; workorder-ba-parallelism.md:1812-1814) but covers `strict_commits`, not the mean. The dispatcher comment (:1953-1956) defines the figure as commits per fsync, which the fix restores. No test covers it. Observability only; no result or durability effect.

**Fix as that verifier refined it.** The finder's fix is correct as proposed; the mean cannot be derived from existing counters because `strict_commits` also counts inline-synced strict commits (src/wal/manager.cpp:438). 1. include/kds/wal/manager.hpp, `WalStats`: add `std::uint64_t batched_commits = 0;` beside `group_batches` (line 135), commented as commits resolved by a batch, staged `strict` ones included. Change `mean_group_batch_size()` (165-169) to return `batched_commits / group_batches` (0.0 when `group_batches == 0`). Reword its comment (163-164) to "mean commits per resolved batch, `group` and staged `strict` alike". 2. src/wal/manager.cpp, `WalManager::ResolveBatches` (282-296): add `stats_.batched_commits += pending_group_commits_;` next to `++stats_.group_batches;`, before `pending_group_commits_ = 0`. 3. Leave `group_commits`, `strict_commits`, `StageStrictCommit` and the `SHOW META` line (src/server/command_dispatcher.cpp:1969-1979) unchanged: no field is added or renamed, only the quotient's numerator changes. Existing assertions keep their values (wal_manager_test.cpp:158 = 16; insert_wal_test.cpp:989 = "1.000", :1008 = "0.000"). 4. Test: add a cell in tests/wal_manager_test.cpp beside the kCommitters cell (line 144-158): N `StageStrictCommit` calls plus M `Commit(kGroup)` calls, one `DrainOnce`, then expect `group_batches == 1`, `group_commits == M`, `strict_commits == N`, `group_batch_max == N + M` and `mean_group_batch_size() == N + M`.

**Verifier, lens `intent`: survived** (confidence high, risk of the fix low). Confirmed at 0b98bc4f. `StageStrictCommit` (src/wal/manager.cpp:456-463) bumps `pending_group_commits_` and `strict_commits` only. `ResolveBatches` (274-299) then bumps `group_batches` and feeds max/min from that pending count, while the mean is `group_commits / group_batches` (include/kds/wal/manager.hpp:165-169). Reachable: `DefersCommit` (src/server/command_dispatcher.cpp:1159-1163) is true for every non-DDL `strict` commit above one core. Not deliberate. BA-S7 part 2 (91a14db0; instructions/v3.0.0/workorder-ba-parallelism.md:1812-1814, manager.hpp:292-297) decided only "counted as strict". The mean was never mentioned. No spec defines it (docs/spec/wal.md:221 says only "group-commit batch sizes"). Nothing in known-gaps, bugs or pending. No test pins a mean after a staged strict commit. The fix leaves the pinned cells unchanged (tests/insert_wal_test.cpp:982-994, 1006-1012; tests/wal_manager_test.cpp:157-158). No on-disk or wire change. It aligns the mean with the three counters that already include staged strict commits.

**Fix as that verifier refined it.** 1. include/kds/wal/manager.hpp, `struct WalStats` (line 126): add `std::uint64_t batched_commits = 0;` beside `group_batches`, commented as every commit a resolved batch held, `group` or staged `strict`. Change `mean_group_batch_size()` (165-169) to `batched_commits / group_batches`, and reword its comment to "mean commits per batch-resolving sync". 2. src/wal/manager.cpp, `ResolveBatches` (274-299): inside the `if`, before `pending_group_commits_ = 0` (line 295), add `stats_.batched_commits += pending_group_commits_;`. 3. Leave `Commit`, `StageStrictCommit`, `group_commits`, `strict_commits` and `pending_group_commits_` untouched. The pending count is what makes the drain request the sync. No new SHOW META field is needed. 4. src/server/command_dispatcher.cpp:1955-1972: adjust the comment only. `wal_mean_group_batch` then counts staged `strict` commits too, so `wal_group_commits / wal_group_batches` no longer equals it above one core. 5. Tests: in tests/wal_manager_test.cpp add a cell beside `ManyCommittersResolveOnOneSync` that stages N `StageStrictCommit` plus M `Commit(kGroup)`, runs `DrainOnce`, and expects `group_batches == 1`, `group_commits == M`, `strict_commits == N`, `mean_group_batch_size() == N + M`, `group_batch_max == N + M`. Optionally assert a mean of at least 1.0 on core 1 in tests/strict_park_rig_test.cpp near line 386. The alternative, keeping the batch counters D2-only by tracking a separate pending count, is rejected: it would report zero batches on an all-`strict` multi-core instance where commits do share syncs.

**Tests the verifiers name.** `tests/insert_wal_test.cpp`, `tests/strict_park_rig_test.cpp`, `tests/wal_manager_test.cpp`, `tests/wal_shared_stream_test.cpp`

### 4.2 Dead code (5)

#### G6. The queueing ask (Acquire, queue_on_conflict, LockHoldings::waiting_, DequeueWaiter) is reachable only from tests

`src/txn/lock_table.cpp:126` - finder's severity **medium**, finder's confidence **high**, slice `txn-locks`, estimated net lines removed 90

Symbols: `LockTable::Acquire`, `LockTable::AcquireInner`, `LockTable::DequeueWaiter`, `LockHoldings::waiting_`, `LockHoldings::waiting_on`, `AcquireResult::already_held`, `LockTable::Release`

**Claim.** The engine asks only with TryAcquire; lock_table.hpp:49 says so itself (`Acquire`, the queueing ask, has no engine caller). Everything that exists for queueing is therefore production code driven by cells only: `Acquire`, AcquireInner's `queue_on_conflict` flag and its withdrawal preamble (151-167), `holdings.waiting_` (300, 322), `LockHoldings::waiting_on()`, `DequeueWaiter` (480-508), Release's dequeue block (644-647), and the documented null-wake hazard of a queueing cross-unit refusal (hpp 507-511, cpp 367-372). `AcquireResult::already_held` is likewise read by tests only. The unit suite mostly exercises a path no statement takes.

**Evidence as the finder read it.** `grep -rn '[.>]Acquire(' src include tools sim fuzz | grep -v PageLatch` -> no hit. `grep -rn 'waiting_\b\|waiting_on\|DequeueWaiter' src include` -> only lock_table.cpp:164-166, 300, 322, 480, 644-646 and lock_table.hpp:586, 591, 918. waiting_ is assigned only at cpp:300 under `if (queue_on_conflict)`, and queue_on_conflict is true only from Acquire (cpp:128). Test callers of Acquire: tests/lock_table_test.cpp 83, lock_family_test.cpp 9, lock_wake_rig_test.cpp 1, read_borrow_rig_test.cpp 1, waystone_opt_in_test.cpp 1. `already_held`: one comment in command_dispatcher.cpp:4857, six reads in tests/lock_table_test.cpp.

**Fix as the finder proposed it.** Delete `Acquire`, the `queue_on_conflict` parameter (AcquireInner keeps `register_wake` only), the preamble at 151-167, lines 300 and 322, `LockHoldings::waiting_`/`waiting_on()`, `DequeueWaiter`, and Release's block at 644-647; Release keeps ReleaseHeld per borrow and ClearWaitFor. No engine caller exists, so results, refusal codes, latch order and wakes are unchanged. Tests: move the 95 Acquire sites to TryAcquire (passing `&wake` and DropWake where a slot or WaiterCount is asserted), replace `already_held` assertions with an unchanged `holdings.size()`, and drop the cells that pin queue-only behaviour (lock_table_test.cpp 134, 510-517, 545, 720, 1421). Covered by tests/lock_table_test.cpp, lock_family_test.cpp, lock_wake_rig_test.cpp, row_wait_wake_rig_test.cpp.

**Verifier, lens `dead`: survived** (confidence high, risk of the fix medium). Not refuted at 0b98bc4f. `LockTable::Acquire` (src/txn/lock_table.cpp:126) has no caller in src, include, sim, fuzz, tools, scripts or bench; lock_table.hpp:49 and cpp:371 say so. `queue_on_conflict` is true only at cpp:128, so the preamble (cpp:164-167), `waiting_ = key` (cpp:300), the reset at cpp:322, Release's block (cpp:644-647) and `DequeueWaiter` (cpp:480-508; callers 165, 645 only) never run in the engine. `waiting_on()` (hpp:586) and `already_held` (hpp:492) are read by tests/lock_table_test.cpp only. The table is memory-only: no on-disk or wire layout, no sizeof assert, no virtual or friend use, no CMake entry affected. No ruling keeps it: AO-0 item 25 and CP-Q9 (a) built no queue. It is not in known-gaps or F1-F32. Finder's 95 test sites are exact (83+9+1+1+1); it missed two cells that need DropWake. Engine risk is low; the medium is test churn.

**Fix as that verifier refined it.** Engine (src/txn/lock_table.cpp, include/kds/txn/lock_table.hpp) - pure deletion, no result, refusal code, latch order or wake changes: 1. Delete `LockTable::Acquire` (cpp:126-129; hpp:607-618). 2. `AcquireInner`: drop the `queue_on_conflict` parameter, keeping `(txn, key, mode, holdings, bool register_wake)` (hpp:874-876, cpp:146-148; TryAcquire's call at cpp:134-135 passes `wake != nullptr`). Delete the preamble cpp:151-167. cpp:245 becomes `if (!register_wake) return result;`. Delete cpp:300 and cpp:322. Delete the comment at cpp:367-373. 3. Delete `LockTable::DequeueWaiter` (cpp:480-508, hpp:916-918). 4. `Release`: delete cpp:640-647's dequeue block; keep the ReleaseHeld loop, `held_.clear()` and `ClearWaitFor(txn)`. 5. `LockHoldings`: delete `waiting_on()` and `waiting_` (hpp:582-586, 591). 6. `AcquireResult::already_held` (hpp:490-492, set at cpp:198): delete with its six test reads. This part is optional and separable; the struct stays as AcquireInner's private result. 7. Comments that would otherwise lie: hpp:49-50, 64, 507-511, 620-624, 640-641, 696-698 ("withdraws its own pending wait"), 854-873, 885-886; cpp:231-234, 246-258, 294-299, 440, 565-567, 692; src/server/command_dispatcher.cpp:4857 (`already_held` wording, only if step 6 is taken). Tests (95 `Acquire` sites: lock_table_test.cpp 83, lock_family_test.cpp 9, lock_wake_rig_test.cpp:71, read_borrow_rig_test.cpp:63, waystone_opt_in_test.cpp:547): - Grant-only sites, which are all of lock_family_test, read_borrow_rig_test and waystone_opt_in_test and most of lock_table_test: `Acquire(...).value().granted` becomes `TryAcquire(...).value()`. - Refusal sites reading `blocking_txn` or `wake.slot`: `TryAcquire(..., &blocker, &wake)`. This applies to lock_table_test.cpp:123-135, 342-355, 382-385, 487, 693-699, 767-775 (the Borrow loop), 881-893, 912-918, 1010-1028, 1089-1092, 1115-1132, 1298-1301, 1391, and to lock_wake_rig_test.cpp:71-74 plus its header comment at line 10. - Cells the finder missed that need `DropWake(wake.key, wake.slot)` before `EntryCount() == 0`, because `Release` no longer withdraws a waiter: `ContendedThreadsOnOneUnitProduceExactlyOneHolder` (lock_table_test.cpp:717-730; count non-null wake slots in place of `waiting_on()`), and `AWakeIsNotAGrant` (1034-1036). - Delete the queue-only cell `ARefusedTransactionTakesItsQueuedRequestWithIt` (494-522); `AWakeRegistrationIsFlippedByTheReleaseAndTakesNoQueuePosition` (1396-1444) already pins the engine's analogue. - Drop the `waiting_on()` assertions at 134, 545 and 1421. - If step 6 is taken, replace the `already_held` assertions at 154, 173, 206, 226, 230 and 551 with `h.size()` / `EntryCount()` unchanged or incremented. Nothing in CMake changes; no file is added or removed.

**Tests the verifiers name.** `tests/lock_family_test.cpp`, `tests/lock_table_test.cpp`, `tests/lock_wake_rig_test.cpp`, `tests/read_borrow_rig_test.cpp`, `tests/row_wait_wake_rig_test.cpp`, `tests/waystone_opt_in_test.cpp`

#### G7. Transaction::last_undo_ptr() has no caller anywhere

`include/kds/txn/manager.hpp:158` - finder's severity **low**, finder's confidence **high**, slice `txn-locks`, estimated net lines removed 10

Symbols: `Transaction::last_undo_ptr`, `Transaction::last_undo_ptr_`, `TransactionManager::Snapshot`

**Claim.** The public accessor and its ten-line comment claim to be what a checkpoint persists. The checkpoint actually reads the private member directly, through TransactionManager::Snapshot() (manager.cpp:743, a friend), and AppendUndo reads and writes the member too. Nothing in the engine, tests, sim, fuzz or tools calls the accessor.

**Evidence as the finder read it.** `grep -rn 'last_undo_ptr()' src include tests sim fuzz tools` -> only the definition at manager.hpp:158. Every other `last_undo_ptr` hit is the unrelated wal::CheckpointActiveTxn / AnalysisResult field (wal/payload.cpp, wal/analysis.cpp, txn/recovery_undo.cpp) or the member `last_undo_ptr_` (manager.cpp:743, 753, 765).

**Fix as the finder proposed it.** Delete the accessor and move the two sentences that matter (the pointer is the durable head of the undo chain; AppendUndo alone advances it) onto the `last_undo_ptr_` member at manager.hpp:188. No behaviour change. The member's real uses are covered by tests/txn_manager_test.cpp, tests/recovery_undo_test.cpp and tests/wal_checkpointer_test.cpp.

**Verifier, lens `dead`: survived** (confidence high, risk of the fix low). Finding holds at 0b98bc4f. `git grep 'last_undo_ptr *('` over the whole tree returns only the definition, include/kds/txn/manager.hpp:158. It is a plain inline non-virtual const accessor on `Transaction`: no override, macro, template, function-pointer or sizeof use. The checkpoint reads the private member through the friend `TransactionManager::Snapshot()` (src/txn/manager.cpp:743); `AppendUndo` reads and writes it (manager.cpp:753, 765). Every other `last_undo_ptr` hit is the distinct `wal::CheckpointActiveTxn` / analysis field (include/kds/wal/payload.hpp:498, include/kds/wal/analysis.hpp:93), which is the persisted one and is untouched. The last caller (a "wrote nothing" test on the retired cross-owner prepare path) was removed in ac4bd646 (AT-S6). No doc cites the accessor; docs/spec/txn.md:245 and :368 name the checkpoint field. Header-only edit, no CMake entry. The member `last_undo_ptr_` (manager.hpp:188) is live and must stay.

**Fix as that verifier refined it.** In include/kds/txn/manager.hpp only: 1. Delete lines 149-158: the ten-line comment and `std::uint64_t last_undo_ptr() const noexcept { return last_undo_ptr_; }`. Also drop the blank line that separated it from `trail()` so that exactly one blank line remains before the `borrows()` comment. 2. Put the durable content of that comment on the member at line 188, `std::uint64_t last_undo_ptr_ = kNoUndoPtr;`, for example: // The newest undo record this transaction wrote - the head of its // `txn_prev_undo_ptr` chain (RV10, `undo_page.hpp`); `kNoUndoPtr` until // it writes one. What a checkpoint persists (`TransactionManager::Snapshot`) // so recovery can walk the chain after a crash: the trail does not survive // one. Advanced only by `TransactionManager::AppendUndo`. Keep the member, `friend class TransactionManager`, `Snapshot()` and `AppendUndo` unchanged. Do not touch `wal::CheckpointActiveTxn::last_undo_ptr` or the analysis field (on-disk checkpoint payload). The comment at src/txn/manager.cpp:752 ("manager.hpp says why") points at the `AppendUndo` declaration comment at manager.hpp:485-490 and stays valid. No test, source, CMake or doc change is needed.

**Tests the verifiers name.** `tests/checkpoint_census_test.cpp`, `tests/recovery_undo_test.cpp`, `tests/superblock_checkpoint_anchor_test.cpp`, `tests/txn_manager_test.cpp`, `tests/wal_checkpointer_test.cpp`

#### G8. Snapshot::sees_everything() has no caller

`include/kds/txn/visibility.hpp:236` - finder's severity **low**, finder's confidence **high**, slice `txn-mvcc-undo`, estimated net lines removed 7

Symbols: `Snapshot::sees_everything`

**Claim.** The accessor on txn::Snapshot and its six-line comment ('makes "nothing changed for a non-transactional caller" checkable in one place') are referenced nowhere. Every reader that asks the question reads `view.sees_everything` directly, through ReadView::Visible's own branch.

**Evidence as the finder read it.** `grep -rn 'sees_everything()' src include tests sim fuzz tools` returns only include/kds/txn/visibility.hpp:236, the definition. The member `ReadView::sees_everything` (read_view.hpp:75, :109) is the one in use.

**Fix as the finder proposed it.** Delete Snapshot::sees_everything() and its comment (visibility.hpp:231-236). No behaviour changes; nothing compiles against it. tests/visibility_test.cpp covers the Snapshot/ReadView::Everything path through Classify.

**Verifier, lens `dead`: survived** (confidence high, risk of the fix low). In worktree `audit-core12-slices` at `0b98bc4f`, a tree-wide grep for `sees_everything` (src, include, tests, sim, fuzz, tools, scripts, docs) finds code hits only at include/kds/txn/read_view.hpp:75, :109, :123 (the `ReadView` data member, its one read in `Visible`, its set in `Everything()`) and include/kds/txn/visibility.hpp:236, the accessor's definition. No call, no member-pointer, no macro/template/concept use, no test reference. `Snapshot` (visibility.hpp:223-237) is an in-memory struct holding an `UndoLog*`; a non-virtual inline member function affects no layout, persisted or wire format. docs/spec/txn.md:391 names the field, not the accessor. Only closed work orders mention the accessor (instructions/v3.0.0/workorder-an-read-view.md:946, workorder-aw-m1-close.md:838) - history, not build inputs. One finder imprecision: nothing outside read_view.hpp reads the field directly either; `ReadView::Visible` (:109) is the sole reader.

**Fix as that verifier refined it.** In include/kds/txn/visibility.hpp delete lines 230-236: the blank line after `UndoLog* undo = nullptr;`, the five-line comment (231-235, "True when this snapshot can never need the undo chain ... checkable in one place.") and line 236 `bool sees_everything() const noexcept { return view.sees_everything; }`, leaving `struct Snapshot { ReadView view = ReadView::Everything(); /* comment */ UndoLog* undo = nullptr; };`. Keep `ReadView::sees_everything` (read_view.hpp:75/109/123) and docs/spec/txn.md:391 untouched - they are the live field. No source, test, CMake or spec change is needed; no test references the accessor. Leave the two closed work orders under instructions/v3.0.0/ as they are (historical records).

**Tests the verifiers name.** `tests/step_vm_mvcc_test.cpp`, `tests/visibility_test.cpp`

#### G9. Payload codecs nothing in production calls: DecodeBackupMark and the ALLOC/FREE PageRun codec

`src/wal/payload.cpp:186` - finder's severity **low**, finder's confidence **high**, slice `wal-write`, estimated net lines removed 50

Symbols: `DecodeBackupMark`, `EncodePageRun`, `DecodePageRun`, `PageRunPayload`

**Claim.** DecodeBackupMark has no caller anywhere, tests included: BACKUP_BEGIN/END are written through EncodeBackupMark, passed by redo on their type, and counted by type in the restore test. EncodePageRun, DecodePageRun, PageRunPayload and its two constants serve ALLOC/FREE, which nothing emits and redo refuses without decoding; only one round-trip test references them. The reserved record numbers stay; only the codec is dead.

**Evidence as the finder read it.** `grep -rnw DecodeBackupMark src include tests sim fuzz tools` hits payload.hpp:126 and payload.cpp:186 only. `grep -rnw 'EncodePageRun\|DecodePageRun\|PageRunPayload\|kPageRunPayloadSize'` outside wal/payload.* hits tests/wal_payload_test.cpp:361-377 only. Writers: backup.cpp:30, sim/instance.cpp:346 and 394; redo.cpp:55-56 passes both backup kinds without reading the payload; payload.hpp:405-408 states nothing emits ALLOC/FREE.

**Fix as the finder proposed it.** Delete DecodeBackupMark (payload.cpp:186-192, payload.hpp:126). Delete EncodePageRun/DecodePageRun, PageRunPayload, kPageRunNrPagesOffset and kPageRunPayloadSize (payload.cpp:484-507, payload.hpp:403-420) with the round-trip cell at tests/wal_payload_test.cpp:361-377, keeping RecordType::kAlloc/kFree and their names. No record, refusal or replay path changes. Remaining coverage: tests/wal_payload_test.cpp (record numbering at 535-547), tests/wal_redo_test.cpp, tests/backup_restore_test.cpp.

**Verifier, lens `dead`: survived** (confidence high, risk of the fix low). Confirmed at 0b98bc4f. `DecodeBackupMark` appears only at include/kds/wal/payload.hpp:126 and src/wal/payload.cpp:186-192; no test, sim, fuzz or tool calls it. Writers use `EncodeBackupMark` (src/server/backup.cpp:30, sim/instance.cpp:346,394); redo passes both kinds by type (src/wal/redo.cpp:55-56); tests/backup_restore_test.cpp:397 counts by type. `EncodePageRun`/`DecodePageRun`/`PageRunPayload`/`kPageRun*` appear only in payload.hpp:410-420, payload.cpp:486-507 and tests/wal_payload_test.cpp:360-378. Nothing emits ALLOC/FREE (record.hpp:58,64; docs/spec/wal.md:103) and redo refuses them undecoded (redo.cpp:535-543). No macro-pasted names, no fuzz target, no CMake entry. The BF work order (line 299) already recorded "only tests use it". The record numbers, names and `BackupMarkPayload` layout stay, so no on-disk format changes. Not checked by building. One side effect: removing covered PageRun lines nudges src/wal's nightly coverage ratio (floor 85.7).

**Fix as that verifier refined it.** 1. include/kds/wal/payload.hpp: delete the `DecodeBackupMark` declaration (line 126). Keep `BackupMarkPayload`, `kBackupMarkIdOffset`, `kBackupMarkStartOffset`, `kBackupMarkPayloadSize`, both static_asserts and `EncodeBackupMark`; the encoder and backup.cpp:28-30,297 and sim/instance.cpp:345,393 use them. 2. src/wal/payload.cpp: delete the `DecodeBackupMark` definition (lines 186-192). `CheckInputSize` and `Load` keep other callers. 3. include/kds/wal/payload.hpp: delete the whole "ALLOC / FREE" section (lines 403-420): comment, `PageRunPayload`, `kPageRunNrPagesOffset`, `kPageRunPayloadSize`, the static_assert, and the `EncodePageRun`/`DecodePageRun` declarations. 4. src/wal/payload.cpp: delete the "ALLOC / FREE" section (lines 484-507, banner included). 5. tests/wal_payload_test.cpp: delete the cell `WalPayloadTest.PageRunRoundTripsAndRejectsAnEmptyRun` with its banner (lines 358-378). Keep `RecordType::kAlloc = 9` and `kFree = 15`, their `RecordTypeName` arms (src/wal/record.cpp:56,62), the redo refusal comment (redo.cpp:535-543), include/kds/storage/free_map.hpp:20, and the numbering and name pins at tests/wal_payload_test.cpp:519,550,561. No CMake change is needed, since wal_payload_test.cpp stays. No spec text names the codec (docs/spec/wal.md:103 and docs/spec/page.md:101 speak of the reserved kinds only). If the nightly coverage run reports src/wal below its floor in scripts/bs/coverage-floor.txt, that is the removed covered lines, not a regression.

**Tests the verifiers name.** `tests/backup_restore_test.cpp`, `tests/wal_payload_test.cpp`, `tests/wal_redo_test.cpp`

#### G10. Heap-chain and var-heap surface that no production code reaches: ChainInsert's tail_hint, ChainVisit's fetcher, ChainTail, ChainLength and five test-only helpers

`src/storage/heap/heap_chain.cpp:56` - finder's severity **low**, finder's confidence **high**, slice `storage-pages`, estimated net lines removed 130

Symbols: `heap::ChainInsert`, `HoldTail`, `heap::ChainVisit`, `heap::ChainTail`, `heap::ChainLength`, `varheap::ChainLength`, `varheap::PageLiveSlots`, `varheap::PageFreeSpace`, `PageView::SlotCapacity`, `PageView::HasSpaceFor`, `storage::BumpPageEpoch`

**Claim.** heap::ChainInsert's `tail_hint` is passed only by tests (the one production caller omits it), so HoldTail's hinted walk, its retry and both write-backs never run in the server. heap::ChainVisit's `fetcher` is passed by nobody, tests included, leaving the ring branch and its long lifetime comment unreachable. heap::ChainTail, heap::ChainLength, varheap::ChainLength, varheap::PageLiveSlots, varheap::PageFreeSpace, ChainAppendResult::grew(), PageView::SlotCapacity, PageView::HasSpaceFor and storage::BumpPageEpoch are referenced only from tests/.

**Evidence as the finder read it.** grep `ChainInsert(` src: only declaration_relation.cpp:217 (6 args, no hint); tests/heap_chain_test.cpp:468,497 pass `&hint`. grep `ChainVisit(` across src tests sim fuzz: every call has 4 args; `fetcher`/`OpenScanRing` appear in no ChainVisit caller. grep ChainTail: tests/heap_chain_test.cpp only. heap ChainLength: heap_chain_test.cpp only; varheap::ChainLength: varheap_test.cpp, fixed_length_tuple_test.cpp. PageLiveSlots, PageFreeSpace (varheap), `.grew()`, SlotCapacity, HasSpaceFor, BumpPageEpoch: zero hits in src/include outside their own definition.

**Fix as the finder proposed it.** Delete the `tail_hint` parameter with HoldTail's hinted branch and the two write-backs (heap_chain.cpp:56-61,104,143; hpp:111-124,146); delete ChainVisit's `fetcher` parameter and branch (cpp:175-201; hpp:169-177); delete ChainTail, both ChainLength functions, PageLiveSlots, varheap PageFreeSpace, grew(), SlotCapacity, HasSpaceFor, BumpPageEpoch, moving any a test still wants into that test's file. Server behaviour, WAL records and lock order unchanged. Tests to trim: heap_chain_test.cpp (three hint cells, ChainTail/ChainLength uses), varheap_test.cpp, heap_page_test.cpp, page_header_test.cpp.

**Verifier, lens `dead`: survived** (confidence high, risk of the fix low). Partly survives, at 0b98bc4f. Nothing named is a persisted or wire format. Dead in production: the only src caller of ChainInsert, src/exec/declaration_relation.cpp:217, passes six arguments; `&hint` appears only at tests/heap_chain_test.cpp:468,498,515. All 18 ChainVisit calls pass four arguments, so heap_chain.cpp:192-195 is unreachable; ScanFetcher's one consumer is cabin_optimizer_exec.cpp:137. varheap::PageFreeSpace has no caller at all, tests included. The finder over-reached on four: - heap ChainTail/ChainLength: BZ-R5 keeps them by name (workorder-bz-heap-hidden-key.md:182), BZ-S2's review rejected making ChainTail test-local (:303), and heap-and-tuple.md:51 names them. - PageLiveSlots: four test files use it, and kReleasedSlotOffset is private to varheap.cpp, so it cannot move. - BumpPageEpoch: waystone_contract_test.cpp:344 and cabin_contract_test.cpp:229 use it. - varheap::ChainLength: fixed_length_tuple_test.cpp:310 also uses it.

**Fix as that verifier refined it.** Narrow the deletion to what nothing but its own tests reaches. 1. `tail_hint`: - include/kds/storage/heap/heap_chain.hpp: drop the parameter (:146) and its comment block (:111-124). - src/storage/heap/heap_chain.cpp: delete HoldTail (:51-61) and have ChainInsert call `WalkToHeldTail(store, head, head)`; drop PlaceOnTail's `tail_hint` parameter (:80) and both write-backs (:104, :143); drop the parameter at :159 and its use at :163. - tests/heap_chain_test.cpp: delete the three hint cells and their banner (:442-522): AHintedInsertMatchesTheUnhintedChainAndTracksTheTail, AStaleHintIsBehindNeverWrong, ADamagedHintFallsBackToTheHeadAndHeals. 2. ChainVisit's `fetcher`: - heap_chain.hpp: drop the parameter (:177) and its comment (:169-173). - heap_chain.cpp: drop the parameter from ChainVisitOnePage (:174) and ChainVisit (:225, :231); replace :175-201 with the plain `store.Fetch(page_id, access)` path and a one-pin comment. - Keep ScanFetcher, OpenScanRing and PlainScanFetcher (the Cabin build uses them). No test changes. 3. varheap::PageFreeSpace: delete include/kds/storage/varheap.hpp:275 and src/storage/varheap.cpp:88-91. No test changes. 4. Optional, test-only: - ChainAppendResult::grew() (varheap.hpp:319): replace tests/varheap_test.cpp:320,340 with `created_page_id != kInvalidPageId`. - PageView::HasSpaceFor (heap_page.hpp:238, heap_page.cpp:99-108): delete the cell HasSpaceForMatchesInsertOutcome (tests/heap_page_test.cpp:261). - PageView::SlotCapacity (heap_page.hpp:373-377, heap_page.cpp:255-267): drop tests/heap_page_test.cpp:113-115 and reword the comments at heap_page.hpp:383,450. Do not delete heap::ChainTail, heap::ChainLength, varheap::ChainLength, varheap::PageLiveSlots or storage::BumpPageEpoch. Removing ChainTail or heap ChainLength would reverse BZ-R5 and need the operator's word plus an edit to heap-and-tuple.md:51. No CMake entry changes. WAL records, lock order and on-disk layout are untouched.

**Tests the verifiers name.** `tests/catalog_test.cpp`, `tests/core_runtime_test.cpp`, `tests/exec_budget_test.cpp`, `tests/exec_subquery_test.cpp`, `tests/fixed_length_tuple_test.cpp`, `tests/heap_chain_test.cpp`, `tests/heap_page_test.cpp`, `tests/inner_build_fixture.hpp`, `tests/step_vm_mvcc_test.cpp`, `tests/varheap_test.cpp`

### 4.3 Duplication (5)

#### G11. Entry lookup by key is spelled seven times and erase-if-idle three times in lock_table.cpp

`src/txn/lock_table.cpp:183` - finder's severity **low**, finder's confidence **high**, slice `txn-locks`, estimated net lines removed 20

Symbols: `LockTable::AcquireInner`, `LockTable::WakeWaiters`, `LockTable::DequeueWaiter`, `LockTable::IntentionWriters`, `LockTable::DropWake`, `LockTable::ReleaseHeld`, `LockTable::WaiterCount`

**Claim.** Seven functions open-code the linear search of a partition for the entry with a given key. Three of them then repeat the same epilogue: erase the entry when it has no holder and no waiter. ReleaseHeld's own declaration comment says a second copy of that order is how a fence counter drifts, yet the entry-erase half of it exists in three copies. The waiter erase by predicate is also written three times.

**Evidence as the finder read it.** Find-by-key loops: AcquireInner 183-188, WakeWaiters 450-454, DequeueWaiter 485-487, IntentionWriters 518-523, DropWake 559-561, ReleaseHeld 583-585, WaiterCount 758-760. `if (e.holders.empty() && e.waiters.empty()) part.entries.erase(part.entries.begin() + i)`: 501-503, 571-573, 596-598. `e.waiters.erase(std::remove_if(...))`: 317-319, 498-500, 568-570.

**Fix as the finder proposed it.** Add two private statics, both called with the partition latch held: `Entry* FindEntry(Partition&, const LockKey&) noexcept` (a const overload for WaiterCount) and `void EraseIfIdle(Partition&, Entry*)`, which erases at `e - part.entries.data()` when both vectors are empty. Replace the seven loops and three epilogues with them. Latch scope, erase condition, wake order and counter movement are unchanged. Covered by tests/lock_table_test.cpp (the EntryCount and WaiterCount cells), tests/lock_wake_rig_test.cpp and tests/row_wait_wake_rig_test.cpp.

**Verifier, lens `simplify`: survived** (confidence medium, risk of the fix low). Evidence is accurate at 0b98bc4f. Seven find-by-key loops over `part.entries`, all under the partition latch, all the same `e.key == key` first-match: src/txn/lock_table.cpp:183-188, 450-454, 485-487, 518-523, 559-561, 583-585, 758-760. The idle-erase epilogue is byte-identical at 501-503, 571-573, 596-598. The two all-partition scans (665, 706) match by overlap and are correctly excluded. No site differs in match rule, latch scope or order, so the dedup is behaviour-preserving; AcquireInner's hot path keeps the same loop, inlined in one TU. Gain is modest (about 20 lines) but real: the entry-GC condition that EntryCount/WaiterCount (AO-R3's probe gate) depend on gets one definition. Finder imprecisions: the header comment at include/kds/txn/lock_table.hpp:920-925 is about release order, already single; the three waiter `remove_if`s (317, 498, 568) have different predicates and scope and must stay.

**Fix as that verifier refined it.** include/kds/txn/lock_table.hpp, private section after `struct Partition` (line 907): declare two statics, both documented "caller holds the partition latch": `static Entry* FindEntry(Partition& part, const LockKey& key) noexcept;` `static void EraseIfIdle(Partition& part, Entry* e);` src/txn/lock_table.cpp: define them above AcquireInner. FindEntry is the existing first-match loop returning `&e` or nullptr. EraseIfIdle is `if (e->holders.empty() && e->waiters.empty()) part.entries.erase(part.entries.begin() + (e - part.entries.data()));`. Replace, keeping every comment, latch scope and statement order: - AcquireInner 182-188: `Entry* entry = FindEntry(part, key);` - WakeWaiters 450-454: `if (Entry* e = FindEntry(part, key)) for (Tenant& w : e->waiters) FlipSlot(w, kick);` - DequeueWaiter 485-504: `if (Entry* e = FindEntry(part, key)) { flip loop; waiters remove_if; EraseIfIdle(part, e); }` - IntentionWriters 517-523: `Entry* entry = FindEntry(part, relation);` - DropWake 559-575: `Entry* e = FindEntry(part, key); if (e == nullptr) return;` then the remove_if by slot, then `EraseIfIdle(part, e);` - ReleaseHeld 583-600: `if (Entry* e = FindEntry(part, held.key)) { holder-erase loop; EraseIfIdle(part, e); }`. Keep the "table measures live borrows" comment, moved onto EraseIfIdle. Leave WaiterCount (758-760) as is: a const overload would re-duplicate the loop for a three-line probe. Do not fold the three waiter `remove_if`s. Do not touch FenceCoversKey or ConflictingOverlap.

**Tests the verifiers name.** `tests/ddl_fence_rig_test.cpp`, `tests/fk_cross_core_rig_test.cpp`, `tests/lock_family_test.cpp`, `tests/lock_release_before_sync_rig_test.cpp`, `tests/lock_table_test.cpp`, `tests/lock_wake_rig_test.cpp`, `tests/read_borrow_rig_test.cpp`, `tests/row_wait_wake_rig_test.cpp`

#### G12. The three row compensations are written twice, in live Abort and in recovery undo

`src/txn/recovery_undo.cpp:215` - finder's severity **low**, finder's confidence **high**, slice `txn-mvcc-undo`, estimated net lines removed 45

Symbols: `RecoveryUndo::Apply`, `TransactionManager::Compensate`, `ReleaseVarHeapSlot`

**Claim.** RecoveryUndo::Apply (recovery_undo.cpp:215-277) and TransactionManager::Compensate's switch (manager.cpp:504-563) carry the same three arms: RetireSlot + SLOT_RETIRE, OverwriteTuple + HEAP_OVERWRITE, ClearDeleteMark + HEAP_DELETE_UNMARK. Each encodes the same payload struct, appends under the aborting transaction's id and stamps the page. varheap_release.hpp exists because the fourth arm had this problem ('three of them and they must not drift'), and manager.cpp:549-553 records a drift bug in exactly these arms (the unmark logged as a mark until 2026-08-11).

**Evidence as the finder read it.** recovery_undo.cpp:216-230 vs manager.cpp:505-520 (SlotRetirePayload{slot}, RecordSpec{kSlotRetire, txn, page}); :232-251 vs :522-540 (HeapWritePayload{prior_trx_id, prior_undo_ptr, slot, len}, kHeapOverwrite); :253-270 vs :542-562 (HeapDeleteUnmarkPayload, kHeapDeleteUnmark). The only differences are the unlogged exit (`break` vs `return OK`) and `std::span(buf).first(n.value())` vs whole `buf`, which are equal because the buffer is sized kHeapWriteFixedSize + image.

**Fix as the finder proposed it.** Add one helper beside ReleaseVarHeapSlot, e.g. `Status CompensateRowWrite(PageStore&, WalManager*, txn_id, page_id, heap::PageView&, slot, UndoRecordType, prior_trx_id, prior_undo_ptr, std::span<const std::byte> image)`, holding the three arms. RecoveryUndo::Apply calls it and bumps compensations_; TransactionManager::Compensate maps TrailAction to the type and calls it after its identity check and locator step. Same page mutations, same records, envelopes and stamps. Covered by tests/recovery_undo_test.cpp (AnInsertsSlotIsRetired, AnOverwriteIsRestoredByteForByte, ADeleteMarkIsCleared, RunningTwiceIsAByteForByteNoOp) and tests/txn_manager_test.cpp (RollbackRestoresTheBytesAnOverwriteReplaced, RollbackClearsTheMarkADeleteSet, RollbackRetiresTheSlotAnInsertTook).

**Verifier, lens `simplify`: survived** (confidence high, risk of the fix low). Confirmed at 0b98bc4f. src/txn/recovery_undo.cpp:216-270 and src/txn/manager.cpp:505-562 are the same three arms: same PageView call, same `wal_ == nullptr` skip after the page mutation, same payload struct and encoder, same RecordSpec{type, aborting txn id, page_id}, same StampPageLsn. The differences are inert: `break` then `++compensations_` vs `return`, and `std::span(buf).first(n.value())` vs `buf`, equal because EncodeHeapWrite returns kHeapWriteFixedSize + tuple.size() (src/wal/payload.cpp:201,218), the buffer's size. Both members are `wal::WalManager*` and `storage::PageStore&`; both images are `std::vector<std::byte>`. Rollback and mount only, so no hot-path cost. Worth it: manager.cpp:549-553 records a drift bug in exactly these arms, manager.cpp:584-586 states recovery was meant to reuse the path, and varheap_release.hpp:13-24 is the precedent. The finder's single helper is imprecise: the unknown-type Corruption messages differ (recovery_undo.cpp:274-276 vs manager.cpp:565), so they must stay with the callers.

**Fix as that verifier refined it.** Add include/kds/txn/row_compensation.hpp and src/txn/row_compensation.cpp (one line in the root CMakeLists.txt beside src/txn/varheap_release.cpp, line 69), namespace kds::txn, with three free functions rather than one switch, so each caller keeps its own switch and its own unknown-type Corruption message: - Status CompensateInsert(storage::PageStore&, wal::WalManager*, std::uint64_t txn_id, PageId, heap::PageView&, std::uint16_t slot): RetireSlot, then if wal is non-null EncodeSlotRetire, Append kSlotRetire, StampPageLsn. - Status CompensateOverwrite(..., std::span<const std::byte> image, std::uint64_t prior_trx_id, std::uint64_t prior_undo_ptr): OverwriteTuple, then EncodeHeapWrite, Append kHeapOverwrite, StampPageLsn. - Status CompensateDeleteMark(..., prior_trx_id, prior_undo_ptr): ClearDeleteMark, then EncodeHeapDeleteUnmark, Append kHeapDeleteUnmark, StampPageLsn. Each keeps the exact order: page mutation first, `wal == nullptr` returns OK after it, the envelope carries the caller's txn_id. Move into the new file the 'aborting transaction's id, not kNoTxnId' comment and the HEAP_DELETE_UNMARK 2026-08-11 comment (manager.cpp:549-553). RecoveryUndo::Apply (recovery_undo.cpp:215-277): each case becomes `if (Status s = CompensateX(store, wal_, txn_id, page_id, view, slot, ...); !s.ok()) return s; break;`. Keep the kInvalid/default arm and the trailing `++compensations_` unchanged. TransactionManager::Compensate (manager.cpp:504-565): each case becomes `return CompensateX(store_, wal_, trx_id, page_id, page, slot, ...);`. Keep the var-heap arm, the identity check, the locator step, the catalog comment and the final `Status::Corruption("trail entry with an unknown action")` unchanged. Do not reuse exec::LogSlotRetire or exec::LogHeapWrite (src/exec/wal_row_log.cpp:111): txn/ sits below exec/. No on-disk, WAL or message change.

**Tests the verifiers name.** `tests/assertion_wal_test.cpp`, `tests/backup_restore_test.cpp`, `tests/crash_point_test.cpp`, `tests/insert_wal_test.cpp`, `tests/mount_recovery_test.cpp`, `tests/recovery_undo_test.cpp`, `tests/sorted_leaf_crash_test.cpp`, `tests/txn_manager_test.cpp`, `tests/varheap_carry_crash_test.cpp`, `tests/wal_recovery_test.cpp`

#### G13. The undo record's tail fields are encoded and decoded by two parallel codecs

`src/txn/undo_page.cpp:196` - finder's severity **low**, finder's confidence **high**, slice `txn-mvcc-undo`, estimated net lines removed 25

Symbols: `ReadRecordHeader`, `WriteRecordHeader`, `EncodeUndoRecordTail`, `DecodeUndoRecordTail`

**Claim.** ReadRecordHeader/WriteRecordHeader (undo_page.cpp:18-50) and EncodeUndoRecordTail/DecodeUndoRecordTail (:196-276) each copy the same eight fields, target_page_id through tuple_key, one at page-relative offsets and one at offsets minus kUndoRecordTailOffset. Redo rebuilds page bytes by decoding with one codec and writing with the other, so the two lists must agree field for field. The file's own header describes this class of drift for the type predicate, when kVarHeapAppend was added to one list and not the other.

**Evidence as the finder read it.** undo_page.cpp:24-32 and :41-49 copy target_page_id, target_slot, image_len, type, flags, reserved, txn_prev_undo_ptr, tuple_key at `p + kUndoRec*Offset`; :213-232 and :251-267 copy the same eight at `p + (kUndoRec*Offset - kUndoRecordTailOffset)`. wal/redo.cpp:171-187 decodes the tail then calls UndoPageWriteAt, which calls WriteRecordHeader.

**Fix as the finder proposed it.** Add two file-local helpers, ReadTailFields(const std::byte* tail, UndoRecordFields&) and WriteTailFields(std::byte* tail, const UndoRecordFields&), using tail-relative offsets. ReadRecordHeader and WriteRecordHeader copy the two link fields and call the helper at `p + kUndoRecordTailOffset`; EncodeUndoRecordTail and DecodeUndoRecordTail call it at `p`, with image_len set as today. Byte-identical page and WAL images. Covered by tests/undo_page_test.cpp, tests/undo_log_test.cpp, tests/wal_recovery_test.cpp.

**Verifier, lens `simplify`: survived** (confidence medium, risk of the fix low). Confirmed at 0b98bc4f. src/txn/undo_page.cpp:24-32 and :41-49 copy the same eight fields, in the same order and sizes, as :213-232 and :251-267; only the base differs (kUndoRecordTailOffset = 16, include/kds/txn/undo_page.hpp:366). The one real difference: EncodeUndoRecordTail writes image_len from image.size() (:212, :217), not from fields. Redo depends on the two lists agreeing: src/wal/redo.cpp:176-187 decodes the tail, then UndoPageWriteAt calls WriteRecordHeader (undo_page.cpp:292). The header claims "one encoder and one decoder ... cannot disagree" (undo_page.hpp:360-362), which the page codec makes untrue. Existing guards are partial: static_assert(kUndoRecordTailHeaderSize == 28) (hpp:371) pins size, not the memcpy list; tests/undo_log_test.cpp:411-418 compares bytes, but that file never sets tuple_key or txn_prev_undo_ptr. The change is byte-identical, keeps every Status and message, and file-local helpers inline. It matches the file's own precedent (CheckRecord :52-54). Gain is modest (about 20 lines net); severity low.

**Fix as that verifier refined it.** Only src/txn/undo_page.cpp changes; no header, format or signature change. 1. In the anonymous namespace, above ReadRecordHeader, add two helpers taking a pointer to the record's +16 (the tail's start): - `void ReadTailFields(const std::byte* tail, UndoRecordFields& r)` - `void WriteTailFields(std::byte* tail, const UndoRecordFields& r)` Each memcpy's the eight fields target_page_id, target_slot, image_len, type, flags, reserved, txn_prev_undo_ptr, tuple_key at `tail + (kUndoRecXOffset - kUndoRecordTailOffset)`, field-wise (rules.md #2; the struct is padded, so no block copy). Move the "RV10's two" comment (now at :224-228) onto WriteTailFields. 2. ReadRecordHeader (:18-34): keep `UndoRecordFields r{}` and the two link memcpy's (prior_trx_id, prior_undo_ptr); replace the other eight with `ReadTailFields(p + kUndoRecordTailOffset, r)`. 3. WriteRecordHeader (:36-50): keep the two link memcpy's; replace the other eight with `WriteTailFields(p + kUndoRecordTailOffset, r)`. 4. EncodeUndoRecordTail (:196-236): keep both size checks and their messages verbatim. Replace :212-232 with `UndoRecordFields written = fields; written.image_len = static_cast<std::uint16_t>(image.size()); WriteTailFields(out.data(), written);` (the same idiom UndoPageAppend uses at :186-188). Keep the image memcpy at `out.data() + kUndoRecordTailHeaderSize`. The finder's "with image_len set as today" must be this copy, or a separate image_len parameter, since `fields` is const and its image_len is ignored by contract (undo_page.hpp:376-378). 5. DecodeUndoRecordTail (:238-276): keep the short-tail check, `DecodedUndoRecord out{}` (links stay zero, as today) and the comment that the links are not in these bytes. Replace :251-267 with `ReadTailFields(tail.data(), out.fields)`. Keep the length-mismatch check and the subspan unchanged. Optional hardening, not required for the dedup: set non-zero tuple_key and txn_prev_undo_ptr in tests/undo_log_test.cpp's APageRebuiltFromItsRecordsAloneMatchesTheLivePage so its byte compare covers those two fields.

**Tests the verifiers name.** `tests/mount_recovery_test.cpp`, `tests/recovery_undo_test.cpp`, `tests/undo_log_test.cpp`, `tests/undo_page_test.cpp`, `tests/wal_analysis_test.cpp`, `tests/wal_payload_test.cpp`, `tests/wal_recovery_test.cpp`, `tests/wal_redo_test.cpp`

#### G14. WalStream::ScanTail re-implements ScanLog's per-segment walk instead of calling ScanLogToEnd

`src/wal/stream.cpp:184` - finder's severity **low**, finder's confidence **high**, slice `wal-write`, estimated net lines removed 35

Symbols: `WalStream::ScanTail`, `ScanLog`, `ScanLogToEnd`, `ValidateSegmentHeader`

**Claim.** ScanTail reads the header, validates it, reads the body, walks a RecordReader, stops at PAD and derives (resume LSN, sealed). ScanLog's loop body does the same steps for the same segment, and the two must agree: the scanner's comment says its sealed-last-segment end is "exactly where WalStream::ScanTail leaves append_lsn_". log_scanner.hpp already documents ScanLogToEnd as "WalStream::Open's resume", but Open does not use it. stream.cpp already includes log_scanner.hpp.

**Evidence as the finder read it.** stream.cpp:184-228 against log_scanner.cpp:118-152 (header read and ValidateSegmentHeader, body ReadAt, RecordReader loop, PAD break) and 154-190 (unsealed end, sealed last segment gives start + segment_size); log_scanner.hpp:121-125; ScanOutcome carries end_lsn and sealed (log_scanner.hpp:73-80). tests/wal_log_scanner_test.cpp:495 already calls ScanLogToEnd from `(end-1)*segment_size + kSegmentHeaderSize`.

**Fix as the finder proposed it.** Replace ScanTail's body with `auto out = ScanLogToEnd(*device_, core_id_, segment_no * segment_size_ + kSegmentHeaderSize); if (!out.ok()) return out.status();` and store out.value().end_lsn into append_lsn_ and flushed_lsn_, out.value().sealed into sealed_, ring_used_ = 0. Same results for an unsealed, PAD-sealed, exactly-full and torn last segment, and the same Corruption statuses (ValidateSegmentHeader is shared, ReadAt errors pass through). Covered by tests/wal_stream_test.cpp Reopen* cells (lines 407-490, 587) and tests/wal_log_scanner_test.cpp.

**Verifier, lens `simplify`: survived** (confidence high, risk of the fix low). Not refuted: in worktree `audit-core12-slices` at `0b98bc4f` the two walks are equivalent for ScanTail's one call (src/wal/stream.cpp:78, last segment only). - ScanLog's argument refusals (src/wal/log_scanner.cpp:41-88) are unreachable: Open already refuses segment_size < kMinSegmentSize (stream.cpp:59), kSegmentHeaderSize 4096 is 8-aligned, and end-1 >= first_segment on both devices (src/wal/file_log_device.cpp:283-296; DetachBelow never reaches end). - Same two ReadAt calls in the same order, same ValidateSegmentHeader, so the same statuses (log_scanner.cpp:118-135 vs stream.cpp:187-207). - Unsealed last segment returns end_lsn with sealed=false, because sealed_by_exhaustion needs segment_no+1 < end_segment (log_scanner.cpp:176-180); the exactly-full case matches. PAD-sealed gives start+segment_size (190-193). - header_block_ is not relied on afterwards: EncodeSegmentHeader memsets it (src/wal/record.cpp:226). Only cost: one std::function call per record at mount, not measured. The gain is real: about 35 duplicated lines go, and log_scanner.hpp:121-125 becomes true.

**Fix as that verifier refined it.** In src/wal/stream.cpp, keep WalStream::ScanTail(std::uint64_t segment_no) with its name and signature (called at stream.cpp:78, declared at include/kds/wal/stream.hpp:420) and replace its body (lines 185-228) with: auto scanned = ScanLogToEnd(*device_, core_id_, segment_no * segment_size_ + kSegmentHeaderSize); if (!scanned.ok()) return scanned.status(); const Lsn resume = scanned.value().end_lsn; append_lsn_.store(resume, std::memory_order_relaxed); flushed_lsn_.store(resume, std::memory_order_relaxed); ring_used_.store(0, std::memory_order_relaxed); sealed_.store(scanned.value().sealed, std::memory_order_relaxed); return Status::OK(); Do not touch header_block_ (StartSegment still uses it), ScanLog, ScanLogToEnd or ValidateSegmentHeader. No new include is needed: stream.cpp:12 already includes log_scanner.hpp. Comment-only follow-ups so the text stays true: - include/kds/wal/log_scanner.hpp:55 ("as WalStream::ScanTail does") and :62-66 ("Shared by this scanner and WalStream::ScanTail"): ScanTail now reaches both through the scanner. - src/wal/log_scanner.cpp:188-190 may stay as written. - Put a one-line comment in ScanTail saying the last segment's (end, sealed) is the scanner's answer, so the append path and recovery cannot disagree. The finder's claim that the statuses are identical holds only because ScanLog's InvalidArgument and Corruption argument checks are unreachable from Open. That depends on Open's segment-size checks at stream.cpp:59-68 staying ahead of the call.

**Tests the verifiers name.** `tests/wal_log_scanner_test.cpp`, `tests/wal_recycle_premise_test.cpp`, `tests/wal_shared_stream_test.cpp`, `tests/wal_stream_test.cpp`

#### G15. The redo writers re-implement the append arithmetic their sibling writers already have (RedoWriteTuple vs InsertTupleAt, PageWriteAt vs PageAppend)

`src/storage/heap/heap_page.cpp:415` - finder's severity **low**, finder's confidence **high**, slice `storage-pages`, estimated net lines removed 45

Symbols: `PageView::RedoWriteTuple`, `PageView::InsertTupleAt`, `varheap::PageWriteAt`, `varheap::PageAppend`

**Claim.** PageView::RedoWriteTuple's append arm is a line-for-line copy of InsertTupleAt at `at == nr_slots`: the same space check and message, tuple header writes, slot write and header bump. varheap::PageWriteAt's append arm is the same copy of PageAppend. Two persisted-layout writers each exist twice, so a layout change must be made in both or redo diverges from the live format; redo.cpp's ApplyBtreeInsert already calls InsertTupleAt directly.

**Evidence as the finder read it.** heap_page.cpp:415-449 vs heap_page.cpp:143-188 (identical `needed`/`avail`, "heap page has no room for this tuple", new_upper, five header memcpys, WriteSlot, nr_slots/lower/upper bump); varheap.cpp:181-197 vs varheap.cpp:108-127 (identical `needed`/`avail`, "var-heap page has no room for this value", new_upper, WriteSlot, header bump). redo.cpp:318 `view.InsertTupleAt(slot, ...)` shows the direct call is already the replay idiom.

**Fix as the finder proposed it.** RedoWriteTuple: after the `slot_idx < h.nr_slots` arm, `auto placed = InsertTupleAt(slot_idx, payload, trx_id, undo_ptr); return placed.ok() ? Status::OK() : placed.status();` (at == nr_slots moves zero directory bytes; the size and trx checks repeat with the same messages). PageWriteAt: after the re-application arm, `auto placed = PageAppend(page, value); return placed.ok() ? Status::OK() : placed.status();`. Same bytes, same codes and messages. Tests: tests/wal_redo_test.cpp (RedoWriteTuple cells, VarHeapWriteAtTest), heap_page_test.cpp, varheap_test.cpp.

**Verifier, lens `simplify`: survived** (confidence high, risk of the fix low). On worktree `audit-core12-slices` at `0b98bc4f` the finding holds and the change is behaviour-preserving. `RedoWriteTuple`'s append arm (src/storage/heap/heap_page.cpp:415-449) is `InsertTupleAt` (133-188) at `at == nr_slots`: same OutOfSpace message, same header memcpys, slot write and header bump. `InsertTupleAt`'s payload/trx/`at > nr_slots` refusals were already passed at 386-401 with identical text, and its memmove (161-163) has length 0. `PageWriteAt`'s append arm (src/storage/varheap.cpp:181-197) is `PageAppend` (108-127). `PageAppend`'s differently worded `kMaxValueSize` refusal (100-105) is unreachable behind 132-136, and its slot is `h.nr_slots == slot`. Both have one caller each, redo only (src/wal/redo.cpp:119, 195), so there is no hot-path cost; redo.cpp:318 already replays through `InsertTupleAt`. No WAL, latch or format change. The gain is modest (about 45 lines, one layout writer per page type) but real, and undo_page.cpp:52-54 shares code for the same reason.

**Fix as that verifier refined it.** 1. src/storage/heap/heap_page.cpp, `PageView::RedoWriteTuple`: delete lines 415-449 (from the comment "Append. Identical arithmetic to InsertTuple..." through `return Status::OK();`) and replace with: // Append: slot_idx == nr_slots, checked above, so InsertTupleAt moves no directory entry and returns slot_idx. auto placed = InsertTupleAt(slot_idx, payload, trx_id, undo_ptr); return placed.ok() ? Status::OK() : placed.status(); Keep everything above it unchanged: the two argument checks (386-391), the `slot_idx > nr_slots` Corruption and the `slot_idx < nr_slots` re-application arm. Those must stay ahead of the call, because `InsertTupleAt` at `at < nr_slots` shifts the directory instead of overwriting and at `at > nr_slots` answers InvalidArgument, not Corruption. 2. src/storage/varheap.cpp, `PageWriteAt`: delete lines 181-197 (from `const std::size_t needed` through `return Status::OK();`) and replace with: // Append: slot == nr_slots, checked above, which is the slot PageAppend takes. auto placed = PageAppend(page, value); return placed.ok() ? Status::OK() : placed.status(); Keep the `kMaxValueSize` check (132-136, its shorter message is the one a redo caller sees), the page-type guard, the `slot > nr_slots` Corruption and the re-application arm unchanged and ahead of the call. 3. Comment only, include/kds/storage/heap/heap_page.hpp:421-424: the sentence "InsertTuple() cannot be used for this..." should say that the append case delegates to `InsertTupleAt` once `slot == nr_slots` is proven. No signature change, no caller change.

**Tests the verifiers name.** `tests/heap_page_test.cpp`, `tests/mount_recovery_test.cpp`, `tests/recovery_undo_test.cpp`, `tests/varheap_carry_crash_test.cpp`, `tests/varheap_lifetime_test.cpp`, `tests/varheap_test.cpp`, `tests/wal_recovery_test.cpp`, `tests/wal_redo_test.cpp`

## 5. Findings no verifier refuted, but not every verifier answered (49)

A verifier that did not return leaves its finding unjudged, which is not
a pass. These are one reader's `[source-read]` claim each, as written on
2026-11-14. **Every one has a verdict since 2026-11-17** - sections 9, 10
and 11 - and a verdict there overrides the finder's text here: several
scenarios below are refuted or narrowed, and two fixes are replaced.

#### G16. Recovery refuses the mount for any loser with more than 2^20 undo records

`src/txn/recovery_undo.cpp:288` - finder's severity **critical**, finder's confidence **high**, slice `txn-mvcc-undo`

Symbols: `RecoveryUndo::RollBackOne`, `kMaxUndoTxnChainLength`, `TransactionManager::AppendUndo`, `CommandDispatcher::DeclaredWriteBorrow`

**Claim.** RollBackOne counts every record of a loser's txn_prev_undo_ptr chain and returns Corruption past kMaxUndoTxnChainLength (1u << 20, recovery_undo.hpp:81) as a cycle guard. Nothing bounds a transaction's undo records: UPDATE and DELETE append one per row, and a statement with no WHERE or a tuple-key range declares one coarse Range borrow, so max_locks_per_txn does not cap it. An autocommit statement has no lifetime ceiling. Live Abort walks the in-memory trail with no cap, so recovery is stricter than the live path. The walk restarts from the same head on every mount, so the refusal is permanent.

**Evidence as the finder read it.** recovery_undo.cpp:286-293 `if (++steps > kMaxUndoTxnChainLength) return Status::Corruption(... "it does not terminate")`. command_dispatcher.cpp:10503 (UPDATE) and :12973 (DELETE) call AppendUndo per row; :11509 `if (where.empty()) return LockKey::Range(access.oid, 0, kIdSpaceEnd)` and :12891 skips the per-row borrow when `declared`. manager.cpp:587 Abort loops the trail uncapped. wal/recovery.cpp:103-106 returns the undo failure to the mount. grep kMaxUndoTxnChainLength: only recovery_undo.{hpp,cpp}; the only cell is RecoveryUndoTest.AChainThatDoesNotTerminateIsCorruptionRatherThanAHang (a self-link).

**Failure scenario.** Table t holds 2,000,000 rows. Autocommit `UPDATE t SET flag = 0` (or `DELETE FROM t`) runs; the process is killed after row 1,048,577 is written and before TXN_COMMIT is durable. At mount, analysis classifies the transaction a loser, RollBackOne compensates 1,048,576 records, then returns Corruption 'chain exceeded 1048576 records; it does not terminate'. The mount fails, and fails identically on every retry: the volume cannot be opened though nothing is damaged.

**Fix as the finder proposed it.** Replace the step cap with an exact cycle detector (Brent: keep an anchor pointer, refuse when `ptr == anchor`, re-anchor at each power-of-two step count). A self-linked or cyclic chain is still Corruption; a long acyclic chain is rolled back. Delete kMaxUndoTxnChainLength. Add a recovery_undo_test cell with a chain longer than 2^20 (kInsert records over never-redone slots keep it cheap). Covered today by tests/recovery_undo_test.cpp and tests/mount_recovery_test.cpp.

#### G17. Ring-sized ASSERT_SNAPSHOT chunks fail-stop the shared log at cores > 1

`src/wal/checkpointer.cpp:115` - finder's severity **high**, finder's confidence **medium**, slice `wal-recover`

Symbols: `LogAssertionSnapshot`, `CutRun`, `Checkpointer::LogAssertionSnapshots`, `AssertionSnapshotFits`, `WalManager::usable_payload_bytes`, `WalManager::AppendThrough`

**Claim.** `LogAssertionSnapshot` cuts a cabin's run against `wal.usable_payload_bytes()`, which is the whole ring (1 MiB less the header). `CutRun` fills each chunk greedily, so every chunk but the last needs an empty ring. `LogBegin` 90 lines above bounds its record by `kLargestSplitRecord` for exactly this reason (commit cfb284f8, review B1: a ring-sized record fits only an empty ring, and other cores refill it during the drains, which end in fail-stop). The snapshot path, the registry's budget and the admission door were not given the same bound.

**Evidence as the finder read it.** checkpointer.cpp:27-28 (LogBegin's bound and its comment at 20-25) against :115 and :175 (`usable_payload_bytes()`); CutRun :89-93 fills to `budget`. stream.cpp:399-403 refuses `OutOfSpace` when `ring_capacity_ - used < total`. manager.cpp:388-406: four `Flush()`+retry rounds, then `stream_->FailStop`. stream.cpp `Flush()` (~:425-470) swaps the ring under the latch and does its `pwrite` unlatched, so peers append meanwhile. A group is 24 + key bytes (payload.hpp:803, 836). tests/assertion_recover_test.cpp `ACabinPastOneRingOfHeadersIsCutToChunksTheRingCanStage` is single-threaded.

**Failure scenario.** cores = 2, one assertion with about 30,000 groups (over 1 MiB of headers). Core 0's cadence checkpoint reaches Start -> LogAssertionSnapshots -> Append(chunk 0, total about ring_capacity). The ring holds other records, so OutOfSpace; each of the four drains empties the ring and writes unlatched while core 1 appends a statement's records into the fresh ring, so each retry is refused. manager.cpp:405 fail-stops the instance's one log: every write on every core is refused until a restart, and the next run's checkpoint repeats it. CREATE ASSERTION's publish (assertion_catalog.cpp:375) takes the same path.

**Fix as the finder proposed it.** One budget helper, `min(wal.usable_payload_bytes(), kLargestSplitRecord - kRecordHeaderSize)`, used at checkpointer.cpp:27, :115, :175 and for `SetRecordBudget` (command_dispatcher.hpp:728) so the admission door and the writer agree. No format change: the reader takes any chunking by `chunk_count`. Add a two-appender cell beside `ACabinPastOneRingOfHeadersIsCutToChunksTheRingCanStage`; existing cover is that cell, `ManyGroupsChunkAcrossRecordsAndAllOfThemComeBack` and `CheckpointerTest.ADirtyTableLargerThanOneRecordIsCutAndStillCoveredWhole`.

#### G18. A region cut during its first map flush keeps a durable headerless map the re-created region never clears

`src/storage/device_page_store.cpp:132` - finder's severity **high**, finder's confidence **medium**, slice `storage-pool`

Symbols: `DevicePageStore::LoadRegionIfPresent`, `DevicePageStore::EnsureRegionResident`, `DevicePageStore::StageMapsLocked`, `DevicePageStore::IsHeaderlessLocked`, `DevicePageStore::FlushMaps`

**Claim.** The map write order syncs a region's headerless map before its free map. For a region whose free map never reached the device, a cut after that sync leaves headerless bits beside an all-zero free-map page. LoadRegionIfPresent answers "absent" before reading the headerless page (132), EnsureRegionResident re-creates the region with `headerless_map == nullptr` (258), and no flush rewrites the stale page (530 needs a resident map). Once the new free map is durable, the next mount loads the stale bitmap, and its clear-on-load (164-174) spares every id the free map now calls allocated. page.md section 5 says the next mount clears such bits.

**Evidence as the finder read it.** device_page_store.cpp:132 `if (RawPageType(view) == kInvalid) return Status::OK();` precedes the headerless load at 138-153. 258-272: fresh `MapRegion pages;`, no read of the device's headerless page. 530: `if (pages.headerless_dirty && pages.headerless_map != nullptr)`. 167-173 clears only `headerless && !free`. Consumers of the stale bit: 1104 (no checksum verify), 2082 StampIfHeadered skip, 1845 and 2103 (both WAL gates skipped), 1663 (FreePage Corruption). tests/map_write_order_test.cpp `Build` syncs region 0's free map before every cut; AHeaderlessBitWhoseFreeBitWasLostIsClearedAtMount covers only an existing free map.

**Failure scenario.** The file grows into region r>=1; a Waystone directory page X is created there before r's first map flush; power is cut after FlushMaps' step-2 sync and the free-map write is lost. Mount: r absent. The cursor re-creates r and reissues X to a heap or btree page; a checkpoint writes r's free map. Next mount: X's stale headerless bit loads with its free bit set, so IsHeaderless(X): its reads skip the checksum, its writebacks skip the stamp and both WAL gates - X can reach the device ahead of its log records - and a later DROP's FreePage(X) answers Corruption.

**Fix as the finder proposed it.** In EnsureRegionResident's creation arm (its device work already runs outside the map hold), read the region's headerless-map page; if it is addressable and not all-zero, give the new region a freshly formatted empty headerless map with its id's free bit set, `dirty` and `headerless_dirty` true, counting two pages on insert and setting `any_headerless_` under the hold. The region's first flush then overwrites the stale bitmap and syncs before any free bit lands. Add a map_write_order cell: zero free-map page plus a headerless page carrying a bit; reissue the id headered, Sync, reopen, expect `!IsHeaderless(id)`.

#### G19. Leaf-chain cycle guard (2^20 pages) acts as a capacity limit: a relation or index past 8 GiB of leaves answers every whole walk with Corruption

`include/kds/storage/visit.hpp:55` - finder's severity **high**, finder's confidence **high**, slice `storage-trees`

Symbols: `kMaxPageWalkLength`, `CheckPageWalkBudget`, `BtreeVisitFrom`, `BtreeLeafCount`, `IndexVisitFrom`, `IndexLeafCount`, `LeafCursor::Step`

**Claim.** `kMaxPageWalkLength = 1u << 20` is spent by every next-leaf loop over a user relation or index: BtreeVisitFrom, BtreeLeafCount, IndexVisitFrom, IndexLeafCount, and the callers' own loops. The counter spans the whole walk, not a slice, so leaf 1,048,577 is refused `Corruption ... page links are cyclic or corrupt`. The volume ceiling is 2^31 pages (16 TiB), and heap-and-tuple.md 3.1 bounds only catalog chains by this number. visit.hpp's comment assumes no relation exceeds 8 GiB. Healthy data is reported as corrupt.

**Evidence as the finder read it.** visit.hpp:50-55 ("Far above any real relation (2^20 pages = 8 GiB)"), 62-67. btree.cpp:1297-1301, 1364-1368. index_tree.cpp:599-604, 657-661. step_vm.cpp:2026-2030 (`for (std::uint32_t pages = 0;; ++pages)` across slices). leaf_cursor.hpp:36-40 ("The chain's walk budget is the whole walk's, not a slice's"). command_dispatcher.cpp:7440-7443. fk_check.cpp:347. common.hpp:30 `kMaxPageCount = 1u << 31`. heap-and-tuple.md:56 names catalog chains only. grep of docs/ for 2^20 / 8 GiB finds no relation-size limit; known-gaps.md:1633-1640 covers only sys.access_stats.

**Failure scenario.** Table t with 200-byte rows (36 per leaf) passes 37.7M rows = 2^20 leaves. `CREATE INDEX i ON t(c)`: LeafCursor::Step reaches walked_ == 1048576 and returns Corruption, so the index can never be built. A `SELECT` with no tuple-key bound (step_vm.cpp:2027), a parent DELETE's reverse FK walk (fk_check.cpp:347 -> btree.cpp:1298), CREATE ASSERTION / TRANSITION builds and a Cabin build fail the same way - below the 100M row-touch budget, which would have answered ResourceExhausted.

**Fix as the finder proposed it.** Bound a leaf chain by the volume's page count, which no chain of distinct pages can exceed: in visit.hpp add `kMaxLeafWalkLength = kMaxPageCount` (fits the uint32 counters) and a `limit` parameter on CheckPageWalkBudget defaulting to kMaxPageWalkLength, so catalog chains keep 2^20 as the spec says. Pass the leaf limit at btree.cpp:1298, step_vm.cpp:2027, leaf_cursor.hpp:40, command_dispatcher.cpp:7441, cabin_optimizer_exec.cpp:153, index_ddl.cpp:483; replace the hand-spelled guards at btree.cpp:1364 and index_tree.cpp:599, 657 with the helper. No test exercises the bound on a tree (tests/btree_test.cpp walk cells, index_tree_test.cpp, walk_slice_rig_test.cpp walk short trees); add a cyclic-sibling cell.

#### G20. A rolled-back CREATE TABLE ... REFERENCES leaves an orphan sys.fkeys row that refuses every DELETE and DROP of the parent

`src/catalog/catalog.cpp:3804` - finder's severity **high**, finder's confidence **medium**, slice `catalog-2`

Symbols: `Catalog::CreateForeignKey`, `Catalog::InitTableAccess`, `CommandDispatcher::CheckNoChildrenBeforeDelete`

**Claim.** CreateForeignKey inserts its row at kBootstrapXid and reports no CatalogRowRef, so it is never on the transaction's trail. ROLLBACK retires the child's sys.objects/tables/columns rows and leaves the sys.fkeys row. InitTableAccess(parent) then lists the dead child in fkeys_in (2770), and the reverse check opens it. ddl-transactional.md says the row "stays" but records no consequence, and the first audit dropped it as "stated". Mount undo of the same loser does retire the row, because the DDL undo hook is installed and writes a kInsert undo record for it; so ROLLBACK and crash recovery leave different catalogs.

**Evidence as the finder read it.** catalog.cpp:3804 `InsertRow(wal_, ddl_undo_hook_, store_, kCatalogPageFkeys, row, kBootstrapXid)` - no trx_id, no `where`. command_dispatcher.cpp:5281-5284 comment: "What the abort does NOT take back is any sys.fkeys row". command_dispatcher.cpp:4786-4788 `for (fk : parent.fkeys_in) { auto child = catalog_.InitTableAccess(fk.rel_oid); if (!child.ok()) return child.status();`. command_dispatcher.cpp:3757-3763 DROP TABLE refuses on any sys.fkeys row with parent_rel_oid == oid. NoteDdlRows (7891) compensates only scope.written. txn/recovery_undo.cpp:143-165 retires a catalog kInsert by identity. CreateCabin got trx_id/where for exactly this reason (catalog.hpp:1075-1079; dispatcher 5324-5329). No sys.fkeys/REFERENCES entry in known-gaps.md.

**Failure scenario.** CREATE TABLE p(id int64, v int64); INSERT INTO p VALUES (1,1); BEGIN; CREATE TABLE c(id int64, pid int64 REFERENCES p); ROLLBACK; DELETE FROM p WHERE id = 1 -> ERR NotFound "no sys.tables row for this oid" (GetSysTableRow of the retired child). DROP TABLE p -> "is referenced by a foreign key on 'oid=N'; drop the referencing relation first". Both forever: no statement names or removes the orphan row. A deadlock victim or the 60 s lifetime sweep rolling back such a transaction does the same.

**Fix as the finder proposed it.** Give CreateForeignKey `std::uint64_t trx_id` and `CatalogRowRef* where`, as CreateCabin has: `InsertRow(wal_, ddl_undo_hook_, store_, kCatalogPageFkeys, row, trx_id, where)`, then set where->oid = row.fk_id and where->rel_oid = kSysFkeysTable (on failure too, as InsertCabinRow does). HandleCreateTable (5288) passes ddl.trx_id and calls NoteRowWritten(ddl, written) before reading the status. Restate ddl-transactional.md lines 145-146 and 174-175. This changes a stated contract, so it needs the operator's ruling. Covered today by tests/foreign_key_test.cpp, tests/drop_table_test.cpp, tests/catalog_test.cpp; none rolls back a REFERENCES create - add that cell.

#### G21. Version-chain walk answers Corruption for a legitimate chain longer than 65,536 steps

`src/txn/visibility.cpp:16` - finder's severity **medium**, finder's confidence **medium**, slice `txn-mvcc-undo`

Symbols: `ResolveThroughUndo`, `UndoLog::Walk`, `kMaxUndoChainLength`

**Claim.** ResolveThroughUndo and UndoLog::Walk refuse after kMaxUndoChainLength (2^16) steps. undo_log.hpp:109-113 justifies the bound as '65,536 uncommitted versions of one tuple, which no transaction this engine can express produces'. Both halves are false. The walk counts versions invisible to the reader, including ones committed after its snapshot. And one transaction can update one row 65,537 times inside the 60-75 s ceiling, since each own-row update links a new record. txn.md section 3.7 states the bound as a damage guard, so the spec sentence needs the same amendment.

**Evidence as the finder read it.** visibility.cpp:15-20 `if (++steps > kMaxUndoChainLength) return Status::Corruption("undo chain exceeds ... treating it as a cycle")`; undo_log.cpp:205-210 the same in Walk (production caller exec/index_ddl.cpp:325, the index backfill). manager.cpp:191-195: an own earlier write passes CheckWriteConflict and 'the new undo record links to the old one'. Each step re-enters Classify (visibility.cpp:52), which continues while the prior writer is invisible. No test exercises the bound (grep kMaxUndoChainLength in tests: none).

**Failure scenario.** A REPEATABLE READ transaction (or a long autocommit analytic SELECT, which has no ceiling) holds a snapshot while a hot counter row takes ~1,000 committed autocommit UPDATEs per second. After about 66 s the row has 65,537 versions newer than the snapshot. The reader reaches the row, steps back 65,536 records, and the statement fails with Corruption 'undo chain exceeds 65536 versions' instead of returning the version its snapshot is entitled to. An online CREATE INDEX backfill over the same row is refused the same way.

**Fix as the finder proposed it.** Use the same exact cycle detector as the recovery finding (one small helper in undo_log.hpp, e.g. UndoCycleGuard::Step(ptr)) in ResolveThroughUndo and UndoLog::Walk, and drop the count cap. Cycles stay Corruption; a long acyclic chain resolves. Amend txn.md section 3.7 and the undo_log.hpp comment. CommandDispatcher::UndecidedInsert's own bounded loop (command_dispatcher.cpp:6463) answers false at the cap and can keep it. Covered by tests/visibility_test.cpp, tests/undo_log_test.cpp, tests/txn_session_test.cpp.

**Verifier, lens `intent`: survived** (confidence medium, risk of the fix low, **the operator's to rule on**). Not refuted: the cap fails legitimate reads, and nothing shows that was chosen. - Both walks count every step and answer Corruption past 2^16 (src/txn/visibility.cpp:16, src/txn/undo_log.cpp:206). - The stated premise is wrong (include/kds/txn/undo_log.hpp:109-113): the walk steps over committed-but-invisible versions, since Classify continues while the writer is invisible (visibility.cpp:52). - UPDATE links every record to the tuple's current undo_ptr with no truncation (src/server/command_dispatcher.cpp:10497-10498); own re-writes link too (src/txn/manager.cpp:191-195). - docs/spec/txn.md:552-553 promises nothing a live view can reach is freed and no read fails for age; autocommit SELECT has no ceiling. - Not in known-gaps.md, docs/pending or docs/inflight/bugs; no work order chose it (the constant dates from the original T01-T14 commit). - Tests pin only the cycle case (tests/undo_log_test.cpp:249, tests/visibility_test.cpp:351), never the count. The fix changes txn.md §3.7's stated bound, hence operator decision. Reachability needs about 65,537 updates of one row under one snapshot; read from code, not run.

**Since G16's fix (2026-11-14) the guard this proposes exists**: `kds::CycleGuard<Id>` in `include/kds/base/cycle_guard.hpp`, which `RecoveryUndo::RollBackOne` already uses for the transaction chain. A fix of G21 reuses it rather than defining `UndoCycleGuard`, and `recovery_undo.hpp:78-80`, cited below, no longer holds the old bound. The verifier's text as written at `0b98bc4f` follows.

**Fix as that verifier refined it.** No `UndoCycleGuard` exists in the tree at 0b98bc4f; the finder's helper is a proposal, so this fix defines it. 1. include/kds/txn/undo_log.hpp: add a small Brent-style guard next to `kMaxUndoChainLength`. It needs O(1) memory and no extra `Read`: `struct UndoCycleGuard { std::uint64_t mark = kNoUndoPtr; std::uint64_t steps = 0, limit = 1; bool Step(std::uint64_t ptr) { if (ptr == mark) return false; if (++steps == limit) { mark = ptr; limit <<= 1; steps = 0; } return true; } };` `Step` is called with each pointer about to be read; `false` means a revisited record, i.e. a cycle. 2. src/txn/visibility.cpp `ResolveThroughUndo` (lines 14-20) and src/txn/undo_log.cpp `UndoLog::Walk` (lines 204-210): replace the `steps` counter and the `++steps > kMaxUndoChainLength` test with `if (!guard.Step(ptr)) return Status::Corruption("undo chain revisits the record at <ptr>; a cycle")`. A long acyclic chain then resolves. A damaged acyclic chain still ends at a failed `Read` or at `kNoUndoPtr`, because undo space is finite. 3. Keep `kMaxUndoChainLength` only for `UndecidedInsert` (src/server/command_dispatcher.cpp:6463), which answers `false` at the cap. Reword its comment at undo_log.hpp:109-113 to drop the "no transaction can produce" claim. 4. Fix the comments that cite the old bound: undo_log.hpp:171-175 (`Walk`'s contract), include/kds/txn/visibility.hpp:42-45, include/kds/txn/recovery_undo.hpp:78-80. 5. Amend docs/spec/txn.md §3.7 (lines 376-378): the walk is bounded by exact cycle detection, a cycle is `Corruption`, and length alone is never refused. 6. Tests: add one to tests/visibility_test.cpp that builds more than 65,536 invisible versions and expects `kVisible`, and one to tests/undo_log_test.cpp for a multi-record cycle. The existing self-referential test must stay green: the guard marks the first pointer and refuses the second.

**Tests the verifiers name.** `tests/fk_parent_hold_test.cpp`, `tests/index_maintain_test.cpp`, `tests/index_reindex_test.cpp`, `tests/index_tree_test.cpp`, `tests/step_vm_mvcc_test.cpp`, `tests/txn_session_test.cpp`, `tests/undo_log_test.cpp`, `tests/visibility_test.cpp`

#### G22. Intact old records past a torn tail are adopted when the stream's end later lands on one

`src/wal/log_scanner.cpp:146` - finder's severity **medium**, finder's confidence **medium**, slice `wal-recover`

Symbols: `ScanLog`, `RecordReader::Next`, `WalStream::ScanTail`, `CutLogAt`

**Claim.** A record is accepted on its CRC and its own-address LSN alone; nothing links it to its predecessor. After a torn tail, `WalStream::ScanTail` resumes at the scan's end and leaves the bytes beyond it as they are. If a power cut persisted later log blocks but not an earlier one, intact old records sit past the end, each still valid at its address. The restore path already zeroes from its cut on (`CutLogAt`); the crash path does not. known-gaps records only that the sim never scatters a log cut and that a disk can.

**Evidence as the finder read it.** record.cpp:201-213 (the only checks: decode, CRC, `lsn == base_lsn_ + cursor_`); log_scanner.cpp:146-158 and stream.cpp:210-227 (both walks; ScanTail writes nothing); src/server/restore.cpp:100-125 (`CutLogAt` zeroes `[cut, segment end)` and syncs, for a PITR cut). known-gaps.md 'Power cuts (BS-S4)': 'The log is cut as a suffix of its unsynced run, never scattered ... A disk can do each of these differently.' analysis.cpp:58-61 upgrades kAborted to kWinner on a later TXN_COMMIT.

**Failure scenario.** A flush wrote R_a at X and R_b at X+a; the cut loses R_a's block and keeps R_b's. Mount 1 ends its scan at X, rolls R_b's transaction back and appends from X. A later restart or crash finds the durable end exactly at X+a (or at any old record boundary not yet overwritten): `RecordReader::Next` decodes R_b and every old record after it. Analysis reads the old TXN_COMMIT and calls the rolled-back transaction a winner; redo applies old page records over newer pages, or a strict applier refuses the mount.

**Fix as the finder proposed it.** At `WalStream::Open`, after `ScanTail`: if any byte from the resume point to the tail segment's end is non-zero, zero that range and sync the device before the first append, as `CutLogAt` does. Mount-only cost, paid only when the tail was torn. Add a cell that keeps a later record while dropping an earlier one; existing cover is tests/wal_stream_test.cpp `ReopenStopsBeforeATornRecord` and tests/wal_log_scanner_test.cpp, neither with bytes past the tear.

#### G23. Background drain writes a truncated run with the untruncated scratch length, so the device refuses it

`src/storage/device_page_store.cpp:2143` - finder's severity **medium**, finder's confidence **high**, slice `storage-pool`

Symbols: `DevicePageStore::WriteBack`, `DevicePageStore::DrainDirtyEvictionQueue`, `CheckPageRunBuffer`, `HeldFrames::kSkip`

**Claim.** WriteBack sizes `scratch` for the claimed run (2048). In kSkip mode a frame another core holds exclusive ends the run early (`copied.resize(k); run = k`, 2057-2065), but the write still passes `std::span(scratch)` - the original run's bytes - with `nr_pages = run`. Every device's WritePageRun requires `buffer == nr_pages * kPageSize`, so a truncated prefix of 2..7 pages is refused InvalidArgument. The prefix the comment at 2052-2054 says "goes out" never does, WriteBack returns, and the rest of the taken queue is abandoned for that pass.

**Evidence as the finder read it.** device_page_store.cpp:2048 `scratch.resize(run * kPageSize)`; 2063-2064 `copied.resize(k); run = k;`; 2142-2143 `device_.WritePageRun(ordered[i], static_cast<std::uint32_t>(run), std::span<const std::byte>(scratch))`. src/storage/page_device.cpp:20-26 CheckPageRunBuffer: `if (buffer_bytes != expected) return InvalidArgument("page run: buffer is ...")`, called by file_page_device.cpp:171 and memory_page_device.cpp:126. kSkip's only caller is DrainDirtyEvictionQueue (2201). No test pins a truncated run >= 2; SlotArrayTest.AScanOnOneCoreLosesNoWriteFromAnother can reach it but discards MaintainFreeReserve's result.

**Failure scenario.** cores=2, store armed. Dirty queue holds consecutive P, P+1, P+2; core 1 holds X(P+2). Core 0's tick drains: run=3, scratch=24576 bytes; the shared try on P+2 fails, run=2; WritePageRun(P, 2, 24576-byte span) -> "buffer is 24576 bytes, expected 16384". Error log "write failed for page P (run of 2)", Warn "writeback drain failed"; P, P+1 and every later queued page stay dirty until re-queued. In drain mode (ReserveFrame under DrainOnPressure, e.g. a rollback at the cap) each such failure spends one of the 8 retries before ResourceExhausted.

**Fix as the finder proposed it.** Pass the truncated length: `std::span<const std::byte>(scratch.data(), run * kPageSize)` at 2143 (or `scratch.resize(run * kPageSize)` after the copy loop). Add an eviction cell: three consecutive dirty queued pages, the third latched exclusive via `LatchFrameForTest(id, PinMode::kExclusive, 7)`; `DrainDirtyEvictionQueue()` is ok and returns 2, and the two pages read clean. Existing cover of the code: EvictionWritebackTest.ContiguousRunsCoalesceIntoOneDeviceCall, EvictionTest.TheDrainWritesQueuedDirtCleanAndTheNextSweepReclaims (tests/eviction_test.cpp).

#### G24. Online CREATE INDEX is refused when a concurrent writer rolls back a spilled value between the backfill's copy and its decode

`src/exec/index_ddl.cpp:308` - finder's severity **medium**, finder's confidence **high**, slice `exec-rows-index`

Symbols: `IndexStagedRow`, `AppendVersion`, `ResolveSpills`, `BackfillLeaf`, `TransactionManager::Compensate`

**Claim.** IndexStagedRow excuses a failed decode of the staged latest version only for a delete-marked row whose deleter every reader sees (the PURGE case from CI-S4's review). A live rollback also releases spilled values: Compensate tombstones every slot the loser appended. A row copied while its head writer was in flight, whose writer then rolls back, fails ResolveSpills with NotFound; since `!row.deleted`, the build returns it. CI-R7's re-read is applied only to a failed undo walk, not to this decode. AppendVersion resolves every spilled column, so the value need not be a key column.

**Evidence as the finder read it.** index_ddl.cpp:212-216 `DecodeRow(...,&spills)` then `ResolveSpills(store, spills, row.value())` over all columns. index_ddl.cpp:308-310 `if (!cx.online || !row.deleted || !unreachable_below(row.trx_id)) return latest.status();`. index_ddl.cpp:455-456 sets head_in_flight under the leaf hold. src/txn/manager.cpp:416-420 `if (entry.action == TrailAction::kVarHeapAppend) { ... ReleaseVarHeapSlot(store_, wal_, trx_id, entry.page_id, entry.slot)`. src/storage/varheap.cpp:217-219 returns `NotFound("var-heap slot ... was released; its value is dead")`. known-gaps.md 1825-1842 and index.md §10.3 record only the PURGE skip and the failed undo walk.

**Failure scenario.** Core A runs plain autocommit `CREATE INDEX ix ON t(a)` (online, IS). Core B: `BEGIN; UPDATE t SET note='<longer than the inline cell>' WHERE id=7;`. BackfillLeaf phase 1 copies row 7 holding B's spill pointer, head_in_flight=true. B issues ROLLBACK: the row is restored and the slot tombstoned. Phase 2 reaches row 7: AppendVersion -> ResolveSpills -> NotFound; line 308 returns it. The statement answers "building index 'ix': var-heap slot N was released" after H3 - an index oid burned, a tree owed to the reclaimer, the schema word moved twice. A multi-row INSERT with long strings that fails on a later row triggers the same.

**Fix as the finder proposed it.** In the `!latest.ok()` arm, before the existing test: `if (cx.online && row.head_in_flight && latest.status().code() == StatusCode::kNotFound) { stale = true; } else if (...existing...)`. The row is then read again through ReadRowAgain (the rollback restores or retires the row before it releases the spill), bounded by kMaxDescentRestarts as today. Optionally decode only the key columns in AppendVersion (the mask CheckUniqueKey builds at index_maintain.cpp:342-345), so a non-key spill can never refuse a build. Covered by tests/index_online_build_rig_test.cpp (WritersDuringTheBackfillLoseNoRow...), which has no rollback-with-spill cell; a new cell needs the same copy/append seam CI-R7 lacks.

**Verifier, lens `codepath`: survived** (confidence high, risk of the fix low). Not refuted; traced at 0b98bc4f, nothing executed. Reachable only above one core (copy and append are one synchronous slice). - BackfillLeaf copies an in-flight head version, spill pointer included, under the leaf hold and takes no row lock (src/exec/index_ddl.cpp:447-457). - The spill is trailed before its row write (src/server/command_dispatcher.cpp:5404). Abort unwinds in reverse (src/txn/manager.cpp:587-588), so the row is restored or retired first, then Compensate tombstones the slot (manager.cpp:416-420) while the writer still counts in flight. - Phase 2: AppendVersion resolves every column's spill (index_ddl.cpp:212-216); Fetch/PageRead return NotFound unwrapped (src/storage/varheap.cpp:217-219, row_codec.cpp:1214). - index_ddl.cpp:308 returns it because `!row.deleted`; the CI-R7 re-read (354-357) covers only a failed undo walk. Docs record only the PURGE skip (known-gaps.md:1825-1836). Consequence is a spurious refusal after H3, never a wrong index.

**Fix as that verifier refined it.** In src/exec/index_ddl.cpp, IndexStagedRow, the `if (!latest.ok())` arm (lines 300-313): add a first test before the existing one. if (cx.online && row.head_in_flight && latest.status().code() == StatusCode::kNotFound) { stale = true; } else { // existing PURGE test, unchanged if (!cx.online || !row.deleted || !unreachable_below(row.trx_id)) return latest.status(); if (!row.head_in_flight) return Status::OK(); stale = true; } Do not add `!IsInFlight(row.trx_id)` to the new test: the slot is tombstoned while the writer is still active (Abort clears it only after the compensations), and a statement-level take-back leaves it in flight. The existing ReadRowAgain loop then indexes the restored row or finds it gone, bounded by kMaxDescentRestarts. Because the row is compensated before its spill, the re-read never sees the dead pointer again from the same update. Precision the finder left out: AppendVersion can also return NotFound from SlotRoot or AppendIndexEntry (lines 224-235). To excuse only the released spill, move DecodeRow + ResolveSpills into a small helper that IndexStagedRow calls first, and apply the new test to that helper's Status alone; the other NotFound sources keep failing the build. Skip the finder's optional key-columns-only decode: `latest.value()` feeds CheckBuiltKeyUnique and AppendIndexEntry takes the whole row, so it is a wider change than this defect needs. Documents: extend the CI-R7 paragraph in docs/spec/index.md §10.3 and the IndexStagedRow header comment to say a failed decode of an in-flight head is re-read; add a line to known-gaps.md "The online index build (CI)" that this arm is untested, since it needs the same copy/append seam CI-R7 lacks.

**Tests the verifiers name.** `tests/index_online_build_rig_test.cpp`

#### G25. A Bound Cabin chain grows past the bound its mount walkers enforce, so a long-lived assertion cannot be revived after a restart

`src/exec/assertion_build.cpp:132` - finder's severity **medium**, finder's confidence **high**, slice `exec-assertion`

Symbols: `BoundCabinChainWriter::Grow`, `BoundCabinChainWriter::AdoptChain`, `AttachEntriesFromPages`, `ReviveAssertion`

**Claim.** Every checked write appends one 32-byte entry and nothing ever removes one (254 per page). Grow() has no page budget, while both mount-time walks of the same chain refuse a chain past 2^20 pages as Corruption (a cycle guard). The limit is therefore never met live, only at the next mount, as a false corruption report. The two walkers also disagree by one page. Needs a pool of at least 2^20 frames, since cabin pages are pinned class; a smaller pool hits the stated boot floor first.

**Evidence as the finder read it.** assertion_build.cpp:132-168 Grow: CreateNew with no bound; `++pages_` at :138 is never read anywhere (grep `pages()` / `pages_` over src include tests sim fuzz: no reader). assertion_build.cpp:54 AdoptChain: `CheckPageWalkBudget(pages++, root, ...)` fails at 2^20 pages visited (visit.hpp:55,62-67). assertion_recover.cpp:42 `if (steps > heap::kMaxChainPages)` (allows one page more). cabin_bound_page.hpp:181-186 kMaxEntriesPerPage == 254. assertion_catalog.cpp:463 AdoptChain failure fails ReviveAssertion; mount_recovery.cpp:218-231 then NoteUnenforceable. assertion.md section 7: entries stay, 'Nothing shrinks'.

**Failure scenario.** A relation under an assertion takes more than 2^20 * 254 = 266,338,304 entries over its life (one per INSERT or DELETE, two per aggregate-moving UPDATE, aborted ones included), or CREATE ASSERTION runs over more than 266M rows. Live appends keep succeeding. At the next restart AdoptChain returns Corruption 'bound cabin chain ... exceeds 1048576 pages; the page links are cyclic or corrupt', the assertion is marked unenforceable and every write to the relation is refused until DROP and CREATE ASSERTION; a re-create over more than 266M live rows builds another chain that cannot survive a restart.

**Fix as the finder proposed it.** Make the bound one fact. Either refuse in Grow() when `pages_ >= storage::kMaxPageWalkLength` (a NotImplemented naming the limit, before CreateNew, so nothing is placed or logged and the limit is a truthful live refusal), or bound both walkers by the volume's allocated page count instead of 2^20. Which one is the operator's decision. In both cases switch assertion_recover.cpp:42 to CheckPageWalkBudget so the two walks share the exact bound.

#### G26. ReserveOne appends ASSERT_RESERVE before the directory apply that can refuse, leaving a record the next mount's fold cannot replay

`src/exec/assertion_check.cpp:628` - finder's severity **medium**, finder's confidence **high**, slice `exec-assertion`

Symbols: `AssertionEnforcer::ReserveOne`, `BoundCabin::ApplyDeparture`, `BoundCabin::Apply`, `ReplayEntry`, `RecoverAssertions`

**Claim.** In the second directory-latch hold the record is logged first and Apply/ApplyDeparture runs second. ApplyDeparture refuses on a missing group or on checked-int64 underflow (the code calls this 'deliberate'), and Apply on sum overflow. The refusal returns with the record in the log, the entry on the page unstamped, nothing in pending_, so the statement's abort writes no ASSERT_ROLLBACK. The fold replays records in live order onto the same header, so it reproduces the refusal, and RecoverAssertions' failure makes every assertion on the instance unenforceable.

**Evidence as the finder read it.** assertion_check.cpp:628-634: `a.chain.Log(...)`, then `applied = departure ? ApplyDeparture : Apply; if (!applied.ok()) return applied;` before `pending_[txn_id].push_back` (:644). bound_cabin.cpp:404-425 ApplyDeparture: NotFound, or OutOfRange on `__builtin_sub_overflow`. assertion_replay.cpp:102-106 ReplayEntry returns the same Apply status. mount_recovery.cpp:258-276: a failed RecoverAssertions calls NoteUnenforceable for every revived assertion ('no assertion will enforce'). No test drives a refusal after the log (tests/bound_cabin_test.cpp:371 covers BoundCabin alone).

**Failure scenario.** Assertion `SUM(x) <= 100 GROUP BY g`. INSERT (g=1, x=-6000000000000000000), (g=1, x=6000000000000000000), (g=1, x=-6000000000000000000): each admitted, sum = -6e18. DELETE the +6e18 row: ReserveDelete -> ReserveOne places the entry, appends ASSERT_RESERVE, then ApplyDeparture computes -6e18 - 6e18, underflows and returns OutOfRange. The DELETE fails; no rollback record exists. A crash before a later checkpoint's base passes that record: the mount folds it, ApplyDeparture fails again, and every assertion comes up unenforceable, each relation refusing writes until DROP and CREATE ASSERTION.

**Fix as the finder proposed it.** Decide before logging. Under the second hold, ask the cabin whether the delta applies (a const check with Apply's/ApplyDeparture's own arithmetic and the departure's group lookup) before `a.chain.Log`; on refusal take the just-placed entry back off the still-held tail (nothing was logged and the held page cannot have reached the device) and return the refusal. Add a cell: a refused departure leaves no ASSERT_RESERVE and a mount after it recovers.

#### G27. CREATE TABLE stores a relation name of 64+ bytes truncated, so two relations can share one name and neither is reachable by the name written

`src/catalog/catalog.cpp:1330` - finder's severity **medium**, finder's confidence **high**, slice `catalog-1`

Symbols: `Catalog::CreateTable`, `Catalog::CheckNameFree`, `Catalog::InsertObjectRow`, `SetName`, `CheckRenameName`, `Catalog::CreateIndex`

**Claim.** Catalog::CreateTable never bounds `name`. CheckNameFree (1362, 1472) compares the full spelling against stored names, which are at most 63 bytes, so it always passes; InsertObjectRow then calls SetName (1216), which silently keeps 63 bytes (oid.cpp:9). CreateNamespace, RenameTable, RenameColumn and the dispatcher's ColumnRowOf all refuse such a name (CheckRenameName, command_dispatcher.cpp:4937); the table door does not, and neither the lexer nor ParseQualifiedName caps an identifier. CreateIndex has the same hole (SetName at 4050, CheckIndexNameFree compares the full name).

**Evidence as the finder read it.** catalog.cpp:1335-1366 (CreateTable's checks: Keystone column, types, column names, layout, CheckNameFree - no length check); catalog.cpp:1641 `if (NameView(row.name) != name) return Status::OK();`; catalog.cpp:1216 `SetName(row.name, name);`; oid.cpp:9 `std::min(s.size(), kCatalogNameMax - 1)`; catalog.cpp:1737 CheckRenameName's `name.size() >= kCatalogNameMax` used only at 1749, 1801, 2259; grep kCatalogNameMax over src/server and src/parser finds only the column check at command_dispatcher.cpp:4937; manual/sql/sql.md:153 and catalog.md:320 promise the refusal for column names only.

**Failure scenario.** `CREATE TABLE <70 x 'a'> (id int64)` twice in namespace public. Each time ExistingRelationReply and CheckNameFree look up the 70-byte spelling, find no stored name equal to it, and the create succeeds with the row named <63 x 'a'>. Result: two live sys.objects rows of one name in one namespace (CT7/NS6 broken); `INSERT INTO <70 x 'a'>` answers `no relation named`; `<63 x 'a'>` resolves to whichever row the scan meets first, and the second relation is unreachable by any name until the first is dropped or renamed.

**Fix as the finder proposed it.** Refuse at the door, as the sibling doors do: call CheckRenameName("table", name) at the top of Catalog::CreateTable (hoist the helper above it) and CheckRenameName("index", def.name) in CheckIndexDef; in HandleCreateTableSql and the CREATE INDEX handler refuse first with the name token's byte (stmt.table_byte_offset), as ColumnRowOf does. Add cells beside tests/column_name_case_test.cpp:271 for a 64-byte table name and index name. Covered today by tests/catalog_test.cpp (CreateTableInsertsObjectTableAndColumnRows), tests/catalog_name_rig_test.cpp and tests/index_ddl_test.cpp, none of which names a relation or index of 64 bytes or more.

#### G28. An index or relation name of 64+ bytes is stored truncated: the object cannot be named again and duplicates are admitted

`src/catalog/catalog.cpp:4050` - finder's severity **medium**, finder's confidence **high**, slice `catalog-2`

Symbols: `Catalog::CreateIndex`, `Catalog::CheckIndexDef`, `Catalog::CheckIndexNameFree`, `Catalog::CreateTable`, `Catalog::InsertObjectRow`, `SetName`

**Claim.** CreateIndex stores `def.name` through SetName, which silently keeps 63 bytes; neither CheckIndexDef nor exec/index_ddl nor the parser bounds the name. CreateTable -> InsertObjectRow (1216) does the same for a relation name. Every name check and lookup compares the full written name against the stored 63 bytes, so it never matches. Column names (dispatcher 4937), RenameTable, RenameColumn and CreateNamespace already refuse this through CheckRenameName, with the comment "a truncated name is not the one that was asked for".

**Evidence as the finder read it.** oid.cpp:9 `n = std::min(s.size(), kCatalogNameMax - 1)`. catalog.cpp:4050 `SetName(row.name, def.name)`; 4295 `if (NameView(row.value().name) != name) return kContinue`; 4256 FindIndexByName `NameView(row.name) == name`; 1641 CheckNameFree same comparison; 1216 InsertObjectRow SetName. `grep -rn kCatalogNameMax src` outside catalog/: only command_dispatcher.cpp:4933-4940 (column names). CheckRenameName callers: 1749, 1801, 2260 only. tests/column_name_case_test.cpp:271-279, 462 pin the refusal for columns only; manual/sql/sql.md:153 states it for columns.

**Failure scenario.** CREATE INDEX <70 x 'a'> ON t(a) is answered created; sys.indexes holds 63 a's. DROP INDEX <the same 70 bytes> -> NotFound. CREATE INDEX <the same 70 bytes> ON t(b) passes CheckIndexNameFree and writes a second row with the identical stored name (CT7's one-name-one-row broken). CREATE TABLE <70 bytes> twice gives two relations with one stored name in one namespace (NS6); the full name resolves to neither, the 63-byte prefix only to the first in page order, so the second can never be named, altered or dropped.

**Fix as the finder proposed it.** Move CheckRenameName above CreateTable and call it at both doors: `CheckRenameName("index", def.name)` at the top of CheckIndexDef and `CheckRenameName("table", name)` at the top of CreateTable - the InvalidArgument RenameTable and CreateNamespace already give. Optionally the dispatcher adds the name's byte, as ColumnRowOf does. Cells beside tests/column_name_case_test.cpp's 63-byte cases; tests/catalog_test.cpp and tests/index_ddl_test.cpp cover the two doors.

#### G29. RowLayout::Build sums column widths in uint32 and checks the page fit once at the end, so a wrapped sum is accepted

`src/catalog/row_layout.cpp:110` - finder's severity **medium**, finder's confidence **medium**, slice `catalog-2`

Symbols: `RowLayout::Build`, `Catalog::InitTableAccess`, `Catalog::CreateTable`

**Claim.** `offset` is uint32, each char(N) adds up to 65535 (the parser's cap), the column count has no cap, and the only bound is `offset > kMaxTuplePayloadSize` after the loop. A sum that wraps past 2^32 passes. Every wrap needs more than 65535 columns, and InitTableAccess then loops with a uint16 index over a larger vector, which never ends. Were that loop fixed, EncodeRow's `payload.subspan(layout.offsets[i], ...)` would write outside a row_size-byte buffer.

**Evidence as the finder read it.** row_layout.cpp:76 `std::uint32_t offset = kKeystoneWordSize;` 110 `offset += width.value();` 152 the single `offset > heap::kMaxTuplePayloadSize` check. parser.cpp:224 type argument <= 0xFFFF; command_dispatcher.cpp:5055-5062 refuses only char(0). No column-count cap: `grep -rni "too many columns\|kMaxColumns" src include` is empty. catalog.cpp:2753 `for (std::uint16_t col = 1; col < access.cabin_ids.size(); ++col)`. row_codec.cpp:406 unchecked subspan. wire/kwp.hpp:59 kMaxFrame 16 MiB.

**Failure scenario.** CREATE TABLE t (id int64, c1 char(65535), ..., c65537 char(65535)) - about 1.3 MB, inside one frame. 8 + 65537*65535 = 2^32 + 7, so offset wraps to 7, passes the check, and the relation is created with row_size 7. The next statement that opens t enters catalog.cpp:2753 with cabin_ids.size() == 65538: `col` wraps at 65535 and the loop never exits, holding the anchor's read hold - that core's reactor is gone, and again after every restart when t is touched.

**Fix as the finder proposed it.** In Build, refuse inside the loop: after `offset += width.value()` (and after a slot column), `if (offset > heap::kMaxTuplePayloadSize) return` the existing Unsupported row-size refusal. That bounds the sum below any wrap and the column count to about 8100, which keeps every uint16 position sound. Make the loop index at catalog.cpp:2753 std::size_t as well. tests/row_layout_test.cpp covers Build (add a wrapped-sum cell); tests/column_slot_test.cpp the slot region.

#### G30. Restore fails when data_file has no directory component, which is the default (`kds.db`)

`src/server/backup_manifest.cpp:186` - finder's severity **medium**, finder's confidence **high**, slice `superblock-backup`

Symbols: `SyncDirectory`, `CopyFileDurably`, `LayOutRestore`

**Claim.** `CopyFileDurably` ends with `SyncDirectory(fs::path(to).parent_path().string())`, and `LayOutRestore` calls `SyncDirectory(fs::path(request.data_file).parent_path().string())` at restore.cpp:436. For a bare file name `parent_path()` is empty, and `SyncDirectory("")` does `::open("", O_DIRECTORY)`, which fails ENOENT. restore.cpp:390-391 already treats an empty parent as legal (`if (dir.empty()) continue;`), so the intent is clear; the two sync sites were missed. `Expeditor::Config::data_file` defaults to `"kds.db"` (expeditor.hpp:110) and nothing makes it absolute.

**Evidence as the finder read it.** backup_manifest.cpp:121-126 (`SyncDirectory` opens `dir` as given); :186; restore.cpp:390-391, 412-415 (`preparing = request.data_file + ".restoring"` copied through `CopyFileDurably`), 436; expeditor.hpp:110 `std::string data_file = "kds.db";`; main.cpp:341, 412 pass `config.data_file` through unchanged; `grep -rn 'absolute(\|canonical(\|realpath' src include` returns nothing.

**Failure scenario.** `kds_server --restore-from /backups/b1` with the default config, or `data_file = kds.db`, or a positional `kds.db`. LayOutRestore verifies the backup, then copies the data file to `kds.db.restoring.tmp`, fsyncs and renames it. `SyncDirectory("")` then fails. The operator sees `restore failed: backup: open directory : No such file or directory`, and the copy is removed. Every restore to a bare-named data file fails this way; `./kds.db` works.

**Fix as the finder proposed it.** In `SyncDirectory`, open `dir.empty() ? "." : dir.c_str()`. One line covers both call sites and any future one. Add a `LayOutRestore` cell that restores to a bare relative data file from a temporary cwd.

#### G31. The archiver stalls for good on a gap among leftover segments, pinning WAL recycling

`src/server/wal_archive.cpp:117` - finder's severity **medium**, finder's confidence **medium**, slice `superblock-backup`

Symbols: `WalArchiver::Run`, `WalArchiver::ArchiveOne`, `WalArchiver::floor`, `FileLogDevice::lowest_segment`, `SameBytes`

**Claim.** The archiver starts at `log_device_->lowest_segment()` (expeditor.cpp:1303), the lowest leftover below the anchor, and walks strictly in order, never skipping. The device contract says leftovers can have gaps (file_log_device.hpp:73-76 "gaps among them are expected"; log_device.hpp:50; `FileLogDeviceTest.OpenSkipsLeftoversBelowTheAnchorAndDeletesNone` models it). At the first missing number `ArchiveOne` fails on every retry. wal_archive.hpp:39 says restart resumes "from the first live segment", which would not hit this; the wiring does otherwise.

**Evidence as the finder read it.** expeditor.cpp:1300-1310 (`first_segment = lowest_segment()`, `HoldDetachedFrom(lowest_segment())`); wal_archive.cpp:117-134 (failure breaks the loop, `next_` not advanced), :162-163 with :35 (`SameBytes` returns IoError when the source cannot be opened), :173 (`CopyFileDurably` on a missing source); expeditor.cpp:1313-1317 (`RecycleBelow(min(bound, archiver->floor()))`); stream.cpp:306-307 (a bound at or below first_segment is a no-op); tests/file_log_device_test.cpp:398-416.

**Failure scenario.** Archiving on. A crash mid-reclaim leaves segments {0, 2} below anchor segment 4 (the shape the device test builds). At mount the archiver starts at 0 and finds it already archived. Segment 1's source is missing, so `SameBytes` returns IoError (or the archive_command exits non-zero) on every retry. `next_` stays 1, so `floor()` is segment 1 and `RecycleBelow` never detaches again. The WAL grows until free space falls under 4 segments, then `blocking()` refuses every write. Only deleting the stray files by hand and restarting clears it.

**Fix as the finder proposed it.** Start the archiver, and the hold, at the bottom of the contiguous run that ends at the live first segment: add `FileLogDevice::lowest_contiguous_segment()` (walk down from `first_segment()` while `s-1` is in `detached_`) and use it at expeditor.cpp:1303 and :1310. A leftover below a hole was detached, hence below the old archive floor and already archived, so it can go with the next reclaim. Add a WalArchiver cell over leftovers with a gap.

#### G32. MemoryLogDevice::Crash(keep_bytes) leaves its survivors unsynced, so a second cut can remove bytes the first left on the platter

`src/wal/memory_log_device.cpp:204` - finder's severity **low**, finder's confidence **medium**, slice `wal-recover`

Symbols: `MemoryLogDevice::Crash`, `MemoryLogDevice::UnsyncedBytes`, `SimInstance::CrashLog`, `CutPower`

**Claim.** The prefix crash keeps the first `keep_bytes` in `pending_` instead of merging them into `base_`, and leaves `durable_end_` where it was. Until the next `Sync()`, `UnsyncedBytes()` counts them again and another `Crash()` or `Crash(keep)` drops them. A real device cannot lose bytes a mount has read back. `MemoryPageDevice::CrashPersisting` promotes what it keeps into `durable_` and clears its overlay; the log double does not, and the sim's mount-fault sweep cuts twice with no sync between.

**Evidence as the finder read it.** memory_log_device.cpp:233-259 (survivors stay in `pending_`; only empty new segments are popped; `durable_end_` untouched) against src/storage/memory_page_device.cpp:339-347 (`durable_[id] = pending_.at(id)`, then `pending_.clear()`). sim/loop.cpp:1403 (`keep = cut.Below(UnsyncedLogBytes() + 1)`) and :1680 (`CutPower(it, "/mount")` after a mount refused under an armed fault). stream.cpp:84 sets `durable_lsn_ = append_lsn()` at open, survivors included.

**Failure scenario.** Sim with a power cut and an at-mount Nth fault: cut 1 keeps S bytes. The mount opens the stream with durable_lsn covering them, redoes, and CheckpointAfterRecovery's pre-flush writes and syncs pages whose page_lsn lies inside S with no log sync (the gate already passes). The armed fault then fails the first log sync and the mount is refused. Cut 2 draws keep < S and drops records those pages reflect. Mount 2 finds a page_lsn past the log's end: the 'LSN past the append point' false alarm sim/faults.hpp describes, or a later record skipped by redo's page_lsn gate.

**Fix as the finder proposed it.** In `Crash(std::uint64_t)`, after the cut and after popping the empty new segments, merge every surviving `pending_` byte into `base_`, clear `pending_`, and set `durable_end_ = base_.size()`. About six lines; `Crash(0)` still equals `Crash()`. Add a cell: write, `Crash(k)`, `Crash()`, read back the first k bytes. Existing cover: tests/memory_log_device_test.cpp `ACrashWithAPrefixKeepsTheHeadOfTheUnsyncedRunAndDropsTheTail`, `ACrashPrefixCanCutInsideOneWrite`, `ACrashPrefixSpansSegmentsInAppendOrder`.

#### G33. Redo reports pages_healed = 0 when the image is the torn page's first record in range

`src/wal/redo.cpp:464` - finder's severity **low**, finder's confidence **high**, slice `wal-recover`

Symbols: `Redo`, `RedoStats::pages_healed`, `PoisonedPages`

**Claim.** `pages_healed` is counted only when `poisoned.erase(page_id)` removes an entry, and a page enters `poisoned` only when a non-image record meets the checksum failure first. When the full page image (or a BTREE_SPLIT image) is the first record redo sees for the torn page, the Corruption arm goes straight to `CreateOverTorn`, the image is applied, and the heal is not counted. That is the usual shape: an index build's or a split's pages have an image as their only record.

**Evidence as the finder read it.** redo.cpp:400-414: Corruption arm inserts into `poisoned` only when `!is_image`, otherwise `CreateOverTorn`. redo.cpp:462-467: `if (poisoned.erase(page_id) != 0) ++stats.pages_healed`. The count reaches the mount's log line (mount_recovery.cpp:55, :82) and `recovery_pages_healed` (command_dispatcher.cpp:2173, tools/mount_cost_benchmark.py:81). The one heal cell, tests/wal_redo_test.cpp `RedoHealTest.AFullPageImageHealsAnAllocatedPageThatFailedItsChecksum`, appends a delta before the image.

**Failure scenario.** A page of an index build is torn by a power cut; its FULL_PAGE_IMAGE is the first record for it in the replay range. Redo rebuilds the page from the image and the mount succeeds, but the log says 'healed 0 page(s)' and SHOW META prints recovery_pages_healed=0, so an operator is not told a page failed its checksum.

**Fix as the finder proposed it.** Record the checksum failure in a local (`bool torn = true` in the Corruption arm) and count on that: `if (is_image) { ++stats.page_images; poisoned.erase(page_id); if (torn) ++stats.pages_healed; }`. Extend `RedoHealTest` with an image-first cell.

#### G34. IsPinnedClassFrame reads a headerless page's first child id as a page type

`src/storage/device_page_store.cpp:2907` - finder's severity **low**, finder's confidence **high**, slice `storage-pool`

Symbols: `DevicePageStore::IsPinnedClassFrame`, `DevicePageStore::SweepLocked`, `DevicePageStore::ReleaseScanSlot`, `DevicePageStore::resident_class_frames`

**Claim.** IsPinnedClassFrame reads `page_type` from byte 0 of any frame. A Waystone directory interior page is headerless: byte 0 is the low byte of child slot 0's page id. When that id is 7, 8 or 13 mod 256 (kFreeMap, kHeaderlessMap, kCabinBound) the frame is taken for a pinned class: the sweep neither reclaims nor queues it, ReleaseScanSlot abandons it, and resident_class_frames() counts it into the mount floor. Every other header read in the store is guarded by IsHeaderless; this one is not.

**Evidence as the finder read it.** device_page_store.cpp:2905-2912 `ReadPageHeader(*frame.bytes).page_type == kCabinBound || kFreeMap || kHeaderlessMap`, no headerless test. Callers: SweepLocked 2990 (before the dirty branch), ReleaseScanSlot 1160, resident_class_frames 1015. Guards elsewhere: 1088, 1104, 1845, 2103; FreePage tests headerless at 1663 before RawPageType at 1683. include/kds/storage/page_header.hpp:49 `kPageTypeOffset = 0`; src/stats/waystone_dir.cpp:18-23 child i at `page.data() + i * sizeof(PageId)`; include/kds/base/common.hpp:56,67,123 values 7, 8, 13. grep IsPinnedClass tests/: only headered and map-id cases.

**Failure scenario.** An opted pattern's directory grows: the new root's slot 0 holds the old root's id, say 263 (0x00000107). Byte 0 of the new root is 0x07 = kFreeMap, so its frame is unevictable at any pressure while resident and is never queued for the background writeback; about 3 in 256 interior pages with slot 0 set are affected, each a frame taken out of a bounded pool's reclaimable set with no counter showing it.

**Fix as the finder proposed it.** After the id-range test, read the type; when it is one of the three pinned kinds return `!IsHeaderless(frame.page_id)`, otherwise false. The map latch under the structure latch is the declared order (WriteBack's StampIfHeadered does the same), and `any_headerless_` keeps the test free on volumes with no directory. Add a cell: `CreateNewHeaderless`, write bytes 13,0,0,0 at offset 0, Sync, `EvictColdFrames` reclaims the frame. Existing cover: EvictionTest.APinnedClassFrameIsNeverReclaimedAndNeedsNoPin, FreeMapRegionTest.MapPagesAreNeverReclaimCandidates.

#### G35. FindNamedIndex reports any failure to read sys.indexes as "no index named"

`src/exec/index_ddl.cpp:595` - finder's severity **low**, finder's confidence **high**, slice `exec-rows-index`

Symbols: `FindNamedIndex`, `DropIndex`, `IndexBuild::ForReindex`, `Catalog::FindIndexByName`

**Claim.** `FindNamedIndex` collapses `!row.ok()` into NotFound without looking at the code. `Catalog::FindIndexByName` propagates `ListIndexes`' status, a scan of sys.indexes' chain whose growth pages are evictable since superblock 31, so it can fail ResourceExhausted (full pool), with an I/O error or with Corruption. DROP INDEX and REINDEX then tell the client an existing index does not exist. This is a wrong refusal code and a Status dropped on the floor.

**Evidence as the finder read it.** index_ddl.cpp:594-598 `auto row = catalog.FindIndexByName(stmt.index_name, view); if (!relation.has_value() || !row.ok()) { return Status::NotFound("no index named '" ...`. src/catalog/catalog.cpp:4246-4247 `auto rows = ListIndexes(view); if (!rows.ok()) return rows.status();`. Callers: index_ddl.cpp:684 (ForReindex), :932 (DropIndex). The dispatcher's first lookup does the same mapping at command_dispatcher.cpp:3030-3032 (`ix.ok() ? ... : std::nullopt`).

**Failure scenario.** `buffer_pool_frames` is at its cap and a sys.indexes growth page is not resident. `DROP INDEX ix` (ix exists): the catalog scan's page fetch is refused ResourceExhausted; FindNamedIndex answers NotFound "no index named 'ix'". A migration that treats NotFound on DROP INDEX as "already gone" proceeds with the index still present and still maintained. A torn sys.indexes page is likewise reported as a missing name instead of Corruption.

**Fix as the finder proposed it.** At the top of FindNamedIndex: `if (!row.ok() && row.status().code() != StatusCode::kNotFound) return row.status();`, then keep the existing NotFound for a real miss or an absent `relation`. The dispatcher's lambda at command_dispatcher.cpp:3030 needs the same propagation (outside this slice) so a transient failure of the first lookup is not turned into `relation == nullopt`. Covered by tests/index_ddl_test.cpp, tests/index_reindex_test.cpp, tests/catalog_name_rig_test.cpp:427, tests/txn_session_test.cpp:1053 (all the true-miss case only).

#### G36. AppendIndexEntry never checks that the covered columns fill the covered buffer, so a width disagreement stores uninitialized stack bytes

`src/exec/index_maintain.cpp:156` - finder's severity **low**, finder's confidence **medium**, slice `exec-rows-index`

Symbols: `AppendIndexEntry`, `LayoutOf`, `EncodeKeyInto`

**Claim.** `key_buf` and `covered_buf` are deliberately uninitialized, on the stated ground that the encoder "errors if the widths disagree". That holds for the key: EncodeKeyInto refuses `at != out.size()` as Corruption. The covered half checks only overflow (`covered_at + width > covered.size()`), never `covered_at == covered.size()`. If the catalog row's entry_width implies more covered bytes than the columns' cells supply, the span's tail is stack garbage. IndexInsert checks only the span's size. The garbage becomes part of the entry's sort key (IX4b) and of the logged INDEX_INSERT.

**Evidence as the finder read it.** index_maintain.cpp:138-142 "Uninitialized on purpose: every byte of the key is written by the encoder, which errors if the widths disagree". :103-108 key check `if (at != out.size()) return Status::Corruption(...)`. :156-157 `std::array<std::byte, index::kMaxIndexEntryWidth> covered_buf; std::span<std::byte> covered(covered_buf.data(), layout.covered_width);`. :165-170 overflow-only check; no check after the loop ends at :181. src/storage/index/index_tree.cpp:354 checks only `covered.size() != layout.covered_width`. catalog.cpp:2815 copies `row.entry_width` into the memo unvalidated.

**Failure scenario.** A sys.indexes row whose entry_width exceeds key_width + 8 + the sum of its covered cells' widths (a damaged row; nothing validates it at memo load). INSERT a row: LayoutOf yields covered_width larger than the loop writes; IndexInsert stores the entry with an uninitialized tail. Two writes of one row version then differ in sort key, so the byte-identical dedupe fails and surplus entries accumulate; stack bytes reach the leaf page and the WAL. The equivalent key-side disagreement is refused as Corruption.

**Fix as the finder proposed it.** After the covered loop (before line 183): `if (covered_at != covered.size()) return Status::Corruption("index '" + std::to_string(ix.index_oid) + "' covered columns encode to " + std::to_string(covered_at) + " bytes, but its catalog row declares " + std::to_string(covered.size()));` - the key half's check and wording. No behaviour change on a consistent catalog. Covered by tests/index_maintain_test.cpp and tests/index_contract_test.cpp (consistent widths only).

#### G37. AdoptChain fetches every chain page write-intent, so each mount dirties and rewrites every Bound Cabin page

`src/exec/assertion_build.cpp:58` - finder's severity **low**, finder's confidence **high**, slice `exec-assertion`

Symbols: `BoundCabinChainWriter::AdoptChain`, `ReviveAssertion`, `CheckpointAfterRecovery`

**Claim.** AdoptChain only reads each page's next link to find the tail, but fetches through `store.Get`, the write-intent accessor that marks the frame dirty. It runs once per assertion at every mount (ReviveAssertion). The completion checkpoint that follows flushes every dirty page before it begins, so each mount writes back the whole chain of every assertion, a cost proportional to the assertion's lifetime writes, with no byte changed. The sibling walk in assertion_recover.cpp already uses GetForRead.

**Evidence as the finder read it.** assertion_build.cpp:58 `auto page = store.Get(page_id);` inside the AdoptChain loop; only `next_page_id()` is read (:63-66). page_store.hpp:266-271 Get = FetchPinned(for_read=false); device_page_store.cpp:1741 `Resolve(page_id, /*mark_dirty=*/true, ...)`, :1049 MarkDirty. assertion_catalog.cpp:463 is the only caller. mount_recovery.cpp:345-354: CheckpointAfterRecovery flushes `target.DirtyTable()` at mount; expeditor.cpp:1255 then :1321 run resume before that checkpoint. assertion_recover.cpp:47 uses GetForRead for the same pages.

**Failure scenario.** An assertion with 30 million entries has about 118,000 chain pages (about 920 MiB). At every mount ReviveAssertion marks all of them dirty and the completion checkpoint writes all of them back before the listener binds, although no byte changed; the mount's write I/O grows without bound with the assertion's age.

**Fix as the finder proposed it.** Fetch with `store.GetForRead(page_id)` in AdoptChain; the walk writes nothing (BoundCabinPage::Open plus next_page_id()). Behaviour is otherwise identical; the tail is fetched write-intent later by Place when it is actually appended to.

#### G38. A folded ASSERT_ROLLBACK removes one of two linkage pairs when the page walk and the fold both attached the entry

`src/exec/assertion_replay.cpp:189` - finder's severity **low**, finder's confidence **medium**, slice `exec-assertion`

Symbols: `CompensateReservation`, `GiveBackReservation`, `BoundCabin::Unapply`, `BoundCabin::DedupeEntryLinkage`, `RecoverAssertions`

**Claim.** After a base, the page walk attaches every unmarked entry on the cabin's pages and the fold's Apply attaches again for a post-base ASSERT_RESERVE; DedupeEntryLinkage reconciles only after the scan. A rollback folded in between finds the pair, skips the relink, and Unapply erases a single occurrence. The surviving copy is an orphaned entry still linked to its group. The header is right; the linkage is not, so the spec's header == sum(entries) proof fails. Only VerifyAgainstEntries reads this, and no production path calls it. The CL give-back path avoided this by running after the reconcile.

**Evidence as the finder read it.** assertion_recover.cpp:218 walk at close_base (attaches entries not marked orphaned, :69-88); assertion_replay.cpp:105 fold Apply adds the pair again; assertion_replay.cpp:180-190 CompensateReservation relinks only if absent, then Unapply; bound_cabin.cpp:375-401 Unapply `header->entries.erase(at)` removes one; assertion_recover.cpp:394-399 Dedupe runs after the scan, and :401-403 says the give-back runs 'after the reconcile above, so each pair is linked once'. bound_cabin.cpp:446-480 VerifyAgainstEntries counts every linked entry, orphaned or not. tests/assertion_recover_test.cpp:1311 covers the duplicate without a rollback; :1853 marks the page before recovery, so the walk skips it.

**Failure scenario.** Checkpoint (base); a transaction reserves entry E in an existing group (ASSERT_RESERVE after the base); the tail page is written back with E unmarked (a later checkpoint's flush or pool writeback); the transaction aborts and ASSERT_ROLLBACK(E) is logged; crash before the marked page is written. Mount: walk attaches E, fold attaches E again, rollback fold removes one. The recovered group links an orphaned entry its count excludes; VerifyAgainstEntries answers Corruption for a correct header.

**Fix as the finder proposed it.** Remove every occurrence of the pair when a reservation is given back during a fold: in CompensateReservation, after the Unapply, erase remaining copies of `at` from the group (or have BoundCabin::Unapply/UnapplyDeparture erase all occurrences with erase/remove; live linkage holds each pair once, so live behaviour is unchanged). Add the cell: reserve after the base, entry on the page unmarked, rollback logged, recover, VerifyAgainstEntries OK.

#### G39. CREATE NAMESPACE's well-known-name refusal exists only on the Catalog object that ran Bootstrap()

`src/catalog/catalog.cpp:2270` - finder's severity **low**, finder's confidence **high**, slice `catalog-1`

Symbols: `Catalog::CreateNamespace`, `Catalog::InitWellKnownObjects`, `Catalog::Bootstrap`, `SysObjectRegistry`, `Catalog::sys_objects_`

**Claim.** CreateNamespace refuses a name the in-memory registry holds (`namespaceSys`, `type_int`, ...) with AlreadyExists. The registry is filled only by InitWellKnownObjects, whose single caller is Bootstrap() (671). Bootstrap runs only when the volume is created: bootstrap.cpp's existing-database branch constructs a bare Catalog, and every peer core emplaces one (core_runtime.cpp:228). So `sys_objects_` is empty on every mount after the first and on every core but 0, and the header's "name-unique across the registry and the page" holds only in the creating process on core 0. Nothing else in production reads the registry.

**Evidence as the finder read it.** grep InitWellKnownObjects over src include tests sim: one call, catalog.cpp:671 inside Bootstrap(). grep `.Bootstrap()` over src sim: bootstrap.cpp:126 only (fresh branch); bootstrap.cpp:88-94 "Catalog::Bootstrap() is deliberately NOT called here". core_runtime.cpp:228 `runtime->catalog_.emplace(*runtime->store_, config.inline_cell_width);`. grep sys_objects_ / sys_objects(): catalog.cpp:581, 590 (Register), 2270 (the check), tests/catalog_test.cpp:70, 74.

**Failure scenario.** Fresh volume, session on core 0: `CREATE NAMESPACE namespacePublic` -> `AlreadyExists ... is a well-known catalog object`. Restart the server (or run the same statement from a session accepted on core 1 at cores >= 2): GetByName searches an empty registry, the check passes and the namespace is created. One statement, two answers, decided by process age and accepting core.

**Fix as the finder proposed it.** Make the registry a property of the object, not of bootstrap: call InitWellKnownObjects() from Catalog's constructor (dropping its noexcept) and remove the call at catalog.cpp:671, so every catalog refuses the same names. Add a cell to tests/catalog_test.cpp that asks CreateNamespace("namespacePublic") of a second Catalog built over the bootstrapped store. (The alternative, deleting SysObjectRegistry and the check, changes the refusal on the bootstrapping core and the two cells at catalog_test.cpp:67 and :203.) Covered today by CatalogTest.ANamespaceNameIsUniqueAndTheTwoReservedSpellingsAreRefused and BootstrapRegistersWellKnownObjects, both on a catalog that ran Bootstrap() itself.

#### G40. CreateCabin and CreateForeignKey read a failed duplicate scan as "none exists"

`src/catalog/catalog.cpp:3606` - finder's severity **low**, finder's confidence **medium**, slice `catalog-2`

Symbols: `Catalog::CreateCabin`, `Catalog::FindCabinOnColumn`, `Catalog::CreateForeignKey`, `Catalog::FindForeignKeyOnColumn`

**Claim.** Both doors test `Find...OnColumn(...).ok()` for their one-per-column rule. The finder returns NotFound for "none" but also returns the scan's own failure (a chain page that cannot be faulted: ResourceExhausted from the bounded pool, an I/O or checksum error). Any non-OK status is taken as "the column is bare" and the insert goes ahead. The Status is dropped where the rule it guards is "two rows for one column leave one set nothing serves".

**Evidence as the finder read it.** catalog.cpp:3606 `if (FindCabinOnColumn(rel_oid, col_pos).ok()) return AlreadyExists` then InsertCabinRow; 3690-3698 FindCabinOnColumn `if (!rows.ok()) return rows.status();`; 3781 the same shape with FindForeignKeyOnColumn (3827-3836). ScanAll (72-141) returns any ChainVisit failure. Compare ResolveRelation 2210, which separates kNotFound from other codes.

**Failure scenario.** sys.cabins spans two pages; column (t, 3)'s cabin row is on the second. CREATE CABIN ON t(c) runs while the pool is at its ceiling: under page 12's hold the scan's fault of page two is refused ResourceExhausted, `.ok()` is false, and the code proceeds. InsertRow finds room on the root page (a slot DROP CABIN gave back) and writes a second sys.cabins row for the column. InitTableAccess keeps whichever row it meets last in cabin_ids; the other id's set is never served or dropped by column.

**Fix as the finder proposed it.** At both sites keep the status: `auto existing = FindCabinOnColumn(rel_oid, col_pos); if (existing.ok()) return Status::AlreadyExists(...); if (existing.status().code() != StatusCode::kNotFound) return existing.status();` - same refusal and message when a row exists, no change when none does. Same for FindForeignKeyOnColumn at 3781. Covered by tests/catalog_test.cpp, tests/catalog_name_rig_test.cpp, tests/cabin_optimizer_exec_test.cpp, tests/foreign_key_test.cpp.

#### G41. `--restore-target latest` reads a missing or unreadable archive directory as an empty archive and restores to the stop

`src/server/restore.cpp:457` - finder's severity **low**, finder's confidence **high**, slice `superblock-backup`

Symbols: `LayOutRestore`, `RestoreRequest::archive_dir`, `RestoreRequest::target_latest`

**Claim.** For a target past the stop, `LayOutRestore` only checks that `archive_dir` is a non-empty string (line 372). The copy loop ends at the first `!fs::exists(archived, ec)`, which is also the answer for a directory that does not exist or cannot be read. With `target_latest` no later check applies: the `end < target` NotFound at 497-506 runs only for an LSN target. The restore therefore succeeds having read no archived segment, though backup.md B14 says `latest` reads every archived segment.

**Evidence as the finder read it.** restore.cpp:364, 372-375 (only `archive_dir.empty()` is refused); 454-457 (`if (!fs::exists(archived, ec)) break;`); 482-507 (every refusal is conditioned on `stopped_early` or `target_lsn != 0`); main.cpp:309-317 assigns `--restore-archive` unchecked; :418-423 prints only `segments to <n>`.

**Failure scenario.** `kds_server --restore-from /backups/b --restore-archive /archive/kdz --restore-target latest`, where the path is mistyped or not mounted. `fs::exists` is false for segment stop+1, so the loop breaks with `last_segment == stop_segment`. The scan ends cleanly at the stop, nothing is refused, and the layout is kept. The instance recovers to the backup's stop and starts serving under a fresh lineage. Every transaction archived after the stop is absent, with no error.

**Fix as the finder proposed it.** After the `archive_dir.empty()` check, refuse when `!fs::is_directory(request.archive_dir, ec) || ec`, with NotFound naming the directory. In the loop, tell 'absent' from 'cannot stat': use `fs::status` and return IoError on an error other than not-found. Optionally also require `scanned.value().last_segment == last_segment` when `first_past == 0`, so a scan that ends before the last laid-out segment is refused too.

#### G42. A failed `waitpid` on archive_command is read as exit 0, so the segment counts as archived

`src/server/wal_archive.cpp:200` - finder's severity **low**, finder's confidence **medium**, slice `superblock-backup`

Symbols: `WalArchiver::ArchiveOne`

**Claim.** `while (::waitpid(pid, &rc, 0) < 0 && errno == EINTR) {}` leaves the loop on any other failure with `rc` still 0. `WIFEXITED(0)` is true and `WEXITSTATUS(0)` is 0, so `ArchiveOne` returns OK. The header's contract is "exit 0 means durable"; here an unknown outcome is reported as durable.

**Evidence as the finder read it.** wal_archive.cpp:199-208: `int rc = 0;`, the EINTR-only loop, then `if (!WIFEXITED(rc) || WEXITSTATUS(rc) != 0)`. :136-138 advance `next_` and the hold on OK. `grep -rn 'SIGCHLD\|SA_NOCLDWAIT\|sigaction' src include` returns nothing, so the server keeps whatever SIGCHLD disposition it inherited across exec.

**Failure scenario.** The server is launched by a parent that ignores SIGCHLD (`trap '' CHLD` in a run script, or a supervisor that sets SIG_IGN; ignored dispositions survive exec). The spawned child is auto-reaped, so `waitpid` returns -1/ECHILD once it ends. A failing archive_command (`exit 1`, target full) is counted as success: `next_` advances, the floor passes the segment, and the recycler removes it. The archive now has a hole; PITR to an LSN is refused NotFound and `latest` stops short.

**Fix as the finder proposed it.** Keep the result: `pid_t waited; do { waited = ::waitpid(pid, &rc, 0); } while (waited < 0 && errno == EINTR);` then `if (waited != pid) return Status::IoError("archive_command: waitpid: " + std::string(std::strerror(errno)));` before the WIFEXITED test. Covered today only on the success path by `WalArchiverTest.AnArchiveCommandIsHandedThePathAndTheName`.

#### G43. Redo's not-dirty filter cannot fire on any Analyze result; two report members are never read

`src/wal/redo.cpp:376` - finder's severity **low**, finder's confidence **high**, slice `wal-recover`, estimated net lines removed 35

Symbols: `Redo`, `RedoStats::skipped_not_dirty`, `RedoStats::deferred_assertions`, `RecoveryReport::orphaned_records`, `MountRecovery::redo_skipped_not_dirty`

**Claim.** Since one stream, `note_dirty` is first-nonzero-wins over a forward scan, and redo scans a subset of analysis's range. Every page-touching record therefore has an entry at or below its own LSN: a record's own LSN, or a CHECKPOINT_BEGIN's recLSN, which is below that BEGIN and so below every later record. Both disjuncts are unreachable. The comment's 'dirtied, written back, re-dirtied' case does not reach it either: the earlier record enters the page first. The one test that sees it hand-edits the result. Also dead: `RedoStats::deferred_assertions` (written, never read) and `RecoveryReport::orphaned_records` (never written or read).

**Evidence as the finder read it.** analysis.cpp:44-47 (`emplace`, replace only an entry of 0), :106-111, :122-127, :169-174 (every page a record names is entered). redo.cpp:363-380. tests/wal_redo_test.cpp:306-308 sets `analysis.dirty_pages[kPage] = analysis.end_lsn` by hand. `grep -rn skipped_not_dirty src include tests sim tools`: redo.cpp:378, redo.hpp:63, mount_recovery.cpp:54 and :81 (a log line), mount_recovery.hpp:86, wal_redo_test.cpp:315. `grep -rn deferred_assertions`: redo.cpp:500 and redo.hpp only. `grep -rn orphaned_records`: recovery.hpp:113 only.

**Fix as the finder proposed it.** Delete the filter block (redo.cpp:363-380), `RedoStats::skipped_not_dirty`, `MountRecovery::redo_skipped_not_dirty` and its fragment of the Info line, `RedoStats::deferred_assertions` and its increment, `RecoveryReport::orphaned_records`, and the cell `RedoTest.ARecordBelowItsPagesRecLsnIsSkippedAndThePageNeverFaulted`. `dirty_pages` stays for the redo start. Same records applied, same refusals; the page_lsn gate already skips what the filter claimed. Cover: tests/wal_redo_test.cpp, wal_recovery_test.cpp, mount_recovery_test.cpp.

#### G44. PageRef::MarkDirty and its MarkFrameDirty hook have no production caller; PinnedGet aliases are test-only

`include/kds/storage/page_store.hpp:123` - finder's severity **low**, finder's confidence **high**, slice `storage-pool`, estimated net lines removed 22

Symbols: `PageRef::MarkDirty`, `PageStore::MarkFrameDirty`, `DevicePageStore::MarkFrameDirty`, `DevicePageStore::PinnedGet`, `DevicePageStore::PinnedGetForRead`

**Claim.** `PageRef::MarkDirty()`, the virtual `PageStore::MarkFrameDirty` and `DevicePageStore::MarkFrameDirty` exist for "a read fetch that turns out to write". No engine code does that: every writer fetches with Get. The path is also unsafe on the shared pool it lives in - a write under a shared page latch can be copied half-done by a writeback. Separately, `PinnedGet`/`PinnedGetForRead` are pre-MG01 spellings of Get/GetForRead kept only for one test file.

**Evidence as the finder read it.** `grep -rn "MarkDirty()\|MarkFrameDirty" src include tests sim fuzz tools`: definitions at page_store.hpp:123, 389, 817-819, device_page_store.hpp:1284, device_page_store.cpp:2838-2845; callers only tests/eviction_test.cpp:147 (EvictionTest.AHandleSeesAndCanDirtyItsOwnBytes) and tests/scan_row_walk_test.cpp:252, 276. page_mgr's BufferPool does not override the hook. `grep -rn PinnedGet src include tests sim fuzz tools`: device_page_store.hpp:620-621 and six uses in tests/eviction_test.cpp (95, 105, 120, 139, 249, 901).

**Fix as the finder proposed it.** Delete PageRef::MarkDirty, PageStore::MarkFrameDirty and the DevicePageStore override, and the two comment references to them (page_store.hpp:285-288). In the three test sites fetch with `Get` instead of `GetForRead` + `MarkDirty` (drop the MarkDirty half of AHandleSeesAndCanDirtyItsOwnBytes). Delete PinnedGet/PinnedGetForRead and spell the six test calls `Get`/`GetForRead`. No production behaviour changes.

#### G45. StructuralChange / IndexChange carry fields nothing in production reads; two parallel change-list types hold what is one list of page ids

`include/kds/storage/insert_placement.hpp:33` - finder's severity **low**, finder's confidence **high**, slice `storage-trees`, estimated net lines removed 30

Symbols: `StructuralChange`, `IndexChange`, `InsertPlacement::Record`, `IndexInsertResult::Record`, `kMaxStructuralChanges`, `kMaxIndexChanges`, `CommandDispatcher::LogSplit`

**Claim.** Both split results record `{page_id, is_new_page[, min_key]}` per page, but every production consumer reads `page_id` only. `StructuralChange::is_new_page` is false at all 11 btree.cpp sites; `min_key` is 0 at ten and `id` at one, never read. `IndexChange::is_new_page` is set at 6 sites and read only by a test. The header's rationale (the heap chain produces InsertPlacement, PAGE_INIT needs min_key) is stale: only btree.cpp builds one. With the fields gone, InsertPlacement and IndexInsertResult duplicate the same array/count/changes()/restructured()/Record() with equal bounds (33).

**Evidence as the finder read it.** `grep -rn is_new_page src include tests sim fuzz tools`: writers btree.cpp (11), index_tree.cpp (6); readers tests/btree_test.cpp:285,300,308 and tests/index_tree_test.cpp:422 only. Consumers: command_dispatcher.cpp:5559-5563 copies `change.page_id` into a vector<PageId>; index_maintain.cpp:232-234 pushes `change.page_id`. `grep -rn 'StructuralChange\|InsertPlacement' src include -l` shows no heap_chain or catalog producer (heap_chain.hpp:76 has its own ChainInsertResult). kMaxStructuralChanges = 2+2*15+1 = 33; kMaxIndexChanges = 2*16+1 = 33.

**Fix as the finder proposed it.** Make both lists `std::array<PageId, N>` with `Record(PageId)` and `changes()` returning `std::span<const PageId>`; drop StructuralChange and IndexChange. LogSplit then passes `placed.changes()` straight to LogTreeSplit (no copy loop) and index_maintain assigns the span. Optionally fold the shared quintet into one `storage::SplitPages` member used by both results. Same pages, same order, same BTREE_SPLIT record. Tests to adapt: tests/btree_test.cpp:284-308 and 1868, tests/index_tree_test.cpp:421-423; covered by btree_test, index_tree_test, sorted_leaf_crash_test.

#### G46. Identity helper AsPage (two copies, 13 call sites), four uncalled index-page accessors and a test-only IndexLeafCount

`src/storage/index/index_tree.cpp:32` - finder's severity **low**, finder's confidence **high**, slice `storage-trees`, estimated net lines removed 45

Symbols: `AsPage`, `IndexInternalView::set_leftmost_child`, `IndexInternalView::key_width`, `IndexLeafView::key_width`, `IndexLeafView::entry_width`, `IndexLeafCount`

**Claim.** `AsPage(std::span<std::byte>)` rebuilds a fixed-extent span from `PageRef::bytes()`, which already returns `std::span<std::byte, kPageSize>`; both copies and their comments ("the store hands out dynamic spans") are stale no-ops. `IndexInternalView::set_leftmost_child`, `IndexInternalView::key_width()`, `IndexLeafView::key_width()` and `IndexLeafView::entry_width()` have no caller in src, include, tests, sim, fuzz or tools. `IndexLeafCount` is reached only from two test cells.

**Evidence as the finder read it.** page_store.hpp:116 `std::span<std::byte, kPageSize> bytes() const noexcept`. AsPage: btree.cpp:66 (uses 699, 838), index_tree.cpp:32 (uses 85, 150, 165, 180, 309, 318, 611, 644, 666). `grep -rnE '\.key_width\(\)|\.entry_width\(\)|set_leftmost_child' src include tests sim fuzz tools` returns only the declaration and definition of set_leftmost_child (index_page.hpp:338, index_page.cpp:338). `grep -rn IndexLeafCount`: index_tree.hpp:233, index_tree.cpp:649, tests/index_tree_test.cpp:145, 864.

**Fix as the finder proposed it.** Delete both AsPage helpers and pass `ref.bytes()` directly at the 13 sites. Delete the four accessors (index_page.hpp:278, 279, 335, 338; index_page.cpp:125, 126, 334, 338-342). Move IndexLeafCount into tests/tree_structure.hpp (it already walks index leaves there) or delete it and count leaves in the two cells. No production behaviour changes. Covered by tests/index_tree_test.cpp, index_race_test.cpp, btree_test.cpp.

#### G47. storage::BufferPool (page_mgr) is compiled into the engine library but referenced only by tests

`src/storage/page_mgr/page_mgr.cpp:45` - finder's severity **low**, finder's confidence **high**, slice `storage-pages`, estimated net lines removed 720

Symbols: `storage::BufferPool`, `storage::Frame`, `storage::BufferPoolCheckpointTarget`

**Claim.** page_mgr.hpp/.cpp and checkpoint_target.hpp (720 lines: Frame, BufferPool, BufferPoolCheckpointTarget) are built into the `kds` library, yet no file under src/, sim/, fuzz/ or tools/ includes them; the server's pool is DevicePageStore. The class's own header says it 'serves tests'. Meanwhile wal.md still names `BufferPool::Flush` as where WAL-before-data is enforced, which misdirects a reader to a class the server never instantiates.

**Evidence as the finder read it.** CMakeLists.txt:81 `src/storage/page_mgr/page_mgr.cpp` in the library sources. grep `page_mgr/` includes: only tests/page_mgr_test.cpp, page_mgr_wal_gate_test.cpp, wal_checkpointer_test.cpp, subsystem_logging_test.cpp, superblock_checkpoint_anchor_test.cpp. grep -w `BufferPool|BufferPoolCheckpointTarget` in src include sim fuzz tools outside page_mgr: comments only (checkpointer.hpp:69, page_store.hpp:17,249, durability.hpp:10). page_mgr.hpp:13-15 'Not on the server's path ... this class serves tests'.

**Fix as the finder proposed it.** Move the three files out of the engine library into a test-support target (or delete them with page_mgr_test.cpp and page_mgr_wal_gate_test.cpp, and give the three scaffold users PageStoreCheckpointTarget over InMemoryPageStore); drop CMakeLists.txt:81; reword wal.md's WAL-before-data paragraphs to name DevicePageStore's gate. No server behaviour, record or lock order changes. Tests: the five files listed in evidence.

#### G48. FkParentVerdicts carries AK-S3's retired collect-pass surface: set_collected / collected / collected_, size, empty

`include/kds/exec/fk_check.hpp:136` - finder's severity **low**, finder's confidence **high**, slice `exec-rows-index`, estimated net lines removed 14

Symbols: `FkParentVerdicts::set_collected`, `FkParentVerdicts::collected`, `FkParentVerdicts::size`, `FkParentVerdicts::empty`, `FkParentVerdicts::Put`

**Claim.** AT-S5f retired the cross-owner collect pass, but its half of `FkParentVerdicts` stayed. `set_collected()` has no caller anywhere, so `collected()` could only ever be false, and it has no caller either. `size()` and `empty()` are unused, and `Put`'s bool ("so a caller can count descents") is discarded at its one call. The comment still says the flag "changes what a miss in the per-row check means"; `CheckForeignKeyOnWrite` has exactly one meaning for a miss (NotImplemented), so the header documents a behaviour no code has.

**Evidence as the finder read it.** `grep -rnE "set_collected|\.collected\(\)|->collected\(\)" src include tests sim fuzz` -> only fk_check.hpp:144 (the definition). `grep -n "fk_held\.|into\.(size|empty|Put|Find)|held\.(size|empty|Find)" src/server/command_dispatcher.cpp` -> only `Find` (4571, 4681, 4749) and `into.Put(fk.rel_oid, tuple_key, resolved);` (4634, result unused). No test names the class (tests/foreign_key_test.cpp:560 is a comment). `git log -S set_collected` -> 94a0b557 (AK-S3) added it, f247c523 (AT-S5f) removed its users.

**Fix as the finder proposed it.** Delete lines 136-137 (`size`, `empty`), 139-145 (the AK-S3 comment, `set_collected`, `collected`) and 153 (`collected_`); make `Put` return void; trim the "A map (AK-S3)" comment to the dedup reason. No caller changes. Covered by tests/foreign_key_test.cpp, tests/fk_parent_hold_test.cpp, tests/fk_cross_core_rig_test.cpp (through the dispatcher).

#### G49. exec::EncodeIndexKey has no production caller; the three production encoders loop over EncodeIndexKeyColumn themselves

`src/exec/index_key.cpp:277` - finder's severity **low**, finder's confidence **high**, slice `exec-rows-index`, estimated net lines removed 38

Symbols: `EncodeIndexKey`, `EncodeIndexKeyColumn`, `EncodeKeyInto`

**Claim.** `EncodeIndexKey` (the composite and prefix encoder) is called only from tests/index_key_test.cpp. Production encodes keys in three other places, each with its own loop over `IndexKeyColumnWidth` and `EncodeIndexKeyColumn`. The header's claim that it "makes prefix seeks work with no second code path" is therefore untrue of the engine. Comments in schema.hpp:505 and index_page.hpp:78 name it as the producer of `key_width` bytes, which it is not.

**Evidence as the finder read it.** `grep -rnw EncodeIndexKey src include tests sim fuzz tools`: definition (index_key.cpp:277, index_key.hpp:134), two comments (include/kds/catalog/schema.hpp:505, include/kds/storage/index/index_page.hpp:78), and tests/index_key_test.cpp:242, 264, 270. Production encoders: src/exec/index_maintain.cpp:81-102 (EncodeKeyInto), src/exec/step_compiler.cpp:1145-1168, src/exec/step_vm.cpp:1426-1435.

**Fix as the finder proposed it.** Delete `EncodeIndexKey` (index_key.cpp:277-306) and its declaration and comment (index_key.hpp:127-135). In tests/index_key_test.cpp replace its three uses with a local helper that loops `EncodeIndexKeyColumn` (the file already has one-column helpers at :95-98). Point the two comments at `EncodeIndexKeyColumn`. No engine behaviour changes. Covered by tests/index_key_test.cpp.

#### G50. Two compatibility paths serve only volumes superblock 35 refuses: the ASSERT_COMMIT fold and CheckGroupKeyKinds

`src/exec/assertion_replay.cpp:112` - finder's severity **low**, finder's confidence **medium**, slice `exec-assertion`, estimated net lines removed 170

Symbols: `ReplayCommit`, `CheckGroupKeyKinds`, `StoredKeyKind`, `GroupKeyKinds`, `BoundCabinPage::ClearReserved`, `DecodeAssertCommit`, `EncodeAssertCommit`

**Claim.** ReplayCommit exists so a log written before CK mounts; CheckGroupKeyKinds exists to find groups keyed 'as written' before the 2026-10-11 coercion fix. Decode refuses every superblock but 35, with no migration, and version 35 (CL-S1, 2026-11-02) postdates both. No mountable volume can hold an ASSERT_COMMIT record or an as-written group key, and no current path writes either. CK-Q4 kept the arm only because the volume could not say when it was written; the bump now says it. The spec lines that keep both are stale on this point.

**Evidence as the finder read it.** superblock.hpp:229 kSuperBlockVersion = 35, :481 Decode refuses any other version. `git merge-base --is-ancestor 9fd02f2e 8751ec2f` (CK-S1 precedes the v35 bump); e4192540 (2026-10-11, CheckGroupKeyKinds and the coercion) precedes 8751ec2f too. ASSERT_COMMIT writers: none (grep kAssertCommit in src: replay arm, redo's list, record name only; tests/assertion_crash_test.cpp:107 pins that none is written). assertion_replay.cpp:109-134, 231-232; assertion_check.cpp:119-169; mount_recovery.cpp:296-306; bound_cabin.cpp:74-118 GroupKeyKinds and cabin_bound_page.cpp:192 ClearReserved have no other caller. KeyFor (assertion_check.cpp:60-73) and the build key every path in the stored kind.

**Fix as the finder proposed it.** Delete ReplayCommit and answer kAssertCommit the way retired kinds are answered (add it to IsRetiredRecordType, refused Corruption by analysis and redo) or as a no-op arm; delete CheckGroupKeyKinds, StoredKeyKind, GroupKeyKinds, the mount's call, ClearReserved and Encode/DecodeAssertCommit. The record number stays reserved. Update assertion.md sections 6.2 and 7 and drop the cells that hand-build these inputs (tests/assertion_wal_test.cpp commit cells, AssertionGroupKeyKindsTest). No mountable volume changes behaviour.

#### G51. Uncalled accessors, a counter nothing reads, and fold arms recovery never reaches

`include/kds/exec/assertion_check.hpp:210` - finder's severity **low**, finder's confidence **high**, slice `exec-assertion`, estimated net lines removed 35

Symbols: `AssertionEnforcer::unenforceable`, `AssertionEnforcer::empty`, `BoundCabinChainWriter::pages`, `AssertionReplayContext::Drop`, `ReplayAssertionRecord`

**Claim.** Four pieces of the slice have no production reader. `AssertionEnforcer::unenforceable()` has no caller at all. `BoundCabinChainWriter::pages()` and the `pages_` it returns are written in two places and read nowhere. `AssertionEnforcer::empty()` is called by one test only. RecoverAssertions returns on ASSERT_DROP and ASSERT_PENDING before it calls the fold, so ReplayAssertionRecord's arms for both, the `AssertionReplayContext::Drop` virtual and `RecoveryContext::Drop` run only when a test calls the fold directly.

**Evidence as the finder read it.** grep `unenforceable()` over src include tests sim fuzz tools: only assertion_check.hpp:210 and assertion_check.cpp:210-213. grep `\.pages()` and `pages_` for the chain writer: only assertion_build.hpp:78,130 and the writes at assertion_build.cpp:72,138. grep `.empty()` on an enforcer: tests/assertion_race_test.cpp only (decl assertion_check.hpp:189, def assertion_check.cpp:176-179). assertion_recover.cpp:307-316 (PENDING returns) and :318-325 (DROP returns) precede both ReplayAssertionRecord calls (:341, :366), the only production callers. Arms: assertion_replay.cpp:235-245; Drop: assertion_replay.hpp:63-65, assertion_recover.cpp:108-111; test users: tests/assertion_wal_test.cpp:147,498, tests/assertion_build_test.cpp:276.

**Fix as the finder proposed it.** Delete `unenforceable()`. Delete `pages()` and `pages_` unless the chain-bound finding's fix takes `pages_` as its counter. Delete the kAssertDrop and kAssertPending arms of ReplayAssertionRecord, `AssertionReplayContext::Drop`, `RecoveryContext::Drop` and the cell `AssertionReplayTest.DropForgetsTheDirectory` (the kept behaviour, a drop of a catalogued assertion is not folded, is pinned by `ADropRecordOfAnAssertionTheCatalogListsIsNotFolded`). Move `empty()` into the race test or delete it with its one use. No production path changes.

#### G52. Catalog::FindIndexesForTable is reached only by two test cells

`include/kds/catalog/catalog.hpp:1310` - finder's severity **low**, finder's confidence **high**, slice `catalog-1`, estimated net lines removed 11

Symbols: `Catalog::FindIndexesForTable`

**Claim.** The method has a declaration and a definition and no production caller: every engine path that wants a relation's indexes reads `TableAccess::indexes` (filled by InitTableAccess) or ListIndexes(). It is a second, unfiltered full scan of sys.indexes kept alive by tests alone.

**Evidence as the finder read it.** grep -rn FindIndexesForTable src include tests sim fuzz tools: include/kds/catalog/catalog.hpp:1310 (declaration), src/catalog/catalog.cpp:4233 (definition), tests/catalog_test.cpp:457 and :553. No other hit.

**Fix as the finder proposed it.** Delete the declaration (catalog.hpp:1310) and the definition (catalog.cpp:4233-4242); in tests/catalog_test.cpp:457 and :553 filter `catalog_.ListIndexes()` by table_oid (or read `InitTableAccess(oid)->indexes`). No production behaviour changes.

#### G53. SysObjectRegistry is vestigial: its one production reader is a CREATE NAMESPACE refusal that works only on a fresh volume's first run on core 0

`src/catalog/catalog.cpp:2270` - finder's severity **low**, finder's confidence **high**, slice `catalog-2`, estimated net lines removed 110

Symbols: `SysObjectRegistry`, `Catalog::InitWellKnownObjects`, `Catalog::sys_objects`, `Catalog::CreateNamespace`

**Claim.** The registry (a class, a header, a .cpp, 22 registrations) is filled only by InitWellKnownObjects, which only Catalog::Bootstrap calls - the fresh-database path. A remounted volume's catalog and every peer core's catalog hold an empty registry. Its only production read is CreateNamespace's `GetByName(name)` refusal, whose stated purpose is protecting the registry's own lookup. GetByOid and sys_objects() are read by one test cell. well_known.hpp still says the registrations "write into sys.objects"; they do not.

**Evidence as the finder read it.** `grep -rn "sys_objects_\|InitWellKnownObjects" src include`: Register at catalog.cpp:581, 590; read at 2270 only; InitWellKnownObjects called at 671 only (Bootstrap). bootstrap.cpp:92 (existing volume) and core_runtime.cpp:228 (peer core) construct a Catalog without Bootstrap(). `grep -rn "sys_objects()\|GetByOid" src include tests sim fuzz`: tests/catalog_test.cpp:70, 74 only. No sys view reads the registry (src/server/sys_views.cpp has no reference).

**Fix as the finder proposed it.** Delete include/kds/catalog/sys_object_registry.hpp, src/catalog/sys_object_registry.cpp (and its CMake line), InitWellKnownObjects, the `sys_objects_` member and accessor, and the check at catalog.cpp:2266-2273; fix the two stale comments in well_known.hpp (47, 271-272) and catalog.hpp (447-449). Not strictly behaviour-preserving: `CREATE NAMESPACE namespacePublic` / `type_int` stops being AlreadyExists in the one state where it is today (fresh volume, first run, core 0) and becomes what it already is after a restart or on any other core. If the refusal is wanted, it must become a constexpr name list every catalog reads. Tests to drop or restate: catalog_test.cpp BootstrapRegistersWellKnownObjects (67-77) and lines 203-207.

#### G54. Three unreferenced symbols: Catalog::FindIndexesForTable, catalog::kMaxPatternDirDepth, CatalogCache::pattern_entries

`include/kds/catalog/rows.hpp:1000` - finder's severity **low**, finder's confidence **high**, slice `catalog-2`, estimated net lines removed 25

Symbols: `Catalog::FindIndexesForTable`, `catalog::kMaxPatternDirDepth`, `CatalogCache::pattern_entries`

**Claim.** FindIndexesForTable has no production caller; InitTableAccess filters ListIndexes itself. catalog::kMaxPatternDirDepth is a second definition of the directory depth bound: every use in the tree resolves to stats::kMaxPatternDirDepth (waystone_dir.hpp:93), which carries the stronger pair of static_asserts, so the catalog copy can drift unread (rules: no second name for one quantity). CatalogCache::pattern_entries() is referenced nowhere, tests included.

**Evidence as the finder read it.** `grep -rn FindIndexesForTable src include tests sim fuzz tools`: definition catalog.cpp:4233, declaration catalog.hpp:1310, tests/catalog_test.cpp:457 and 553 only. `grep -rn kMaxPatternDirDepth src include tests`: rows.hpp:1000-1001 (definition and its own static_assert); every other hit is in src/stats/waystone_dir.cpp, include/kds/stats/*.hpp or tests/waystone_dir_test.cpp, all in or using kds::stats. `grep -rn pattern_entries src include tests sim fuzz tools`: catalog_cache.hpp:251 only.

**Fix as the finder proposed it.** Delete Catalog::FindIndexesForTable (catalog.cpp:4233-4242, catalog.hpp:1310) and restate tests/catalog_test.cpp:457 and 553 over ListIndexes() filtered by table_oid; delete rows.hpp:992-1001 (the comment, the constant and its static_assert), leaving stats::kMaxPatternDirDepth the one definition; delete catalog_cache.hpp:251. No behaviour, refusal, lock order or WAL record changes. tests/waystone_dir_test.cpp already pins the stats constant.

#### G55. restore.hpp surface nothing in production uses: `MarkRestoreOwed(path)`, `DataFileCheck::pages_forgotten`, `ForgetUnwrittenPages`' declaration and `out`

`src/server/restore.cpp:42` - finder's severity **low**, finder's confidence **high**, slice `superblock-backup`, estimated net lines removed 20

Symbols: `MarkRestoreOwed`, `MarkRestoreOwedOn`, `ForgetUnwrittenPages`, `DataFileCheck::pages_forgotten`, `PrepareRestoredVolume`

**Claim.** Three unused pieces. (1) `MarkRestoreOwed(const std::string&, ...)` has no production caller: `LayOutRestore` and the sim go through `PrepareRestoredVolume` -> `MarkRestoreOwedOn`; only tests call the path overload, and it runs `CheckWindow` twice. (2) `DataFileCheck::pages_forgotten` is incremented at restore.cpp:197 and read nowhere. (3) `ForgetUnwrittenPages` is declared publicly with an `out` parameter, but its one caller is `PrepareRestoredVolume` in the same file and passes none.

**Evidence as the finder read it.** `grep -rn 'MarkRestoreOwed(' src sim tools tests`: the definition at restore.cpp:42 and nine calls in tests/backup_restore_test.cpp (205, 254, 269-272, 406, 459, 574); expeditor.cpp only names it in a comment. `grep -rn pages_forgotten src include tests sim tools fuzz`: restore.hpp:31 and restore.cpp:197 only. `grep -rn ForgetUnwrittenPages src tests sim tools`: restore.cpp:228 (definition), :308 (the call, no `out`), comments.

**Fix as the finder proposed it.** Delete `pages_forgotten` and its increment. Make `ForgetUnwrittenPages` file-local with no `out` (or call `WalkDataFile(device, true, nullptr)` from `PrepareRestoredVolume`) and drop its declaration, keeping the header's comment on `PrepareRestoredVolume`. Move `MarkRestoreOwed(path)` into a helper in tests/backup_restore_test.cpp that opens a `FilePageDevice` and calls `MarkRestoreOwedOn`; `CheckWindow` still runs first there, so the InvalidArgument cells at :269-272 need a real file or a direct `MarkRestoreOwedOn` call. No production behaviour changes.

#### G56. Every armed page hit re-proves allocation under the instance-wide free-map latch

**Taken by DO's E4b** (`instructions/v3.5.0/workorder-do-frame-table-long-holds.md`
§7, 2026-11-21, on the operator's standing go-ahead): the armed hit asks no
bit, the unarmed `Resolve` is unchanged (DO-R2), and `page.md` and
`rules.md` are reworded. The entry below is the audit's as it stood.

`src/storage/device_page_store.cpp:1044` - finder's severity **low**, finder's confidence **medium**, slice `storage-pool`

Symbols: `DevicePageStore::Resolve`, `DevicePageStore::FetchAndPin`, `DevicePageStore::IsAllocated`, `DevicePageStore::FreePage`

**Claim.** Resolve asks IsAllocated before it looks for the frame, so each hit at cores > 1 takes `map_latch_` nested inside `frames_latch_`; the header gives this nesting as the reason the second latch exists. On a hit the check is redundant: a resident frame implies a set bit, because FreePage erases the frame and clears the bit in one hold of both latches, ReleaseClaim only clears ids that never had a frame, and a fault's id sits in `loading_`, on which FreePage defers. The armed miss path already tests the bit itself.

**Evidence as the finder read it.** device_page_store.cpp:1044-1045 `if (!IsAllocated(page_id)) return NotAllocated(page_id); if (auto it = frames_.find(page_id) ...`; armed hit path 2453-2457 calls Resolve under `hold`; miss path 2492 `if (!IsAllocated(page_id)) return NotAllocated(page_id);` before FaultIn. FreePage 1655-1699 (both latches, erase at 1692, clear at 1695), deferral on `loading_`/`claiming_`/`claimed_` at 1670. device_page_store.hpp:582-586 states "no clear bit has a resident frame"; 1573-1577 names the hit path's IsAllocated as why `map_latch_` is separate.

**Fix as the finder proposed it.** In Resolve, probe `frames_` first and serve the hit; call IsAllocated only when the frame is absent, before FaultIn. Results and refusals are unchanged (an unallocated id still answers NotFound before any device read, since it can have no frame), and no lock order is added - one nested mutex acquisition fewer per hit. Reword the header's "every accessor tests the bit" clause. Covered by tests/eviction_test.cpp, tests/page_free_test.cpp, tests/frame_table_race_test.cpp, tests/two_core_rig_test.cpp.

#### G57. The `access` parameter of BtreeVisit, BtreeVisitFrom, IndexVisit and IndexVisitFrom is kRead at every call site

`include/kds/storage/btree/btree.hpp:269` - finder's severity **low**, finder's confidence **medium**, slice `storage-trees`, estimated net lines removed 8

Symbols: `BtreeVisit`, `BtreeVisitFrom`, `IndexVisit`, `IndexVisitFrom`

**Claim.** Four whole-chain visit functions take a `storage::PageAccess access` that every caller in src, tests and sim passes as `PageAccess::kRead`. The modes that vary (kScan for the outermost SELECT walk, kWrite for UPDATE/DELETE) go through `BtreeFetchLeaf` and `BtreeVisitLeafPage`, which own the per-leaf loop for callers that need them. The parameter documents a choice nobody makes on these four.

**Evidence as the finder read it.** `grep -rn -A4 'IndexVisitFrom(\|IndexVisit(' src tests sim fuzz tools | grep PageAccess`: index_maintain.cpp:324, step_vm.cpp:1455, index_tree.cpp:675 and 12 test sites, all kRead. Same grep for BtreeVisit / BtreeVisitFrom: fk_check.cpp:347, command_dispatcher.cpp:12014, sim/integrity.cpp:298 and 10 test sites, all kRead. Varying modes: command_dispatcher.cpp:7495 (`BtreeVisitLeafPage(..., page_access, ...)`), step_vm.cpp:1951 (`BtreeFetchLeaf(..., access_mode)`).

**Fix as the finder proposed it.** Drop the parameter from the four functions; BtreeVisitFrom passes `PageAccess::kRead` to BtreeVisitLeafPage, and IndexVisitFrom calls `store.GetForRead(current)`. BtreeVisitLeafPage and BtreeFetchLeaf keep theirs. Results, pins and latch modes are unchanged. Call sites to edit: 4 in src, 1 in sim, about 22 in tests (btree_test.cpp, index_tree_test.cpp, index_race_test.cpp, tree_structure.hpp, fixed_length_tuple_test.cpp).

#### G58. RetireDeleteMarks and ScanAll carry a second `inner` Status that duplicates ChainVisit's return, and the sweep hand-rolls RetireLogged

`src/catalog/catalog.cpp:1095` - finder's severity **low**, finder's confidence **high**, slice `catalog-1`, estimated net lines removed 14

Symbols: `ScanAll`, `Catalog::RetireDeleteMarks`, `RetireLogged`, `heap::ChainVisit`

**Claim.** Both visitors assign every failure to a captured `inner` and also return it, then the caller tests `inner` before `walked`. ChainVisit returns the visitor's failure verbatim (ChainVisitOnePage -> ResolveVisit passes a non-OK status through unchanged), so `inner` non-OK implies `walked` is the same Status; CheckObjects (1596-1621), written later over the same walk, does without it. RetireDeleteMarks also spells `page.RetireSlot` + `LogCatRetire(..., kBootstrapXid, ...)` inline, which is exactly RetireLogged(wal_, store_, page, page_id, slot, kBootstrapXid).

**Evidence as the finder read it.** catalog.cpp:76, 97, 132, 138-139 (ScanAll); 1095, 1111, 1123, 1132, 1138-1139 (RetireDeleteMarks); heap_chain.cpp:210-211 `auto outcome = storage::ResolveVisit(fn(page_id, page, i), "ChainVisit"); if (!outcome.ok()) return outcome.status();` and :232 `if (!next.ok()) return next.status();`; visit.hpp:41 `if (!outcome.ok()) return outcome.status();`; catalog.cpp:296-300 RetireLogged vs 1122-1134.

**Fix as the finder proposed it.** Delete `inner` and its assignments in both functions and return `walked` (ScanAll: `if (!walked.ok()) return walked; return rows;`); in RetireDeleteMarks replace lines 1122-1134 with `if (Status s = RetireLogged(wal_, store_, page, page_id, slot, kBootstrapXid); !s.ok()) return s;`. Same statuses, same SLOT_RETIRE records, same latch order. Covered by tests/catalog_test.cpp, tests/txn_session_test.cpp and tests/purge_trigger_rig_test.cpp (the sweeps) and every catalog read.

#### G59. WalStream::ScanTail repeats ScanLog's segment walk; the scanner's 'Open resumes from this' fields have no reader

`src/wal/log_scanner.cpp:116` - finder's severity **low**, finder's confidence **high**, slice `wal-recover`, estimated net lines removed 35

Symbols: `WalStream::ScanTail`, `ScanLog`, `ScanLogToEnd`, `ScanOutcome::last_segment`, `ScanOutcome::sealed`

**Claim.** Two sites walk a segment the same way: validate the header, read the body, loop `RecordReader`, stop at PAD, compute the end. log_scanner.hpp says `ScanLogToEnd` is `WalStream::Open`'s resume and that `ScanOutcome::{last_segment, sealed}` is the pair the stream resumes from, but Open calls its own `ScanTail`. The append point and recovery's scan end must agree, which is the reason the file gives for sharing `ValidateSegmentHeader`. `ScanOutcome::last_segment` is written and never read; `sealed` is read by one test.

**Evidence as the finder read it.** Site 1: log_scanner.cpp:116-195 (ScanLog's loop). Site 2: stream.cpp:184-228 (ScanTail). log_scanner.hpp:79-81 ('WalStream resumes appending from exactly this pair') and :122-125 ('WalStream::Open's resume'). `grep -rn ScanLogToEnd src sim`: log_scanner.cpp and src/server/restore.cpp:293 only. `grep -rn '\.last_segment' src include sim tests tools`: only the two writes at log_scanner.cpp:98 and :140 (main.cpp:422 is RestoreLayout's). `.sealed` is read only at tests/wal_log_scanner_test.cpp:426.

**Fix as the finder proposed it.** Make ScanTail `auto out = ScanLogToEnd(*device_, core_id_, segment_no * segment_size_ + kSegmentHeaderSize)`, then `resume = out.end_lsn` and `sealed = out.sealed`. ScanLog from the last segment's first record gives the same three results: sealed last segment -> start + segment_size; unsealed -> last record's end; empty -> start + header. Header errors are the shared function's. Delete `ScanOutcome::last_segment`. Cover: tests/wal_stream_test.cpp reopen cells (`ReopenStopsBeforeATornRecord`), tests/wal_log_scanner_test.cpp, tests/wal_roll_instruments_test.cpp.

#### G60. The reclaim-at-the-limit loop is written twice, in ReserveFrame and BeginNoRefuseWindow

`src/storage/device_page_store.cpp:829` - finder's severity **low**, finder's confidence **medium**, slice `storage-pool`, estimated net lines removed 12

Symbols: `DevicePageStore::ReserveFrame`, `DevicePageStore::BeginNoRefuseWindow`, `DevicePageStore::InlineBatchLocked`, `DevicePageStore::ReclaimWalk`

**Claim.** Both functions run the same skeleton: an attempt loop bounded by kRefuseRetries, a fresh ReclaimWalk per attempt, and an inner loop that takes the structure latch, tests an admission condition, runs InlineBatchLocked, continues on a reclaim and breaks on `walk.Done`. They differ only in the admission test (take a slot / promise a share), ReserveFrame's drain step between walks, and the refusal text. BeginNoRefuseWindow's comment already says it promises "under the same limit an ordinary fill meets".

**Evidence as the finder read it.** Site 1, ReserveFrame, device_page_store.cpp:829-848 and 860: `for (attempt...) { ReclaimWalk walk; for (;;) { LatchGuard structure(...); <admit>; const SweepResult batch = InlineBatchLocked(); if (batch.reclaimed != 0) continue; if (walk.Done(batch, batch.progressed, SlotCountLocked())) break; } ... if (++attempt < kRefuseRetries) continue; ...`. Site 2, BeginNoRefuseWindow, 948-962: the same lines around `if (used + window_promised_ + frames <= capacity_)`.

**Fix as the finder proposed it.** One private helper, e.g. `template <class Admit> bool ReclaimUntil(Admit&& admit_locked, bool drain_between_walks)`: it owns the two loops and the ReclaimWalk, calls `admit_locked()` under the structure latch (the callback does its own take/promise and returns true), runs the drain step only when asked, and returns false after kRefuseRetries. ReserveFrame and BeginNoRefuseWindow keep their admission lambdas, counters, FailStop and messages. Same latch holds, same batch sizes, same retry count. Covered by tests/bounded_pool_test.cpp and SlotArrayTest in tests/eviction_test.cpp.

#### G61. AT-S16's parent-securing protocol (Parents, FetchParent, SecureParents) is written out twice, once per tree

`src/storage/btree/btree.cpp:403` - finder's severity **low**, finder's confidence **medium**, slice `storage-trees`, estimated net lines removed 80

Symbols: `Parents`, `FetchParent`, `SecureParents`, `Parents::PagesToCreate`

**Claim.** The clustered tree and the index tree each carry a full copy of the `Parents` struct with PagesToCreate, `FetchParent` (recorded parent first, then bounded re-descents from path[0] rewriting the path) and `SecureParents` (climb while full, grown-over refusal, `grows`). The index copy's own comment says "every word of it holds here". They differ only in key type, view classes, the layout check, tally names, the structural-refusal note (clustered only) and PinAllowance (index only). A fix to the protocol must be made twice or the trees diverge.

**Evidence as the finder read it.** btree.cpp:403-417 (Parents), 423-461 (FetchParent), 463-489 (SecureParents). index_tree.cpp:214-227, 232-269, 271-297. Same loop bounds (`attempt <= kMaxDescentRestarts`, `if (at == 0) break`), same `path[i + 1] = current` rewrite, same `ChildFor(key) == child` test, same grown-over branch and `PagesToCreate` arithmetic. index_tree.cpp:205-213 states the equivalence in prose.

**Fix as the finder proposed it.** One header-only template in src/storage (e.g. tree_parents.hpp) over a small traits struct: `CheckInternal(ref, id) -> Status`, `ChildFor(ref, key) -> PageId`, `IsFull(ref)`, `LeafGrownOver(leaf)`, `NodeGrownOver(ref)`, `BeforeHold(parents, store)` (the index's allowance.Grow; no-op for the clustered tree), and the two refusal builders (each tree's own tally, message and NoteStructuralRefusal). Both trees instantiate it; hold order, refusal codes, messages and tallies stay as they are. Covered by tests/btree_race_test.cpp, index_race_test.cpp, btree_test.cpp, index_tree_test.cpp, sorted_leaf_rig_test.cpp.

#### G62. An index's IndexLayout is re-derived from (key_width, entry_width) at four sites, only one of them guarded

`src/exec/index_maintain.cpp:60` - finder's severity **low**, finder's confidence **high**, slice `exec-rows-index`, estimated net lines removed 10

Symbols: `LayoutOf`, `IndexLayout`, `IndexBuild::Begin`

**Claim.** `covered_width = entry_width - key_width - kIndexTupleKeyWidth` is spelled out four times. Only IndexBuild::Begin guards the subtraction; the others wrap a uint16 if a row's entry_width is narrower than its key plus tuple key. One constructor beside `IndexLayout` would state the inverse of `leaf_entry_width()` once.

**Evidence as the finder read it.** src/exec/index_maintain.cpp:60-66 (`LayoutOf`, used at :136 and :311); src/exec/index_ddl.cpp:748-751 (IndexBuild::Begin, guarded at :730-734); src/exec/step_vm.cpp:1385-1388; src/server/sys_views.cpp:565-567. All four are `static_cast<std::uint16_t>(X.entry_width - X.key_width - index::kIndexTupleKeyWidth)` paired with `key_width = X.key_width`. include/kds/storage/index/index_page.hpp:111-132 defines IndexLayout with `leaf_entry_width()` as the forward direction and no inverse.

**Fix as the finder proposed it.** Add to `index::IndexLayout` (index_page.hpp): `static constexpr IndexLayout FromWidths(std::uint16_t key_width, std::uint16_t entry_width) { return {key_width, static_cast<std::uint16_t>(entry_width - key_width - kIndexTupleKeyWidth)}; }`. Replace the four derivations with it and delete `LayoutOf`. Begin keeps its guard before the call, so every refusal, message and layout value is unchanged. Covered by tests/index_maintain_test.cpp, tests/index_ddl_test.cpp, tests/index_contract_test.cpp, tests/index_tree_test.cpp.

#### G63. The bootstrap-xid-to-kNoTxnId envelope rule is copied into six log helpers, and LogCatDeleteMark's copy also rewrites the payload's deleter

`src/catalog/catalog.cpp:255` - finder's severity **low**, finder's confidence **high**, slice `catalog-1`, estimated net lines removed 6

Symbols: `LogCatRow`, `LogCatDeleteMark`, `LogCatRetire`, `LogCatPageInit`, `LogCatAnchorUpdate`, `LogCatPageImage`, `OverwriteForDdl`

**Claim.** `if (x == kBootstrapXid) x = wal::kNoTxnId;` is written six times: LogCatRow (234), LogCatDeleteMark (255), LogCatRetire (269), LogCatPageInit (312), LogCatAnchorUpdate (327), LogCatPageImage (356); OverwriteForDdl spells it a seventh way (399-402). In LogCatDeleteMark the reassigned variable is then used for the payload too (`fields{deleter, slot}`), so a bootstrap-id mark would be logged with deleter 0 while the page holds 1, and redo (ApplyDeleteMark re-stamps from the payload) would diverge from the page. Unreachable today: both DeleteMarkLogged callers (2464, 4189) are transactional-only.

**Evidence as the finder read it.** catalog.cpp:234, 255, 269, 312, 327, 356 (the six copies); 255-257 `if (deleter == kBootstrapXid) deleter = wal::kNoTxnId; ... const wal::HeapDeleteMarkPayload fields{deleter, slot};`; 292 `page.DeleteMark(slot, deleter)` runs before with the unmapped id; wal/redo.cpp:133 `view.DeleteMark(fields.value().slot, fields.value().trx_id)`; grep DeleteMarkLogged: catalog.cpp:2464 and 4189, each under `transactional`.

**Fix as the finder proposed it.** One `constexpr std::uint64_t EnvelopeTrx(std::uint64_t trx) noexcept { return trx == kBootstrapXid ? wal::kNoTxnId : trx; }` beside the B1 note at 226-233, used in the RecordSpec of each helper and in OverwriteForDdl; LogCatDeleteMark keeps `deleter` for the payload and passes EnvelopeTrx(deleter) only to the envelope. Same records for every reachable input. Covered by tests/mount_recovery_test.cpp, tests/recovery_undo_test.cpp, tests/drop_table_test.cpp and tests/index_ddl_test.cpp.

#### G64. "Rewrite a catalog row in place, outside any transaction, keeping its stamp" is spelled out at nine call sites

`src/catalog/catalog.cpp:282` - finder's severity **low**, finder's confidence **high**, slice `catalog-1`, estimated net lines removed 8

Symbols: `OverwriteLogged`, `Catalog::ClearPendingRoots`, `Catalog::RenameTable`, `Catalog::RenameColumn`, `Catalog::AllocateRowId`, `Catalog::AdmitExplicitRowId`, `Catalog::MutatePatternRow`, `Catalog::SetPatternWaystone`, `Catalog::RenewPatternDirectories`, `Catalog::RecordAccess`

**Claim.** Nine of OverwriteLogged's eleven callers pass the same three trailing arguments, `wal::kNoTxnId, tuple.trx_id, tuple.undo_ptr`, each after its own `row.Encode()`: ClearPendingRoots (984), RenameTable (1786), RenameColumn (1889), AllocateRowId (2888), AdmitExplicitRowId (2950), MutatePatternRow (3129), SetPatternWaystone's OFF walk (3253), RenewPatternDirectories (3376) and RecordAccess (3515, null wal). The rule each restates in a comment (BF-R2, B1: no envelope transaction, the header's writer kept) is one rule, and a site that passes the wrong stamp re-stamps a row as bootstrap-visible.

**Evidence as the finder read it.** grep -n "OverwriteLogged(" src/catalog/catalog.cpp: 984, 1786, 1889, 2888, 2950, 3129, 3253, 3376, 3515 all end `wal::kNoTxnId, tuple.trx_id, tuple.undo_ptr`; the other two are OverwriteForDdl (400) and ClearIndexBuilding (4127), which pass a transaction.

**Fix as the finder proposed it.** Add beside OverwriteLogged: `Status RewriteKeepingStamp(wal::WalManager* wal, storage::PageStore& store, heap::PageView& page, PageId page_id, std::uint16_t slot, std::span<const std::byte> bytes, const heap::PageView::Tuple& tuple) { return OverwriteLogged(wal, store, page, page_id, slot, bytes, wal::kNoTxnId, tuple.trx_id, tuple.undo_ptr); }` and call it at the nine sites. Identical page writes and HEAP_OVERWRITE records. Covered by tests/alter_table_test.cpp (both renames), tests/drop_table_reclaim_test.cpp (ClearPendingRoots), tests/catalog_test.cpp and tests/catalog_page_ceiling_test.cpp (row-id bumps, pattern rows).

## 6. The findings a verifier refuted (2)

Kept so that the next reader of the same slice does not report them again.
A refutation is one reader's claim too: it is why the finding is not taken
up, not a proof that the code is right.

#### G65. heap::ChainInsert assumes ids arrive ascending; its only production caller issues ids before a yielding build, so a valid CREATE ASSERTION is refused OutOfRange

`src/storage/heap/heap_chain.cpp:67` - finder's severity **medium**, finder's confidence **high**, slice `storage-pages`, kind bug

**Claim.** ChainInsert gives a growth page min_key = the id that grew it and refuses any later id below the tail's min_key as 'the id sequence has gone backwards'. Its premise (heap_chain.hpp:32, heap-and-tuple.md 3.1: every id placed is above every id held) is false for the declaration relations: the id is issued by AllocateRowId before the build (assertions), or before the root hold (transitions, expression cabins), so a later-issued id can be placed first.

**Verifier, lens `codepath`: refuted** (confidence high, risk of the fix medium, **the operator's to rule on**). Refuted as already known, not as wrong. The path is real: src/storage/heap/heap_chain.cpp:67-73,82,121 refuse an id below a grown tail's min_key; src/exec/assertion_catalog.cpp:292 issues the id before the build and :392 places it after; only the target's X is held (src/server/command_dispatcher.cpp:4047-4051) and the build yields (:2538), so a second relation's create can grow the chain first. But docs/inflight/known-gaps.md:406-419 records exactly this: two concurrent CREATE ASSERTIONs place rows out of issue order and "the one issued first and placed second is refused OutOfRange after its build". The code also matches the spec as written (docs/spec/heap-and-tuple.md:54). What is new is only that the entry is stale: one core now suffices via the yield, and sys.transitions (src/exec/transition.cpp:429) and sys.cabin_exprs (src/exec/cabin_ddl.cpp:126) share the shape, which the entry denies at :409-410.

**Verifier, lens `intent`: refuted** (confidence high, risk of the fix medium, **the operator's to rule on**). Refuted as already known, not as wrong; the code does what the finder says (src/storage/heap/heap_chain.cpp:67-73, :82, :121; src/exec/assertion_catalog.cpp:292 issues before the yielding build, :392 places after). docs/inflight/known-gaps.md:406-421 records this defect, including "the one issued first and placed second is refused `OutOfRange` after its build". The operator left it on purpose: instructions/v3.0.0/workorder-bb-issue-under-the-leaf.md:263-285 (§1.8), :546 (BB-R9), :618 (BB-Q5, "as proposed"). The refusal is spec-stated (docs/spec/heap-and-tuple.md:54) and pinned by tests/heap_chain_test.cpp:153, :194, :268, so the proposed fix needs an operator ruling. Two things in the finding are not in the known-gap entry, which is stale on both: - Since cca7415b the build yields (src/server/command_dispatcher.cpp:4083-4088), so one core reaches it, not only two. - sys.transitions (src/exec/transition.cpp:429-437) and sys.cabin_exprs (src/exec/cabin_ddl.cpp:126-139) share the shape, cross-core only.

#### G66. FenceCoversKey and ConflictingOverlap are one all-partition scan written twice

`src/txn/lock_table.cpp:655` - finder's severity **low**, finder's confidence **high**, slice `txn-locks`, estimated net lines removed 25, kind duplication

**Claim.** Both functions walk every partition under its own latch, pick entries by a key predicate, and run the identical holder loop: skip the asker, skip an intention mode, test `Compatible(h.mode, want)`, report the holder, register the wake on that entry, return true. Only the entry predicate differs (range unit containing the key at 666-667; `Overlaps(fence)` at 711). The comments at 670-675 and 739-743 each warn that the two answers must not drift apart, which is what one body would guarantee. ConflictingOverlap is also public with no caller outside AcquireInner.

**Verifier, lens `simplify`: refuted** (confidence medium, risk of the fix low). The facts hold: src/txn/lock_table.cpp:663-685 and 704-752 share the partition loop and holder loop (`h.txn == txn`, `IsIntention`, `!Compatible(h.mode, want)`, `RegisterWake` tail), differing only in the entry predicate (666-667 vs 711) and `Contention::Add(Tally::kFenceWalks)` at 662. `ConflictingOverlap` has one caller (lock_table.cpp:344). Refuted on worth. The duplicated executable core is about 8 lines; a template helper plus two lambda wrappers plus a header declaration nets roughly 4 lines saved (about 40 to 36). The drift the finder cites is already closed: the comment at 670-675 says the answers "cannot drift apart" because both read the shared `Compatible`/`IsIntention` (lock_table.hpp:241-242), and tests/lock_table_test.cpp:1333-1371 pins both sides. The bulk of each body is direction-specific rationale that must survive anyway. `FenceCoversKey` is a measured per-row path (lock_table.hpp:420-423, BP-H10). Cosmetic gain against a change to the grant-verify scan.

## 7. What is left

`[design]` In the order it would run:

1. ~~The verifiers that did not return~~: done. G16-G21 and G23-G26 in
   sections 9 and 10, G27-G58 and G60-G64 in section 11; G22 and G59 moot.
   Every finding of this run now has a verdict. Thirteen logic defects are
   fixed (section 12) and nine dead-code survivors are removed (section
   13). **What is left of this item is the operator's**: section 11's five
   questions - G31 and G39 among them, which are the two logic defects not
   fixed, and G44 and G47, the two dead-code survivors not removed - and
   whether the 5 duplication survivors are taken up; until then none of
   those is to be changed.
2. ~~G1-G5~~ and ~~G6-G15~~: done, section 8.
3. **The other 15 slices**, or the decision that the audit stops here.

## 8. What became of G1-G15

`[source-read]` and `[measured]` as marked. Taken up on 2026-11-14 on the
operator's word (`instructions/v3.4.0/raft-marks-2026-11-14.md` §1), on
worktree `audit-g1-g15-fixes` from `2789a457`; the decisions the verifiers
left open were adopted on the standing go-ahead (that file's §2), never
marked by the operator. Each step was reviewed by `critics-developer`; no
engine defect was found in either review.

| Finding | Became | Commit | Cell |
|---|---|---|---|
| G1 | **fixed**: `WalStream::Open` syncs the device before `durable_lsn()` claims what it scanned; a writable `FileLogDevice` open also fsyncs its directory (a review finding next to G1) | `cbe61e87`, the directory sync in the review commit | `ReopenSyncsWhatItScannedBeforeClaimingItDurable`, `ARefusedSyncRefusesTheReopen` - both fail with the sync removed `[measured]` |
| G2 | **fixed**: the var-heap walk's 2^20-page budget replaced by Brent's cycle check; a legal chain is bounded only by the page-id space | `cbe61e87` | `ACycleInTheLinksIsRefusedFromTheRootAndFromAHint` pins the guard; a chain past 2^20 pages cannot be built in a cell, so the defect itself has none |
| G3 | **fixed**: `InsertDeclaration` logs each spill at its append (G3-D (a)); `LogChainInsert` lost its spills | `cbe61e87` | `TransitionCatalogTest.ASpillBeforeARefusedPlacementIsStillLogged` - fails with the on-append log removed `[measured]` |
| G4 | **fixed** (G4-D (a), `[quiet-wrong]`): the open zeroes an unsealed tail from one record header past the scan's end; the scrub writes only the blocks from the first non-zero one to the last, out of the scan's own buffer | `cbe61e87`; narrowed at `713a84d0`; the close's mount regression remedied at `7c2dec3b` | `AnIntactRecordAboveAHoleIsNeverReadBackIntoTheStream` - fails with the scrub removed `[measured]` |
| G5 | **fixed**: `WalStats::batched_commits` is the mean's numerator | `cbe61e87` | `TheBatchMeanCountsStagedStrictCommitsAsMembers` - fails with the count removed `[measured]` |
| G6 | **removed**: the queueing ask whole, `already_held` with it (G6-D (a)); the cells ask through `TryAcquire` | `41a48732` | `ARefusedTransactionTakesItsQueuedRequestWithIt` deleted (queue-only) |
| G7, G8 | **removed** | `41a48732` | - |
| G9 | **removed**: `DecodeBackupMark`, the ALLOC/FREE codec and its round-trip cell; the record numbers stay | `cbe61e87` | - |
| G10 | **removed, narrowed** (G10-D (b)): the tail hint, the fetcher, `varheap::PageFreeSpace`, `grew()`, `HasSpaceFor`; BZ-R5's helpers and `SlotCapacity` kept | `cbe61e87` | three hint cells deleted |
| G11 | **applied**: `FindEntry`, `EraseIfIdle` | `41a48732` | - |
| G12 | **applied**: `txn/row_compensation.{hpp,cpp}` | `41a48732` | - |
| G13 | **applied**: `ReadTailFields`/`WriteTailFields`; the optional test hardening not taken (G13-D (b)) | `41a48732` | - |
| G14 | **applied**: `ScanTail` resumes through `ScanLogToEnd` | `cbe61e87` | - |
| G15 | **applied**: the redo append arms delegate to `InsertTupleAt` and `PageAppend` | `cbe61e87` | - |

**What bounds that.** The cells shown failing were run against the tree with
the fix taken out by hand, not against `2789a457`. G2's own failure, a chain
past 8 GiB refused after a restart, has no reproduction; the first spilling
write after a mount still walks its chain from the root. Since `7c2dec3b` the scrub
tests the scan's own buffer and reads nothing twice. `[measured]` The close's A/B
(`bench/v3.4.8/results-audit-g-close-v3.4.8-16-g713a84d0.md`) put every
ordinary-path shape inside its spread and a mount 25-33 ms slower; after the
remedy (`7c2dec3b`, `4cf04d4c`) a mount is 4-6 ms over `2789a457`, inside the
baseline's spread (`results-audit-g-close-v3.4.8-20-g4cf04d4c.md`), accepted as
G4-M (a). The full suite ran 4439/4439 at `4cf04d4c`. Two cuts the
reviews proposed were not taken and are not owed: folding `AcquireInner`
into `TryAcquire`, and the forward declaration in `row_compensation.hpp`.

## 9. The resumed verification: G16-G20

`[source-read]` On 2026-11-14 the operator asked for the verification to be
resumed and chose the five findings their finders rated critical or high
first. The first run's resume was the earlier session's alone, so this is a
fresh pass by the same method: two verifiers per finding, one tracing the
code path and one asking whether the behaviour is intended or known, each
told to refute it and to answer "refuted" when in doubt. It ran on worktree
`audit-g1-g15-fixes` at `6a3ce231` (`v3.4.9-1-g6a3ce231`), every cited line
re-located there. Ten of ten returned. Nothing was built, run or changed.

| Finding | Outcome | Still present at `6a3ce231` | The verifiers' refined fix | Operator's ruling needed |
|---|---|---|---|---|
| G16 | **survived** both, high | yes | `RecoveryUndo::RollBackOne`'s 2^20-step cap becomes a Brent cycle check, as G2's; `kMaxUndoTxnChainLength` goes. The live `Abort` already walks a trail of any length, so a statement over 2^20 rows rolls back live and is refused at the mount after a crash, at every remount | no |
| G17 | **survived** both (high, medium) | yes | the assertion snapshot's chunks, `VisitSnapshots`' budget and the admission budget cut against `kLargestSplitRecord`, as `LogBegin` already does; a ring-sized chunk on the shared stream fits only an empty ring and fail-stops the log after its drains | yes (intent lens): the bound `assertion.md`'s AZ-S3 paragraph and `wal.md` §4.1 state changes |
| G18 | **survived** both, medium | yes | `EnsureRegionResident`'s creation arm installs an empty headerless map when the device holds a stale one, so a region whose first free-map write a cut lost never answers a reissued id as headerless (which would skip its checksum and both WAL gates) | no; `page.md` §5's clear-on-load sentence widened |
| G19 | **survived** both, high | yes | every user-relation and index leaf walk takes G2's cycle guard (moved to `visit.hpp`) in place of the 2^20-page budget; catalog and heap chains keep theirs, as `catalog.md` and `heap-and-tuple.md` state | no |
| G20 | **survived** both (high, medium) | yes | `CreateForeignKey` takes the DDL's transaction id and a `CatalogRowRef`, and `CREATE TABLE ... REFERENCES` notes its `sys.fkeys` rows on the trail, as the Cabin rows already are; a `ROLLBACK` then retires them as the mount's undo does | yes (both lenses): `ddl-transactional.md` §5 states the rows "stay" and lists foreign keys as not transactional |

**What bounds that.** "Survived" is two readers failing to refute; no cell
was written and nothing reproduced. The full verdicts, with their path:line
evidence and fixes, are in this session's workflow journal (run
`wf_a6a8d1d7-ddb`), not copied here beyond the table.

**What became of them**, on the operator's word of 2026-11-14 (W5,
`instructions/v3.4.0/raft-marks-2026-11-14.md` §4): all five fixed on
worktree `audit-g1-g15-fixes`, branch `worktree-audit-g16-g20-fixes`, from
`63fec9d6` - `f9014108`, then the review round. Each cell named here fails
on `63fec9d6` and passes on the fix `[measured]`.

| Finding | Became | Cell |
|---|---|---|
| G16 | the loser's chain walked whole, a cycle refused by `kds::CycleGuard` (`base/cycle_guard.hpp`, Brent's check) | `RecoveryUndoTest.ALongAcyclicChainIsRolledBackWhole` (2^20 + 1 records), `ACycleOfTwoRecordsIsCorruption` |
| G17 | `WalManager::shared_record_payload_bytes()`, the largest split's bound, for the snapshot run, the checkpoint's visit, `CHECKPOINT_BEGIN` and admission; a split-sized record's residual refusal recorded in `known-gaps.md` (G17-D, the operator's mark) | `AssertionRecoverTest.ASnapshotRunBesideAnotherCoresAppendsDoesNotStopTheLog` (3 of 3 failing on the ring bound) |
| G18 | a region re-created over a non-zero headerless-map image gets an empty map, installed as `EnsureHeaderlessMap` installs one; a volume an older build already left so is not repaired (`known-gaps.md`) | `MapWriteOrderTest.ARegionReCreatedOverADurableHeaderlessMapClearsIt`, `ACutAnywhereInAReCreatedRegionsFirstFlushLeavesNoStaleBit`, each over a valid and a torn image |
| G19 | every user-relation and index leaf walk bounded by `storage::LeafChainGuard` - mount undo's leaf re-find included, which the review found the commit had missed - and catalog and heap chains keeping their stated budget | `LeafCursorTest.AChainLongerThanTheOldBudgetIsWalkedToItsEnd` (2^20 + 2 leaves), `ACycleIsFoundAcrossSlicesWhereverItReentersTheChain`, the btree, index and re-find cycle cells |
| G20 | `CREATE TABLE ... REFERENCES` puts each `sys.fkeys` row on its trail (G20-D, the operator's mark); `CreateForeignKey`'s unused `flags` parameter dropped | `ForeignKeyCheckTest.ARolledBackCreateTableTakesItsForeignKeyWithIt`, `...TakesEveryForeignKeyItDeclared`, `ForeignKeyRecoveryTest.ACrashedCreateTableReferencesLeavesTheCatalogARollbackDoes` |

`[measured]` The close's A/B, `63fec9d6` against `83375075`
(`bench/v3.4.9/results-audit-g16-close-v3.4.9-5-g83375075.md`): no shape
regressed - the scan census 15-25 ns a leaf page cheaper, the point
statements, scenario 0, the hot row and mount inside their spread, scenario
2 +1.8 % and not claimed. The full suite ran 4458/4458 after `origin/main`
(`27c6ebad`) was merged at `5f7287a9`, and the sim corpus 280/0.

What bounds that: G19's failure itself, a relation past 8 GiB of leaves, is
reproduced only through `LeafCursor`'s synthetic chain, not a real tree; G18
does not repair a volume an older build already wrote; and the measurement
did not reach G16's long loser chain, G17's 272 KiB snapshot cut, G18's
region creation or G20's foreign-key create, no driver exercising them.

## 10. The resumed verification: G21, G23-G26

`[source-read]` On 2026-11-15 the operator asked for the verification of
G21-G64 to be resumed (W8, given in Korean; recorded in English). CLA kept
the scale the operator chose for section 9 - the finders' highest severity
first, two verifiers a finding, about ten verifiers a pass - and took the
first five of the ten the finders rated medium. The method is section 9's:
one verifier tracing the code path and one asking whether the behaviour is
intended or known, each told to refute it and to answer "refuted" when in
doubt. It ran on worktree `audit-g1-g15-fixes` at `030b5bd9`
(`v3.4.10-1-g030b5bd9`), every cited line re-located there. Ten of ten
returned. Nothing was built, run or changed.

| Finding | Outcome | Still present at `030b5bd9` | The verifiers' refined fix | Operator's ruling needed |
|---|---|---|---|---|
| G21 | **survived** both (high, medium) | yes | `ResolveThroughUndo` (`txn/visibility.cpp`) and `UndoLog::Walk` (`txn/undo_log.cpp`) take `kds::CycleGuard` in place of the 2^16-step count, as G16's walk did; `kMaxUndoChainLength` stays only for `UndecidedInsert`, which answers false at it. Reachable two ways: one transaction updating one row 65,537 times, read by any concurrent reader, and 65,537 committed updates of a hot row under one long `SELECT`'s snapshot; the online index backfill and the foreign-key check walk the same chain | yes (both lenses): `txn.md` §3.7 states the bound and its `Corruption`, though as a damage guard; G16-D and CG-D are the precedent |
| G23 | **survived** both, high | yes | `DevicePageStore::WriteBack` passes the cut run's own length, `scratch.data()` for `run * kPageSize`, to `WritePageRun`; a `kSkip` drain whose run another core cut at its third page or later sends a buffer every device refuses `InvalidArgument`. No page is lost (the frames stay dirty), but the pass cleans nothing and a drain-mode pass counts toward `ResourceExhausted` | no |
| G24 | **survived** both, high | yes | `IndexStagedRow` decodes the version before it appends, and a `NotFound` decode of a head that was in flight at the copy is read again by the CI-R7 loop rather than failing the build; a writer on another core rolling back a spilled value between the backfill's copy and its decode makes an online `CREATE INDEX` refused, never wrong | no; `index.md` §10.3's CI-R7 paragraph widened |
| G25 | **survived** both, high | yes | `BoundCabinChainWriter::AdoptChain` and `AttachEntriesFromPages` bounded by a cycle check (G19's guard) in place of the 2^20-page budget, which the two walks also apply one page apart; a Bound Cabin chain grows with its relation's write history and its pages are never freed. Reachable only with `buffer_pool_frames` past about 2^20 (the pages are pinned), a smaller pool refusing the growth live | no; the finder's other option, a live refusal in `Grow`, would be a new stated limit and is not proposed |
| G26 | **survived** both, high; the fix's risk medium | yes | `ReserveOne` checks the apply before it logs `ASSERT_RESERVE` - one arithmetic shared by a const check and `Apply`/`ApplyDeparture` - and on a refusal takes the placed entry back off the tail it still holds, so no unlogged entry shifts the next record's index at replay. Today an unchecked departure that underflows a SUM (inserts of -6e18, +6e18, -6e18, then the +6e18 row deleted) leaves a record the mount's fold refuses the same way, and the mount then leaves every assertion of the instance unenforcing | no: the statement error stays, only the stray record goes |

**What bounds that.** "Survived" is two readers failing to refute; no cell
was written and nothing reproduced. G23's harm is throughput and a drain's
retries, not data; G24 needs more than one core; G25 needs an 8 GiB pool.
The full verdicts, with their path:line evidence and fixes, are in this
session's workflow journal (run `wf_62ea49b0-3c0`), not copied here beyond
the table.

**What became of them**, on the operator's word of 2026-11-15 (W8,
`instructions/v3.4.0/raft-marks-2026-11-15.md` §8-§9): all five fixed on
worktree `audit-g1-g15-fixes`, branch `worktree-audit-g21-g26-fixes`, from
`f63c6023` (build inputs `61917b0f`'s, `origin/main` with F4) - `0304a822`,
then two review rounds, `6c26ee45` and `f2b8aa09`. Each cell named here
fails with `030b5bd9`'s copy of the files the fix changed and passes on the
fix `[measured]` (F4 changed none of them).

| Finding | Became | Cell |
|---|---|---|
| G21 | `ResolveThroughUndo` and `UndoLog::Walk` bounded by `kds::CycleGuard`, length never refused (G21-D, the operator's mark); `kMaxUndoChainLength` kept for `UndecidedInsert` alone; `txn.md` §3.7 amended | `UndoLogTest.AChainLongerThanTheOldBoundIsWalkedToItsEnd` (2^16 + 2 records), `VisibilityTest.AChainLongerThanTheOldBoundResolvesToTheVersionTheViewSees`, and a two-record cycle in each |
| G23 | a `kSkip` drain run another core cut short sizes its buffer to the prefix | `EvictionWritebackTest.ADrainRunCutShortByAnotherCoresHoldWritesItsPrefix` |
| G24 | the backfill decodes before it appends; a `NotFound` decode of a version the head writer wrote - the head, or an older one, which the review found the first commit had missed - is read again, and a re-read finding the row exactly as copied fails with the decode's own status | none: the copy/append seam CI-R7 lacks (`known-gaps.md`) |
| G25 | `AdoptChain` and `AttachEntriesFromPages` bounded by the page-chain cycle guard, `LeafChainGuard` renamed `storage::PageChainGuard` | `BoundCabinChainAdoptTest.ACycleIsCorruptionAndAnAcyclicChainIsAdoptedToItsTail` (pins the cycle report; no cell holds a chain past 2^20 pages, and the re-link has none) |
| G26 | `ReserveOne` checks the apply (`BoundCabin::CheckApply`/`CheckDeparture`, one arithmetic with the applies) before it logs, a refusal taking the entry back off the held tail (`BoundCabinPage::TakeBackLast`); a departure with no group refused at its first hold, before any page work | `AssertionCrashTest.AnUnderflowingDepartureLeavesNoRecordAndTheMountStaysEnforcing` - fails on `030b5bd9` and fails again with the take-back removed |

**Found by the review, not fixed - each a question for the operator.**

- **G26-R `[quiet-wrong]`: a departure that raises a SUM is never
  admitted.** `[source-read]` at `0304a822`, one reviewer. A `DELETE`'s
  departure, and a group-moving `UPDATE`'s, is reserved with no admission
  check, on the premise that a departure "cannot violate an upper bound"
  (`assertion.md` AS11, the `DELETE` row of §4.2). For `SUM` over a column
  that holds negative values, which the spec admits, removing a negative
  contribution raises the group's sum: under `CHECK SUM(x) <= 100 GROUP BY
  grp`, inserting `(1, 1, -50)` then `(2, 1, 140)` is admitted (sum 90), and
  `DELETE ... WHERE id = 1` is accepted with group 1 then summing to 140.
  The declared invariant is broken with no refusal. The reviewer's fix:
  admit a departure whose contribution is negative against the bound, with
  a hold, as an arrival is, and narrow AS11 to `COUNT` and to `SUM` over
  non-negative values - a contract change, so not taken under the
  go-ahead.
- **G21-R: `UndecidedInsert` keeps the 2^16 cap**, as the operator's G21
  ruling kept it; past it a named key meeting an undecided insert is
  refused `AlreadyExists` where BD-Q9 (a) says it waits. Two reviewers
  proposed the cycle guard there too. Recorded in `known-gaps.md` (Locks).

**Rejected at review, with reasons.** A shared helper for G21's one
duplicated message (two lines in two walks that are rightly separate). A
long-chain cell for G25 (no store holds 2^20 pinned pages cheaply, and the
`PageStore` interface is too wide to fake for one cell). A cell for the
re-link's guard (`AdoptChain` walks the same chain first at the revive, so
a cycle is refused before the re-link is reached). Corruption in place of
the take-back's own error exits (unreachable: the page was opened and the
index returned under the same latches). Dropping `cx.online` from G24's
test (it changes nothing today). The bound's order before the exactness
check (a dead value on the last pass answers `TxnConflict` and the retry
`NotFound`, which is not wrong).

`[measured]` The full suite ran 4469/4469 on the merged tree at
`e944b639` (after `origin/main` `32354dbe`, documents only), and the sim
corpus 280/0.


`[measured]` The close's interleaved A/B in `build-release`, `61917b0f`
(`v3.4.10-6-g61917b0f`) against `f2b8aa09` (`v3.4.10-10-gf2b8aa09`),
`bench/v3.4.10/results-audit-g21-close-v3.4.10-10-gf2b8aa09.md`
(`f153f3e5`), ran on a host another session was compiling and testing on,
so only its quiet cells resolve anything. G21's cell, writes that resolve
every row through one undo step, is +0.7 % to +2.4 % (about 1.4-2.6 ns a
resolved row at 10,000 rows), but its own control, a non-key scan
`UPDATE` the fix does not reach, read +4.2 % to +4.5 % in the same run, so
that bound is no tighter than build-layout noise. G26's assertion insert
cell (`--cores 1`) and G25's mount with an assertion read A and B equal;
the hot-row, scenario 0 and scenario 2 cells sit inside their noise. Not
measured: G23 and G24 (no driver reaches the cut drain run or the online
backfill's decode), `CheckDeparture`, deep undo chains, and every cell on
a quiet host.

## 11. The resumed verification: G27-G58, G60-G64

`[source-read]` On 2026-11-17 the operator asked for what the audit left
unverified to be verified to its end (W7 of that day, given in Korean;
recorded in English; `instructions/v3.4.0/raft-marks-2026-11-17.md` §7).
That is the 37 findings this entry still carried as unjudged. The method is
section 2's: a logic defect read by two verifiers, one tracing the code path
and one asking whether the behaviour is intended or known; dead code by one
asking whether it is really dead; duplication and complexity by one asking
whether the change is behaviour-preserving and worth it; each told to refute
and to answer "refuted" when in doubt. It ran on worktree
`cw-optimistic-page-read`, branch `worktree-audit-g27-g64-verify`, at
`102d4450` (`v3.4.12-1-g102d4450`), every cited line re-located there.
Nothing was built, run or changed.

**Two departures from sections 9 and 10, both CLA's.** The verifiers were
batched by slice, two to four findings each, so 16 verifiers carried the 53
verdicts (32 for the 16 logic defects, 13 dead code, 8 duplication). And the
16 were first launched at once: every one was lost to the account's
five-hour usage limit before it wrote a verdict. On the operator's word
after the reset (W8: *"in the next session, fetch them six at a time and
process them"*) they were resumed in waves of six, six, four. Sixteen of
sixteen then returned.

**Where the 37 stand.** 31 survived, some in part; 1 is moot; 5 are refuted.

### 11.1 Logic defects (16): 15 survived, 1 moot

Each row is two verdicts. "Narrowed" means the defect stands and the
finder's scenario or reach does not.

| Finding | Outcome | Site at `102d4450` | What the verifiers changed, and the refined fix | Operator's ruling needed |
|---|---|---|---|---|
| G27 | **survived** both, high | `src/catalog/catalog.cpp:1330`, `:1216` | Nothing upstream caps an identifier (lexer, parser, KWP). `CheckRenameName` hoisted above `CreateTable` and called first; the dispatcher refuses with the table name's byte, as `ColumnRowOf` does for a column | no: `catalog.md:322` states the 63-byte bound |
| G28 | **survived** both, high; narrowed | `src/catalog/catalog.cpp:4058`, `:3919` | "Cannot be named again" is overstated: the 63-byte prefix reaches the object, so the defect is a duplicate name and an answer naming a spelling that was not stored. `CheckRenameName("index", def.name)` at the top of `CheckIndexDef`; `REINDEX` reaches it with a stored name and cannot be refused | no |
| G29 | **survived** both, medium | `src/catalog/row_layout.cpp:76`, `:110`, `:152`; `src/catalog/catalog.cpp:2753` | The wrap needs exactly the finder's shape, 65,538 `char(65535)` columns (about 1.3 MB of statement), a hostile DDL only; the stored row size is then 7 and the next `InitTableAccess` runs a `uint16` loop over 65,538 columns that cannot end, under the anchor's read hold. `Build` refuses before the add (`width > kMaxTuplePayloadSize - offset`), which also covers one damaged `len`; the loop index becomes `size_t` | no |
| G30 | **survived** both, high | `src/server/backup_manifest.cpp:122`, `:186`; `src/server/restore.cpp:436` | `data_file` is never made absolute and its default is the bare `kds.db`. `SyncDirectory` opens `.` for an empty directory; one site covers both. The failure is a refused restore that leaves nothing behind | no |
| G31 | **survived** both, medium; narrowed | `src/server/expeditor.cpp:1228`, `:1235`; `src/server/wal_archive.cpp:117-136` | A process crash cannot leave the hole (unlinks run in ascending order): it needs a power loss on a filesystem that does not order unlinks, one failed unlink, or a file removed by hand. The stall is permanent within a run, and each restart clears one hole. `FileLogDevice::lowest_contiguous_segment()` at both sites | **the lenses differ**: intent says yes, narrowly (`wal_archive.hpp:36` "never skips one" and `backup.md` B11 hold for a leftover below a hole only if it was already archived); codepath says no, and asks that `backup.md` state it |
| G32 | **moot** both | `src/wal/memory_log_device.cpp:204-261` (unchanged) | The scenario was real at `0b98bc4f` and is G1's defect seen from the sim: `WalStream::Open` now syncs what it scanned before it claims it (`src/wal/stream.cpp:93`, `cbe61e87`). **The finder's fix should not be applied**: promoting the survivors would blind the sim to a regression of that sync. At most one header sentence saying the survivors stay unsynced on purpose | no |
| G33 | **survived** both, high | `src/wal/redo.cpp:400-414`, `:462-467` | An operator-facing undercount (`recovery_pages_healed`, the mount's log line); no replay decision reads it. A local `torn` flag set in the checksum arm, counted after the apply; exact, one a heal | no |
| G34 | **survived** both (high, medium); narrowed | `src/storage/device_page_store.cpp:2939-2946` | The finder's scenario, a grown directory, is test-only: production writes depth 0 or 1. What is reachable is one frame an opted pattern, at 3 in 256, held out of the reclaimable set; never a wrong answer. `IsPinnedClassFrame` returns `!IsHeaderless(id)` on a type match | no: it restores `eviction.md` EV3 |
| G35 | **survived** both, high | `src/exec/index_ddl.cpp:644-648`; `src/server/command_dispatcher.cpp:3099-3103` | A wrong code and message only; nothing is written. The dispatcher's first lookup makes the same collapse earlier, so both sites change. The fix must not filter by code, since the store itself can answer `NotFound` for a never-written growth page: return `ListIndexes`' failure as it is. **`DROP CABIN` has the same collapse** (`src/exec/cabin_ddl.cpp:245-249`), outside the finding | no |
| G36 | **survived** both, medium; narrowed to a damage guard | `src/exec/index_maintain.cpp:156-181` | No admitted DDL builds the disagreement, and the finder's scenario stores nothing (every index page carries its widths and the descent refuses `Corruption`). What reaches a page: a damaged `sys.indexes` row with `REINDEX INDEX`, or a damaged `ncovered` / covered column. The finder's one comparison after the covered loop, before the untouched-row return | no: it enforces `index.md:206-209` |
| G37 | **survived** both, high | `src/exec/assertion_build.cpp:60` | Unchanged by G25. `GetForRead` in `AdoptChain`; nothing else. It removes the write-back of every chain page at every mount, not the reads | no |
| G38 | **survived** both (medium, high) | `src/exec/assertion_replay.cpp:165-192`; `src/exec/bound_cabin.cpp:436`, `:473` | Unchanged by G25, G26 and CL, and easier to reach than stated. No production path reads the stale pair (`VerifyAgainstEntries` has test callers only) and the next mount drops it. The lenses place the fix differently: erase every copy of the pair in `Unapply` itself, or in `CompensateReservation` after it, leaving the live path's refusal alone | no |
| G39 | **survived** both (medium, high) | `src/catalog/catalog.cpp:2270-2273` | One statement, two answers by core and by process age. The refusal protects nothing: no production code resolves through the registry. `sys` and `public` are refused unconditionally and are not affected. Either delete the check, which `namespace.md` NS7 supports, or refuse from a `constexpr` name list every `Catalog` shares | **yes** (both lenses): NS7 (`namespace.md:187-189`) lists two refusals; `catalog.hpp:450` and `tests/catalog_test.cpp:203-207` state a third. One ruling with G53 |
| G40 | **survived in part** (high, medium) | `src/catalog/catalog.cpp:3606`, `:3782` | **The `CreateForeignKey` half is refuted as unreachable**: its one caller passes the oid `CreateTable` just issued. The Cabin half stands on a narrower trigger than the finder's, whose slot-reuse step cannot happen (a catalog chain never gives a slot back): a pool refusal that clears between two fetches at `cores >= 2`, or in-memory damage. `CreateExprCabin`'s shape - return `ListCabins`' failure - not a filter by code | no: it enforces `catalog.md` CT7 |
| G41 | **survived** both, high | `src/server/restore.cpp:372-375`, `:457` | The damaged-archive guard does not catch it. Refuse `NotFound` when the archive is not a directory, before the first write; `fs::status` in the loop. An existing but wrong directory still restores to the stop, indistinguishable from an empty archive | no, unless `latest` over an archive with no segment of the lineage is also to be refused (`backup.md` B14) |
| G42 | **survived** both, medium; narrowed | `src/server/wal_archive.cpp:199-208` | The one reachable failure is `ECHILD` under an inherited `SIG_IGN` for `SIGCHLD`, which a plain shell, systemd and a container's PID 1 do not produce. Return `IoError` when `waitpid` does not return the pid; and, so that the archive then works at all, set `SIGCHLD` to `SIG_DFL` once in `main` | no; the `SIGCHLD` reset is a process-wide choice to state |

### 11.2 Dead code (13): 11 survived, 2 refuted

One verdict each.

| Finding | Outcome | What the verifier changed, and the refined fix | Operator's ruling needed |
|---|---|---|---|
| G43 | **survived**, medium | "Cannot fire on any `Analyze` result" is false as written: what makes the filter dead is `RecoverCore`'s floor (`src/wal/recovery.cpp:74-77`), and the cells that call `Redo` unfloored (`tests/wal_recycle_premise_test.cpp:219`, `:316`, `:553`, `tests/wal_high_water_test.cpp:174`) very likely fire it today and must be run, not assumed. Delete the filter, the two unread members and `orphaned_records`; state the floor in `Redo`'s header | no; the mount's Info line loses ", skipped-not-dirty N" |
| G44 | **survived**, medium | Nothing in production calls `PageRef::MarkDirty`, `MarkFrameDirty` or the `PinnedGet` aliases. Two of the three test callers of `MarkDirty` already do nothing | **yes, lightly**: `page.md:80` names `MarkDirty()` in `PageRef`'s surface (and a `page_class()` that does not exist) |
| G45 | **survived** in its dead half; the merge refuted on worth | `is_new_page` and `min_key` are read by tests only (the finder said `min_key` is never read; one cell asserts it). Both lists become arrays of page ids and the two change types go; the two result types are not merged (about 12 lines for a third type name) | no |
| G46 | **survived** | The four index-page accessors have no caller. `AsPage` is not dead but an identity with 11 call sites, not 13, and a third copy at `src/exec/index_maintain.cpp:226-227`. `IndexLeafCount` is test-only with three callers since G19's cell; leave it or move it to the tests | no |
| G47 | **survived** in its narrow form; **refuted** in its wide form | No production path reaches `storage::BufferPool`. Moving `page_mgr` out of the engine library into a test-support target survives; deleting it (the 720 lines) does not: it is the only code and the only test behind three spec sentences | **yes** for anything beyond the move: `wal.md:35`, `:129`, `:131`, `:147` and `page.md` sections 8 and 18-4 name `BufferPool` / `MarkClean`. The move also changes `src/storage`'s ratcheted coverage floor |
| G48 | **survived**, high | As the finder wrote it; the AZ work order already recorded it as not taken, a scope deferral. `Put` returns `void` | no |
| G49 | **survived**, high | `docs/spec/index.md:267` (IX5) names `exec::EncodeIndexKey` as the one function; the sentence is already untrue of the engine and must be reworded with the deletion. The byte encoding, which is IX5's contract, is `EncodeIndexKeyColumn`'s and does not move | no contract changes; one spec sentence is reworded |
| G50 | **refuted** as a deletion, medium | The unreachability held: only superblock 35 mounts, no writer emits `ASSERT_COMMIT`, and no v35 volume, backup or archive can carry one or a group keyed as written. But `CheckGroupKeyKinds` is called at every mount with an assertion, and `assertion.md:363-369`, `:495-497` and `wal.md:170` state both as present behaviour | **yes**, to delete: it reverses CK-Q4 (a) to (c). BP-R4's retired-kind precedent is the shape |
| G51 | **survived**, three pieces of four | `unenforceable()`, `empty()` (its test callers are in `assertion_recover_test.cpp`) and the fold's unreached arms go; `ASSERT_DROP` joins the existing no-op arm instead of being deleted, or the fold would answer a false "not an assertion record". **`pages()` stays**: G25's cell reads it as the only observable that the adopt reached the tail | no |
| G52 | **survived**, high | `Catalog::FindIndexesForTable`: two test callers, none in production. Judged once, here | no |
| G53 | **refuted** as dead code | Every fact the finder states is true, and the finder says itself that the deletion is not behaviour-preserving: a production path reaches the registry and its answer is a client-visible refusal, the only one of the 22 stored well-known names. It is one of the two answers to G39, not an independent deletion | **yes**, with G39 |
| G54 | **survived**, high, all three symbols | `catalog::kMaxPatternDirDepth` is referenced only by its own assert (every other hit is `stats::`'s), and the two constants already differ in type | no |
| G55 | **survived**, two parts of three | `MarkRestoreOwed`'s path overload (nine test callers) and `DataFileCheck::pages_forgotten` are dead. `ForgetUnwrittenPages` is reached on every restore and named by `backup.md:64` and four other places: at most it loses its external linkage, keeping the name. `backup.md:16` then names `MarkRestoreOwedOn` | no |

### 11.3 Duplication and complexity (8): 5 survived, 3 refuted

One verdict each.

| Finding | Outcome | What the verifier changed, and the refined fix | Operator's ruling needed |
|---|---|---|---|
| G56 | **survived**, medium; unmeasured | "A resident frame implies a set bit" could not be broken, and `page.md:102` states it. The cost is uncontended latch work and hold time, not contention, and it is unmeasured: **measure in `build-release` before building**, ideally inside CW-S0's census, whose hit-path description omits this latch. `Resolve` probes `frames_` first and asks `IsAllocated` only before a fault | no contract moves; `page.md:109` and `rules.md:33` say "`Resolve` begins with `IsAllocated`" and are reworded |
| G57 | **refuted** on worth | Every caller does pass `kRead`. 4 to 8 lines for about 29 call-site edits; `index_tree.hpp:209-211` states the signature parity with `ChainVisit` as deliberate, and `ChainVisit`'s callers do vary | no |
| G58 | **survived**, high | About 12 lines, not 14. The sweep is also the one site that mutates and logs by hand, against the stated purpose of the logged pairs | no |
| G60 | **refuted** on worth, high | What carries logic is already shared (`ReclaimWalk::Done`, `InlineBatchLocked`); a shared loop nets about zero lines and needs a flag for the one behavioural difference, on the path every fault takes | no |
| G61 | **refuted** on worth, medium | Eight real differences a template would carry, one of them behavioural (`NoteStructuralRefusal` is the clustered tree's alone, BA-S14). Net 10 to 25 lines, not 80. The history shows no drift: three symmetric edits landed in both files, three deliberate divergences would each have been a new seam | no |
| G62 | **survived** as duplication only | The "only one of them guarded" half is refuted as a robustness point: no writer produces such widths, and a damaged row is refused loudly at every site. About 6 lines. Width robustness, if wanted, is a bound in `SysIndexRow::Decode`, a separate change | no |
| G63 | **survived**, high | **`LogCatDeleteMark`'s rewrite of the payload's deleter is a latent defect, not a difference to keep**: redo stamps the tuple header from the payload (`src/wal/redo.cpp:123-133`), so a bootstrap-id mark would read 1 on the live page and 0 on a replayed one. Unreachable today: both callers are behind `transactional`. `EnvelopeTrx()` for the envelope, the unmapped id for the payload | no |
| G64 | **survived** on its claim; the fix replaced | The finder's wrapper adds about 5 lines; it does not remove 8. `OverwriteLogged` itself takes the tuple and an acting transaction, so that all eleven callers fit one rule and none can transpose the stamps; about 4 lines fewer | no |

**What bounds that.** "Survived" is one or two readers failing to refute; no
cell was written and nothing reproduced. Every verdict is `[source-read]`.
Where a row says a path is unreachable or a fix is sound, that is a reader's
trace, not a run. G29's hang and its two quadratic name checks were traced,
not executed. G56's cost is not measured. Batching put two to four findings
before each verifier, which sections 9 and 10 did not do; each was told to
judge every finding on its own. The full verdicts, with their `path:line`
evidence, were returned to the session and written to its scratch
directory, which is not durable; this section's rows are what is kept.

**Seen by the verifiers outside the findings, not judged by a second
reader.** `DROP CABIN` reading a failed scan as "no cabin" (G35's row).
`page.md:80` naming a `PageRef::page_class()` that does not exist (G44's).
`index_tree.hpp:103-106` calling the two change-list bounds unrelated when
they are one formula (G45's). `wal_archive.hpp:39` and `expeditor.cpp:1221`
saying "the first live segment" where the code takes the lowest on disk
(G31's).

**What the operator is asked.** Nothing here is taken up: section 7's rule
stands, and a survivor is a candidate, not a work order.

- **G39 with G53**: is a well-known object's stored name refused by
  `CREATE NAMESPACE` at all? NS7 as written says no (delete the check and
  the registry); the header and one cell say yes (a shared name list).
- **G31**: may a leftover segment below a hole be removed unarchived, on
  the premise that it was archived before the hole could form?
- **G44**: `page.md:80`'s list of `PageRef`'s surface.
- **G47** (settled by goal run G1798859459282: removed, its four checkpoint
  cells ported to `DevicePageStore`): move `page_mgr` to a test target only, or also reword `wal.md`
  and `page.md` and delete it.
- **G50**: keep CK-Q4 (a), or retire `ASSERT_COMMIT` as BP-R4 retired
  `TXN_PREPARE`.
- **Whether and in what order the 31 are taken up.** CLA's proposal, for
  when it is asked: the fifteen logic defects first, G27/G28, G29, G30,
  G41, G42 and G35/G40 ahead of the rest, since each is a refusal or a
  propagated status with a low-risk fix and no ruling; then the dead code;
  the duplication last, G56 only after its measurement.

## 12. What became of the logic defects: G27-G30, G33-G38, G40-G42

`[source-read]` and `[measured]` as marked. On 2026-11-17 the operator had
section 11's fifteen logic defects taken up, in the order it proposed (W10,
given in Korean; recorded in English:
`instructions/v3.4.0/raft-marks-2026-11-17.md` §8). **Thirteen are fixed;
G31 and G39 wait for the rulings section 11 asks**, and nothing was built
for either. The work is on worktree `cw-optimistic-page-read` (its
directory; a worktree-isolated session cannot make a second), branch
`worktree-audit-g27-g42-fixes`, from `22669b95` - three steps (`9c52cb3c`,
`72292b30`, `2bb9ab6e`), each reviewed by `critics-developer`, then the
review rounds (`6d4ee233`, `6dec07af`, `ef0e3664`).

| Finding | Became | Cell |
|---|---|---|
| G27, G28 | `catalog::CheckNameFits` (the former `CheckRenameName`) asked by `CreateTable` and `CheckIndexDef`; the dispatcher refuses a table's, a column's and an index's name through one `NameFitsAt`, at the name's byte. `DROP INDEX` / `REINDEX` of a spelling too long names no stored index and says so | `ColumnNameCaseTest.ARelationOrIndexNameLongerThanTheCatalogHoldsIsRefusedAtItsByte` |
| G29 | `RowLayout::Build` refuses a declared column that would pass a page's capacity before it adds the width, so the sum cannot wrap; `InitTableAccess`'s cabin loop indexes by `size_t` | `RowLayoutTest.AWidthSumThatWrapsThirtyTwoBitsIsRefusedNotAccepted` (one damaged `len`, and the 65,537 columns a statement can write) |
| G30 | `SyncDirectory` opens `.` for an empty parent | `BaseBackupTest.ARestoreToADataFileWithNoDirectoryComponentLaysItOut` |
| G33 | redo counts a heal by the image having been laid over a torn page (`healing`), not by an earlier record having met the tear | `RedoHealTest.AnImageThatIsTheTornPagesFirstRecordCountsAsAHeal` (and a second image over the healed page is not a second heal) |
| G34 | `IsPinnedClassFrame` asks `IsHeaderless` on a type match | `DevicePageStoreHeaderlessTest.AHeaderlessPagesFirstByteIsNotReadAsAPinnedPageType` |
| G35 | `Catalog::LookupIndexByName` keeps a miss and a failed read apart; `FindNamedIndex` and the dispatcher's first lookup return the read's failure. `DROP CABIN`, which section 11 named beside it, the same | `CatalogReadFailureTest.ADropIndex...`, `AReindex...`, `ADropCabin...` |
| G36 | `AppendIndexEntry` refuses `Corruption` when the covered columns do not fill the covered half, ahead of the untouched return | `IndexMaintainTest.ACatalogRowCoveringLessThanItsEntryWidthIsCorruptionNotStackBytes` (a `sys.indexes` row's `ncovered` struck in place) |
| G37 | `BoundCabinChainWriter::AdoptChain` fetches read-only | `BoundCabinChainAdoptTest.AdoptingAChainLeavesItsPagesClean` (a `DevicePageStore`'s dirty table) |
| G38 | `BoundCabin::Unapply` and `UnapplyDeparture` forget every link to the entry - the intent lens's placement, taken at review over a recovery-only method | `AssertionRecoverTest.ARolledBackEntryTheWalkAndTheFoldBothAttachedIsInNoGroup` |
| G40 | `FindCabinOnColumn` and `FindForeignKeyOnColumn` return an optional row, so none is not a status; `CreateCabin` and `CreateForeignKey` return the scan's failure | `CatalogReadFailureTest.ACreateCabinWhoseDuplicateScanFailedWritesNoSecondRow` |
| G41 | `LayOutRestore` refuses a named archive that does not exist (`NotFound`), cannot be read (`IoError`) or is not a directory (`InvalidArgument`), before anything is laid out; a segment's status is asked only below the target | additions to `PointInTimeTest.ARestoreToAnLsnPastTheStopEndsJustBeforeIt` (a missing archive, and an existing empty one) |
| G42 | `ArchiveOne` returns `IoError` when `waitpid` does not return the command's pid; `WalArchiver::Start` puts SIGCHLD's default back where a command is configured and the disposition is ignored - both halves, as the code-path lens asked | `WalArchiverTest.ACommandWhoseExitCannotBeReadIsNotCountedAsArchived` |
| G31, G39 | **not taken**: each needs the operator's ruling (section 11), and the operator deferred both on 2026-11-17 into pending entries of their own - `docs/pending/archiver-stalls-on-a-hole-among-leftover-segments.md` (G31) and `docs/pending/well-known-name-refusal-in-create-namespace.md` (G39, with G53) | - |

`[measured]` **Every cell fails with its fix taken out** - each fix removed
by hand from the fixed tree, the cells run, the fix put back - and passes
with it. Two cells did not, the first time: `ADropCabin...` and
`ACreateCabin...` passed without their fixes, the injected read failure
landing on an earlier read of the same page (the statement's memo load).
They were rewritten to refuse every fetch of the page in turn and name
none, and `ACreateCabin...` to make the relation's memo current first;
both then went red.

**The reviews.** No review found a wrong answer. Taken from them: the
per-column lookups' optional shape and the end of `CreateForeignKey`'s
filter by code, which did not do what its comment said; one wording for the
name bound; the archive check's three answers; a SIGCHLD handler the
process installed left alone; `DetachEntry` folded into `Unapply`; the
unread-exit cell ordered by a file and not a sleep; the two-image heal
cell; the latch-protocol comments. **Rejected, with reasons**: converting
`FindIndexByName` in place to an optional (about 25 test call sites in 9
files rely on its `NotFound` shape; it stays as a wrapper no statement
asks, recorded in `known-gaps.md`); dropping the 65,537-column case of
G29's cell (it is the finding's own shape and the only one a statement can
write); caching a headerless bit on the frame for G34 (a second copy of a
fact the map holds, for a cost not measured).

**What changed that a client can see**: `CREATE TABLE` and `CREATE INDEX`
refuse a name of 64 bytes or more (`catalog.md`, `index.md` §11,
`manual/sql/sql.md`); a restore naming an archive that is not there is
refused, a target equal to the stop included (`backup.md` B14); the
manual's two new refusal rows. What the fixes leave is in `known-gaps.md`,
"The audit's logic defects (G27-G42)".

`[measured]` The full suite ran 4578 of 4578 at `ef0e3664`
(`ctest -LE bs-nightly`, Debug, `-j8`), the last build input; two cells are
disabled and two skipped, as before. The sim corpus (`scripts/sim.sh 4`,
the Debug build, the same commit) ran 280 runs with 0 failures.
`origin/main` was `22669b95`, the commit the branch opened from, so there
was nothing to merge.

**What bounds that.** The overhead is not measured: the milestone is the
fifteen and it is not closed while G31 and G39 wait, so its interleaved A/B
is owed at that close. G29's hang, G34's pinned frame, G37's mount write-back
and G42's inherited disposition are each pinned by a cell of the mechanism,
not reproduced on a running server. G36's cell damages a catalog row by
hand, the only way the defect is reached.

## 13. What became of the dead code: G43, G45, G46, G48, G49, G51, G52, G54, G55

`[source-read]` and `[measured]` as marked. On 2026-11-20 the operator had
the nine dead-code survivors that need no ruling taken up (given in Korean;
recorded in English: `instructions/v3.4.0/raft-marks-2026-11-20.md` §11).
**All nine are removed, each as section 11.2's verifier refined it; G44 and
G47 wait for the rulings section 11 asks**, and nothing was changed for
either. The work is on worktree `audit-dead-code-g43-g55`, branch
`worktree-audit-dead-code-g43-g55`, from `1c7bb774`: one commit,
`8f5d4388`, 43 files, 472 lines out and 247 in.

| Finding | Became | What stayed, and why |
|---|---|---|
| G43 | Redo's not-dirty filter, `RedoStats::skipped_not_dirty` and `deferred_assertions`, `RecoveryReport::orphaned_records`, `MountRecovery::redo_skipped_not_dirty` and the mount line's ", skipped-not-dirty N" are gone; `redo.hpp` states what the caller owes - a redo start at or above the scan start, which `RecoverCore` floors it to. The cell `RedoTest.ARecordBelowItsPagesRecLsnIsSkippedAndThePageNeverFaulted`, which reached the filter by editing an analysis result by hand, goes with it | `dirty_pages`, for the redo start |
| G45 | `StructuralChange` and `IndexChange` are gone: `InsertPlacement` and `IndexInsertResult` list page ids, `LogSplit` hands the list to `LogTreeSplit` with no copy, and `index_maintain` assigns it. Same pages, same order, same `BTREE_SPLIT` | The two result types and the two bounds are not merged (the verifier's verdict). `index_tree.hpp`'s sentence calling `kMaxStructuralChanges` "the wrong bound" for an index - section 11's unjudged aside - is reworded: the two are counted from two splits and are equal |
| G46 | Both `AsPage` helpers and the third inline copy in `index_maintain.cpp`; `IndexLeafView::key_width` / `entry_width`, `IndexInternalView::key_width` / `set_leftmost_child` | `IndexLeafCount`: three test callers, and the verifier left it either way |
| G48 | `FkParentVerdicts::size`, `empty`, `set_collected`, `collected` and `collected_`; `Put` returns `void` | - |
| G49 | `exec::EncodeIndexKey`. `index.md` IX5, `schema.hpp` and `index_page.hpp` name `EncodeIndexKeyColumn`, which carries the byte encoding and did not move. The cell `APrefixEncodesAsABytedPrefixOfTheWholeKey` goes: with every encoder a per-column loop the prefix property holds by construction, and the cell pinned the deleted function's short-values path | `ACompositeKeyOrdersColumnByColumn`, over a local per-column helper |
| G51 | `AssertionEnforcer::unenforceable` and `empty`; `AssertionReplayContext::Drop` and `RecoveryContext::Drop`; `ASSERT_DROP` joins the fold's no-op arm, answered OK and never folded (`assertion.md` §7). The cell `DropForgetsTheDirectory` became `ADropRecordIsPassedOverNotFoldedAndNotRefused` | `BoundCabinChainWriter::pages()` (G25's cell reads it); `wal::DecodeAssertDrop`, test-only now, with the round-trip cell that pins the record's bytes |
| G52, G54 | `Catalog::FindIndexesForTable`, `catalog::kMaxPatternDirDepth` with its comment and assert (`stats::kMaxPatternDirDepth` is the one definition), `CatalogCache::pattern_entries` | - |
| G55 | `MarkRestoreOwed`'s path overload, now a helper in `tests/backup_restore_test.cpp`; `DataFileCheck::pages_forgotten`; `ForgetUnwrittenPages`' declaration and `out` - file-local in `restore.cpp`, the name kept. `backup.md` B2 names `MarkRestoreOwedOn` | `DataFileCheck`, one field now, for `VerifyDataFilePages`' callers |

`[measured]` **G43's premise was run, not only read.** Section 11.2 asked
that the cells calling `Redo` unfloored be run. A build with the old filter
put back, and a line written to a file each time it would have skipped a
record, ran the whole suite: 4,863 cells passed and the filter fired in
none - no mount, no restore, no simulation cell, and none of the unfloored
cells of `wal_recycle_premise_test.cpp` and `wal_high_water_test.cpp`. The
one cell written to fire it is the one deleted, which set the entry by hand.

**The reviews.** Three `critics-developer` reads, one per slice (G43/G45/G46,
G48/G49/G51, G52/G54/G55), each told to refute. None found a wrong answer;
the first could not break G43's premise (one production caller, the floor,
one scan for both phases, a checkpoint's dirty table taken before its BEGIN
is appended). Taken from them: `redo.hpp`'s sentence on a record below the
scan start; two heap-chain clauses in `insert_placement.hpp` and a
"dynamic spans" clause in `redo.cpp`, stale since the types changed; the
new leaf's `min_key` read off the page where the deleted field was
asserted; `assertion_replay.hpp`'s skip rule, which said a drop record
makes an id unknown, and its "five" record types, which are six; the
`LayOutRestore` comment's order of steps; a window cell whose zero-reads
check could not fail on an empty device, given a page to read. **Rejected**:
pointing the prefix cell at a production prefix encoder instead of deleting
it (the two are inside the step compiler and the VM and not callable
alone); naming `restore.cpp` where `backup.md` cites the header for
`ForgetUnwrittenPages` (the header still carries the description). **One
reviewer's claim was wrong**: that nothing calls `empty()` on an
`AssertionEnforcer` - three lines of `tests/assertion_recover_test.cpp` did,
as section 11.2's verifier said, the build refused them, and they ask
`AnyOn` of the relation now.

**Outside the nine, found by the suite and fixed.**
`DropTableReclaimServingTest.ATwoCoreMountReclaimsOnceEveryCoreHasCheckpointedWhileServing`
failed once in the first full run. `[measured]` It is not this change's:
with the old filter put back the same expectation failed 3 times in 1,600
runs, eight at a time, the filter firing in none; with it out, 2 in 320 and
9 in 1,600. Each page still allocated after the remount was a leaf or an
internal node of the relation being written, or an undo page: a freed id
returns through the store's free list ahead of the cursor (`page.md` §5),
and the client is still writing when the reclaim ends. The cell required
every dropped page to be unallocated; it now requires one to be free or no
longer the dropped relation's. 0 failures in 1,600 runs after.

**What changed that an operator can see**: the mount's recovery line no
longer carries ", skipped-not-dirty N", a count that was always 0. Nothing
else: no statement's answer, refusal, lock or record changes.

`[measured]` The full suite ran 4,863 of 4,863 on `8f5d4388`'s build inputs
(`ctest -LE bs-nightly`, Debug, `-j8`), two cells disabled and two skipped,
as before, while another session's build ran on the host. A run of the same
inputs just before it failed one cell,
`StrictParkRigTest.AnExplicitStrictCommitParksAndPublishesAtItsSync`, on a
2 s deadline, with this session's own eight-way stress of the reclaim cell
running beside it; the run counted is the one after, with nothing of this
session beside it. `origin/main` had moved to `b0a824db` (CV, `v3.4.16`, DK
and DL written) and is merged at `755e9000`: one conflict, in
`src/storage/index/index_tree.cpp`, where CV's `IndexFetchLeaf` had taken
the type and layout checks out of `IndexVisitFrom` - CV's side kept - and
three `AsPage` calls CV added went with the helper.

**The merged tree's suite was not executed before the push.** CV brought
source, so the run at `8f5d4388` does not cover `755e9000`; the operator
asked for the push with the hook skipped while the merged tree was still
building (`raft-marks-2026-11-20.md` §11). `[measured]` **Run after the
push, it passed**: 4,895 of 4,895 on the tree `main` carries at `1cd689ae`
(`v3.4.16-6-g1cd689ae`; `ctest -LE bs-nightly`, Debug, `-j8`). **The simulation corpus was not
run to its end**: `scripts/sim.sh 4` passed its first 17 runs on
`8f5d4388`'s Debug build and was stopped for the merge.

**What bounds that.** The overhead is not measured: no interleaved A/B was
run. What the change does to a path a statement takes is two things - a
split no longer copies its page list into a vector, and `InsertPlacement`
and `IndexInsertResult` are smaller by a `bool` and a key, or a `bool`, per
slot of 33 - and neither was timed. G43's premise rests on the suite's
mounts; a volume the suite does not build - a
checkpoint cut short by the 16-busy bound, a PITR cut - was read by the
reviewer and not run. The rate of the reclaim cell's failure was taken
while another session's build ran on the host.
