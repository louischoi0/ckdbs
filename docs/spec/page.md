# KDS Page Management

Page allocation, the buffer pool, the file layout, and the I/O path. Consistent with `docs/rules/rules.md`, `docs/spec/wal.md`, `docs/spec/waystone-concpets.md`, `docs/spec/sched.md`; frame replacement is `docs/spec/eviction.md`'s.

## 0. Decision Record

| # | Decision | Choice |
|---|---|---|
| S1 | Page layout abstraction | **Common 32-byte page header** at offset 0 for all header-bearing page classes |
| S2 | Store interface | **`PageRef`** — RAII pinned-page handle; the `PageStore` contract hands out no raw span |
| S5 | Disk layout | **Single data file**; `offset = page_id × 8192`; extent-based growth |
| S7 | Multi-core page access | **One buffer pool for the instance** (§6); every core reads and writes every page, and no core owns one |
| S9 | Page checksums | **Adopted** — CRC32C in the common header, computed at flush, verified at load |
| S11 | Paging mechanism | **Explicit buffer pool. mmap is rejected for data and WAL** (§15) |
| S12 | Page → relation resolution | **`owner_oid` in the common header** (§2a) — the page is the mapping, no auxiliary structure |
| S3/S4/S6/S8/S10 | Eviction, dirty tracking, space management, frame memory, observability | §§5, 7-9 and 11 state what is built |

## 1. Page Classes

Two page classes exist, and the distinction is load-bearing:

- **Headered pages** — heap, B+ tree, undo, catalog, superblock, var-heap, Waystone entry pages: carry the common header (§2), are checksummed, carry `page_lsn`, and participate in WAL and recovery. The free-map and headerless-map pages carry the header and its checksum too, but they are the store's own regions, not frames: written with no record, their `page_lsn` always 0, repaired at recovery by the allocation floor (§5).
- **Headerless pages** — **the Waystone directory's interior pages only.** Their tiling is an exact power of two (2048 × 4 B directory children = 8192 exactly), so a header would steal a slot and force division-based addressing, violating the shift/mask derivations in `docs/spec/waystone-concpets.md` §5–6. The exemption is safe *because of* Waystone's advisory contract: a damaged interior page leads a walk to a page that is not the instance's waystone, which the headered target's own check turns into a miss — always correct. A page is marked headerless durably, in a bitmap page of the free map's shape (`kHeaderlessMap`, §5), because the store is opened before there is a catalog to ask and a verify on first touch would otherwise reject the page. The rejected alternative — halving fanout to make header room — would double the directory's space cost for integrity it does not need.
- Consequences: WAL `FULL_PAGE_IMAGE` and checksum verification apply to headered pages only; recovery never replays onto headerless pages; the buffer pool records the class per frame so instrumentation can enforce both this rule and Waystone invariant 8.

## 2. Common Page Header

Fixed 32 bytes at offset 0 of every headered page. Type-specific content begins at offset 32.

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 1 | `page_type` | frozen append-only enum: `heap`, `btree_internal`, `btree_leaf`, `undo`, `catalog`, `superblock`, `freemap`, … (`0` = invalid/unformatted) |
| 1 | 1 | `format_version` | per-type layout version; bumps are format events |
| 2 | 2 | `flags` | unused: written 0, read by nothing (§2b) |
| 4 | 4 | `checksum` | CRC32C over the full 8 KiB with this field zeroed (§10) |
| 8 | 8 | `page_lsn` | LSN of the last WAL record applied (wal.md §9); 0 = never logged |
| 16 | 8 | `page_epoch` | bumped when tuples on the page move (`heap-and-tuple.md` §3.1a, R4); 0 = never moved |
| 24 | 8 | `owner_oid` | oid of the owning object, 0 = unattributed (§2a) |

Codec rules as everywhere (rules.md §2/§5): field-wise memcpy helpers, mirror struct + `offsetof` `static_assert`s, fixed-width LE, no bitfields. A shared `page_header` codec module owns this layout; type-specific codecs compose it and must not re-implement it.

**A reserved word that gains a meaning under which 0 is the correct default is not a format event.** Every page ever written carries 0 there and reads correctly; no `format_version` bump, no backfill. Offsets 2, 16 and 24 were all assigned that way.

## 2a. Page Ownership — `owner_oid`

The engine's other mappings run forward only (relation → descriptor page, var-heap root, index roots); `owner_oid` is the one thing that resolves a page back to its owner. It is the catalog `Oid` (u64) of the owning object, at offset 24 of the common header. No map pages, no in-memory reverse index, no free-list extension: the page itself is the mapping, and the reverse query is a scan (below). A consumer that needs the reverse direction hot is a new proposal, not this one.

- **Stamping:** written once by `FormatPage` at page initialization and **immutable until the page is re-initialized** — the `min_key` discipline. Reuse re-stamps through re-initialization, never in place: a page id a dropped relation's reclaim freed (§5) is a new page when it is handed out again, formatted with its new owner's oid. Written under the initializer's exclusive access, read under an ordinary shared pin; inside the checksummed span like every header field, so flush/verify need nothing new. Every page-creating entry point of a relation's structures takes the owner - heap `CreateEmpty`/`CreateEmptyAs`, var-heap `FormatPage`/`CreateChain`/`ChainAppend`, btree `FormatRoot`/`BtreeInsert`, both index `CreateEmpty`s, `index::FormatRoot`/`IndexInsert` - though the common `FormatPage` and the var-heap's `FormatPage` default it to 0 for system callers, so a relation path that forgot it would stamp 0 rather than fail to compile; rebuilds (`SplitLeafAndInsert`, `DivideInternalNode`) re-read the page's own stamp; `CREATE TABLE` and `CREATE INDEX` issue the oid *before* the first page (the index oid via `IndexDef::index_oid`), so roots and backfill-split pages stamp from birth; an FPI-created page carries the stamp inside the image.
- **Per-class semantics:** heap pages and the relation's `kVarHeap` chain carry the relation's oid. System classes — undo, catalog, superblock, freemap — carry 0; `page_type` already identifies them. The catalog's fixed roots carry what bootstrap gave them - 0 for the fixed core, the relation's well-known oid for the three declaration relations, which `ChainInsert` grows - and **every page a catalog chain grows onto past its root carries its catalog relation's oid** since superblock 31 (`kCatalogRoots`, `catalog.md` CT5; D5 of the catalog page ceiling, under the operator's ruling of 2026-10-18, "$!recommended"): `sys.statistics`' guarded walk tells its chain's pages by it, and reclaim passes it by (§5). Headerless pages are exempt by class (§1). B+ tree pages carry their **immediate owner**: clustered-tree pages the relation's oid — the clustered tree *is* the relation's storage — and secondary-index pages the index's own oid. One uniform rule: the object whose structure the page is. Relations and indexes do **not** share an oid space: an index oid is a `sys.indexes` row id (`AllocateRowId(kSysIndexesTable)`), a separate issue-once sequence, and `DropIndex` *retires* the row rather than tombstoning it. Owner resolution is therefore discriminated by `page_type`, which the header carries next to the oid: `kIndexLeaf`/`kIndexInternal` owners resolve against `sys.indexes` (orphan = no row carries the id, sound because row ids are never reissued), every other class against `sys.objects` (orphan = the `kTypeDroppedTable` tombstone). A relation-level query over index pages takes the catalog's index → relation edge.
- **WAL:** redo reproduces the stamp. `PAGE_INIT`'s payload is 24 bytes — `owner_oid` at offset 16, four reserved bytes at 12 keeping the codec's mirror struct naturally aligned (rules.md §2), the 12-byte prefix unchanged — and the decoder accepts the 12-byte legacy form as owner 0, **discriminated by a length *floor*, never by equality**: `DecodeRecord` hands a payload codec the record's 8-byte-aligned tail rather than the exact payload, so a 12-byte payload arrives as 16 bytes of payload-plus-zero-padding and a 24-byte one as exactly 24, and an equality test would refuse every legacy record read through the envelope. `docs/spec/wal.md` §5.2 carries the payload.

What it answers, and at what cost:

1. **Owner of page P:** read the header. O(1) with the page in hand.
2. **Is P orphaned:** its `owner_oid` resolves to a `kTypeDroppedTable` tombstone row. The tombstone's retype-never-retire rule (`docs/spec/drop-table.md`) and the never-reissued oid floor make the test ABA-proof **for a tombstoned oid** — a stamped oid can never come to mean a *different* live relation. A **burned** oid - a failed or rolled-back `CREATE TABLE`'s, which leaves no row - can be issued again after a restart, so its pages would be attributed to the next relation that takes it; that is why the reclaim walks from a tombstone's roots rather than reclaiming by census (`instructions/v3.0.0/workorder-bf-drop-table-page-reclaim.md` BF-Q5), and why a create that did not stand is reclaimed from the roots it named and never by its oid (DV-S2, `drop-table.md` DT1). An **unattributed page is never reclaimable**.
3. **Pages of relation X:** a sequential full-file header scan, O(all pages). Deliberately unindexed: the reverse query is rare and sequential, and the single-file arithmetic layout (§4) makes the scan one forward read of the file.

