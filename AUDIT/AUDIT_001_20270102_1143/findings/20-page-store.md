# 20-page-store

Tree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Reading only; nothing was built, run or measured. `DPS` is `src/storage/device_page_store.cpp`, `DPH` is `include/kds/storage/device_page_store.hpp`.

## Coverage

Read in full: `include/kds/storage/device_page_store.hpp` 1-2159, `include/kds/storage/page_mgr/checkpoint_target.hpp` 1-40, `include/kds/storage/page_mgr/page_mgr.hpp` 1-303, `include/kds/storage/page_store.hpp` 1-1115, `src/storage/device_page_store.cpp` 1-3842, `src/storage/page_mgr/page_mgr.cpp` 1-377. Nothing of the slice was left unread.

Read beyond the slice: `docs/spec/eviction.md`; `docs/spec/page.md` §3-§11 and part of §12; most of `docs/spec/wal.md` §11; `base/latch.hpp`; `page_latch.hpp` 1-200; `data_syncer.hpp/.cpp`; `file_page_device.cpp`; `varheap.cpp` 318-430; `dirty_table_collector.cpp` 30-130; `page_store_checkpoint_target.hpp`; the writeback tick in `expeditor.cpp`; `HandleSync` in `command_dispatcher.cpp`.

No quiet-wrong defect was found in the slice. 20-10 is the nearest: a device fault the store does not detect.

"Whole form" below is the structure latch taken on all 16 stripes, which excludes every resident hit, unpin and stamp of every core. "Stripe" is one of the 16.

## Findings

### 20-1. Every page written back is copied under the whole structure latch, where the page's own stripe is enough

Lens: scaling (and perf)
Severity: medium
Confidence: high that the hold is whole and per page; medium on the proposal (argued from the rules, not built)
Where: `DPS:2351-2376` (the hold, the 8 KiB `memcpy` at `:2375`); the stripe rules in `DPH`'s "In stripes by page id"; `DPS:2163` (the claim poll)
Scenario: `cores = 8`, a checkpoint step or the tick's drain writes N pages. Each page costs 16 mutex acquisitions, and an 8 KiB copy runs while no other core can hit, unpin or stamp any page. Paid per page written back, so it grows with the write rate. Under it the code touches only the page's own frame: `dirty_gen`, `stamped_since_copy`, `owes_image`, the bytes.
Checked: the writeback holds the page shared (`:2336`, `:2337`), so no exclusive holder changes the bytes. The two sites the copy must be ordered against, the post-grant dirty mark (`:3498`) and the stamp, hold that same page's stripe. The run's claim (`:2267`) and the clean (`:2491`) are separate holds and stay whole. Not in `known-gaps.md`; KG-133 and KG-134 are about a fetch's and an unpin's holds.
Proposal: take `page_stripe(page_id)` at `:2352`, and at `:2163`, which is a lookup only. Trade-off: two more stripe sites to keep to the rules, and the comment at `:3494-3496` ("which hold every stripe") has to be restated. TSan and the two-core writeback cells are the check.

### 20-2. The batch WAL gate reads every page header of its batch under one whole hold, so a client `SYNC` blocks every core for the whole dirty set

