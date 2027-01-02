# 22-btree-index - findings

Tree: worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). All claims are
source-read. No build, test or server was run. One arithmetic script ran
outside the tree (finding 22-1 names it).

## Coverage

Read in full, every line:

- `include/kds/storage/btree/btree.hpp` 1-436, `btree_page.hpp` 1-188
- `include/kds/storage/index/index_page.hpp` 1-413, `index_tree.hpp` 1-289
- `src/storage/btree/btree.cpp` 1-1901, `btree_page.cpp` 1-195
- `src/storage/index/index_page.cpp` 1-554, `index_tree.cpp` 1-872

Not read in the slice: nothing. Callers were read in part, where a claim
needed them: `step_vm.cpp`, `command_dispatcher.cpp`, `index_maintain.cpp`,
`index_purge.cpp`, `index_ddl.cpp`, `tombstone_retire.cpp`, `heap_store.cpp`,
`redo.cpp`, `payload.cpp`, `recovery_undo.cpp`, `page_reclaim.cpp`.

## Findings

### 22-1. A wide index grows a level-16 root that its own page check refuses, so the index, and every later write that maintains it, fails `Corruption` from then on
Lens: risk
Severity: medium (the effect is a table that takes no insert; it needs an entry wider than about 2 KB)
Confidence: high for the missing guard; medium for the row counts (arithmetic, not run on the engine)
Where:
- `src/storage/index/index_tree.cpp:314-341` (`SecureParents` sets `grows` with no depth test)
- `src/storage/index/index_tree.cpp`, `IndexInsert`'s growth block (`old_root_level + 1`)
- `src/storage/index/index_page.cpp`, `IndexInternalView::CreateEmpty` (refuses level 0 only)
- `src/storage/index/index_page.cpp:543` (`CheckAgainst` refuses `level >= kMaxBtreeDepth`, 16)
- `include/kds/storage/insert_placement.hpp:23-29` (the bound is justified by the clustered node's 678 fanout, "a cycle guard rather than a capacity limit")

Scenario:
1. `CREATE TABLE t (id int64 PRIMARY KEY, k int64 NOT NULL, v varchar(3000) ...)`, then `CREATE INDEX ix ON t (k) COVERING (v)`. `CheckIndexLayout` admits it: the internal entry is 8 + 8 + 3000 + 4 = 3,020 bytes, under 4,072. A node holds 2 separators and a leaf 2 entries.
2. Rows arrive with ascending `k`. Each midpoint divide leaves one entry in the old leaf and two children under the old node, so the height is about log2(rows).
3. By the arithmetic of the two `SplitInto` functions, the insert of row 65,537 finds a full level-15 root and writes a level-16 one. That insert succeeds, is logged (34 pages is still within the record's bound) and its root is published.
4. Every later descent loads that root and answers `Corruption` ("reports level 16"). Every `INSERT` into `t` fails, as does every `UPDATE` that moves `k` or `v` and every read through `ix`. The state is durable.
5. `REINDEX` rebuilds through the same insert path at the same widths, so it should meet the same limit. `DROP INDEX` is the way out.

With 3 separators a node (internal entry 2,037 to 2,714 bytes) the same arithmetic gives 98,305 rows. With 4 it had reached 13 levels at 3,000,000 rows. Keys in random order fill nodes better and reach it later.

Checked:
- No depth test exists upstream: `grep kMaxBtreeDepth` over `src`, `include` and `tests` shows only the sites above, the descent guards and the clustered twins. `CheckIndexDef` (`catalog.cpp:4684`) has no width or depth rule.
- `index.md:414-418` admits that a wide `COVERING` makes the tree deeper, and states no limit. Not in `known-gaps.md`, `bugs/` or `docs/pending/`.
- `tests/index_tree_test.cpp`'s widest-entry cell stops at 1,024 rows.
- The clustered tree has the same code shape and cannot reach 16 levels: its separators are 12 bytes.
- The row counts come from a 20-line model of the right spine, not from the engine. To verify: extend that widest-entry cell to 65,538 rows.
- Not verified: that `DROP INDEX` reclaims the tree. `page_reclaim.cpp:382-400` reads the level without `CheckAgainst`, which suggests that it does.

Proposal:
- Refuse the growth in `SecureParents` when the new root's level would be 16, before anything is written. The refusal is then a named limit (`OutOfSpace` or similar) and the index stays readable. Trade-off: inserts of new keys still stop, so this turns damage into a limit and does not remove it.
- Also cap the entry width at `CREATE INDEX` so that a node holds at least 8 separators (about 1,018 bytes). Trade-off: declarations accepted today are refused.
- 22-3's append rule raises the ascending case from 2 children a node to 3.

### 22-2. Every secondary-index write away from the rightmost leaf fetches and latches the right sibling, although the leaf's own last entry usually answers
Lens: perf
Severity: medium
Confidence: high (the path and its soundness); the gain is unmeasured
Where: `src/storage/index/index_tree.cpp:68-88` (`LeafStillCoversKey`), called at `:199` for each `IndexInsert`, in `IndexRemoveEntries` for each entry, and in the reverse step. The clustered twin has the shortcut: `src/storage/btree/btree.cpp:145-151`.

Scenario: an `INSERT` into a relation with four indexes on non-monotonic columns makes four extra page fetches, paid per index per row. They run inside the clustered leaf's exclusive hold (22-4). When the sibling is not resident, each is a pool miss.

Checked:
- Soundness: every entry of a leaf sorts below the sibling's first entry, which is the separator and is never removed (`RemoveEntry` refuses position 0). So a key at or below the leaf's last entry is covered, and only a key above it needs the sibling.
- The cost was measured by milestone DM: 0.99 sibling fetches a statement with one index and 3.97 with four; 0.43 to 0.61 % of server CPU warm; the sibling missed a 2,048-frame pool in 49.4 % of indexed inserts (`instructions/v3.4.0/workorder-dm-leaf-upper-bound.md`, DM-S0). DM closed with nothing built because its cure was a memo of the sibling's bound, with a `[quiet-wrong]` surface. This test uses no memo and no state.
- The clustered tree got the test after DM, in `dae587ce1`; the index tree did not. Not recorded in `known-gaps.md` or `docs/pending/`.

Proposal: before the sibling fetch, return true when the key is at or below the leaf's last entry (one `memcmp`). Trade-off: a damaged right sibling is no longer noticed by a write that did not need it. Warm gain is bounded by DM's 0.43 to 0.61 %; the case for it is a working set larger than the pool.

### 22-3. An index leaf always divides at its midpoint, so an index on ascending keys keeps every leaf about half full
Lens: perf
Severity: medium
Confidence: high
Where: `src/storage/index/index_page.cpp`, `IndexLeafView::SplitInto` (`keep = nr_entries / 2`) and `IndexInternalView::SplitInto` (`mid = nr_entries / 2`). The clustered tree has both an append cut and a run cut: `src/storage/btree/btree.cpp:1037-1059`.

Scenario: keys arrive in ascending order: a timestamp, a sequence, or the Keystone index of a heap relation with issued ids. Each divide leaves the lower half in a leaf no later insert reaches. The index holds about twice the pages it needs, so range walks read, and the pool caches, about twice the leaves.

Checked:
- No rightmost or append rule exists in `index_tree.cpp`.
- `index.md` IX4a marks the midpoint `[PROPOSED]`, says any divide point is sound, and §13 lists split point and fill factor as open. The consequence for monotonic keys and for every heap's Keystone index is not recorded in `known-gaps.md`.

Proposal: when the leaf has no right sibling and the entry sorts above all it holds, open a new leaf holding only that entry and leave the old one full, with the same rule for internal nodes. Trade-off: a later out-of-order key divides a full leaf. The separator rule is unchanged and no leaf is left empty. The choice is open in the spec, so it is the operator's.

### 22-4. A clustered leaf stays latched exclusive for the whole of a row's index maintenance, assertion reservation and undo append, so issued-key inserts of every core queue on the rightmost leaf
Lens: scaling
Severity: medium
Confidence: high for the hold; low for its share of a real workload (unmeasured)
Where: `src/server/command_dispatcher.cpp:13790-13880`: `placed.value().held` lives across `NoteCabinWrite`, `MaintainIndexes` (`:13810`), `ReserveInsert` and `AppendUndo`, until the row is logged.

Scenario: a btree relation with issued keys and N secondary indexes, inserted into from several cores. Every insert lands in the rightmost leaf. Each holds it through N index descents, N index records, possible index divides and possible cold reads, while the other cores wait.

Checked:
- The hold is deliberate. `index.md` IX13 wants the index record before the row's, and the take-back path relies on the slot not moving. So this is a cost, not a defect.
- KG-133 prices the frame latches of the same leaf, not this hold's length. No entry for the length was found by plain-string searches of `known-gaps.md` and `docs/pending/` ("rightmost leaf", "leaf hold", "leaf's hold", "under the leaf", "hot leaf").

Proposal: measure first, with ASH page-latch waits for a four-index issued-key insert at `cores` 1 and 4. If the share is real, fetch the index leaves before the clustered placement so the hold meets no cold read. 22-2 also shortens it. Trade-off: an extra descent per index, and a warmed page can be evicted again.

### 22-5. An index divide leaves the vacated half's bytes in the old page, and the split's log record carries them
Lens: perf
Severity: low
Confidence: high for the bytes; the log volume is unmeasured
Where: `src/storage/index/index_page.cpp`, end of `IndexLeafView::SplitInto` (the comment "The vacated bytes are left as they are") and of `IndexInternalView::SplitInto`; `include/kds/storage/log_page_image.hpp:116-152`.

Scenario: a divide images the old leaf with up to about 4 KB of dead entries. The packed image leaves out zero bytes only, so the dead entries go into that record and into each later image of the page until they are overwritten. Paid per divide.

Checked: `RemoveEntry` does zero the slot it vacates, so the two paths differ. The comment weighs hiding the bytes from readers and does not mention the log. Redo copies the image, so it is correct either way. Not recorded.

Proposal: zero the vacated range in both functions. Trade-off: one `memset` of up to 4 KB per divide.

### 22-6. `CompactLeafAndInsert` has no minimum gain, so a full leaf under delete and insert churn can be rebuilt and imaged for each row
Lens: perf
Severity: low
Confidence: medium (the path is read; its frequency is not measured)
Where: `src/storage/btree/btree.cpp:883-956`, called at `:1293`.

Scenario: a full leaf of live rows has one retirable tombstone. An insert rebuilds the whole leaf, logs its image and places one row, which fills it again. The next delete and insert in that key range repeat it. Each pays a page rebuild, one heap-allocated vector per row (`CollectKeyed`, `:806-828`) and a page image, where a divide would make room for many inserts.

Checked:
- BH-S5 states compaction before a split as a rule, and a leaf with fewer than two keys needs it.
- When compaction collects the leaf and then declines, the divide collects it a second time.

Proposal: divide when the rebuilt leaf would stay nearly full, except for the shapes BH-S5 names. Separately, copy the page to a stack buffer and keep spans instead of a vector per row. Trade-off: more leaves under churn; the threshold needs a measurement.

### 22-7. The index insert path zeroes a 4,072-byte buffer and allocates for every entry
Lens: perf
Severity: low
Confidence: high
Where: `src/storage/index/index_tree.cpp`, `IndexInsert` (`entry_buf{}`, and `out.held.push_back` on the no-divide path); `src/exec/index_maintain.cpp`, `AppendIndexEntry` (the re-fetch by `placed.value().page_id`, and `write.entry.assign`).

Scenario: each index entry of each row pays one 4,072-byte fill, one vector allocation for the hold, one for the entry copy, and a second fetch of a page already held. The clustered insert also allocates for its one hold (`btree.cpp:1282`).

Checked: the encoder, the rowid write and the covered copy together write every byte of the used span, so the fill is not needed. `AppendIndexEntry` leaves its own two buffers unfilled for exactly this reason, and says so.

Proposal: leave `entry_buf` uninitialized, hold the first `PageRef` inline, and read the entry through the hold. Trade-off: a small inline-first container for the holds.

### 22-8. Clustered seeks return only a page id, so each caller fetches the leaf a second time
Lens: perf
Severity: low
Confidence: high
Where: `src/storage/btree/btree.cpp:1521-1527` (`BtreeSeekLeaf` drops the held leaf). Callers: `step_vm.cpp:2172` and `:3300`, `command_dispatcher.cpp:14033-14036` and `:22830`, `btree.cpp:1606`.

Scenario: every bounded clustered range walk pays one extra fetch and latch of its first leaf, per seek.

Checked: H58 recorded this for the index tree, since fixed by `IndexSeekLeafHeld`. The clustered forward seek is the part that remains.

Proposal: a `BtreeSeekLeafHeld` twin. Trade-off: a walk that yields before its first leaf must still drop the hold.

### 22-9. Comments in the slice and beside it state rules the code no longer follows
Lens: risk
Severity: low
Confidence: high
Where and what:
- `btree.hpp:150-166` calls `kMedian` the default; the server starts with `leaf_division_cut_run = true` (`expeditor.hpp:497`).
- `insert_placement.hpp`, `kMaxLeafHops`: "nothing removes a leaf". `BtreeUnlinkLeaf` does.
- `index_tree.hpp:38`: no index on a heap relation (IX3). Heap indexes exist and carry a rowid.
- `command_dispatcher.hpp:2915` says `unlink_emptied_leaves` is off by default, and `known-gaps.md:2047` says both settings are; `expeditor.hpp:474` has it on.

Scenario: a later change argues from "nothing removes a leaf" or from the wrong default. The hop loop itself stays correct, because a removed leaf restarts the descent.

Checked: each pair was read on both sides.

Proposal: correct the five statements. Trade-off: none.

### 22-10. Small test-only and single-use surface
Lens: dead
Severity: low
Confidence: high
Where: `GetLeafDivisionCut` (`btree.cpp:1897`) is called only from `tests/btree_test.cpp`. `IndexVisitFrom` (`index_tree.hpp:253`) has no caller outside `index_tree.cpp`.

Scenario: none at run time.

Checked: grep over `src`, `include`, `tests`, `sim`, `tools` and `fuzz`.

Proposal: make `IndexVisitFrom` file-local; keep the getter, which the test's guard needs to restore the setting. Trade-off: none.

## Recorded and still open

- KG-006, KG-518, KG-032/KG-519: the median divide, and parents imaged whole in a split.
- KG-520: the leftmost emptied leaf under each level-1 node stays in its chain.
- KG-546: consumed Keystone index leaves stay.
- KG-056, KG-057: still as recorded.
- H56: a forward ordered index run re-seeks from the root for each batch leaf.
- G46 (`IndexLeafCount` is test-only), G57 (`access` is always `kRead`), G61 (the parent-securing protocol exists twice).
- `index.md` §12.2: an index tree's stale-descent refusal reaches the client and is not re-run.

## Checked and sound

- No quiet-wrong defect was found in the slice, by reading only.
- Divide against descent: the coverage check, the move right and the restart leave no gap; the named root is never hopped from.
- `SecureParents` rechecks routing under its holds, and claims pages and pins the anchor before the first write. Holds go rightward, then upward; no cycle was found.
- Unlink: left sibling, leaf and parent are held exclusive and every fact is rechecked; a seek never returns a removed leaf.
- Forward walks outrun by a divide land left. The clustered reverse walk steps by the immutable `min_key`, the index reverse walk by the first entry. No missed or repeated entry was found.
- Divide and compaction keep delete marks, `min_key`, the sibling link, `grown_over` and the owner, and raise the page epoch.
- The unique check runs under the `kIndexKey` lock and resolves rows after it releases the index leaf.
- Redo of `BTREE_INSERT` and `INDEX_INSERT` finds the slot by the same search and refuses a mismatch.