What it does not give:

- **No free/allocated state.** The free map (§5) owns "is this page free"; `owner_oid` says who a formatted page belongs to, never whether it may be allocated. Neither substitutes for the other.
- **Nothing in recovery.** Redo is page-id-physical, and recovery undo's mount refusal on an identity mismatch stands; neither reads this field.

**oid 0 is unambiguous as "unattributed."** It is *not* free catalog-wide (`kNamespaceSys = 0` is a live persisted oid) but it names an object that owns no pages, and no page-owning object can carry it: system relations sit at oid 115+, user objects from `kUserOidStart` = 4000. Pages written before the field existed carry 0 permanently and are never reclaimable.

**Its consumers:** the anchor's identity check when a relation's access is filled (`catalog.cpp`); a dropped relation's reclaim, which frees a page only when it carries the oid its parent says it should (`drop-table.md` DT1, BF-R3); the one verifier of a remembered location, which misses on a page another relation owns (`exec/tuple_verify.hpp`, BF-R10); and a statement's bind, which checks that a relation's anchor and first page still carry its oid. None of them is a census: there is no scan of the file.

## 2b. The common `flags` word

The 2-byte `flags` word at offset 2 is written 0 by every format and
**read by nothing**. It held a stream stamp, `core_id + 1` of the core
that last wrote the page; BP-H5 stopped writing it, so a page last written
before that carries a stale nonzero value and nothing acts on it. It stays
in the header because removing it is a format event; a later stage that
wants the two bytes takes them with a version bump.

## 3. `PageRef` — the Pinned-Page Handle

Raw spans are unsafe the moment eviction exists; the interface fixes it structurally:

- `PageRef` is a move-only RAII guard: construction pins the frame, destruction unpins. It exposes `page_id()`, `bytes()` (fixed-extent span, valid exactly as long as the ref lives), `MarkDirty()`, and `page_class()`. **It carries the store's record of the frame it pinned** (DO's E4d, an opaque pointer `FetchPinned` and `CreatePinned` hand back): an armed `DevicePageStore` releases on it with no lookup - the page latch, then the pin in one structure-latch hold - since no eraser takes a pinned frame (asserted at the erase) and a table node keeps its address; a store that hands back none, and an unlatched pin, release by page id.
- `PageStore` contract: `CreateAt(page_id) → StatusOr<PageRef>`, `CreateNew() → StatusOr<pair<PageId, PageRef>>`, `Get(page_id) → StatusOr<PageRef>`, `GetForRead(page_id) → StatusOr<PageRef>`. Unbalanced unpins are impossible by construction; `Frame` is an implementation detail no caller names.
- **A page can be pinned with no latch** (`PageStore::PinUnlatched`, `UnlatchedPin`, `PinMode::kUnlatched`). The handle keeps the frame resident and nothing more: a later `Get` of the page is a hit that neither the pool nor the device can refuse, and the holder has taken no place in any latch order. It exists for a write that must not fail on a fault it reaches after it has written: a B+ tree split that grows a level pins the relation's anchor before it writes anything (`heap-and-tuple.md` §5). An unlatched pin counts against the pool like any pin (EV4) and is given back as soon as the latched access it prepared has been taken.
- **A shared latch can be given back for a while with its pin kept** (`LatchYield`): the frame stays this page's, another core may write it meanwhile, and the holder reads it as it stands once the latch is taken again. It is what a walk does while an outer row's nested work runs (`parser-v2.md` R1). A store that arms no latch has none to give back, and says so.
- Pin discipline: holding a `PageRef` across a task suspension point is legal but metered (§11) — suspended portals and long scans are the known holders.
- **A debug build bounds the pins held at once**: `DevicePageStore::kPinCeiling` (8) per operation, times the threads that may pin the store, plus what open `PinAllowance`s grant, and it aborts past that, naming the count. The ceiling is derived for the ordinary case. Two operations hold pins no constant bounds: a join, one for each step a walk answers, which grants itself nothing and so aborts a debug build past the ceiling (`known-gaps.md` KG-560), and a secondary index's divide, which secures one parent per level it climbs (`index.md`): it grants one pin for every parent past the first, before taking it, and the grant is revoked when the holds it covers drop. **A writeback's run grants itself its own pins too** (since CX-S1a): it pins up to `kWritebackRunPages` (8) consecutive dirty frames for its copy - the ceiling whole - and it is reached from inside operations that hold pins of their own, a fault's inline drain and a harness's sync inside a statement among them, so its run's pins are an allowance given back once the copy has returned the last of them. The abort also prints raw frames for `addr2line`. A release build checks nothing.
- A stamp records the frame's `recLSN` (the lowest LSN stamped since the last clean, or since the copy of a clean the dirty generation skipped) — the hook feeding the checkpoint dirty-page table (§8).

## 4. Single-File Store

- One data file per KDS instance. Mapping is pure arithmetic: `file_offset = page_id × 8192`. No file/segment indirection, no mapping table.
- Capacity: `page_id` is u32 with `2³¹` target pages ⇒ 16 TiB file ceiling (design constant, asserted).
- Growth is extent-based and crash-safe (§14); sparse regions are permitted.
- Well-known pages (superblock, free-map and headerless-map pages, catalog bootstrap) keep their fixed low ids; the superblock at page 0 anchors the WAL anchor table (wal.md §14-3). It holds no free-map root: the map's pages are found by arithmetic (§5).
- Segmentation across files is a non-goal; the contract is one file and one arithmetic mapping.

## 5. SpaceManager

Owns "which page_ids exist / are free" inside the disk-backed store, behind the unchanged `PageStore` seam (`DevicePageStore`, `include/kds/storage/free_map.hpp`):

