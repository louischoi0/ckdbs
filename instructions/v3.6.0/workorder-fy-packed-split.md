# Work order FY - a split's pages packed in its record: `BTREE_SPLIT`'s whole-page volume measured page by page, then cut with the zero-byte pack the write fetch's image already uses

Status: **CLOSED 2026-12-02** at FY-S3 (§8), merged to `dev`; **OPENED 2026-12-02** in the milestone runner's run, on worktree `wf-fy`; written 2026-12-01 (`raft-marks-2026-12-01.md` §8),
on the operator's words *"Find the milestone related to shrinking the btree
split WAL record"* - CLA's answer: no order owns it; FD measured the volume
and left a packed split to "an order of its own, unwritten" (FD-Q4) - and
then *"Write it as the FY milestone"*, and on the scope *"I am running the
TPC scenario now, and the WAL commit wait is too high against PostgreSQL;
the WAL is larger too for the same data"* and *"The var-heap's fixed length
probably had an effect as well, but for now keep the FY milestone to
shrinking the btree split record"*, and then *"And the weight has to be on
shrinking the WAL as a whole and on cutting the commit wait"* (all given in
Korean, rendered here).
Written by CLA in a Claude Code session on worktree `fy-packed-split` from
`8da8cda0c` (`v3.5.3-185-g8da8cda0c`, `origin/dev`), documents only.
**Nothing was built, run or measured.** §1 is read in the tree at
`8da8cda0c`; the figures are FD-S1's, quoted with their file. **The scope
and the aim are the operator's** (§4a: what FY changes is the split's record
and nothing else; what it is judged by is the whole log's size and the
commit wait); every other
item of §4 carries CLA's proposal, unmarked, and FY-S0 waits for the
operator's word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `8da8cda0c`; `[measured]` quoted, with its results file;
`[design]` CLA's, unbuilt; `[quiet-wrong]` where a wrong choice turns a
correct answer into a wrong one with no error.

Related: `workorder-fd-log-volume-and-replay-range.md` (closed narrow; FD-R2,
FD-Q2, FD-Q4, FD-S1); `instructions/v3.4.0/workorder-dh-page-image-volume.md` (closed; DH-R1 to
DH-R3, DH-Q11 to DH-Q13); `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`
(BD-R12, the split as one record);
`bench/v3.5.3/results-fd-s1-v3.5.3-99-gedbfd3066.md` (section V);
`docs/inflight/known-gaps.md` KG-032; `docs/spec/wal.md` §5.2, §10;
`instructions/v3.5.0/workorder-ej-change-feed-and-standby.md` (written, not opened).

## 0. What FY is

Kind: log volume; a record-format change, which FD-R2 keeps for an item and
an order of its own. This is that order.

`[measured]` FD-S1, on `wf-fd` at `edbfd3066`
(`bench/v3.5.3/results-fd-s1-v3.5.3-99-gedbfd3066.md`, section V; release,
one core, a 100,000-row table):

| cell | log bytes | `BTREE_SPLIT` records (bytes) | split share of the log |
|---|---|---|---|
| `CREATE INDEX t_v ON t (v)` (online build) | 15,894,216 | 417 (10,307,680) | 64.9 % |
| 4-client named-key ascending insert, 15 s, round 0 | 92,729,688 | 1,058 (26,101,920) | 28.1 % |
| the same, round 1 | 92,672,768 | 1,060 (26,151,200) | 28.2 % |

About 24,700 bytes a split: three whole pages. The verbatim image, which
FD-Q2 asked about, is not the volume (one page, 8,224 bytes, in the build;
none in the insert). **What packing a split's pages would save was not
measured**; FD-S1's estimate is "a third to a half of the split's bytes
(basis: an append split leaves one full leaf, one nearly empty leaf and a
parent; confidence: low)". A full leaf of small-integer rows packs to about
0.40 of a page under DH's pack (`wal.md` §10, `bench/v3.4.15/`).

FY measures that saving page by page first (S0), and builds the packed
split only if the premise holds (FY-Q1).

