# BTREE-AA-001-S0 - the census: where scenario 5's splits come from, and what B1 would have logged

Stage S0 of `workorder-btree-aa-001-split-logged-as-what-it-changed.md`,
on `wf-btree-aa-001` from `7005d128a` (`v3.6.9-14-g7005d128a`), runner
run 1796358793697 (auto gate). This stage lands documents, a driver, a
report script and a spike patch. **No engine code lands.** Tags follow the
order: `[source-read]` read at `7005d128a`, `[measured]` with its results
file, `[design]` CLA's, `[assumed]` unverified.

The measurement is
`bench/v3.6.9/results-btree-aa-001-s0-v3.6.9-14-g7005d128a.md`. This file
states what was read in the tree, what the figures answer, and the re-plan
they force.

## 1. The order's §1, re-read at `7005d128a` `[source-read]`

`git diff --stat 887763b5 7005d128a` prints nothing for
`src/storage/btree/btree.cpp`, `include/kds/storage/log_page_image.hpp`
and `src/storage/index/index_tree.cpp`. Each line §1 and §0 cite was
re-read and stands, with three bounds restated: `LogBtreeSplit` ends at
`:121`, not `:122`; the division's cut runs `:932-945`, not `:932-933`;
and `docs/spec/sys-views.md` moved (8 lines added), so §0's "counts no
append" is at `:1074`, not `:1066`. As read at `7005d128a`:

- the append split at `btree.cpp:859-860` (comment) and `:1140`
  (`appends`); the new leaf at `:1222-1249`; `PromoteSeparator` at `:1277`;
  the link at `:1290`; the record at `:1292-1297`;
- the division's cut at `:862-869` and `:932-945`: the insertion point
  **only on the rightmost leaf** (`old_next == kInvalidPageId`), the median
  otherwise;
- the compaction at `:786-800`;
- the internal right-split against the divide at `:659-685`;
- `LogBtreeSplit` at `log_page_image.hpp:77-121`, one record of kind 37 or
  30;
- the counters at `docs/spec/sys-views.md:530-531`.

## 2. The marks this stage ran under

Q0, Q1 and Q2 are marked in the order's §5 (auto gate). The Method is
`DEV-ASIS`, CLA's proposal, adopted under auto gate (the method is the operator's to revisit, R9): the question is a record's
bytes, and the device does not move them. `strict` was cut, and Q1 (a)
names `group` only.

## 3. What the census answers `[measured]`

**H1 is refuted.** In scenario 5's mix window, append splits are 180 of
7,699 records (2.6 % of the split bytes) at one core and 386 of 16,083
(1.8 %) at four. Leaf divisions are 87.9 % and 89.5 %, compactions 2.6 %
and 2.7 %, secondary-index splits 3.4 % and 3.8 %, and `s5_history`'s heap
page growth (logged as a split record too) 3.6 % and 2.3 %. The order's §0
assumed that "each district's newest leaf grows at its own upper end" and
so takes the append split. The tree does not behave that way: in the mix,
`s5_order_lines` divides (5,845 and 12,444 times over the whole process)
far more than it appends, and its appends are the load's ascending inserts
(results §5).

**H2 holds, and it does not matter.** B1 would log an append split in 0.040
to 0.057 of B0's bytes, and no B1 was ever longer than its B0 (R6 never
fired). Measured against the whole log, B1 saves 0.55 % at one core and
0.36 % at four, 21 to 30 B per commit. **Q2's bar (5 % of the whole log per
commit in scenario 5) is missed by a factor of nine or more.** Only the
ascending-insert cell `AI` would meet it (11.74 %), and Q2 names
scenario 5.

**Where the split bytes are instead** (results §3):

- **Mid-chain divisions at the median.** The two halves pack to the same
  mean (1,594 / 1,606 B and 1,600 / 1,619 B), as `btree.cpp:932-945` cuts a
  leaf with a right sibling at the median. `[hypothesis]`, unverified:
  scenario 5's per-district keys put a district's newest key below the
  next district's lowest key in the same leaf. The new key then sorts
  inside the leaf, not above it, and a median cut keeps the next
  district's keys above it in the right half. So every later fill of that
  district divides again rather than appends, and each division leaves two
  half-full leaves. No counter records where the incoming key landed
  relative to the leaf's top key. It would be refuted by a count of
  divisions whose leaf holds keys of two districts (key div 10^9 for
  `s5_order_lines`, div 10^7 for `s5_orders` and `s5_new_orders`) that
  reads under half the divisions. Changing the cut is outside this order
  (§7: "Change where a leaf divides").