- **Free map:** bitmap pages (`page_type = freemap`), one bit per page id, 1 = allocated, addressed by explicit shift/mask over the page body. One headered free-map page covers `(8192 − 32) × 8 = 65,280` pages (~510 MiB of data file). The map is **region-based**: region N covers ids `[N × 65,280, (N + 1) × 65,280)`, and its two bitmaps — the free map and the headerless map (§1) — are the first two ids inside it, so locating the bitmap for a page_id is arithmetic, not lookup, up to the 2^31-page ceiling. Region 0's pair is pages 1 and 2, beside the superblock.
- **Extent = 64 pages** (`kDefaultExtentPages`) — the unit of file growth. Every core allocates from the one map, under its latch (below).
- **The free map is not logged.** `ALLOC` and `FREE` are reserved in the WAL record enum and emitted by nothing; recovery repairs the map by raising the allocation floor (`RaiseAllocationFloor`). A crash between extent growth and first use is benign (§14).
- **A page is freed by one primitive**, `PageStore::FreePage` (`instructions/v3.0.0/workorder-bf-drop-table-page-reclaim.md` BF-R5). Its callers: a dropped relation's reclaim (`drop-table.md` DT1), which since DV-S2 also walks a `CREATE TABLE` that did not stand; a failed index build's free (`exec/index_ddl.cpp`); the mount's renewal, which frees a stale Waystone directory's trail pages (`waystone-concpets.md` §4c); and **a removed btree leaf** (BTREE-AB-001 F3, `heap-and-tuple.md` §4.1e), freed by core 0's tick once every core's oldest live unit (a task from its submit to its end, or one reactor iteration) and every core's oldest unended transaction began after its unlink, and the durable redo start is past the page's `page_lsn` (Q5 (a')), or by the mount after its completion checkpoint, or by its dropped relation's reclaim; that free reads the page first - a clear id is refused `NotFound` and is a free already done - and frees only a page that is still a removed leaf of its relation. In one hold of the frame table then the map, it discards the page's frame - dirty or not - and clears its bit. It defers while the frame is pinned, latched or claimed by a writeback, or while a fault or a `CreateAt` of the id is in flight. It refuses `Corruption` for an id in the system range, a map id, a headerless id and a Bound Cabin page. The system range is the fixed ids below `kFirstUserPageId` only: a page a catalog chain grew onto is above it, and **what keeps a catalog page from being freed is the caller's check**, not this refusal - a reclaim (`server/page_reclaim.cpp`) frees only a page whose owner is the oid of the dropped relation or of one of its indexes and whose kind is one the walk expects there - anchor, btree, index or var-heap - so a catalog page, `kHeap` with a catalog oid, is skipped, a re-drive meeting a freed id a catalog chain has since taken included; a failed index build's free (`exec/index_ddl.cpp`) takes only `kIndexLeaf`/`kIndexInternal` pages of the index's oid and refuses `Corruption` at any other. No refusal was added for it (D6 of the catalog page ceiling, under the operator's ruling of 2026-10-18, "$!recommended"); `CatalogPageCeilingTest`'s `AReclaimNeverFreesACatalogPageAndAFreedIdMayBecomeOne` and `AReclaimRedrivenAfterACrashPassesACatalogPageOnAnIdItFreed` pin the skip. The caller owns the precondition: no record that names the page can be replayed again (BF-R4), and no reader can reach it. **What this makes true:** no clear bit has a resident frame.
- **A freed id comes back through a free list** (BF-R6), in memory and under the map latch. `CreateNew` pops it ahead of the cursor, skipping an id that is resident or has a fault in flight. The cursor passes over a listed id, `CreateAt` takes one off, and `CreateNewHeaderless` never takes one. The cursor and the recovery floor never move for it: a clear bit below the floor can be an id the log names, while the list holds only ids a reclaim checked and gated and claims given back unused, which no record names. A crash forgets the list. After a clean restart the cursor finds the cleared bits again; after a crash the floor hides those below it for that run. A headerless create that lands on a freed id after a restart writes zeros over the dead image, durably, before its bit is set.
- **What is allocated and reached by no root is counted, not swept** (DV, `instructions/v3.5.0/workorder-dv-unreachable-page-reclaim.md`). `server::RunVolumeCensus` marks from every root the catalog names and reports the rest by class and owner, at a mount where `volume_census_at_mount` asks, into the mount's log line and `sys.volume_census` (`sys-views.md` §6.4a). No statement and no mount frees a page for being unmarked: the classes measured over one page per 1,000 operations are closed where they leak (`drop-table.md` DT1, `waystone-concpets.md` §4c), and no sweep is built (DV-Q7).
- A page the map calls allocated that the device holds as all zeros reads `NotFound`, not `Corruption` (§10).
- **The map has a latch of its own** (AM-S3), `map_latch_`, armed on the same word as the frame table's. It guards `map_regions_` and every region in it — the two bitmaps, the lazily installed headerless pointer (FM6), the two dirty flags (the pair's, and the headerless map's alone), and the headerless claims not yet marked. Three rules:
  - **Every public reader takes it** - `IsAllocated` (on the fault path, the writeback path and the WAL gate), `IsHeaderless`, `map_residency` - since an unlatched read races region creation's `insert`. Internal callers already holding it use the `...Locked` bodies.
  - **Device work never runs under it** (AM-S2). Region creation resolves the file grow and the device read *outside* the hold and publishes with `try_emplace` *under* it, so two cores creating one region both succeed and the loser returns the winner's bitmap rather than replacing a map the winner has already allocated out of. `FlushMaps` copies each dirty region's bytes under the hold, clears its flag there, and writes after — clearing at the copy rather than after the write is what makes a concurrent allocation re-dirty the region instead of losing its bit.
  - **The order is the frame table's latch and then this one, never the reverse.** Both halves are debug-asserted rather than stated: a public reader aborts if reached from inside the map hold, and the frame table's one structural mutation aborts if reached while holding the map.
- **Why a second latch and not the frame table's.** The two are *nested*: `FreePage`, the named-id claim and the free-list pop decide under the frame table and then the map, and the sweep asks the map under the frame table; one latch would be a second acquisition on one thread, which `base/latch.hpp` says is a hang. **An armed hit asks no bit** (DO's E4b): a resident frame is an allocated page, since `FreePage` erases the frame in the hold that clears its bit, and a debug build asserts it. Order: *structure → allocation, allocation the inner leaf* (AM-S2's ruling).
- **A claimed id is in use before its frame exists.** `CreateAt` sets the map bit under the hold and inserts the frame after releasing it, so between the two the page is allocated, not resident, and its device bytes are zeros - the signature the claim path reads as a *torn creation* and re-claims. The store therefore keeps a set of ids claimed and not yet resident (the fault path's in-flight shape), and the claim path refuses one in it, so a second caller is never handed the same page (AM-S3).
- **Who writes the map back when one store serves every core** is answered by the hold rather than by a rule: N checkpointers each call `FlushMaps`, the first to take it clears the dirty flags while it copies, and the rest find nothing and write nothing. **And a later caller waits for the first one's write** (BF-R5's map write barrier, `map_flush_latch_`, held from the copy to the last write): without it, a `Sync` that found every region clean returned before another core's copied state was on the device. A `PersistMaps` or `Sync` that returns now covers every region state copied before it began, which is what a reclaim orders its frees by.
- **The map write order: a headerless bit is durable before the free bit that makes its id exist is written.** The free map makes an id allocated and the headerless map says an allocated id is read without a checksum, and a device keeps any subset of the writes since its last sync, so issuing the headerless map first orders nothing: a power cut that kept the free map and lost the headerless map left a Waystone directory page allocated, read as headered, and refused `Corruption` for a checksum it never had, and the headerless-map page's own free bit allocated over bytes that never landed. A map flush therefore (1) copies every dirty region under the map latch and writes the headerless map of each region whose headerless map changed since its last copy (a per-region flag beside the dirty flag, set where the bitmap is installed and where a bit is set or cleared), (2) syncs the data file if it wrote one - once per flush, not per region, since regions are independent and one sync orders every pair - and (3) writes the free maps of that same copy, never a fresh one, so a directory page placed between the steps cannot put both its bits in one unsynced window. **A flush with no headerless map changed has no step 2** - every volume without a Waystone directory, and every flush after a directory's pages are placed - so the cost is one extra data-file sync per flush that carries a new directory page. The blocking callers (`Flush`, `Sync`, `PersistMaps`) wait on the sync inside `FlushMaps`; the checkpoint's run task may not (`wal.md` §11 step 3, BI), so it runs step 1 (`WriteHeaderlessMaps`, answering a data-sync ticket), parks on the ticket, and runs step 3 (`WriteFreeMaps`, which refuses `OutOfRange` while the ticket is pending). The copy waits between the two in a stage under the map write barrier, and a blocking flush that takes the barrier meanwhile adopts it - syncing first - so BF-R5's coverage holds across the park; a flush that fails gives the stage back to the regions, and the run's second half answers that failure rather than publishing over free maps nobody wrote. A blocking flush holds the barrier across its sync, so a run's half can wait for it on the reactor (`known-gaps.md`). Two states close the window around it. **A headerless create's claimed id is left out of every free-map image** - a flush's and a backup's (`MapImages`) - until its headerless bit is set: the claim sets the free bit and the mark the headerless bit in a later hold, after a device read and possibly a zero-write, and a copy on another core between them would otherwise put the free bit on the device alone. **A region whose free map never landed does not inherit its headerless map** (the audit's G18): a cut that loses the free-map write of a region's *first* flush leaves a durable headerless map beside a free-map page of zeroes, so the region is absent at the next mount and is created again - and its creation reads the headerless-map page, and over any non-zero image - valid or torn - puts an empty map, owed by the region's first flush, written and synced before any free bit of the region lands. Left there, the stale bits would be loaded beside the free bits the re-created region sets, and an id the cursor reissued as a headered page would read as headerless. The empty map stays, and with it the `IsHeaderless` lookup on that volume. **A volume a build before the fix already re-created such a region on is not repaired**: both maps then landed, the region loads, and nothing tells a stale bit from a live one without reading the page (`known-gaps.md`). **A headerless bit whose id the free map calls free is cleared when its region is loaded**, and the region re-written at the next flush: it is the state a cut between steps 2 and 3 leaves, `IsHeaderless` already reads the id as headered, and a kept bit would make the id's next, headered, owner unstamped on write, unverified on read and refused by `FreePage`. `tests/map_write_order_test.cpp` cuts the power at every page write of each form of the flush and keeps every subset a seed picks.

## 5a. The var-heap page class

`kHeapData` (`page_type = 15`, since superblock 39): a heap relation's data page (`docs/spec/heap-and-tuple.md` §3.1b) - the slotted heap body, logged, imaged and checksummed as a btree leaf is, its owner the relation's oid. It alone takes a slot release (`kSlotFlagFree`, SLOT_FREE) and a reuse; it only appends a slot, so no slot index - a rowid - shifts.

`kVarHeap` (`page_type = 10`, `include/kds/storage/varheap.hpp`): the out-of-line store for values too long for a tuple's fixed-width tagged cell (`docs/spec/heap-and-tuple.md` §3.4).

- **Headered, checksummed, logged** — an ordinary authoritative page class, with a `page_lsn` and a `VARHEAP_APPEND` record (`wal.md` §5.2). Waystone pages and the trail directory are *advisory*, and those rules must not be pattern-matched onto this one: losing a var-heap value loses a committed value, not a hint.
- **Layout:** the same slotted shape as a heap page — common header, an 8-byte page header (`flags`, `nr_slots`, `lower`, `upper`), a slot directory of `{offset u16, length u16}` growing down, values growing up from the tail `next_page_id` reservation. What it is *not* is a heap page: no MVCC tuple header, no delete-mark, no slot retirement, because a value has no lifetime of its own — it lives and dies with the version pointing at it.
- **Chain:** one per relation, rooted at `sys.tables.varheap_page_id` and allocated at `CREATE TABLE` for any schema that can spill, grown by tail append once no released slot of the value's length and no emptied page takes the value (`heap-and-tuple.md` §3.4b, §3.4c). The root never moves, which is what keeps it a cacheable fact (`catalog_cache.hpp`'s rule). No `min_key` and no ordering: values are reached only through the pointers in the tuples that own them, so a walk is never a search.
- **Relayout-exempt by construction.** Values are immutable per version, so nothing that moves tuples has a reason to touch a `kVarHeap` page, and none may.
- **Max slot = 8144 bytes**, one page's worth. A longer value, up to 1 MiB, is a chain of slots (`docs/rules/rule-fixed-length-tuple.md` §8b); the page knows nothing of it.
- **Release:** a rollback releases its own appends (`VARHEAP_RELEASE`, `heap-and-tuple.md` §3.4). A superseded value is released once no reader can reach it, and a deleted row's at its retire (§3.4a, §4.1e there); a released slot is filled again by a value of exactly its length, or its page set back once every slot is released (§3.4c, §3.4b there).

## 6. The Buffer Pool

- **One `DevicePageStore` for the instance**: a peer borrows core 0's store rather than opening its own (`include/kds/server/core_runtime.hpp`), so one frame table caches every core's pages and a page faulted on one core is served from the frame another loaded.
- **Unconditional.** The sharing rests on the volume having one WAL stream, because the writeback gate is a property of the log; a volume with more than one is refused at mount (`wal.md` §3, the superblock's `log_topology`), so every mountable volume has one pool.
- **What synchronizes it**: the frame table carries a **structure latch** (`frames_latch_`, `base/latch.hpp`), armed only at `cores > 1`, held across every structural mutation and every read of a `Frame`'s metadata — the insert, all three erasers, and the pin accounting. **The latch is 16 stripes by page id** (`FrameTableLatch`, `base/latch.hpp`'s `StripedLatch`): a structural change, a sweep, a writeback's claim and clean and a dirty-table chunk take every stripe, in index order, and are exclusive as one latch is; five acts on one resident page - the hit's lookup and pin, the unpin, an exclusive grant's dirty mark, the stamp and `MarkFrameDirty` - take that page's stripe alone, read the table and write only their own frame and atomics, and so run beside the same acts on pages of other stripes; a no-refuse window's promise, where the pool has the room, takes any one stripe and raises an atomic, and its end lowers it under no hold. A stripe holder takes no other stripe and never the whole latch. Fetch-and-pin is one operation under one hold (`FetchPinned`), and a miss publishes the page id to an in-flight set and drops the latch across the device read rather than holding one across I/O. Frame *bytes* need none of this: a page's bytes sit in a **slot** of a chunked array that never moves while the store lives (BE-R1), and a `PageRef` holds a raw pointer into the slot, so a pinned page's bytes survive any growth of the array or the table; the `Frame` itself is the page table's node, whose references outlive rehashing.
- **The page latch** (`include/kds/storage/page_latch.hpp`; `rules.md` §3's row): every resident frame carries one 32-bit word — an exclusive bit, the owning core, a count — operated on by CAS through `std::atomic_ref`, and **armed only at `cores > 1`** from the superblock's core count; an unarmed store never touches it. Taken with the pin and released with it: `Get` and the `Create*` accessors hold a frame exclusive, `GetForRead` shared. **Writeback takes it too since AT-S8 step 1b**: each page is copied under its latch, shared - waiting out another core's exclusive holder on a flush, trying once and leaving the frame dirty in the background drain - one page at a time and released before the WAL gate; and a frame is cleaned after its write only if its dirty generation, bumped at every dirty mark, has not moved since the copy - otherwise a writeback could persist half of another core's write with a valid checksum and drop the mark of a write that had not gone out. **And a writeback claims each frame from its copy to its clean since AT-S10e** (§8), so two writebacks of one page land in copy order; the claim is taken before the page latch, and its waiter holds no claim and - by the premise `HeldFrames::kWait` states and nothing enforces, that no flush caller holds a page latch across the flush - no page latch. Re-entrant for the owning **core** — a task may hold one page twice, and shared under its own exclusive — where "the owning core is the running task" is a discipline, not a gate: no task parks holding a pin, the suspend audit *records* a violation in debug builds only (`sched/coro.hpp`'s `NoteSuspension`, not fatal), and a park under a latch would be a silent second exclusive grant to the next task on that core; a per-task owner is AM-S2's escalation if the audit ever records one. **Never upgraded**: a shared holder asking for exclusive is a self-deadlock, aborted in debug and an unbounded spin on the reactor thread in release. The debug check is a thread-local multiset of the pages this thread holds shared now, exact on the same premise `CurrentCore()` rests on: one reactor per thread, no handle crossing threads. Acquisition order: **outer** to the WAL stream latch — a task appends while holding its page latches, and no WAL path asks for a page latch while holding the stream latch (recovery's redo is the one place `wal/` touches a frame at all, and it runs on the mount thread holding no stream latch) — **outer to the visibility window latch**, which is a leaf - it is taken by a visibility read, by undo growth's reclaim under whatever page the write holds, and by the delete-mark purge under a catalog page, and nothing holding it asks for a page latch (BB-S1's census) - never held across a park; and held across a writeback's durability wait by one path only since DX-S1 - a fault's sweep only queues a dirty frame (BB-S1's census), but a drain-mode reservation drains holding the caller's pins, as a rollback's row locator does with its leaf (`eviction.md` §3.3). It is sound because that drain runs in `kSkipPinned` and claims no pinned frame: a shared try re-enters this core's own exclusive hold (`page_latch.hpp`'s `Next`), so a writeback that claimed one could copy a page mid-write, and the writer thread takes no page latch, so the wait closes no cycle. Page against page is **unordered, and nothing makes that safe**: two page latches are held on every split and chain growth (a descent holds one at a time), and one pool serves every core, so two holders can wait on each other. The pairs held at once are listed in `device_page_store.hpp`'s "The page latch" section — the split's old leaf and new sibling, a catalog chain growth's old tail and new page, and since AM-R8 a scan ring's shared hold on a heap leaf across its consumer's var-heap fetches — and **stating the order is still owed**. **One pair is stated since BB-S1, and this is its home** (`instructions/v3.0.0/workorder-bb-issue-under-the-leaf.md` BB-R4): a **user relation page** — the btree leaf a row lands on, then any parents its split secured — is **outer to a `sys.tables` chain page** (catalog page 7 and the pages its chain grows onto). Today the pair is taken by a `DELETE`'s reverse foreign-key check, whose catalog-cache miss reads page 7 shared under the parent leaf's exclusive hold (`InitTableAccess`); an insert fixes its id before its descent, holding no user page (BD-R6). It is stated beside the two cross-relation pairs declared where they are taken: a relation page before a Bound Cabin page (`assertion.md` §6.1), and page 9 before page 7 (`rules.md` §3's catalog row). **BB-R4's order** has four levels: (1) a user relation page, (2) a `sys.tables` chain page, (3) the lock table's partition latch, (4) the WAL stream latch. Nothing holds a level 2-4 latch and then asks for a user relation page, directly or through a third latch: BB-S1's census, in the work order's §6, is the proof and the list a new path is checked against, and a path that would is a defect. A page created under a hold is not a pair - no other core can reach it until it is linked. Two more items are owed with it. A re-validation after a write descent's gaps in `btree.cpp` and `index_tree.cpp` - the parent released before the leaf is fetched, and at a root leaf the shared read dropped before the exclusive re-fetch (below a level-1 node the leaf is fetched exclusive at once, DK's D1): each acts on a page whose range another core can change in between. **The clustered tree's is closed since AT-S5c** (`LeafStillCoversKey`, and a stale descent restarts), **and the secondary index's since AT-S15** (the same check, its bound the right sibling's first entry, which holds only while no index entry is removed - `index.md` IX14); and a split's walk back up is checked in both trees since AT-S16: every parent it writes is found, asked whether it still routes the key to the node below, and held exclusive before the first write - bottom-up, a level at a time, the one multi-page hold a tree takes besides a leaf's rightward read - and a root a level grows over is marked so no core naming it grows a second one (`heap-and-tuple.md` §5, `index.md`). And starvation — waits spin, then yield, with no queue and no writer preference, so steady shared holders of a hot page can starve an exclusive request; that one is not made worse by sharing, only reachable by more threads. **The latch is live in production at `cores > 1`** and inert at one core (AM-S1; `device_page_store.hpp`'s header).
- **Cross-core page access is what the pool is**, for writes as well as reads: **every core writes every page, the superblock and the catalog pages included**, under the page latch on the core its statement runs on; the free map, which lives in the store's regions rather than in frames, is written by every core under its own map latch (§5; `crosscore.md` CC11 names each).
- **No core owns a page.** `sys.tables.owner_core` is retired, and no field of the row names a core (`docs/spec/crosscore.md` CC7). `PAGE_HANDOFF` is a retired record kind: nothing writes it, and analysis refuses a log carrying one `Corruption` (`wal.md` §3).
- **The device under them is shared, and that is declared** (`rules.md` §3): one `PageDevice` serves every core's store, and **any core grows it** (the operator's decision of 2026-09-08). What synchronises that: `page_capacity_` is a `std::atomic<uint32_t>` — a reader loads a bound that only rises, so a stale value under-reads and faults nothing it should not, and the class would not survive a shrink — and the grow is serialised inside the device (`FilePageDevice::grow_mu_` around the `posix_fallocate`, the new bound published after the file has the blocks; `MemoryPageDevice`'s one latch), so two cores running off the end at once produce one grow. The growth lock is a leaf — nothing is taken under it — and is never held across a park. **A page latch is outer to it**: what reaches the grow is a split or a chain growth, which holds its page exclusive across `CreateNew()`. Neither of this store's own latches is held there: the structure latch drops across the device read (the "what synchronizes it" bullet above) and §5's "device work never runs under it" is the map latch's rule. The order is the page latch, then this, and nothing under it.

## 7. Eviction

`docs/spec/eviction.md` owns replacement. What runs:

- **CLOCK** (second-chance) over unpinned frames, with a per-frame usage counter capped at `kClockUsageCap` = 5; the sweep decrements and reclaims at zero.
- The sweep runs **at a fill's reservation** - a miss or a creation reaching the `buffer_pool_frames` capacity - in bounded batches, before the fill's slot exists, and **on core 0's 50 ms writeback tick**, which keeps a free reserve between capacity / 16 and capacity / 8 and writes the dirty queue clean (`eviction.md` §3.2, §4). The capacity is required and a ceiling (BE-R3).
- **Clean-preferred:** a dirty frame at usage zero is queued for writeback, never reclaimed before it is written clean under §8. **The one exception is a freed page** (§5, BF-R5): its frame is discarded dirty or not, because no replay names it any more and its bytes are dead.
- **Resident classes** are pinned by class, never candidates: the fixed system pages below the resident limit, the catalog's fixed roots among them, and Bound Cabin pages (`eviction.md` EV3). A page a catalog chain grows onto is not resident by class: it is above the limit and evictable (`crosscore.md` CC12 CR3). A pinned frame is never reclaimed at any budget.
- A `SELECT`'s outermost walk faults its pages in cold (BE-R5), and the background group's bulk scans run through a small dedicated ring of frames that does not bump usage counters (`eviction.md` EV6).
- Exhaustion — every frame pinned or un-flushable — is a bounded re-walk then `ResourceExhausted`, admitted only outside a mutation's no-refuse window; the fault path writes back and waits only in drain mode - recovery, rollback, the assertion loops (`eviction.md` §3.3).

## 8. Dirty Tracking, Flush & Checkpoint Integration

The pool enforces the WAL contract in code, not by caller discipline:

- Each frame tracks `dirty`, `recLSN` (the lowest LSN redo must replay into it), and a `page_lsn` mirror. A mutation path appends its record, then `StampPageLsn()` with the record's LSN, which records the `page_lsn` the gate reads and lowers the frame's `recLSN` to it where it is unset or higher; the stamp of a record that carries the page whole (`StampWholePage`: a `PAGE_INIT`, a page image, a page-list record's pages) never lowers `page_lsn` and clears the frame's creation mark (`Frame::never_landed`, `wal.md` §11 item 3), so a created page carries its creation's LSN, comes under the write-ahead gate, and agrees with what redo leaves after the same record. **The minimum, not the first stamp**: a record logged after its page is released can be stamped after a higher one. A clean resets it; a clean the dirty generation skips moves it up to the lowest LSN stamped since the copy, where one was, and otherwise keeps it (`Frame::stamped_since_copy`, wal.md §11-2).
- `SetWalGate()` installs the default `WalDurability`, and `SetCoreWalGate()` gives one core a gate of its own (BA-S1). Every write path (`Flush`, `Sync`, `FlushPages`) asks the gate of the core it runs as (`CurrentCore()`), or the default where that core has none, and asks that same gate for the whole writeback. It first calls `EnsureDurable()` on the highest `page_lsn` among the pages it is about to write — wal.md §8-1 is unbypassable. One call per flush batch, not per page.
  - Each peer registers its attached manager in `CoreRuntime::Open`, before its first writeback, and takes it back in `~CoreRuntime`, before the manager is destroyed. Core 0 keeps the default, its owning manager. The reason is wal.md §8-1's: a manager's sync writes its own core's state, so a peer must never ask core 0's.
  - A core with neither a gate of its own nor a default writes ungated, which is sound only for a caller that logs nothing (the WAL-free unit tests; the simulator installs a default).
- **One writeback path.** `WriteBack()` — durable → checksum → write → clean — serves `Flush()`, the checkpointer's `FlushPages()` and the dirty-eviction-queue drain; the checkpointer is a consumer of the writeback machinery, not a parallel implementation. Ascending contiguous runs are coalesced into one `WritePageRun` of at most `kWritebackRunPages` = 8 (64 KiB), best-effort, never a correctness property.
- **A writeback holds each frame from its copy to its clean** (AT-S10e, `Frame::writing` in `device_page_store.hpp`, under the structure latch, in the frame's padding). The claim is set when a run is found, and released at the clean — cleaned or not — under the same hold, and on every early exit (the drain's truncated run, a WAL gate refusal, a failed device write). A writeback that meets a claimed dirty frame either waits for the claim and looks again (`HeldFrames::kWait` — `Flush`, `Sync`, `FlushPages`, so every checkpoint: still dirty means a write the other did not carry, and this one writes it) or leaves the frame to its writer (`kSkip`, the dirty-eviction-queue drain); a run stops at a claimed neighbour. The wait (`AwaitWritebackClaim`: brief yields, then 50 µs sleeps, because a claim spans a device write and possibly a WAL sync) holds no claim of its own — a run is claimed, written and released before the next is looked at — so two writebacks cannot wait on each other. Before AT-S10e the dirty generation made the clean honest but left the order of two writebacks' device writes to chance: the one that copied the older image could land after the newer one had written and cleaned the frame, leaving the disk one write behind a clean frame — a committed update lost with no crash.
- Checksum is computed inside writeback immediately before write-out (§10); `MarkClean` exists only as the completion step of the flush path.
- The dirty table `{page_id → recLSN}` is exported for `CHECKPOINT_BEGIN` (wal.md §11). **Above one core it is a fuzzy table** (DO's E2, on the operator's mark): `DirtyPagesWithRecLsn` - and the publish's `DirtyPageIds`, and `Flush`, which collects through it - walk the slot array 1,024 slots a hold of the structure latch, releasing it between chunks and handing it to one waiting fetch before taking it again, so each frame is read as of its chunk's hold; a page met twice (moved from a walked slot to one not yet walked) is merged to its lowest non-zero recLSN. That is a correct input to `RedoStartFrom` on two premises, which the DO order's §5a proves it rests on: no core yields between an append and its stamp - **checked since DZ-S1**: the suspend audit records a suspension between a record's append and its page's stamp in debug builds (`wal/stamp_audit.hpp`; every kind, `PAGE_INIT` included since WAL-AF-002-S2) - and the walk has no suspension point. **A cadence checkpoint's two walks are the second premise's exception since DZ-S1** (`storage/dirty_table_collector.hpp`): its run task collects them in slices - 16 chunks a walk slice, then a two-pass radix sort by page id and the merge, 64 Ki entries a slice - with a yield between, and DZ-S0 re-read §5a for that: every window a yield opens is a page dirtied after its slot's visit, which the same run's publish writes before its anchor (a record below the begin record leaves its page a recLSN below it, and a page created and not yet stamped by a whole-page record or landed formatted reads no recLSN in the publish's table: `wal.md` §11 item 3), and the one thing a yield breaks, the begin record's active-transaction table, is taken after the walk with no suspension before the append (`workorder-dz-checkpoint-reactor-residue.md` DZ-R1). A record stamped on a page after its chunk was walked and appended before `CHECKPOINT_BEGIN` is the window a one-hold table already had, covered as before - by the publish, which writes every such page - one whose recLSN is below the begin record or absent, `wal.md` §8 item 3 - before the anchor's page, and by each core's fold. At one core a synchronous walk is one pass; a cadence run's is sliced at every core count, the store armed or not (`DevicePageStore::WalkDirtySlice`). The vector is sized before the walk from the configured capacity and sorted after it (DO's E1). No hold exceeds about 0.3 ms at 1 Mi dirty frames on DO's host; a synchronous walk stalls its caller for the whole walk, about 50 ms there under load (`bench/v3.5.0/results-do-s3-e2-v3.5.0-62-g1cfe6c0f.md`), and a cadence run's sliced walk its reactor for a slice, the longest 3.2-3.5 ms a cell at 1 Mi dirty frames at DZ's close (`bench/v3.5.0/results-dz-close-v3.4.17-209-g27e85e848.md`). `sys.meta`'s `contention_frame_table_walk*` fields time every such hold (`client-manual.md`). The frame table is reserved to the configured capacity at open (DO's E3), so no insert rehashes it under the latch.

## 9. Frame Memory

Frames are slots in chunks of 1,024, each chunk's page bytes one allocation that never moves, grown a chunk at a time up to the capacity and never returned (BE-R1); a slot's bytes cost the process nothing until a page is read or built into it. There is no O_DIRECT. A coalesced write-out run (§8) is still a bounded copy into scratch: consecutive page ids sit in unrelated slots, and the copy is what freezes a page's bytes with its page_lsn.

## 10. Checksums

- CRC32C (hardware-accelerated where available — SSE4.2 `crc32` on x86-64; the software fallback is a correctness twin used by the deterministic sim, `include/kds/storage/crc32c.hpp`); field per §2; scope: all headered pages; computed at flush (§8) into the writeback's copy of the page, never into the frame (DX-S2: the frame is held shared during the copy, so a stamp there raced every other share's read), so a resident frame's field holds whatever its last load or format left and is read by nothing; verified on every load from disk — never on buffer hits.
- Verification failure ⇒ `Status::Corruption`; during recovery, a checksum-failed page with an available image (`FULL_PAGE_IMAGE` or `PACKED_PAGE_IMAGE`, `wal.md` §10) or `PAGE_INIT` in the replay range is restored from it (wal.md §10) — checksum *detects*, the image *heals*. **Every logged-class page has one in range since DB**: the frame owes an image from its fault-in and each writeback copy, and its first write fetch after either logs it (`DevicePageStore::FetchPinned`, `Frame::owes_image`); a page created and never copied heals from its `PAGE_INIT`. Page 0, the free-map and headerless regions, and the unlogged classes are not imaged and a tear of one is still refused (`docs/inflight/known-gaps.md`).
- **A never-written page is not a checksum failure.** A page the free map calls allocated that the device cannot address or holds as all zeros reads `NotFound` ("allocated but was never written"), not `Corruption` — the same reading `DevicePageStore::Open` gives an all-zero free map. **A start asks which of the two an unwritten page 1 is before it writes anything** (`RefuseLostFreeMap`, `src/server/expeditor.cpp`; a file that ends before page 1 is asked the same): a first start that was cut short is bootstrapped again, and a file whose page 0 carries a published anchor, or any page of which carries a `page_lsn` (the bootstrap logs nothing), is a database that lost its free map and is refused `Corruption` naming page 1. A later region's map reading as zeros is not asked. An allocated page that was never written is ordinary because a page's bit is set when it is claimed and its bytes reach the device only at a write-back, so a crash between the two leaves it, and the distinction is what recovery needs: redo *creates* a page from `NotFound` under a `PAGE_INIT`, where a `Corruption` it could only poison and wait for an FPI. `CreateAt` accepts such an id after proving the device holds nothing. A torn page with a zero header and a nonzero body is not all zero and still fails verification. **A freed page keeps its dead image on the device** (§5), so a reused id is never the all-zero signature: every logged creation's first record is a `PAGE_INIT`, a whole-page image or a `BTREE_SPLIT` image, which redo applies over whatever is there, and the one unlogged headerless class never takes a freed id without zeroing it first (BF-S1's Census A). One case is refused rather than healed: a page that was flushed and later zeroed whole by device damage, whose first in-range record is ordinary and whose `FULL_PAGE_IMAGE` follows, is refused at redo — reachable only by damage between a checkpoint and a crash.
- Headerless pages are exempt by class (§1).

