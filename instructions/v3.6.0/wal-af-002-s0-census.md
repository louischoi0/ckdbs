# WAL-AF-002-S0 - the census: every page creation, the record that creates it, and what a creation stamp may clear

Stage S0 of `workorder-wal-af-002-a-creation-record-stamps-its-page.md`, on
`wf-wal-af-002` from `2a966a511`, runner run 1796655116265 (auto gate).
Read-only: nothing was built, run or measured. Tags as the order's:
`[source-read]` read at `2a966a511` with `path:line`, `[design]` CLA's,
`[assumed]` unverified.

## 1. The order's §1.1, re-read at `2a966a511` `[source-read]`

Every citation of §1.1 stands at `2a966a511` line for line, with one
correction and one addition.

- **Correction: both undo-log arms stamp their `PAGE_INIT` today.** §1.1
  says the helper's comment names one caller that takes the LSN to stamp
  (the reclaim arm). The fresh arm stamps too: `UndoLog::TailFor`
  (`src/txn/undo_log.cpp:130-148`) formats the created page, logs its
  `PAGE_INIT` (`:139`) and calls `StampInit` (`:141`; `:31-34`, `store_.StampPageLsn`)
  before it returns, with nothing between that can suspend. The page is
  stamped and still never landed, so the publish writes it; S2 changes only
  which stamp it calls.
- **Addition: `StampPageLsn` writes `page_lsn` unconditionally**
  (`src/storage/device_page_store.cpp:1945`, `SetPageLsn`), lowering it
  where a later record already stamped the page; only `rec_lsn` and
  `stamped_since_copy` keep the minimum (`:1952-1956`). A creation stamp
  made after another record stamped the page would lower `page_lsn` below
  a change the page holds, and redo's gate (`src/wal/redo.cpp:613`) reads
  `page_lsn` - a constraint on S2 (§4 C2).

## 2. Every creation path and the record that creates its page `[source-read]`

The store creates a frame in three ways, each through `PublishFreshPage`
(`device_page_store.cpp:895-905`, `Inserting::kCreate`, which sets
`never_landed`, `:889`): `CreateNamedIdUnpinned` (`CreateAt`,
`CreateOverTorn`; `:1549-1636`), `CreateNewFrom` (`CreateNew`, and the
headerless `CreateNewHeaderless`; `:1675-1695`) and `CreateClaimedUnpinned`
(`PageClaims::CreateNew`; `:1777-1783`).

**A. Created by a `PAGE_INIT`** - the seven emitters of the order's §1.1, `LogCatPageInit`'s four callers
listed apart.
Each is a plain function (no coroutine), so nothing can suspend between
the append and a stamp made in the same function.