Lens: scaling, risk
Severity: medium
Confidence: high
Where: `DPS:2090-2105` (`HighestDirtyPageLsn`), called at `:2112`; `DPS:2705` (`Flush` passes `DirtyPageIds()`); `src/server/command_dispatcher.cpp:2915` (`SYNC`); `DPS:3696-3702` (`TakeDirtyEvictionQueue`, the same shape)
Scenario: a pool with D dirty frames and a client sends `SYNC`. `Flush` collects the D ids in chunks that release the latch, then `AwaitWalGate` walks all D ids in one hold: a hash probe and a read of the page's header for each, normally a cache miss each. No core can hit a page meanwhile. The eviction drain does the same over its whole queue, twice: once to take it, once to gate it.
Checked: `page.md:160` states "No hold exceeds about 0.3 ms at 1 Mi dirty frames"; that was made true of the dirty walk (DO's E2) and this hold is not in it. It is a `FramesGuard`, not a `WalkHold`, so the walk's timer does not see it. A cadence checkpoint hands bounded steps, so it is not the exposed caller. KG-130 records that a synchronous walk stalls its caller, not this hold, which stalls the other cores.
Proposal: scan in chunks (`kFrameChunk` ids a hold) and hand the latch over between them. The result may be stale: each run is gated again on the LSN in its own copy. Trade-off: a page stamped after its chunk costs one more per-run gate call. Clearing `queued` can be chunked the same way.

### 20-3. The 50 ms tick writes the whole dirty eviction queue on core 0's reactor, with no page or time bound and no yield

Lens: risk, scaling (work pinned to core 0)
Severity: medium
Confidence: high for the path; the length of a stall is not measured here
Where: `src/server/expeditor.cpp:2984-2989`; `DPS:2640-2644`; `DPS:2675-2695` (`MaintainFreeReserve`, a drain per batch)
Scenario: a pool under pressure with a write-heavy load. Every core's sweep queues frames found dirty at usage 0 (`DPS:3781-3786`). The next tick takes the whole queue and calls `WriteBack` on it: buffered `pwrite`s, and `EnsureDurable` for pages whose log is not yet synced. Every session of core 0 waits until the last run is written. The queue is bounded only by the number of dirty frames at usage 0.
Checked: BE-S3's C2 (`instructions/v3.0.0/workorder-be-bounded-pool.md`) bounded the reclaim of one tick to one deficit, not the pages the drain writes. DZ-S2 moved a cadence checkpoint's writes off the reactor for this reason (KG-126, KG-128); the eviction drain was not moved. KG-003 mentions in passing that the tick's drain waits for the log on its reactor; the missing bound is not recorded. `io-aa-001-s0-census.md` §4.2 lists the write as blocking.
Proposal: cap the pages a tick takes, leaving the rest queued, or stage the batch through `StageWriteBack` and `DataSyncer::Post` as a checkpoint step does. Trade-off: a cap slows cleaning under a burst, so more fills meet `ResourceExhausted`; staging lengthens the claims, which is KG-128's cost.

### 20-4. A refused fill walks the frame table under the whole latch to word its error message, after up to eight back-to-back sweeps with no wait

Lens: scaling, risk
Severity: medium
Confidence: high
Where: `DPS:1004` with `DPH:902` (`kRefuseRetries = 8`); `DPS:1011-1018` (the walk); `DPS:1119-1128` (the window's loop, same retries, no walk)
Scenario: a pool whose frames are dirty or pinned. Each refused fill laps the slot array at least eight times, in batches of whole holds, and then visits every frame in one whole hold to count `pinned` and `dirty` for the text. With many statements being refused, the cores that could still serve hits are blocked by the refusals. The cost is O(frames) per refused fill and is highest when the pool is already short.
Checked: DO's census lists the walk as H4, "only on a refusal", and left it. The retry is there because "a drain on another core may have cleaned frames meanwhile" (`:1002-1003`), but nothing between two attempts gives that drain time. An accepted census item, reported because a refusal storm is when it costs most.
Proposal: drop the two counts from the message, or take them from the last sweep's own steps; park briefly or stop early when a retry made no progress. Trade-off: a less detailed message, or a slightly later refusal.

### 20-5. A pool miss takes the whole latch four times

Lens: scaling, perf
Severity: medium
Confidence: high for the count; the gain is not measured
Where: `DPS:3157` (publish to `loading_`), `DPS:971` (`ReserveFrame`), `DPS:842` (`InsertFrame`), `DPS:3193` (`LoadingGuard` re-locks); `DPS:3182` with `DPH:1980-1985` (one condition variable for all loads)
Scenario: a read load larger than the pool. Each miss is at least 64 mutex acquisitions in four intervals that exclude every hit. A fetch refused because its read would wait has reserved a slot before it asks the device (`DPS:1262`, then `:1279`), gives it back, and pays all four holds again when it is re-run. Each finished load wakes every waiter of every other load.
Checked: `page.md` §12 documents the hit's holds, not the miss's. KG-133 covers the hit path only. The `loading_` set is written under the whole form because stripe sites read it.
Proposal: in rising order of work: ask `ReadPageNoWait` into a private buffer before reserving; insert the frame, erase `loading_` and pin in one hold; split `loading_` and its condition variable by stripe. Trade-off: the first costs a copy on a read served from the page cache; the last changes the rule that `loading_` moves only under the whole form, so every reader of it must be re-argued.

### 20-6. The pin gauge is two instance-wide atomic writes per fetch that no release build reads

Lens: scaling, dead
Severity: medium
Confidence: high
Where: `DPS:3374-3378` and `:3585` (the writes); `DPH:991-995` (the readers); `DPS:3384` (the ceiling test, inside `#ifndef NDEBUG`)
Scenario: every fetch and every release on every core writes `live_pins_`, one word, so its cache line moves between cores twice per page fetched, read or write. In a release build nothing consumes it: `live_pins()` and `pin_high_water()` have no caller under `src/` and no report prints them.
Checked: grep over `src include tools sim` finds only the definitions. The suspend audit uses the thread-local `t_pins_here` (`:3370`). KG-133 records that `live_pins_` is an instance-wide word; that it has no release reader is new. `page.md` §11 lists both as the store's counters, which no surface prints.
Proposal: compile both out under `NDEBUG`, or keep them per core and sum on read. Trade-off: tests that read the gauge in a release build need the per-core form, which gives no exact instance-wide high-water mark.

### 20-7. Each write fetch also writes two more shared words, next to each other

Lens: scaling
Severity: low
Confidence: high for the writes; medium that they share a line (read from declaration order, not from a layout dump)
Where: `DPS:1228` and `:3499` (`++dirty_gens_`, twice per armed write hit); `DPS:1117` and `:1143` (`window_promised_`, raised and returned per no-refuse window); `DPH:2044-2064` (declared beside `capacity_`, `live_pins_`, `pin_ceiling_`)
Scenario: an update-heavy load on many cores. A write hit marks the frame dirty before the grant, drawing a generation, and again after it. The first mark is redundant when armed: the pin already keeps the frame, and `AcquirePageLatch` marks every exclusive grant. It also makes a writeback whose copy falls between the two marks skip its clean, leaving the page to be written again.
Checked: unarmed, the mark at `:1228` is the only one and is needed. KG-133 and KG-213 name `live_pins_` and `hits_`, not these two.
Proposal: skip the pre-grant mark for a latched armed hit; draw generations from a per-frame counter seeded from the shared one at insert; align the hot atomics to lines of their own. Trade-off: a per-frame counter must still never repeat across an eviction (AT-S8 step 1b, KG-058's untested case), so the seed has to stay shared; the pre-grant mark must stay for `kUnlatched` pins.

### 20-8. The sweep reads each page's own header before the tests that need only the frame

Lens: perf
Severity: low
Confidence: high
Where: `DPS:3766` before `:3768`, `:3772` and `:3781`; `DPS:3673` (the header read); `DPS:3754` and `:2758` (a hash probe per slot); `DPH:2079` (`owners` holds page ids)
Scenario: under pressure most visited frames have usage above 0 and are only decremented. For each, the sweep first reads the page body's header, memory it otherwise would not touch, under the whole latch. Paid per sweep step, up to 512 steps a hold. The hash probe per slot exists because a slot stores its page's id and not its frame.
Checked: the comment at `:3758` says the refusals are "in the order they are cheapest to test", which does not hold for this one. Moving the class test after the usage test changes one thing: a pinned-class frame's usage is decremented, and it is still never evicted.
Proposal: test the class only at usage 0, before the dirty test; store a `Frame*` beside each slot's id (`unordered_map` nodes do not move). Trade-off: 8 bytes a slot, and the pointer must be cleared in the hold that erases the frame.

### 20-9. `pool_misses` counts fetches that read nothing

Lens: risk (a misleading counter)
Severity: low
Confidence: high
Where: `DPS:955` (`misses_.Add()` on entry to `ReserveFrame`); `DPS:1281-1290` (the refused read); `src/server/command_dispatcher.cpp:3145` (printed by `SHOW META`)
Scenario: a cold point `SELECT` whose read would wait is refused, parked and run again. It adds two misses for one device read. A fill refused `ResourceExhausted` adds one for none, and a page creation adds one. A hit ratio computed from `pool_hits` and `pool_misses` reads too low on exactly the cold loads it is used to judge.
Checked: the comment at `:1281` says "nothing was read, so nothing is booked", which holds for the wait event and not for this counter. `pool_would_wait` is printed, so a reader who knows can subtract it.
Proposal: count at the completed read, and creations apart. Trade-off: the figure is not comparable across the change.

### 20-10. A page written to or read from the wrong place on the device passes verification

Lens: risk (an undetected device fault)
Severity: low
Confidence: high that the store does not detect it; how often a device does this is not known here
Where: `src/storage/page_header.cpp:146-165` (the checksum covers the page's bytes only); `include/kds/storage/page_header.hpp:36-46` (the header has no page id); `DPS:1344` (the only check on a load)
Scenario: a device or filesystem fault puts page A's valid image at page B's offset. B's next miss verifies A's bytes as sound. If A and B belong to one relation, the owner check made at a bind does not see it either, and a walk returns A's rows in B's place.
Checked: no text in `docs/` or `instructions/` names this case. The WAL heals a page only when its checksum fails. KG-081 records that the owner is checked once per bind, not per page.
Proposal: extend the CRC with the page id when stamping and verifying. No header field moves. Trade-off: every stored checksum changes meaning, so it is a format event needing the operator's decision, and every site that verifies a page image (backup, restore, redo) must be given the id. It does not catch a write the device dropped.

### 20-11. `allocated_pages()` reads a plain integer other cores write

Lens: risk (a data race)
Severity: low
Confidence: high
Where: `DPS:797-804` (no latch); `DPS:677` and `:908` (the callers on a running server); `DPH:2022` (the member), `DPH:823` ("written under the map latch only")
Scenario: with the log at Debug or Trace, one core formats the message while another claims a page under the map latch. By the language that is undefined behaviour; on x86-64 the effect is a stale number in a log line.
Checked: the combined accessor at `DPH:827` is the latched form. The other callers run at mount and shutdown.
Proposal: make the member a relaxed atomic. Trade-off: none found.

### 20-12. Five accessors have no caller outside tests, and two comments describe a tree that is gone

Lens: dead, risk (documents that disagree)
Severity: low
Confidence: high
Where: `DPH:820`, `:821` (`pages_freed`, `pages_reused`), `:865` (`IsPinnedClass(PageId)`), `:1052` (`pinned_frames`), `:1002` (`pin_allowance`); `docs/spec/page.md:133` against `DPH:211`; `include/kds/storage/page_store_checkpoint_target.hpp:9-11`
Scenario: the accessors cost only their upkeep. `EvictColdFrames` is used by `sim/instance.cpp:380-382` and tests. The documents matter more: `page.md` §6 says page against page is "unordered, and nothing makes that safe" and that stating the order is owed, while the header states one (old before new, leaf before parent, leaf before its right neighbour). A reader of the authoritative spec is told no rule exists. The adapter's header says the buffer pool "is not on the server's path yet", of a class only tests use.
Checked: grep over `src include tools sim`. `frame_capacity`, `frame_slots`, `first_evictable_page_id` and the `...ForTest` functions are test seams and are skipped.
Proposal: delete the accessors or move them to a test peer; put the header's order into `page.md` §6. Trade-off: test edits.

### 20-13. A staged writeback zero-fills each run's buffer before copying over it

Lens: perf
Severity: low
Confidence: high for the fill; the cost is not measured
Where: `DPS:2328` (`scratch.resize`), then `:2375`
Scenario: a checkpoint step stages its runs, each keeping its own buffer, so each run allocates up to 64 KiB, zeroes it and overwrites it. Paid per run of at most 8 pages, on the reactor. An unstaged writeback reuses one buffer and pays little.
Checked: nothing reads the buffer before the copy.
Proposal: `std::make_unique_for_overwrite<std::byte[]>`, or a small pool of run buffers. Trade-off: the run type carries a length beside its pointer.

## Recorded and still open

- KG-002: a cold scan evicts a hot set touched less often than the scan laps the pool.
- KG-003: a full pool still refuses what the re-run does not reach; its drain runs on the statement's reactor.
- KG-005, KG-058: the reclaim walk's total bound, and a stale writeback against a re-faulted frame, have no cell.
- KG-006, KG-007: a rollback compensation and the writers outside a statement can be refused a frame.
- KG-077: a crash forgets the free list.
- KG-126, KG-128: what a cadence checkpoint leaves on its reactor; a staged claim lasts as long as its batch.
- KG-130, KG-131: a synchronous dirty walk stalls its caller; a fetch can wait milliseconds on mutex unfairness.
- KG-132: the fuzzy dirty table's premise is checked in debug builds only.
- KG-133, KG-134, KG-213: the per-fetch stripe holds, the unpins by id, and the instance-wide hit counter.
- KG-135: a stale fetch of a claimed id given back unpublished would be served in a release build.
- KG-393: the sweep takes the map latch for a Bound Cabin frame on a volume with a Waystone directory.
- KG-535, KG-536: writeback starts have no crash rig, and a failed one is reported nowhere.
- G44, G47, G60: `PageRef::MarkDirty` and the `PinnedGet` aliases, `BufferPool`, and the reclaim loop written twice.

## Checked and sound

- Fetch and pin are one hold, and the sweep, `FreePage` and the ring's release all refuse a pinned frame.
- The post-grant dirty mark and its generation: a write after a writeback's copy is never cleaned by it.
- WAL before data: the copy freezes the bytes with their `page_lsn`, and each run is gated on that LSN.
- Two writebacks of one page are ordered by the `writing` claim, staged runs included, and every exit gives it back.
- A truncated drain run resizes its buffer to the prefix (G23's fix holds).
- `FreePage` defers on a pin, a page latch, a claim or a load in flight; a popped free id skips one still loading.
- Used plus promised frames never exceed the capacity, with the promise raised under one stripe.
- `LoadingGuard` erases and wakes on every exit, and waiters look again from the start.
- Map write order: the headerless map is durable before the free bit, and a failed stage is marked dirty again.
- `DataSyncer`'s tickets lose no wakeup, and a writeback request completes no ticket.