## 11. Configuration & Observability

- Config: `buffer_pool_frames` - **required**, the pool's maximum for the instance, refused at boot when absent, `0`, or below the volume's floor (`eviction.md` §6) - and checkpoint cadence (owned by wal.md). The extent size (`kDefaultExtentPages`, §5) and the resident-class list are build-time, not keys.
- Counters per store: live pins (`live_pins()`, summed over the frames when asked) and, in a debug build, the pin high-water (`pin_high_water()`, 0 in a release build), resident pages, and the pool's (`pool_counters()`, printed by `SHOW META` as `pool_*`: capacity, resident, slots, hits, misses (pages read from the device into a frame, so neither a creation nor a refused fetch is one), inline and background reclaims and batches, partial batches, steps, queued and drained dirty pages, refusals, and `pool_would_wait`, the fetches refused because their read would have had to be waited for, §12). A failed checksum verify is logged at Error and names corruption; allocation and write-back are logged at Trace, batch write-back and sync at Debug, every device-level failure at Error.

## 12. Read Path

- **Hit path:** a probe of the frame table (`std::unordered_map<PageId, Frame>`), a pin increment and a usage-counter bump — no syscalls. **Not lock-free**: the probe and the pin are one hold of the page's stripe of the structure latch (§6), and the page latch word is taken after it. Both are armed only at `cores > 1`, so a single-core instance pays no locks and no atomics. **Armed, a read hit is two holds of its page's stripe and a write hit three, with a fourth at its stamp** (DO-S2; one stripe of 16 since goal run G1796882317000, where each was the instance's one latch): the fetch's - one hash lookup, no free-map bit asked, since a resident frame is an allocated page (E4b, E4c) - the exclusive grant's dirty mark, which also takes the frame's image debt (E4a), and the release's one (E4d).
- **Miss path:** a slot reserved, then a read through the `PageDevice` seam (`FilePageDevice`; `MemoryPageDevice` under the simulator, with fault injection), then checksum verification (§10) — the hit path never touches it. **The read is a synchronous `pread` on the reactor's thread for every caller but six** (`storage/miss_refusal.hpp`, DE; the third FA-S2's, the fourth PLAN-AE-002-S1's, the fifth PLAN-AF-001-S4's, the sixth IO-AE-001-S3's):
  - **a statement that is itself a plain `SELECT`, whose head is a descent run inline** (a tuple key lookup, a key set, a probe), runs its body with the thread's refusal armed;
  - **a `SELECT`'s outermost walk awaited on a reactor** fetches each leaf with `PageAccess::kScanNoWait`;
  - **its outermost reverse walk** makes each step's descent with the thread's refusal armed for that call alone (below);
  - **a step of a column gather**, which is no statement, runs with the refusal armed (`storage::MissRefusalScope`, which drops the arm and the note on every way out) and is taken again once the page was read (`plan-stats.md` PS29);
  - **a search by distance's read of a surviving row's vector** runs with the refusal armed for that decode alone, and the row is set aside (§12.2);
  - **a `WARM`'s task** makes each descent with the refusal armed, and is the one of the six that never reads where it stands (§12.3).

  For those six the store first asks the device for the page **without waiting** (`PageDevice::ReadPageNoWait`; the file device's is `preadv2` with `RWF_NOWAIT`). A page the operating system's cache holds is copied into the reserved slot where the statement stands, as any miss is. **Only a read that would wait is refused**: the slot goes back and the fetch answers `StatusCode::kNotResident`, a code no client is sent. The refused page is handed to the **disk queue** (`sched/disk_queue.hpp`, IO-AA-001-S2), whose server backend is B-thread (`storage/thread_disk_queue.hpp`, the page reader of DE) or, under `disk_queue = ring`, B-ring (`storage/ring_disk_queue.hpp`, one kernel completion queue a core, IO-AA-001-S3): a thread - or the kernel, for the asking core - reads it into a buffer the backend owns and drops it — what the read leaves is the page in the operating system's cache, never a second image of a page beside the pool's — and the asker's core finds it done (B-thread wakes it; B-ring's completion is in its readiness set). **The backend is chosen once, at start, by the boot key `disk_queue`** (`thread`, the default; `ring` where the kernel admits the queue, else B-thread, said at `info`), and `SHOW META`'s `disk_queue` block names it. What each backend costs is measured, not stated here (`known-gaps.md`, the page reader's entries). The statement meanwhile is parked under `io.page_read` (a search's rows set aside under `io.var_heap_read`, §12.2), holding no page, and every other session of its core runs. Then the descent's statement is **discarded and run again from its head** (`sched.md` §3), and the walk **fetches the same leaf again**, synchronously. A device whose no-wait read never answers "would wait" — `PageDevice`'s default, and `MemoryPageDevice` outside the simulator's `SetNoWait` modes — is read as before, and so is a file system that refuses the flag (the file device then reads every later page synchronously).
- **Every other reader blocks its core for the device's time**, as before: a write and its read phase, a locking read, a `SELECT` run inside another statement, a traced or `ANALYZE` `SELECT`, a walk the query layer drives to its end, a forward walk's own descent to its first leaf, an index walk's and a join's inner fetches under a walk's leaf, an undo chain and a spilled value read under one but for a search's vectors (§12.2), a build's walk, recovery and every background task (`known-gaps.md`, "Statement scheduling").
- The path rests on the operating system's cache: the data file is opened without `O_DIRECT` (§9), and with it a read off the reactor would leave nothing behind for the fetch that follows.
- No read is coalesced. **Pages are read ahead at three places**: the rows a statement has already named (§12.1), 16 pages ahead by default; the vectors of the rows a search set aside (§12.2), as many at a time; and the keys a client asked for by `WARM` (§12.3), off by default. The one read that leaves a reactor to be waited for is the one above.

**The outermost reverse walk parks too** (FA-S2, `RunReverseWalkStep`). A
step left is a descent (`BtreeFetchLeafAtOrBelow`), so the page it would
wait for is not known before the fetch and may be an inner page: the descent
is made under the thread's miss-refusal arm, set for that call alone and
dropped before anything suspends. A descent whose note is set is discarded
whatever it returned - the note is obeyed, never the outcome - the page
handed to the page reader, the walk parked under `io.page_read`, and the
same descent made again - **reading where it stands**, as the forward
walk's second fetch does: what ends a park without its read is followed by a
synchronous one, and a step hands the reader one page.

### 12.1 Pages a step already names (IO-AF-001)

An index step collects its rows' tuple keys before it reads the first row; a key set
(`id IN (...)`) and a write's key loop hold theirs too. Under
**`read_ahead_pages`** = W (0 to 32, 16 by default; 0 is off) each starts the reads of the
rows' pages that follow, W at most asked for and not reached, and then reads each row
exactly as without it. One window serves them all (`exec/read_ahead.hpp`).

- **What is asked.** `PageStore::AskAhead` calls `PageDevice::StartRead`: the file
  device's is `posix_fadvise(WILLNEED)`, one call a page, after which the kernel reads into its
  own cache. It takes no frame, is told to nobody and is not waited for.
- **No answer depends on it** `[quiet-wrong]`. No fetch is skipped, shortened or
  re-ordered, no byte comes back through it, and a page id named for it is used for nothing
  else: one that a split or a free has made stale starts a read nobody needs, one past the
  file nothing. The step's own fetch is the authority. **It converts no blocking reader**: a
  page not there in time is waited for on the core, as before.
- **The width is the instance's**: no statement, plan or session names its own. One served each of the nine shapes
  IO-AF-001-S4 read, on one device at one core.
- **When.** The window opens at a row whose own read waited for the device, and moves on as the
  rows it asked for are reached. A step whose pages are in the pool or in the operating
  system's cache names nothing. **At a window's first asks the outermost index step gives its
  core back once**, holding nothing, as at a slice boundary (`sched.md` §3); a stream's
  window is a pass's, and a statement that does not yield (a traced one) does not here. To
  tell a read that waited, the misses of a row with others behind it are first asked without
  waiting (`ReadPageNoWait` inside `storage::ReadWatch`); every other blocking miss is read as
  without a window, and where the file system refuses the flag no window opens.
- **Naming.** A heap's page is in the entry's rowid. A btree's is found by
  `btree::BtreeNameColdPage`: the descent over the pages the pool holds, ended at the first one it
  does not - an inner page, or the leaf one level above itself. **An inner page not held is
  asked for and the window waits at it**: what the rows under it are on is named once the step
  has read it, so at each such page the window empties and refills, with no second yield. The descent reads no page,
  fetches no leaf and leaves no note. `GetIfResident`, a hit like any other, and `IsResident`,
  which counts and bumps nothing, are its two questions, under the page's stripe alone (§6).
- **Which steps.** The index step, the union (`index.md` §8b), the stream (IX8d) and a key set, at any
  depth of a chain; and the key loops of an `UPDATE`, a `DELETE` and a `SELECT ... FOR UPDATE`
  (`index.md` §9a): a list on the tuple key, a unique key, an index, an `OR`'s branches. Not an
  ordered index run, a join's probe by key, a Cabin's set, or the first rows a locking read takes.
- **A key set and a write name a btree's rows alone.** A heap's row is found through its Keystone index,
  whose leaf has to be read before the row's page is known, and neither keeps the rowids an
  index step does.
- **A key set never yields** (CU-Q8). As a top-level head it is refused at a page that would wait: it
  asks for the values that follow before the refusal leaves, and the run made after the park goes on
  asking from the leaf it was refused at. Refused at an inner page, it asks for what it can name, which
  is that page where the next value lies under it too, and the window opens at the next wait. Each run asks its window again, so a page still on its
  way is asked for a second time. Past the eight runs again it reads where it stands, behind the window.
- **A write asks between two of its rows, where its loop holds no page**, and never inside one. A read
  that waited anywhere in a row's write opens the window, an index's or an undo page's included. The
  loop gives its core back at its slices as without a window (`sched.md` §3), not at the first asks;
  the resume goes on ahead of where it stopped, and as a key set's run does it may ask for a page a
  second time.
- **What it did**: `ahead_asked` and `ahead_resident` in `ANALYZE`'s step line and in its `write` line, and
  `read_ahead_asked` in `sys.meta` (`sys-views.md`). Nothing is counted while it is off.

### 12.2 A search's vectors, read while its core runs others (PLAN-AF-001-S4)

A `SELECT` ordered by a distance to a constant computes it for every row its `WHERE` keeps, and a vector out of its
row is a page of its own or nearly. **A row whose vector's page would have to be waited for is set aside**: its visible
version's bytes and the page's id are kept, and the step goes on; a walk lets its leaf go at the leaf's end as ever, and no page is held at the park. Once the rows set aside wait on
**`read_ahead_pages`** = W pages (§12.1's setting, and no second name for it; 0 reads each vector where the step stands) the
step's next slice boundary reads them (`ChainRunner::ReadSetAside`, `exec/step_vm.cpp`), and its end reads what is left:

- **A round** takes the rows of at most W pages, in page order. Each page but the last is asked of the kernel (`AskAhead`),
  the last is handed to the disk queue, and **the statement parks once, for that one**, under `io.var_heap_read`, holding no
  page. Then each row is answered: its columns decoded from the bytes kept, its distance, the heap, the sink. The slice's
  count and its 2 ms hold inside a round too.
- **That the last page came says nothing of the others** `[quiet-wrong]`: a row whose page would still be waited for is
  set aside again, and after four parks it is read where the statement stands, so a device that never answers ends a
  search slowly and never holds it.
- **The order the rows come back in reaches no answer** `[quiet-wrong]`: a sort whose keys hold a distance ends in the
  tuple key (`types.md` §2g), so it is total. No other statement sets a row aside. What may differ is which of two
  refusals a statement that has two reports.
- **The bytes kept name values that stay** `[quiet-wrong]`: a value is released once no reader can reach its version
  (`heap-and-tuple.md` §3.4a), and the statement's view is registered until it ends, its parks included.
- **Where.** A chain of one step whose run is awaited on a reactor, whatever the step but a tuple key, a key set or a probe by it (those run inline, as
  above) and an ordered index run. Not: a distance the `WHERE` compares, which the filter reads first; a join; a distance in
  the list with none in the `ORDER BY`; a statement whose subquery is asked of each row (one run once, ahead of the chain, bars nothing); a traced one; `ANALYZE`, the query layer and a write.
  A Cabin's set is gathered with no boundary: past 1,024 rows set aside the rest are read where they stand.

### 12.3 A key warmed ahead: `WARM` (IO-AE-001)

`WARM <relation> WHERE <keys>` asks for the pages a descent to each key's leaf
meets to be **resident in the pool, on a best effort**, and is answered `WARM`
before any is asked for. It says nothing of how many keys exist or how many
pages were resident, and no later statement can read its outcome but in
`sys.meta`.

**It is an option, off by default.** `warm_keys_per_second`, 0 to 1,000, is how
many keys the instance's `WARM`s together may ask for in a second, and 0 is off: a `WARM` is
then parsed, bound, answered `WARM` and let go whole, counted `warm_dropped_off`.
It is not refused, since a refusal would fail the transaction of a client that
sends one wherever an operator had switched it off. Nothing of it runs in an
instance no client sends one to: what such an instance pays is one byte of the
frame tested at a pool hit.

**What it takes.** `<keys>` is the tuple key with `=`, a value list on it, or
every column of an embedded primary key with `=`, and nothing beside it: a warm
tests no row, so any other conjunct is refused `NotImplemented` at its byte, a
subquery, a view and a heap relation too. A relation or a column that does not
exist is refused as any statement's is. A key no row can have is let go
silently. `WARM` is a dispatcher verb: it reserves no word. Any rank that may
`SELECT` sends it; it is admitted in a transaction, a `READ ONLY` one included,
takes nothing of that transaction's and is not undone with it, and is refused
in a failed one. Its names resolve as any statement's do, so while a DDL is open
it is handed a `REPEATABLE READ` transaction's view, and a `LOCK ADVISORY` after
it that adds a hold is refused (`txn.md` §5a).

**What it may not do `[quiet-wrong]`.** No statement's answer depends on a warm.
It takes no view and no row lock, reads no slot of a leaf, and writes no page,
no log record and no statistic a plan reads; a spilled value's page and the
undo chain are therefore not warmed. A page it brings in is published by the
store's own fetch. The notes its refused fetches leave on the thread (miss,
structural, pool) are cleared before its step ends, or the reactor's next
statement would obey them.

**How it runs.** A task in the `maintenance` group. In passes:

1. every key not yet done is descended with the thread's miss refusal armed, in
   steps of at most 64 keys and 2 ms. A step takes the relation `IS` without
   waiting and gives everything back before it ends. A key whose leaf is reached
   is done;
2. each page a descent was refused is submitted to the disk queue as a **hint**
   (`DiskQueue::TrySubmitHint`), every one before the task waits for any;
3. the task parks under `io.page_read` until all are read, holding no page and
   no lock, and passes again. Where the queue took none it waits 200 us or more: an
   idle core turns when its next timer is due.

**It never reads on the reactor.** A hint is refused, not read in place, where
no thread runs, the ring is full, or the kernel refuses the submission; and a
warm whose device cannot answer "would wait" is dropped whole. A file system is
known to refuse the flag only once it has: the one descent that meets that first
refusal reads its pages in place, and no key after it is asked. Resolving the
relation at acceptance reads the catalog as any statement's does.

**It is bounded, by its rate first.** What a warm costs the sessions beside it is a
descent, a page copied in and a page gone from the pool for each key, so the
instance's keys a second are what bounds it: keys past `warm_keys_per_second` are
let go at acceptance, counted `warm_dropped_rate`, one rate for every core and
session. 128 keys may be taken at once after an idle time, and no more however long it was.
A bound on reads in flight is not one on the rate: a refused
read that does not wait starts the device's own. Beside the rate: at most 128 keys a
statement, 8 passes and 1 s; at most 32 warms live on a core, one past them
dropped at acceptance; and at most 64 hints in flight for the instance, over every
core and warm. Those are constants, and every figure here is `[provisional]`. A key refused for want of
room is asked again at the next pass. **A live warm is a unit**
(`sched/unit_stamps.hpp`): until it ends, a second or little more, no leaf unlinked and no
superseded value noted since it began is given back.

**What it is worth is the client's to judge.** It gives the statement that uses
the key a lower p50 where the page is on the device and the ask is sent ahead of
it by more than a read's time; no throughput gain was shown, a `SELECT` of the
same keys sent far enough ahead does as much, and asks sent back to back raised
the p50 of other sessions' point reads (`manual/sql/sql.md`, `WARM`, has the
figures).

