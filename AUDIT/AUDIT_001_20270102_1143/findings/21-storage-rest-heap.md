# 21-storage-rest-heap

Every claim is read on worktree `audit-whole-engine` at `08b0c1efe`
(`v3.7.12`). Nothing was built, run or measured. Costs are stated as what is
done per what, never as a time.

## Coverage

Read in full: every file of `slices/21-storage-rest-heap.txt` (the
`include/kds/storage/` and `src/storage/` rows: anchor and cabin-bound pages,
crc32c, data_syncer, dirty_table_collector, file and memory page devices,
free_map, heap_chain, heap_page, rowid, in_memory_page_store,
insert_placement, keystone, log_page_image, miss_refusal, page_bytes,
page_header, page_latch, page_store_checkpoint_target, page_write_fence, the
ring, thread and sim disk queues, tagged_cell, varheap, varheap_reuse, visit).

Read in part, to follow links out of the slice: `src/exec/heap_store.cpp`,
`src/exec/heap_release.cpp`, `src/storage/device_page_store.cpp` (claims,
free, region creation, open), `src/wal/redo.cpp`, `src/wal/stream.cpp`,
`src/server/expeditor.cpp` (disk queue and sync wiring),
`src/server/command_dispatcher.cpp` (`take_back`, `StepPageReuse`),
`src/txn/varheap_release.cpp`, `docs/spec/heap-and-tuple.md` §3.1b and §3.4,
`docs/spec/page.md` §5 and §14.

Not read: `DevicePageStore`'s own sync and flush bodies (another slice), the
kernel's side of `fallocate` and `io_uring`.

## Findings