- **The parent, imaged whole on every split.** It packs to 4,025 and
  4,202 B in scenario 5's divisions, the largest page in the record. Under
  B2 (FY's P3, on paper as Q4 (a) proposes; Q4 is unmarked) a division
  would also log its parent as one separator.
- **Not the write fetch's image of a page the split images again.** Held
  pages that paid a write-fetch image after the newest `CHECKPOINT_BEGIN`
  and are then imaged again by their split hold fetch images of 7.8 % (four
  cores) to 10.1 % (one core) of the whole log. But 98 to 99 % of those
  pages carry records stamped between the two images. Those records heal
  from the first image, so it is not redundant. The pure duplicates
  (nothing stamped between) are 0.11 to 0.12 % of the whole log (results
  §4). The first pass, before the review, could not tell the two apart.
  That image is the write fetch's (`docs/spec/wal.md` §8), which the
  order's §7 leaves alone and WAL-AD-001 owns.

Q1's other items: a compaction never touches a parent, and its one page
packs to 2,914 and 2,956 B. Internal growth is rare in the mix window: 11
and 30 internal divides, one internal right-split and one root growth at
four cores.

## 4. The re-plan this forces

The order's H1 row says it: "the order then closes after S0 with the census,
and B1 is not built". So:

- **S1 (the proof of H3), S2 (the build, a format event) and S3 (the A/B)
  are not opened.** Nothing they would rest on stands. H3 stays unproven,
  and Q3 and Q5 stay unmarked; neither is needed.
- **The next step is the milestone's close (S4, narrowed)**: no spec moves,
  since nothing was built. The close writes `known-gaps.md` entries for
  what S0 found and left unbuilt. Those are the median cut of a mid-chain
  leaf as scenario 5's main split source (with §3's hypothesis and its
  falsifier), and the parent imaged whole in every split record. The
  write-fetch image of a split's held page is not an entry: pure duplicates
  are about 0.1 %.
  Each names the order a later step would need. No sys counter for appends
  is proposed: the census needed the spike's shape counters, not a
  permanent one.
- **B2 stays on paper (Q4 (a), CLA's proposal; Q4 stays unmarked).** The
  census does not price it, but it
  names the bytes it would address: the divisions' parents, 4,025 and
  4,202 B of each 7,300 to 7,500 B division record.

## 5. The spike, and what it did not count

`bench/v3.6.9/archive/btree-aa-001-s0-v3.6.9-14-g7005d128a/spike.patch`,
never landed. The spike builds a thread-local context per split while
`BtreeInsert` runs and parks it under the split's first changed page
(`InsertPlacement::changes().front()`, which `LogBtreeSplit` receives as
`pages.front()`, the record's envelope page). A record with no parked
context is a secondary index's split or, when its envelope page is
`kHeapData`, a heap's page growth (`heap_store.cpp:323-325`). It counts by
shape and role
in `LogBtreeSplit`, and notes each write-fetch image's LSN in
`WalManager::LogPageImage` and the newest `CHECKPOINT_BEGIN` in the
checkpointer. The counters are process-wide and printed by `SHOW META` as
`baa_*`.

Not counted: a division's cut point (median against insertion point;
inferred from the halves' sizes only), the key range a divided leaf held,
and `strict`.

## 6. Review

critics-developer, two passes. The second, on the landing documents,
corrected figures against `runs.jsonl.gz` (7.8 % not 8.3 %, 0.11 not 0.10,
`AI`'s second-pass roles), restated three citation bounds (§1), and
marked Q4 unmarked. The first, after the first run: no engine file was
edited, and the parking, roles, B1 sizes and thread safety were confirmed
(its C3 to C6). Findings:

- **C1, applied, then re-run**: the unparked class `index` also held
  `s5_history`'s heap page growth, which `heap_store.cpp:323-325` logs
  through `LogBtreeSplit`. It is now classed by the envelope page's type.
  Secondary indexes are 3.4 / 3.8 % of the split bytes, not 7.1 / 6.0 %.
- **C2, applied, then re-run**: "imaged twice in one interval" could not
  tell a pure duplicate from a heal base. The spike now compares the held
  page's `page_lsn` with its fetch image's LSN. This turned §3's 8 to 10 %
  "imaged twice" into about 0.1 % pure duplicates.
- **Bloat 2, applied**: two counters equal to the append shape's own were
  dropped.
- **Rejected: bloat 1** (read entry lengths from the encoded payload
  instead of re-packing). The extra hold time it removes touches timings
  only, and no timing judges anything here. **Rejected: bloat 3 and 4**:
  cosmetic, in a patch that is never landed.
- **C4, noted**: a leaf root's grown-over mark is left out of B1's link
  part. That is at most 16 B, once per tree.
- **C7, noted**: the spike's extra hold time could move a few
  rightmost-leaf divisions. Estimate: under 1 % of splits (confidence
  low); no figure above rests on it.

The first pass is kept as `runs-before-review.jsonl.gz`. H1's verdict is
the same in both passes.