**A foreground read is not queued behind a hint.** B-thread takes a hint only
when no statement's read waits, and keeps one thread out of them, so with one
thread it takes none. B-ring keeps a quarter of the ring's entries, at least
one, out of them. The device itself orders what it was given: a hint already
submitted shares the drive with a statement's read.

**Heat.** A page a warm faults in enters as an ordinary miss does, at usage 1; a
page it finds resident keeps the usage it had, so repeating a `WARM` holds no
page (`eviction.md` EV3, EV7).

**Counters**, in `sys.meta`'s `warm` section:

| field | counts |
|---|---|
| `warm_keys_per_second` | the rate in force; 0 is off |
| `warm_statements`, `warm_keys` | warms accepted, and the keys they named |
| `warm_keys_no_read`, `warm_keys_read` | keys whose leaf was reached with nothing asked of the disk queue, and through it. The first is not "resident": a page the operating system's cache held was copied in |
| `warm_parks` | parks, each one `io.page_read` event: to be taken out of that event's count to read the statements' own |
| `warm_pages_read`, `warm_pages_used`, `warm_pages_untouched` | pages a warm faulted in; those a foreground fetch then hit; those that left the pool unhit |
| `warm_reads_asked`, `warm_reads_refused` | hints the disk queue took and refused |
| `warm_dropped_<cause>` | keys let go: `key_cap` (past 128), `busy` (32 warms live on the core), `no_reader` (no reactor, clock or disk queue that completes later), `rate` (past the keys a second), `off` (`warm_keys_per_second = 0`), `device` (cannot refuse a read), `relation` (held by a DDL, dropped, or not in this core's memo), `pool` (no frame), `moved` (the tree divided faster than the descent), `room` (no queue room within the passes), `deadline`, `failed` (the descent failed; the statement that needs the key says how) |

A drop is never an error, and a stop drops every warm.

## 13. Write Path

- Every write-out runs through §8's one `WriteBack()` path and passes the WAL gate; commit latency itself is WAL group-commit territory (wal.md §6), not this path.
- Write-out is driven by `Flush()`, the checkpointer's `FlushPages()` and the drain of the dirty-eviction queue, which runs on core 0's 50 ms writeback tick (`eviction.md` §4). There is no writer thread.
- Batches coalesce ascending contiguous runs (§8); the single-file arithmetic mapping (§4) makes id-order literally file-order.

## 14. Growth

The file is growable to the 16 TiB ceiling:

- Growth unit is the extent (§5). `FilePageDevice` grows by `extent_pages` via `posix_fallocate` — real block reservation, not a size change — and a file whose size is not a whole number of pages is opened at the whole pages where its tail reads zero, which a growth cut short leaves (a file system that allocates in 4 KiB steps, out of space or power part-way), and is `Corruption` where the tail holds a non-zero byte, which is a page cut short. Extension is idempotent on replay.
- The free map is unlogged (§5), so no `ALLOC` record precedes an extension; a crash between extension and first use leaves pages the allocation floor re-absorbs at recovery.
- **A creation can be claimed ahead of the write it serves** (`PageStore::ClaimNew`, `PageClaims`). A claim does everything a creation can fail at - it reserves the frame slot, claims the id (the free list first, then the cursor) and makes the device addressable for it - and publishing a claimed page cannot be refused by the pool or the device. A B+ tree split claims every page it will create once its parents are held and before it writes anything, so a file that cannot grow refuses the insert with the tree as it was; claims not used are given back onto the free list, never back under the cursor: another core's map copy may have put a claimed id's free bit on the device while the claim stood, and the cursor serves headerless creates, which must never take an id whose free bit is durable ahead of its headerless bit (the map write order, §5). A claimed id is in flight to `CreateAt` (refused `AlreadyExists`) and to `FreePage` (`kDeferred`). A store with no device claims nothing, and its claimed creations are ordinary ones.
- Shrinking/truncation is a **non-goal**. A dropped relation's pages are freed and their ids reused (§5), but nothing returns space to the filesystem.

## 15. mmap Evaluation — Rejected for Data & WAL

mmap was evaluated as the paging mechanism (map the single file, let the kernel page it). It is attractive on the surface — the arithmetic single-file layout is exactly mmap-shaped, and the kernel page cache comes free. It is rejected, for reasons that are well documented across DBMS engineering literature and are *worse* than usual under KDS's architecture:

1. **Write-ordering control is lost.** The kernel may flush a dirty mapped page at any moment. That silently violates WAL-before-data (§8, wal.md §8-1) and destroys torn-page/FPI guarantees — `msync` granularity and timing cannot reconstruct the ordering contract. This alone is disqualifying for a durability-bearing engine.
2. **Page faults stall the whole core.** A fault blocks the faulting *thread*. In a thread-per-core cooperative reactor, that is not one slow query — it freezes every task on the core for an unbounded device-latency window, gutting the SLO model (docs/spec/sched.md).
3. **Error handling is incompatible.** I/O errors surface as `SIGBUS` mid-instruction — irreconcilable with the no-exceptions/`Status` error rules and with any notion of a clean failure path.
4. **It breaks deterministic testing outright.** Kernel paging cannot be injected, scheduled, or fault-injected through the `PageDevice` seam; rules.md §4 (whole-engine simulation with torn-write injection) would be unenforceable. In KDS this is not a nice-to-have — it is how every guarantee in wal.md §16 is proven.
5. **Performance at scale is worse, not better:** TLB shootdown storms on eviction, kernel reclaim contention, 4 KiB kernel granularity vs 8 KiB engine pages, and no interposition point for checksums (§10) or the flush gate (§8).

**Verdict:** an explicit buffer pool with seam-injected I/O (decision S11), one for the instance. mmap may appear in offline tooling (e.g. read-only backup inspection utilities) but never inside the engine's data or WAL paths.

## 16. Required Amendments

Applied; none outstanding.

## 17. Open Decisions

The decisions this section once listed are not recorded here. Each section above states what holds today; a rule this file does not state is not made.

## 18. Testing Requirements

1. **Header codec:** round-trips; offset asserts; unknown `page_type` ⇒ error; version-bump gate.
2. **PageRef:** pin balance by construction; span validity bounded by ref lifetime under eviction pressure; ref-across-suspension metering.
3. **Eviction & residency:** pinned never evicted; resident classes never candidates; clean-preferred order; the full suite runs under a tiny frame budget (`KDS_TEST_FRAME_BUDGET` in debug builds) so every run exercises the sweep.
4. **WAL gate:** scripted `WalDurability` stub proves `Flush` waits for `durable_lsn ≥ page_lsn` under randomized deterministic schedules; `MarkClean` unreachable outside flush completion.
5. **Checksum:** flush-computed, load-verified, hit path untouched (instrumented); injected corruption ⇒ `Corruption`; FPI restoration with wal.md's crash matrix (wal.md §16-4 names the cells); hardware/software CRC32C equivalence.
6. **Write path:** flush batches are id-sorted and coalesced (assert on the I/O trace).
7. **Growth:** extension idempotent on replay; 16 TiB ceiling asserted.
8. **Single file:** arithmetic mapping property tests; sparse growth.