### 21-1. A data-file growth that fails part-way can leave a file size that is not a whole number of pages, and the next mount refuses the volume as `Corruption`
Lens: risk
Severity: medium
Confidence: low (the engine's half is read in code; that a file system leaves such a size is from knowledge of ext4 and not read or reproduced here)
Where: `src/storage/file_page_device.cpp:275-280` (the growth), `:73-77` (the open), `src/server/expeditor.cpp:1102-1103` (the mount)
Scenario: `EnsureCapacity` calls `posix_fallocate` for an extent (512 KiB) and on any error but "unsupported" returns it, leaving the file as the kernel left it. A file system that allocates in several steps and raises the file's size after each (ext4 does, in its own block size, 4 KiB) can answer `ENOSPC` with the size already moved to an odd multiple of 4 KiB. The running instance is unharmed: `page_capacity_` did not move and a later growth starts again at the old bound. But if it stops before a growth succeeds - likely, the disk is full - `Open` finds `size % 8192 != 0` and refuses the mount with `Corruption`, though no page was ever written past the old capacity. Freeing disk space does not help; only truncating the file by hand does. A power cut in the middle of such a growth reaches the same state.
Checked: no caller truncates after a failed growth and `Open` has no repair; grep of `known-gaps.md`, `bugs/`, `docs/pending/` and `docs/spec/` for the size check finds only `page.md` §14, which states the refusal as the rule. XFS, the ukjin host's file system, sets the size once after the allocation as far as is known, so it would not show there.
Proposal: on a failed growth, `ftruncate` back to `old_bytes` under `grow_mu_` before returning; and at open, treat a tail shorter than one page as an unfinished growth (round the capacity down, say so at `warn`). Trade-off: rounding down at open also accepts a file truncated by damage by under a page; the torn last page is then reported at its first read instead of at the mount. `page.md` §14 would change with it.

### 21-2. At the 16 TiB ceiling the allocator hands out page id 2^31, which fails as `InvalidArgument` and then stays at the free list's end, so "full" is never said
Lens: risk
Severity: low
Confidence: high
Where: `src/storage/device_page_store.cpp:1498-1532` (`ClaimNextFreeIdLocked`), `:1799-1802` and `:1833-1860` (`ReleaseClaim`), `src/storage/file_page_device.cpp:231-235`
Scenario: a region is 65,280 ids, and 2^31 is not a multiple of it: the last region (32,896, base 2,147,450,880) has only its first 32,768 bits below the ceiling. The loop tests `candidate < kMaxPageCount` but returns `RegionBase + *found` without testing it. With ids up to 2^31 - 1 allocated and the cursor inside that region, the scan finds bit 32,768 and returns id 2^31. `EnsureCapacity(2^31 + 1)` refuses it as `InvalidArgument` ("simply wrong") rather than `OutOfSpace`; `ReleaseClaim` then puts the id on the free list, and every later create that finds no lower listed id pops it and fails the same way. The client reads a bad request where the volume is full.
Checked: no data is lost or overwritten, since the device refuses before any write; the region-creation ceiling (`device_page_store.cpp:309-314`) answers `OutOfSpace` correctly but is not reached, the region being legal. Not recorded.
Proposal: after computing `id`, leave the loop when `id >= kMaxPageCount`, so the function's own `OutOfSpace` is returned. No trade-off; a free-map test over a map page of region 32,896 covers it without a 16 TiB file.

### 21-3. Every CRC32C is one dependent chain of 8-byte steps, which leaves about two thirds of the instruction's throughput unused
Lens: perf
Severity: low
Confidence: medium (the loop is read; the 3-cycle latency and one-a-cycle throughput are the published figures for current x86 cores, not measured here)
Where: `src/storage/crc32c.cpp:44-66`; callers `src/storage/page_header.cpp` (page stamp and verify), `src/wal/record.cpp:163,186`, `src/server/backup.cpp:216`
Scenario: each `_mm_crc32_u64` waits for the one before it, so an 8 KiB page is 1,024 steps end to end. It is paid once per page read from the device, once per page written back, twice per log record over its life (append and recovery) and once per page copied by a backup. Finding 17-2 makes the append's share matter more than its size: it is paid under the instance's one stream latch, full page images included. On a non-x86 build the same work is a byte-at-a-time table (`:71-77`).
Checked: one kernel exists, chosen at `:96-103`; no interleaved or carry-less-multiply variant is in the tree or in `docs/`.
Proposal: three interleaved streams folded with a precomputed shift (or `PCLMULQDQ`) above about 1 KiB, the present loop below it. Measure first as an A/B on a read-miss cell and a page-image-heavy write cell. Trade-off: about 60 lines and a constant table whose errors would read as corruption, so the software path must stay as the test oracle, as it is now.

### 21-4. A heap insert scans its page's whole slot directory for a free slot, although freed slots are already handed out by a list
Lens: perf
Severity: low
Confidence: high
Where: `src/exec/heap_store.cpp:357` (`PlaceOn`), `src/storage/heap/heap_page.cpp:445-455` (`FindFreeSlot`)
Scenario: `HeapInsert` first takes a released slot from `HeapSpace::TakeFree`, then goes to the core's filling page. On that page `PlaceOn` still reads every slot entry before appending. A filling page normally has no free slot, so each inserted row pays one pass over the rows already on it, under the page's exclusive latch: on average half the rows a full page holds, more for narrow rows.
Checked: the scan has no early exit but a hit; nothing in the header says "no free slot". It is needed for correctness of space only - a page whose freed slots the list lost (a restart) - not for a result.
Proposal: skip the scan unless the page came from `TakeFree` or from a mount's re-discovery. Trade-off: a slot freed on the filling page and not listed waits for the next release pass. A header count would be exact but adds a persisted field to keep in redo.

### 21-5. The var-heap reuse table is one latch and ordered sets for the instance, and it sends every core's equal-length appends to the same page
Lens: scaling
Severity: low
Confidence: medium (the latch and the order are read; no contention was measured)
Where: `src/storage/varheap_reuse.cpp:91-108` (`ClaimSlot`, `EndClaim`), `:126-142` (`TakeHanded`, `EndHanded`), `:77-89` (`NoteSlot`), `include/kds/storage/varheap_reuse.hpp:87-94,269-270`
Scenario: update-heavy traffic on spilled values from many cores. While any slot is offered or handed anywhere in the instance, each spilled append takes the one latch to claim and again to end the claim, and each release takes it once more, each with an O(log n) search of a set of up to 2^20 nodes. Two relations that share nothing still meet there. Separately, `ClaimSlot` returns `lower_bound`, the lowest page with a slot of that relation and length, so N cores appending equal-length values to one relation are given slots of one page and queue on its exclusive latch, although other pages have slots to give. `TakeHanded` also does a `fetch_add` on a shared word per append even when nothing is handed.
Checked: the relaxed `offered_` and `handed_count_` tests skip the latch when the table is empty, so a load that frees nothing pays only the `fetch_add`. KG-117 records what the scheme cannot reuse, not this cost.
Proposal: partition by relation (and hand slots out starting from a per-core position in the set). Trade-off: slots gather on fewer pages less well, so pages empty later. Read it with ASH on a multi-core spilled-update cell before building.

### 21-6. The heap locator cache costs up to 1 MiB for each heap relation on each core, with no budget, no setting and no view that reports it
Lens: risk
Severity: low
Confidence: high
Where: `include/kds/storage/heap/rowid.hpp:60-68`, `src/exec/heap_store.cpp:317-318`
Scenario: the first keyed access to a heap on a core allocates 2^17 words for that core's catalog entry. Keys hash across it, so random access touches all of it whatever the relation's size: a heap of 100 rows visited by few keys touches a page per key, a busy one the whole MiB. 200 busy heaps on 16 cores reach 200 x 16 x 1 MiB = 3.1 GiB outside `buffer_pool_frames`, the setting an operator sizes memory by. Each catalog-entry rebuild starts it cold again.
Checked: the cost per core and heap is documented (`docs/spec/heap-and-tuple.md:47`, "1 MiB at most a core and heap, outside the buffer pool"); the product over relations, the absence of a bound and of a report are not. The cache itself is sound: a hint is accepted only for an undeleted row under the key.
Proposal: size the table from the relation's row estimate (a power of two, 4 KiB to 1 MiB), and report the sum in `sys.meta`. Trade-off: a relation that grows past its estimate misses more until its entry is rebuilt.

### 21-7. Each Bound Cabin entry carries an 8-byte location hint that every write fills and nothing in production reads
Lens: dead
Severity: low
Confidence: high
Where: written at `src/exec/assertion_check.cpp:722-726` and `src/exec/assertion_build.cpp:258-261`; `include/kds/storage/cabin_bound_page.hpp:159-161` (`hint_valid`); the contract at `docs/spec/assertion.md:316`
Scenario: a grep of `src/` and `include/` finds no reader of a `BoundCabinEntry`'s `page_id`, `page_epoch`, `slot` or `hint_valid()` beyond the codec; the `hint_valid()` calls in `step_vm.cpp`, `fk_check.cpp` and `cabin_optimizer_exec.cpp` are the other Cabin's entry (`stats/cabin_store.hpp:150`). The spec says the hint is used and "healed in place" on failure, which no code does. 8 of each entry's 32 bytes, and the same bytes in each `ASSERT_*` log record, are paid per governed row write for nothing. With 4 bytes of padding also unused, an entry needs 20 to 24 bytes.
Checked: `assertion_recover.cpp`, `assertion_replay.cpp` and redo decode entries and use the key, flags, value and group id only.
Proposal: correct the spec now. Drop the field only with a superblock move made for another reason: 24-byte entries hold a third more per page. Trade-off: a format change, and a later feature that visits a group's rows would want the hint back.

### 21-8. When the kernel refuses io_uring submissions the reactor does the reads itself, and the counter that records it has no reader
Lens: risk
Severity: low
Confidence: high
Where: `src/storage/ring_disk_queue.cpp:277-291`, `include/kds/storage/ring_disk_queue.hpp:100-102`, `src/server/command_dispatcher.cpp:3163-3170`
Scenario: under `disk_queue = ring`, `io_uring_enter` fails with a lasting error. `SubmitPending` then calls `WarmPage` for each queued request on the core's reactor thread, so every cold read blocks every session of that core. Answers stay right. `submit_failures_` counts it, but no view prints it (nor does any test read it): the `disk_queue` section shows `submitted`, `completed` and `full` only, and nothing is logged. The operator sees latency with the ring reported as in force.
Checked: the fallback itself is sound - tickets are finished, slots stay held until their completions drain. The ring is off by default, which bounds the reach.
Proposal: print `disk_queue_submit_failures` in the same section and log the first failure at `warn`. Trade-off: one field.

### 21-9. Functions of this slice that only tests call
Lens: dead
Severity: low
Confidence: high
Where: and what each is:
- `heap::ChainTail` (`src/storage/heap/heap_chain.cpp:135`), `heap::ChainLength` (`:10`), `varheap::ChainLength` (`src/storage/varheap.cpp:717`): tests only. The header offers `heap::ChainLength` "for `SHOW`-style reporting", which does not exist; both heap walks fetch through `store.Get`, exclusive, and would stall writers if a report ever used them.
- `BumpPageEpoch` (`src/storage/page_header.cpp:142`): tests only; the tree moves an epoch by `SetPageEpoch`.
- `varheap::PageLiveSlots` (`src/storage/varheap.cpp:303`), `PageLatch::HasSharedHolders` and `IsHeldExclusiveBy` (`include/kds/storage/page_latch.hpp:200,210`): test probes, worth keeping.
- `heap::kMaxChainPages` (`include/kds/storage/heap/heap_chain.hpp:75`): an alias nothing uses, tests included.
Scenario: no wrong outcome; the cost is a second way to do a thing the engine does elsewhere.
Checked: `grep -rl` over `src`, `include`, `tests`, `sim`, `tools`. `linked_page` and `value_page`, listed in `mechanical-dead-candidates.md`, are struct members in use, not functions.
Proposal: delete `heap::ChainTail`, `BumpPageEpoch` and the alias; move the two `ChainLength`s into a test helper. Trade-off: the tests that call them change.

## Recorded and still open

- KG-117 (`known-gaps.md:3529`): a released var-heap slot takes only a value of its exact length, and a chain never shrinks.
- IO-AA-001-R7 (`known-gaps.md:2783`): `ThreadDiskQueue::kPageReadThreads = 4` is provisional; reads past four queue.
- Same entry: `RingDiskQueue::kRingDepth = 32` is proposed and no other depth is priced.

## Checked and sound

- `DataSyncer`: a failed sync is sticky, is set before any waiter is answered, and its handler stops the log and aborts (`expeditor.cpp:2225-2231`), so no frame is called clean over bytes the kernel dropped; no lost wake-up found in request, run and stop.
- Ring and thread queues only warm the OS cache: a short read or an error is dropped by design, and the asker's own read loops short transfers and reports the error. Buffers outlive their reads; the completion queue cannot overflow.
- Page latch and write fence: acquire/release orders, the sequentially consistent store-load pair, and share-count saturation. Its lack of fairness was noted from the code; no starvation scenario was traced.
- Heap pages: slot bounds, free and reuse arithmetic, redo's reuse path, and the rollback of a row placed on a reused slot. Data pages never shift a slot.
- Var-heap reuse: a claimed or listed slot is re-asked under the page's hold before it is written; refills and set-backs are logged.
- Free map: bit scan, region placement and the top region's map-page ids, except 21-2.
- Dirty-table sort and merge, anchor slots, the Bound Cabin codec, tagged cells, Keystone word helpers.