`[operator]` **What prompted it**: in a TPC scenario run of 2026-12-01 the
operator reads the WAL commit wait as too high against PostgreSQL and the
log as larger for the same data. That is the operator's observation of a run
in progress; CLA has read no results file for it and FY claims nothing about
it. **What FY changes is one part of that volume and no more**: the bytes a
split logs. The var-heap's fixed length, which the operator names as a
probable second part, is outside FY (§6).

`[operator]` **What FY is judged by** (§4a): the size of the log as a whole
for the same data, and the commit wait - not the split record's own size,
which is the means. `[design]` How the first is expected to reach the
second, each link measured by S0 and none assumed:

- **Fewer bytes a sync.** A commit waits in `commit.wal_flush` for its
  record to reach the durable point (`docs/spec/wait-events.md`), and the
  sync it waits behind carries every byte appended before it, a split's
  24,700 among them.
- **Fewer rolls.** A segment is filled sooner by a larger log, and a roll
  holds the append latch across its I/O (KG-040); the commits that overlap
  one are counted in `kWalRollBlockedWaits` and `kWalRollBlockedWaitNs`
  (`include/kds/base/contention.hpp:121-122`). Beside a 24 MB/s log a
  one-row commit's p95 was about 171 ms at `group` against a p50 under 1 ms
  (DG-S0, in KG-040's entry, `[measured]` at `e9952d64`).

Estimate: FD-S1's "a third to a half of the split's bytes" is 9 to 14 % of
the ascending insert's whole log and 22 to 32 % of the index build's (basis:
the shares in the table above; confidence: low, as FD's own). Scenario 5's
share is not known and is S0's first figure.

## 1. The tree as read `[source-read]`, at `8da8cda0c`

- **The record.** `BTREE_SPLIT` is kind 30 (`include/kds/wal/record.hpp:205`):
  every page one split wrote, as full images, in one record. Payload
  (`include/kds/wal/payload.hpp:486-524`): `[nr_pages:u32 | reserved:u32 = 0]`,
  then `nr_pages` entries of `[page_id:u32 | reserved:u32 = 0 | kPageSize
  bytes]`; `kBtreeSplitEntrySize = 8 + kPageSize` (`:500`), at most
  `kMaxBtreeSplitPages = 34` (`:515`). It carries the inserted row, so no
  insert record follows it.
- **Why one record.** The record's CRC makes the split replay whole or not
  at all; a run of separate images could end between the parent and the link
  (BD-R12; `include/kds/storage/log_page_image.hpp:46-51`).
- **The one writer.** `storage::LogBtreeSplit`
  (`include/kds/storage/log_page_image.hpp:77`), used by the clustered tree
  and a secondary index alike: held pages imaged through the caller's hold,
  created pages copied, the relation's anchor page added when the split grew
  a root, one `Append`, every page stamped with the record's LSN.
- **The readers.** Redo applies each page through its own gates "as if it
  were an image of its own" (`src/wal/redo.cpp:567`); analysis decodes it
  (`src/wal/analysis.cpp:116`); restore decodes it
  (`src/server/restore.cpp:324`); the record-kind tally names it `split`
  (`src/server/command_dispatcher.cpp:2875`). Tests decode it in
  `tests/insert_wal_test.cpp`, `tests/sorted_leaf_crash_test.cpp`,
  `tests/wal_redo_test.cpp` and `tests/wal_payload_test.cpp`.
- **The stream's floors** are sized from the verbatim maximum,
  `kRecordHeaderSize + BtreeSplitSize(kMaxBtreeSplitPages)`
  (`include/kds/wal/stream.hpp:165`), so a split's record is never refused
  for its size.
- **The pack that exists.** `PACKED_PAGE_IMAGE` is kind 35
  (`include/kds/wal/record.hpp:248`): a bitmap of the page's nonzero 8-byte
  words and, for each, a mask byte and its nonzero bytes;
  `EncodePackedPageImage` answers 0 for a page that does not pack to under
  `kPackedImageMaxPayload`, and `DecodePackedPageImage` refuses everything
  that is not exactly one encoding of one page
  (`include/kds/wal/payload.hpp:440-484`). **Only the write fetch's image is
  packed** (DH-Q13 (a), `wal.md` §10): a split's pages are verbatim by that
  mark.
- **A split's image is also a heal.** A page created by a split owes no
  image of its own: "its `PAGE_INIT` (or its split's image) is in range"
  (`wal.md` §10). Whatever FY logs for a page must still recreate it whole
  over a torn copy.

## 2. The candidates `[design]`

- **P0 - nothing built.** S0's figures, KG-032 restated with them.
- **P1 - each page packed inside the one record.** A new record kind for a
  packed split: the count, then per page its id, a form byte (verbatim, or
  DH's zero-word pack), a length and the bytes, padded to the record
  alignment. Each page is packed by `EncodePackedPageImage` as it stands; a
  page that does not pack is carried verbatim in the same record; a split
  none of whose pages pack is logged as kind 30. One record, one CRC:
  BD-R12 is untouched. Redo unpacks every page into buffers of its own and
  applies a page only once every page of the record has decoded.
- **P2 - a created page logged as its used region.** Smaller than P1 for the
  nearly empty leaf of an append split, and it needs the page type's layout
  in the log path, which DH-R1 keeps out. Not proposed.
- **P3 - the split as an operation.** The record names the leaf, the
  dividing key and the pages created; redo divides again. The smallest
  record, and the largest obligation: redo must reproduce the division byte
  for byte from a page that may be torn, the old leaf then owes an image of
  its own (§1, last bullet), and the record is no longer its own heal. Laid
  out on paper in S0 with what it would need; built by no stage (FY-Q4).

## 3. Rules

- **FY-R1. Byte for byte** `[quiet-wrong]`: the page redo lays from a packed
  split is the page that was logged, every byte, for every page type a split
  writes (the clustered leaf and internal page, the two index kinds, the
  anchor). Nothing but a zero is ever left out (DH-R1). A page unpacked
  wrongly is a wrong page under a valid CRC, with no error; this rule's
  cells are what stand between FY and that.
- **FY-R2. Whole or not at all.** One record a split, as today. A record
  that is not exactly one encoding of its pages - a count that disagrees
  with its length, an unknown form, a nonzero reserved field, a page that
  fails DH-R2's list - ends recovery by name and **changes no page**: every
  page decodes before the first is applied.
- **FY-R3. One packer.** FY calls `EncodePackedPageImage` and
  `DecodePackedPageImage` and writes no second pack. A change to the pack
  itself is not FY's.
- **FY-R4. Every reader in the stage that adds the writer.** S0 lists every
  site that reads kind 30 (§1's list is the reading at `8da8cda0c`, not the
  census); redo, analysis, restore and the tally read the new kind before
  any path writes it, and a reader the census missed is a mount or a restore
  that refuses.
- **FY-R5. The format event, said** (DH-R3's form): `wal.md` states what
  this build reads of an older log (kind 30, as before), what an older build
  does with a log that holds the new kind (refuses it at redo, having no
  applier), and what a backup or a point-in-time recovery over such a log
  needs. No superblock or segment version moves unless FY-Q2 (b) is marked;
  if it is, the close raises `y` (`CLAUDE.md`, Version Management).
- **FY-R6. The floors stay.** A packed record is never longer than the
  verbatim record of the same pages, so `stream.hpp`'s floors are left as
  they are; FY lowers none.
- **FY-R7. The pack is paid under the split's holds.** S0 measures the pack's
  time per page; the close measures an insert load's and an index build's
  throughput and p99 with and without it. A regression outside the cell's
  run-to-run spread is reported as one and stops the close.
- **FY-R9. Three figures a cell, in this order** (§4a's aim): the whole
  log's bytes for the same rows written; the commit wait - `commit.wal_flush`'s
  count and time a commit, its p50, p95 and p99, and the roll-blocked
  tallies; then the split's own bytes. Every table of S0 and S3 carries all
  three for each arm, the rows written beside them, at `group` and at
  `strict`. A cell whose arms wrote different row counts in a fixed time
  reports bytes a row, not bytes.
- **FY-R10. A saving in the split that does not show in the whole log or in
  the commit wait is reported as that**, and is no ground for the build by
  itself (FY-Q1).
- **FY-R8.** FY-Q2 is the operator's own mark and is not adopted on a
  standing go-ahead; a run that sets this aside says so in §4a in those
  words.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md` (the last run of a repeated cell
  collects its waits), and the measurement budget.

## 4. Items for the operator (FY-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FY-Q0 | Is FY opened, and how far? | S0 only: the premise, then the stop | (b) whole, if S0 meets FY-Q1 | - |
| FY-Q1 | What saving opens the build? Stated on the aim (§4a), not on the split's own bytes. | P1 is built if S0's spike shows **the whole log at least 5 % smaller a row written in scenario 5, or at least 8 % in the ascending insert**, at `group`; the commit wait's change in the same cells is reported beside it and, where it is outside the cell's run-to-run spread, named as a gain or a loss. Below both, FY closes with P0, KG-032 is restated with the figures, and S0's by-kind table says where the rest of the log is. **Both numbers are CLA's and low-confidence**: 8 % is just under the lower end (9 %) of what FD-S1's estimate gives for that cell | (b) built whatever S0 shows; (c) a threshold on the commit wait itself; (d) other numbers, the operator's | - |
| FY-Q2 | The record's form. `[quiet-wrong]` (FY-R1) | P1 as a **new record kind**, the next unassigned at the opening commit (37 at `8da8cda0c`, `record.hpp`); kind 30 keeps its payload and its meaning and is still written for a split that does not pack. No superblock move: an older build mounting a log with no packed split has lost nothing (kind 35's precedent, DH-R3) | (b) kind 30's payload re-versioned through its reserved word, with a superblock bump so an older build refuses the volume at the door and not at redo | - |
| FY-Q3 | The other verbatim whole pages (`LogFullPageImage`: an index build's root, a catalog chain's link edit, an assertion build, `PURGE INDEX`'s leaf, a var-heap link edit). | not taken: FD-Q2 (a) stands (8,040 bytes saved a build) | (b) packed in FY-S1 by the same call | **(a)**, the operator's (§4a) |
| FY-Q4 | The split as an operation (P3). | laid out in S0 with its obligations and its estimated record size; built by no stage of FY; a new order on the operator's word | (b) S0's spike measures it beside P1 | - |
| FY-Q5 | A switch for the packed split. | none, as the image has none (DB-Q4): one form is written, and S0's spike is the comparison | (b) a boot key for one release | - |

## 4a. Marks

- **The aim**: the operator's own word, 2026-12-01
  (`raft-marks-2026-12-01.md` §8), *"the weight has to be on shrinking the
  WAL as a whole and on cutting the commit wait"*. FY is judged by the whole
  log's size for the same data and by the commit wait (FY-R9, FY-R10,
  FY-Q1's terms, FY-S3's close). **That the aim is a measure FY reports and
  is judged by, and does not widen what FY changes beyond the split's
  record, is CLA's reading** of this word beside the one below, given
  minutes apart; the operator may say otherwise.
- **The scope, and FY-Q3 (a)**: the operator's own word, 2026-12-01
  (`raft-marks-2026-12-01.md` §8), *"for now keep the FY milestone to
  shrinking the btree split record"*. FY takes `BTREE_SPLIT`'s record and no
  other source of log volume: not the other verbatim whole pages (FY-Q3
  (a)), not the var-heap's fixed length, and nothing in the commit path
  itself. "For now" is the operator's: the rest is left for the operator to
  open, not struck.

No other item carries the operator's word.

**Marked 2026-12-02 in the milestone runner's run** (workflow mode, AUTO GATE
on by the operator's standing word for it; worktree `wf-fy` from
`ff84c287d`):

- **FY-Q0 (b)**, the whole milestone, if S0 meets FY-Q1: the run's
  instruction names the whole milestone, every stage in written order, so
  the stop of (a) is taken as FY-Q1's gate and not as an end. CLA's reading
  of the run's instruction, adopted under auto gate (runner run
  1796183208675).
- **FY-Q1 (a)**: 5 % of the whole log a row in scenario 5, or 8 % in the
  ascending insert, at `group`. CLA's proposal, adopted under auto gate
  (runner run 1796183208675).
- **FY-Q2 (a)**, a new record kind (37, `PACKED_BTREE_SPLIT`), no superblock
  move. CLA's proposal, adopted under auto gate (runner run 1796183208675).
  **FY-R8 is set aside by this run**: FY-Q2 is the operator's own mark and
  is not adopted on a standing go-ahead; this run adopted it under auto
  gate, on the operator's run-level word that every operator item is
  adopted at CLA's proposal, and the operator may reverse it.
- **FY-Q4 (a)**: P3 on paper in S0, built by no stage. CLA's proposal,
  adopted under auto gate (runner run 1796183208675).
- **FY-Q5 (a)**: no switch. CLA's proposal, adopted under auto gate (runner
  run 1796183208675).

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **FY-S0** | the premise. §1 re-read at the opening commit and the readers' census (FY-R4). A measurement spike, **not landed**, that packs each page of each `BTREE_SPLIT` and records, by the page's role (the leaf that split, the new leaf, an internal page, a new root, the anchor), its packed size and the pack's time. Cells, in `build-release`: FD-S1's two (the online index build; the 4-client ascending insert), a random-key insert (a split in the middle leaves two half leaves), a load whose rows are wide random bytes (pages that do not pack), and scenario 5 at one core and at four. Every cell carries FY-R9's three figures for the engine as it is and for the spike. **Scenario 5's log by record kind** - bytes and count a kind, from the tally the engine has (`command_dispatcher.cpp:2875`) - is reported whole: it says what share is the split's and what the rest is, and FY acts on the split's alone. P3 on paper (FY-Q4) | a results file under `bench/`: the whole log, the commit wait and the split's bytes a cell, and scenario 5's log by kind; FY-Q1 read against it; the stop for FY-Q2 |
| **FY-S1** | the record: the payload's layout, its encoder and decoder, and their cells - a round trip for every page type a split writes, a record of packed and verbatim pages mixed, 34 pages, and one cell for each refusal of FY-R2 | `wal.md` §5.2 and `payload.hpp` state the layout; no path writes the kind yet |
| **FY-S2** | the readers, then the writer: redo (unpack all, then apply), analysis, restore, the tally; `LogBtreeSplit` packs. Cells: a log cut inside a packed split replays none of it (`SortedLeafCrashTest`'s cut); a torn page of a split heals from the packed record; a second recovery lays nothing; a restore and a point-in-time recovery over a log of packed splits; the sim corpus (`scripts/sim.sh`); and a mutant for each of FY-R1 and FY-R2 killed in a single-mutant run | every reader and the writer on the new kind; `wal.md` §10 and §11a |
| **FY-S3** | the close: the suite; the interleaved A/B over FY's change on S0's cells (FY-R7); **the aim's figures on the same cells, before and after** (FY-R9): the whole log's bytes a row and the commit wait, at `group` and `strict`, the last run of each cell collecting its waits; `wal.md`'s format event (FY-R5); KG-032 rewritten | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close". If S0 does not meet FY-Q1, S1 and S2 are not opened and
S3 is the close of a measurement.

## 6. What FY does not do

- It does not change when a tree splits, how many pages a split writes, or
  the order they are written in.
- It does not build the split as an operation (P3), a page-type-aware image
  (P2), or any compression of the log beyond DH's pack.
- It does not pack the other verbatim whole pages unless FY-Q3 (b) is
  marked.
- It does not move the stream's floors, the segment size, or the checkpoint
  cadence.
- It does not take KG-033 (the image a fault-in owes), which the operator
  accepted at DH's close.
- **It does not take the var-heap's fixed length** as a source of log
  volume, or any other record kind's size (§4a). S0's by-kind table of
  scenario 5 reports every kind's share, so the next order for the log's
  size is written from figures; FY shrinks the split's and no other.
  **GA is the order for the row's part** (`workorder-ga-fixed-length-row-in-the-log.md`,
  written 2026-12-01, not opened; `raft-marks-2026-12-01.md` §12), and the
  by-kind run is one run for both (GA-R8).
- **It changes nothing in the commit path itself**: not the group commit,
  not a durability class, not when a sync is issued, not the segment roll
  (KG-040; FX-S3 on paper). The commit wait is FY's measure and it is moved
  only through the bytes a split appends.
- **It sets no figure beside PostgreSQL.** The operator's comparison is what
  prompted FY; FY's cells are KDS before and after, and a gap against
  PostgreSQL is neither measured nor promised closed here. The hold and the
  waits of scenario 5 beside PostgreSQL are FS's to read
  (`workorder-fs-hot-row-hold.md`, written, not opened).

## 7. What must be met first, and what waits for it

**Before FY**: nothing. FD is closed and its figures are the baseline; S0
needs a release build.

**FY before**: EJ, if opened - a change feed that reads rows out of a
`BTREE_SPLIT`'s page images (`instructions/v3.5.0/workorder-ej-change-feed-and-standby.md`)
reads the new kind too, and FY-S0's census names it as a reader to come.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-01

Written on worktree `fy-packed-split` from `8da8cda0c`, documents only.
Nothing built, run or measured; no item marked.

### FY-S0 landed 2026-12-02

On `wf-fy` from `ff84c287d` (`v3.5.3-286-gff84c287d`). Results:
`bench/v3.5.3/results-fy-s0-v3.5.3-286-gff84c287d.md`; driver
`tools/fy_s0.py`, tables `tools/fy_s0_report.py`; the spike
(`archive/fy-s0-v3.5.3-286-gff84c287d/spike.patch`: an arm switch, a page
role log, every kind in `SHOW META`) is not landed.

- **§1 re-read at the opening commit**: as written at `8da8cda0c`; kind 37 is
  the next unassigned kind (`record.hpp`, `kSlotFree = 36` the last).
- **The readers' census (FY-R4)**: kind 30 is read by redo
  (`src/wal/redo.cpp`), analysis (`src/wal/analysis.cpp`), a backup's log
  check (`src/server/restore.cpp`, `VerifyBackupLog`), the tally
  (`command_dispatcher.cpp`, `SHOW META`'s `wal_split_*`) and its name
  (`src/wal/record.cpp`); the tests that decode a real log's split
  (`insert_wal_test.cpp`, `sorted_leaf_crash_test.cpp`) and the codec's
  (`wal_payload_test.cpp`, `wal_redo_test.cpp`). `sim_loop_test.cpp`'s heal
  cell switches over whole-page kinds and passes a split by. No tool, script
  or `sim/` source decodes it. A reader to come: EJ's change feed (§7).
- **Hypothesis**: packing each page of a split with DH's pack takes FY-Q1's
  share off the whole log. Falsifier: scenario 5's log a row under 5 %
  smaller and the ascending insert's under 8 %, at `group`. **Confirmed**:
  25 to 28 % and 23 %; every cell 23 to 42 % at either durability; the
  split's own bytes 58 to 82 % smaller a record; no page failed to pack in
  the runs whose roles were logged (the `strict` `pack` runs; none for the
  index build).
  FD-S1's estimate (a third to a half of the split) was low.
- **The commit wait**: no change outside the run-to-run spread (the same
  pair at one core read 336 -> 1,723 us and 2,593 -> 2,116 us a commit in two
  passes); said so by FY-R10. The roll-blocked waits at four cores fell in
  both `group` passes with the rolls (one run a pair; no claim).
- **FY-Q1 met; S1 and S2 open** (FY-Q0 (b)). FY-Q2 is (a), adopted under auto
  gate (§4a).
- Overhead not measured; measured at the milestone's close.
- **A third pass** of scenario 5 at `group`, its waits windowed (the review
  found the first two passes' `sys.ash` reads covering each server's whole
  life): log a commit -27.1 % and -26.2 %, `commit.wal_flush` 65 % / 63 % of
  samples at one core and 87 % / 88 % at four (off / pack).
- **A reader the census adds**: `tools/fd_s1.py` reads the tally's
  `wal_split_*` only; once the writer packs it under-counts a split's bytes
  by kind 37's (`wal_packed_split_*`, S2's tally).
- Review (`critics-developer`): every figure matched the raw data; nine
  claims corrected (the split's fall 58 to 82 %, not 61; the role names'
  caveat; P3's gain two fifths, not a sixth; the p99 pairs; the outlier run;
  the role-logging runs' cost; the scenario 5 window's end); the driver's
  ASH read windowed, `every_core` made to refuse a short read, the report's
  bucket-0 bound fixed. Declined: folding the driver's ASH and META reads
  into `db_close.py`'s helpers - a refactor of a landed stage's tool, left
  for S3 if it reuses the driver.
- Lock: 5.5 min waited for another session's suite (0.55 min counted, the
  run's instruction counting 10 %); about 21 min of the stage's 25 spent (the
  operator's word of 2026-12-01 in the run's instruction).


### FY-S1 landed 2026-12-02

On `wf-fy` after `404307386`. **The record**: kind 37, `PACKED_BTREE_SPLIT`
(`record.hpp`), its layout in `payload.hpp` and `wal.md` §5.2 -
`[nr_pages | reserved]`, then per page `[page_id | form | reserved |
reserved16]` and the page verbatim (form 0) or a `PACKED_PAGE_IMAGE` payload
padded to the record alignment (form 1). `EncodePackedBtreeSplit` packs each
page with DH's encoder (FY-R3) and answers the payload's size; **a size of
`BtreeSplitSize(n)` is a split no page of which packs, whose payload is then
kind 30's byte for byte**, so the writer logs it as kind 30 with no second
encoding. `DecodePackedBtreeSplit` rebuilds every page into buffers of its
own and refuses, `Corruption` by name, every record that is not one encoding
of its pages (FY-R2). `DecodeSplitPages` reads either kind. No path writes
kind 37 yet.

- Cells (`wal_payload_test.cpp`): a round trip of every page type a split
  writes through the record envelope; packed and verbatim pages mixed; a
  split that packs no page equal to kind 30's payload; 34 pages of every
  density over 20 rounds, never longer than kind 30's (FY-R6); one refusal
  each of FY-R2's list, the padding inside a packed entry and a cut packed
  prefix included; kind 37 pinned.
- Review (`critics-developer`): no correctness bug (the output sizing for the
  last entry, the packer's stray byte, the decoder's subtractions checked).
  Taken: the encoder answers a size and the second encoding of a split that
  packs nothing goes (the struct `PackedSplitEncoding` deleted); one
  `AlignToRecord` in `record.hpp` for the two copies; the entry's name built
  only on a refusal; four cells (padding, cut prefix, the verbatim-read
  refusal named, the kind 30 equivalence). Declined: a shared count-check
  helper for kinds 30 and 37 - two two-line checks, each naming its own
  record.
- Suite: `ctest -LE bs-nightly -j4` on these build inputs, 5,800 of 5,800
  passed (5 disabled or skipped as at the base), 224 s.
- Overhead not measured; measured at the milestone's close.

### FY-S2 landed 2026-12-02

On `wf-fy` after `158fab767`. **Every split is logged packed where a page
packs**: `storage::LogBtreeSplit` encodes into a kind-30-sized buffer and
logs kind 37 when the size is below `BtreeSplitSize(n)`, else kind 30 with
the same bytes - one encoding, no second pass. **Every reader takes either
kind through `DecodeSplitPages`** (FY-R4): analysis, redo, and the restore's
backup-log check; the tally counts `wal_packed_split_records` /
`wal_packed_split_bytes` (`wal.md` §13). A reader search over `src`,
`include`, `sim`, `tools` and `contrib` found no other decoder of a split
(the incremental backup's page table and the stamp audit read no payload).
`wal.md` §5.2, §10 (the format event: an older build refuses kind 37 at
redo, naming it UNKNOWN), §11a and §13.

- Cells: a log cut inside a packed split replays none of it
  (`SortedLeafCrashTest`'s two cuts, each asserted to fall in a kind 37); a
  packed split replays every page and analysis dirties each; a packed split
  one of whose pages does not decode is refused and changes no page, the
  pages before the bad one included (FY-R2); a torn page heals from a packed
  split and a second recovery lays nothing; a base backup's log and a
  point-in-time window each carry packed splits and restore to their rows
  (`backup_archive_test.cpp`); the two new `SHOW META` keys pinned.
- Mutants, single-mutant run: FY-R1 (a verbatim page one byte short; a packed
  page's padding left as the packer left it) and FY-R2 (a record that packs no
  page accepted; an entry's reserved fields unchecked), 4 of 4 killed.
- Sim corpus (`scripts/sim.sh 4`, `build-release`): 291 runs, 0 failures,
  the multi-core smoke included.
- Review (`critics-developer`): no engine bug; every split reader reached.
  Applied by the reviewer: the live-log scan in the backup cell opens
  read-only; a lost separator in `wal.md` §13. Taken from its proposals: the
  new meta keys pinned; `tools/fd_s1.py` counts both split kinds (S0 named it
  a reader that under-counts once the writer packs); the redo cells read the
  page header and packed-prefix offsets by name; §5.2 no longer says "every
  split". Declined: analysis reading only the page ids of a packed split -
  its full decode is the FY-R2 refusal by name the refusal cell rests on, and
  its mount cost is unmeasured.
- Suite: `ctest -LE bs-nightly -j4` on these build inputs, 5,803 of 5,803
  passed (5 disabled or skipped as at the base), 207 s.
- Overhead not measured; measured at the milestone's close.

### FY-S3 landed 2026-12-02 - FY closed

On `wf-fy` at `933b34aa0` (`v3.5.3-289-g933b34aa0`) against the base
`ff84c287d`. **The close's A/B** (`bench/v3.5.3/results-fy-close-v3.5.3-289-g933b34aa0.md`):
two `build-release` servers pinned to CPUs 0-7, three passes interleaving
the arms in every cell of S0's (`tools/fy_s0.py --bin-off`, tables
`tools/fy_s3_report.py`), under one `mlock measure` that did not wait, 21 min
22 s.

- FY-R9, the whole log a row: 0.592 to 0.776 of the base in every cell and
  pass (medians: the index build 0.669, the ascending insert 0.676 at
  `strict` and 0.766 at `group`, the random insert 0.669-0.686, wide rows
  0.596-0.661, scenario 5 0.730-0.745 at one and four cores); a split record
  from about 24,660 bytes to medians of 4,188-10,193. The commit wait: median
  ratios 0.753 to 1.087, in eight cells a cell's three ratios on both sides
  of 1, in three all below it, in none all above - FY-R10: the saving is in
  the log's bytes, and this A/B does not resolve one in the commit wait.
- FY-R7, throughput and client p99: no cell's median regresses outside its
  spread (the lowest median, AI `group`'s 0.922, has passes 0.727-1.133). The
  spread is wide (0.38 to 2.66 on a host at load 5; a cell's three span 0.24
  or more in every cell but RI `strict`'s 0.04), so outside that cell a
  regression of a quarter or more could go unseen; S0's per-page pack time
  is the finer bound.
- Waits (ASH, every pass, the last quoted): the same classes in both arms
  but single `sysio.checkpoint` samples; `group` loads wait in
  `commit.wal_flush`; `strict` loads are on CPU to ASH, whose sampler runs
  at reactor turn boundaries, while the wait statistics count the inline
  sync as `commit.wal_flush`.
- FY-R5's format event is `wal.md` §10 (S2). KG-032 rewritten. CLAUDE.md's
  WAL row carries the packed split.
- Suite: the close's build inputs are S2's (`933b34aa0`, 5,803 of 5,803);
  S3 changed `tools/` and documents only.
- Review (`critics-developer`): the A/B sound and every tabled figure
  recomputed from the archive. Applied by the reviewer: the per-pass ratios
  paired by pass index, not list position; the archive's `.gz` read; the
  prose brought to the data (the lowest ratio 0.592, not 0.596; the commit
  wait "not resolved", not "unchanged"; a `strict` sync is a
  `commit.wal_flush` wait the 10 Hz ASH does not catch, not a missing
  event; the spread's real width; IB's time ratio kept apart). Taken from
  its proposals: FY-R9's commit-wait p50/p95/p99 and roll-blocked tallies
  tabled; `arm_env`'s argument required; the budget's source named.
  Declined: one `figures()` shared by the S0 and S3 reports (two one-off
  tables), and alternating the arms' order a pass (disclosed instead; the
  measurement is spent).
- No superblock move (FY-Q2 (a)), so no `y` raised.