| site | class (header) | stamps its `PAGE_INIT` today | the frame held from creation to the log |
|---|---|---|---|
| `UndoLog::TailFor` fresh arm, `src/txn/undo_log.cpp:130-148` | `kUndo` (headered) | yes, `StampInit` `:141` | yes, the `PageRef` is returned to the caller |
| `UndoLog::TailFor` reclaim arm, `:99-128` | `kUndo` | yes, `:122` | yes; **not a store creation** (a recycled page, §4 C1) |
| `LogChainInsert`, `src/exec/wal_row_log.cpp:87` (a `heap::ChainInsert` growth, `src/storage/heap/heap_chain.cpp:102`) | `kHeap` (headered) | no; the `HEAP_INSERT` after it stamps (`:101-102`) | **no**: the new page's `PageRef` drops at `ChainInsert`'s return (the result carries the tail's only, `heap_chain.cpp:129-130`); it is reached only through the linked tail, which the caller holds (`:121-127`), and `LogChainInsert` re-fetches it (`wal_row_log.cpp:82`) |
| `LogSpill`, `wal_row_log.cpp:37` (a `varheap::ChainAppend` growth, `src/storage/varheap.cpp:377`) | `kVarHeap` (headered, §3.1) | no; the `VARHEAP_APPEND` after it stamps (`:65-66`) | held until its `VARHEAP_APPEND` (`wal.md` §8, "a spill keeps its var-heap page held") |
| `LogCatPageInit` from the catalog chain's growth, `src/catalog/catalog.cpp:563-582` | `kHeap` | no; the row's record stamps (`ReportPlacedRow`, `:593`, through `LogCatInsert`, `:496`) | yes, pinned and exclusive (`:556-561`) |
| `CreateTable`'s heap root, `catalog.cpp:1553-1571` | `kHeapData` | no; nothing stamps it until a row lands | yes, the scoped ref, to the scope's end at `:1586` |
| `CreateTable`'s btree root, `:1573-1585` | `kBtreeLeaf` | no | as above |
| `CreateTable`'s var-heap root, `:1600-1612` (`varheap::CreateChain`, `varheap.cpp:270`) | `kVarHeap` | no | **no**: `CreateChain` returns the id, the pin dropped; the log follows |
| `CreateTable`'s anchor, `:1620-1638` | `kAnchor` | no, but the `ANCHOR_UPDATE` after it stamps (`:378-380`) | yes, the scoped ref |
| `BoundCabinChainWriter::Grow`, `src/exec/assertion_build.cpp:140-158` | `kCabinBound` (headered: `Format` writes the common header, redo's applier `redo.cpp:93-101`) | no; the first entry record stamps | yes, `created` lives to the function's end |

**B. Created by a whole-page record** - the record carries the new page
whole and redo creates the page from it (`redo.cpp:576`, `is_image`;
page-list records apply each page as an image, `:750-768`).

| site | class | record | stamps the new page |
|---|---|---|---|
| a clustered B+ tree split, new leaf / node / root (`src/storage/btree/btree.cpp:457`, `:702`, `:723`, `:990`, `:1284`) | `kBtreeLeaf`, `kBtreeInternal` | `BTREE_SPLIT` / `PACKED_BTREE_SPLIT`, one a split (`CommandDispatcher::LogTreeSplit`, `src/server/command_dispatcher.cpp:9506-9540`) | yes, every page the record names at its LSN (`include/kds/storage/log_page_image.hpp:98-103`); a created page already written and evicted reads `NotFound`, which is accepted |
| a secondary index's split (`src/storage/index/index_tree.cpp:479`, `:558`, `:587`) | the index kinds | the same record, through `LogTreeSplit` with the index's oid | yes, as above |
| a heap relation's growth (`src/exec/heap_store.cpp:305-327`) | `kHeapData` | the same record (`wal.md` §8: "one `kBtreeSplit` per B+ tree split or heap page growth"); the new page is in `placed.held` (`heap_store.cpp:325`) | yes, as above |
| an index build's tree (`src/exec/index_ddl.cpp:873`, `:1103`) | the index kinds | `FULL_PAGE_IMAGE` (`index_ddl.cpp:177`, `:902`, `:1113`) | yes, `LogFullPageImage` stamps (`log_page_image.hpp:41-44`) |

A split's record names created and pre-existing pages alike, and the hold
list does not tell them apart: a heap growth's new page is held beside the
page it links from (`heap_store.cpp:325-326`), while a btree split's
created pages are not held (`log_page_image.hpp:56-63`). §4 C1 follows.

**C. Created by no record** - recLSN 0 for life, written by the publish
(R2), untouched by this order:

| site | why no record |
|---|---|
| `bootstrap.cpp:112` (page 0), `catalog.cpp:779` (the fixed catalog pages), `catalog.cpp:929` and its `CreateChain` (a system relation's roots) | bootstrap: a fresh volume written and synced before it serves |
| `catalog.cpp:4452` (`CreateOverTorn` of a catalog chain's head) | the mount's repair of a head no record healed; the mount's synchronous checkpoint writes it |
| `src/stats/waystone_dir.cpp:41` (headerless), `:105` (headered entry page) | Waystone classes are unlogged (`wal.md` §8) |
| `src/storage/page_mgr/page_mgr.cpp:143`, `:353` | the buffer pool's pass-through to its backing store; its callers are the rows above |
| redo's `CreateAt` / `CreateOverTorn` (`redo.cpp:569`, `:577`) | replay; R5 |

## 3. The other questions S0 owes `[source-read]`

### 3.1 The header of every `PAGE_INIT`ed class

**Every `PAGE_INIT`ed class is headered.** `kVarHeap`: the common
32-byte header at offset 0, then the var-heap's own 8-byte header
(`include/kds/storage/varheap.hpp:73-80`), formatted through
`storage::FormatPage` (`src/storage/varheap.cpp:70-73`), and `page.md` §1
lists the var-heap among headered pages (`docs/spec/page.md:22`).
**The stamp audit's comment is wrong** (`src/wal/stamp_audit.cpp:35-36`,
"a var-heap body is headerless and has no page_lsn"); S2 rewrites it with
the exemption. `kUndo`, `kHeap`, `kHeapData`, `kBtreeLeaf`, `kAnchor` and
`kCabinBound` are formatted through the common header (redo's applier,
`redo.cpp:80-105`). The one headerless class, the Waystone directory's
interior, is created by `CreateNewHeaderless` with no record (§2 C).

### 3.2 Redo, restore and a backup's copy

- **Redo** creates a page it does not hold at a `PAGE_INIT` or a
  whole-page record (`redo.cpp:576-583`, `CreateAt`), heals a torn one
  at either (`:556-575`, `CreateOverTorn`), gates every record on
  `page_lsn` (`:611-614`) and sets `page_lsn` to the record's LSN after it
  applies (`:638-641`). A page redo creates goes through `PublishFreshPage`
  and is marked never landed; the mount's checkpoint writes every page of
  its dirty table (`src/server/mount_recovery.cpp:373-377`, `at_mount`,
  `FlushPages`), so R5 holds: S2 adds nothing to redo.
  The comment at `redo.cpp:543-549` restates WAL-AF-001's rule ("a frame no
  copy of which has landed reads no recLSN ... and is written") and is S2's
  to re-word: under S2 a created, stamped, unlanded page may be left, and
  its `PAGE_INIT` is then in range by §6's argument.
- **Restore** reads a `PAGE_INIT` only to list its page among those a
  whole-page record in the backup's range rebuilds
  (`src/server/restore.cpp:336-356`, with the images and every page-list
  record), then mounts by recovery from the backup's start. It reads no
  recLSN and stamps nothing; S2 does not touch it.
- **A backup's copy** starts at the durable anchor's redo start
  (`src/server/backup.cpp:108`, `durable_redo_start()`), so it rests on the
  same claim as a crash (R1): a page the publish left is replayed from the
  log the backup copies. It reads no frame's recLSN.

### 3.3 What else reads a frame's recLSN

- The run's start: `RedoStartFrom(begin_lsn_, dirty)`
  (`src/wal/checkpointer.cpp:350`; `src/wal/analysis.cpp:25-31`), from a
  walk with `for_publish = false`, which reads `rec_lsn` whatever
  `never_landed` says (`device_page_store.hpp:1553-1555`). A creation
  stamp gives a snapshot page its creation's LSN where it gave 0, so the
  start is the same or lower (the order's §6, H4).
- The begin record's dirty table, which analysis seeds from
  (`analysis.cpp:206-226`): the same entries.
- The publish's table (`for_publish = true`) and its filter
  (`checkpointer.cpp:805`).
- `MergeDirtyTable` (`device_page_store.cpp:2747-2760`): lowest non-zero.
- The buffer pool's checkpoint target (`page_mgr.cpp:314`,
  `checkpoint_target.hpp:24-30`) and the in-memory store's: neither has
  `never_landed`; they serve tests and the simulator.
- Nothing outside the checkpointer, analysis and the mount's dirty-id list
  (`src/server/mount_recovery.cpp:374`, ids only) reads it.

### 3.4 The audit

`NoteStamp` (`src/wal/stamp_audit.cpp:69-78`) clears a note for any stamp
of the page **at or above** the noted LSN. With `Stamps(kPageInit)` true, a
site that stamps nothing for its `PAGE_INIT` but stamps the page with a
later record before it suspends passes the audit (the first row's stamp
covers the `PAGE_INIT`'s note). So R4's audit checks that no site suspends
with its creation unstamped; it does not check that a site used the
creation stamp. A site that does not leaves its frame never landed and the
publish writes it - a write, never a page, once C4's narrowed clear is built
(R3); before it, C4's window. Which sites cleared the mark
is H1's to read at S3, and S1's cells pin the sites they name.

## 4. Constraints the census puts on S2 `[design]`

- **C1. The mark is cleared by the stamp of a whole-page record, for every
  page the record carries whole** (revised at the review, finding 2). A
  `PAGE_INIT`, a `FULL_PAGE_IMAGE`/`PACKED_PAGE_IMAGE` and every page of a
  page-list record (`BTREE_SPLIT`, its packed kind, `BTREE_UNLINK`) rebuild
  their page whole at redo (`redo.cpp:551-556`, `:750-768`). A frame
  stamped by one at `L` has recLSN at most `L` (the minimum), so a publish
  that leaves it (recLSN at or above the begin record) has `L` in the
  replay range, and replay from `L` rebuilds the page whatever the device
  holds. This holds whether or not the record created the frame: a frame
  faulted in has the mark clear already, and a never-landed frame imaged
  later is rebuilt from the image. **A stamp of any other record does not
  clear it** (B1's case: a row record stamped on a page whose creation is
  below it). Consequences: no created-page list is needed for a split (the
  draft's C1 asked for one); the undo log's reclaim arm may use the same
  stamp; and the clearing lives in one store call taken by the whole-page
  emitters - `LogPageInit`'s callers, `LogFullPageImage`, `AppendPageList`
  and the write fetch's owed image.
- **C2. The creation stamp never lowers `page_lsn`.** It writes
  `page_lsn = max(page_lsn, L)` and lowers `rec_lsn` and
  `stamped_since_copy` to `L` (§1). Every site found logs the creation
  before the first record into the page, so the max is a guard, not a path.
- **C3. A creation stamp that finds the frame gone is not a failure.** A
  frame not resident was written back before eviction (a dirty frame is
  evicted only after its copy lands: `SweepLocked`, `device_page_store.cpp:3648-3655`,
  and `ReleaseScanSlot`, `:1332`, refuse a dirty frame), so the device
  holds the page and the mark was cleared by the copy. That copy holds
  the creator's writes: a copy that cleans the frame was taken after the
  creator's exclusive hold ended, since the hold's grant re-marks the
  frame (`:3365-3367`). The third eraser, `FreePage` (`:1846-1865`), drops
  a dirty frame, but only of a page no one pins or latches and that is
  being freed; no site in §2 frees its page between creation and log. `AppendPageList` already reads a copied
  page's `NotFound` this way (`log_page_image.hpp:56-63, 99-102`).
- **C4. The `[assumed]` premise (4) of KG-534 is false, and a copy clears
  the mark today on a frame it did not carry the creation of.** A created
  page is not always formatted and logged before a copy of the frame is
  taken: `CreatePinned` admits a writeback copy of the zeroed frame between
  the raw create and the creator's exclusive grant
  (`device_page_store.cpp:3181-3189`, its own comment). That copy lands
  with no format, clears the mark (`CleanCopiedLocked`, `:2426`), and
  leaves the frame dirty because the grant moved its generation; recLSN
  then becomes what was stamped since the copy (`:2427-2428`). At today's
  unstamped `PAGE_INIT` sites that is the first row's `L1`: with
  `PAGE_INIT@L0 < begin <= L1` the publish under `needed` leaves a page
  whose device copy is unformatted and whose `PAGE_INIT` can be below the
  redo start - a refused mount or a row laid on an unformatted page.
  `[source-read]` only: no cell has shown it, and which writer reaches a
  just-created frame in that window (a checkpoint step, the eviction
  sweep, a backlog writeback) is unverified. It is a WAL-AF-001 gap open at
  `2a966a511` (KG-534's entry is amended), and S1 owes it a cell.
  **What S2 does about it** `[design]`: a copy clears the mark only if the
  bytes it copied carry a non-zero `page_lsn`. Every site formats before it
  logs and stamps after it logs, and a copy is taken under a share of the
  page latch, which excludes the creator's exclusive hold, so a copy that
  carries a `page_lsn` was taken after a stamp and holds the format. A copy
  of the zeroed frame leaves the mark set and the publish writes the page.
  With C1, R3 then holds as the order wrote it: a site that does not take
  the creation stamp costs a write, never a page. The creation stamp alone
  would close the window only for the sites that take it, and the audit
  cannot tell a site that forgot (§3.4).
- **C5. Redo's undo page is not the live one byte for byte**
  (the review's finding 3). `ApplyPageInit` formats a `kUndo` page through
  the generic `FormatPage` (`redo.cpp:104`), not `FormatUndoPage`
  (`src/txn/undo_page.cpp:137-155`), so `first_trx_id`, `prev_page_id`,
  `flags` and `lower` differ after replay. Replay already rests on this for
  every crash before a publish; S2 makes an anchor rest on it too. The
  order's §6 "the frame at run time and after replay agree" holds for
  `page_lsn` alone. Whether any reader of a replayed undo page reads those
  fields is unverified; the review found none. S1's undo-page cell reads a
  loser's rollback through a replayed undo page.
- **C6. One core a creation.** No site hands a created page to another
  core between its creation and its record: every create-then-log runs on
  the calling dispatcher's thread (the census agent's read of §2's sites).
  Whether a build's coroutine (`BuildRun::Execute`) can resume on another
  core between slices is unverified; a fenced index build's root is an
  unlogged owner until its images (`index_ddl.cpp:867`, `:1005`).

## 5. The answers

- **The gate: no class found that cannot be stamped.** Every page a
  `PAGE_INIT` or a whole-page record creates is headered and logged; every
  site logs in a function with no suspension point; the sites that drop
  their page's pin before its record (a split's created pages, a heap
  chain's growth, `CREATE TABLE`'s roots, a deferred spill) are covered by
  C3 and C4. The order does not stop at S0.
- **Q2's condition holds: (a)**, a whole stamp. Every `PAGE_INIT`ed class
  has a `page_lsn` (§3.1).
- **Q4's condition: (a).** The order asked for (a) where pages created by
  another record are over a tenth of the creations a publish writes. No
  count was taken (S0 is read-only); the census answers it by the paths:
  in the OLTP scenarios every data page creation - a btree leaf, an
  internal node, a heap relation's growth, an index's split - is a
  split record's (§2 B), and `PAGE_INIT` covers the undo log, the
  var-heap's growth, catalog chains and `CREATE TABLE`'s roots (§2 A).
  Under (b) the publish would keep writing every new leaf, which is most
  of what H1 wants to remove. S3's H1 reading is the count.
- **Q1 (a) is buildable**, with C1 to C4. The store gains one stamp for
  a whole-page record (C2's max for `page_lsn`, the minimum for recLSN, the
  mark cleared, a missing frame answered OK per C3) and the copy's clear
  narrowed (C4); every `PAGE_INIT` site of §2 A stamps its record with it
  before it returns, and the image and page-list emitters take it in place
  of `StampPageLsn`.
- **What S1's cells need to name** (from §2): a heap relation's growth (a
  split record, the common case) and a `PAGE_INIT` page (an undo page or a
  var-heap growth), each created after a run's begin record, left by the
  publish under S2, crashed after the anchor and mounted, on a fresh id
  and on a reused one; a page of an unlogged class (Waystone), which stays
  written; and C4's window - a copy of a just-created frame before its
  creator formats it, then a filtered publish, a crash after the anchor and
  a mount - which today's build is expected to fail (`[source-read]`; S1
  reads it).
