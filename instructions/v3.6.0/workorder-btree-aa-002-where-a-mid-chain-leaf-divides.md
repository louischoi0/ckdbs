# Work order BTREE-AA-002 - where a mid-chain leaf divides: KG-518's two-group reading counted, and a cut that turns scenario 5's divisions into appends priced before any build

Status: **WRITTEN 2026-12-04, not opened** (`raft-marks-2026-12-04.md`
§12), on the operator's words, given in Korean and rendered here: to CLA's
answer naming what BTREE-AA-001's close left - KG-518 (the median division
of a mid-chain leaf as scenario 5's split source) and KG-519 (a division's
parent imaged whole) - *"Of the two, write first the one that is cheaper
and will finish quickly. And make the Q2 bar 2 %."* This is KG-518's.
Written by CLA in a claude.ai session on `btree-aa-002-mid-chain-cut`, a
branch of the session's clone, from `f745a9bd8` (`origin/dev`), documents
only. **Nothing was built, run or measured.** §1 is read in the tree at
`f745a9bd8`; every figure is quoted from the file named beside it. Inside
this file `S0`, `R1`, `Q1` are `BTREE-AA-002-S0`, `-R1`, `-Q1`.

**Follows BTREE-AA-001** (`docs/rules/rule-document-ids.md` §2.3: an order
taking up what a milestone's close left open). **What BTREE-AA-001 left to
it**: its S0 refuted H1 - the split bytes are median divisions of mid-chain
leaves, not appends - and its close entered that finding, with an
unverified cause and the count that would refute it, as KG-518, "a new
order's" (`btree-aa-001-s0-census.md` §3, §4). Changing where a leaf
divides was outside BTREE-AA-001 (its §7); it is this order's whole scope.

**Why this one first** `[design]`: it needs **no record format event** -
the division's record stays today's images, only which keys go to which
page changes - so it waits for no open format event (WAL-AB-001,
WAL-AC-001, WAL-AE-001), and its S0 is a counter in a spike and its S1 a
one-line cut behind a spike switch. KG-519's B2 is a new record kind with a
`[quiet-wrong]` proof and a torn-page obligation. And this order goes first
on its own merit: if a cut turns divisions into appends, B2's bytes shrink
with them and BTREE-AA-001's B1 (appends logged as their changes) gains
the volume it lacked.

**Exploratory, measurement first.** A count (S0) and a priced spike (S1)
before any build.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `f745a9bd8`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified; `[quiet-wrong]` where a
wrong choice turns a correct answer into a wrong one with no error.

Related: `docs/spec/heap-and-tuple.md` §4.1; `docs/spec/wal.md` §10;
`docs/spec/sys-views.md` (`leaf_divisions`);
`instructions/v3.6.0/workorder-btree-aa-001-split-logged-as-what-it-changed.md`;
`instructions/v3.6.0/btree-aa-001-s0-census.md`;
`bench/v3.6.9/results-btree-aa-001-s0-v3.6.9-14-g7005d128a.md` and its
archive's `spike.patch`; `instructions/v3.0.0/raft-marks-2026-10-07.md`
§17 (BD-Q11); `docs/inflight/known-gaps.md` KG-518, KG-519;
`tools/eqbench/src/scenarios/s5_orderentry.rs`.

## 0. What BTREE-AA-002 is

`[measured]` In scenario 5's mix (`results-btree-aa-001-s0-...md` §1, §3;
`DEV-ASIS`, `group`):

| cell | whole log B / commit | divisions | division B (of split B) | division B of the whole log `[design]`, from the same row | new leaf / old leaf / parent, mean packed B |
|---|---|---|---|---|---|
| `S5_1` | 5,525 | 6,405 | 46,816,296 (87.9 %) | 19.5 % | 1,594 / 1,606 / 4,025 |
| `S5_4` | 5,719 | 13,681 | 102,721,392 (89.5 %) | 19.2 % | 1,600 / 1,619 / 4,202 |

Both halves pack to the same mean: the median cut. Each division leaves two
half-full leaves.

`[assumed]` (KG-518, census §3): scenario 5's keys are grouped -
`s5_orders` by `district*10000000 + o_id`, `s5_order_lines` by
`order*100 + number`, `s5_new_orders` by the order's key
(`s5_orderentry.rs:16-18`) - and a district's newest key sorts below the
next district's lowest key in the same leaf. The new key lands inside the
leaf, not above it, so the leaf divides at the median instead of taking an
append split, and the next district's keys ride in the right half. The
next fill of the same district then divides again.

**In one line**: count whether scenario 5's divisions are leaves holding
two key groups; if they are, price - in a spike, on the whole log a
commit - a cut that leaves the incoming key on top of the old leaf and moves
the next group out, so the group's later keys take the append split; build
it only if it takes at least 2 % off scenario 5's whole log a commit.

## 1. The tree as read `[source-read]`, at `f745a9bd8`

- **The append split** takes an id above every key a full leaf holds, on
  any leaf, rightmost or not; it moves nothing (`btree.cpp:855-861`,
  `heap-and-tuple.md:336`).
- **The division** takes an id that sorts inside a full leaf. It merges
  the leaf's keyed versions with the incoming one in key order
  (`btree.cpp:900-925`) and cuts once (`:930-946`): **the rightmost leaf**
  (`old_next == kInvalidPageId`) at the insertion point where
  `incoming_at > 0` and the moving half fits one leaf (`FitOneLeaf`,
  `:778`) - BD-Q11 (a) (`raft-marks-2026-10-07.md` §17); **every other
  leaf at the median** (`:945`). The spec states the same
  (`heap-and-tuple.md:231`).
- **What any cut keeps** (`heap-and-tuple.md:228-230`, `btree.cpp:970-980`):
  the old leaf keeps its `min_key` (invariant 2); the new leaf's `min_key`
  is `merged[cut].key`, the smallest key moved (invariant 3); the old leaf
  is rebuilt and its `page_epoch` set one past (§3.1a's pairing rule).
  `[design]` Neither argument uses where the cut is, only that
  `0 < cut < merged.size()` and that each half fits one leaf.
- **The record**: a division is one `PACKED_BTREE_SPLIT` imaging the old
  leaf, the new leaf and every written ancestor (`wal.md` §10); redo lays
  the images. **The cut is not in the record**: redo never recomputes it.
- **Counters**: `leaf_divisions` per relation and index
  (`sys-views.md:530-531`) counts divisions and no append; BTREE-AA-001's
  spike (`archive/btree-aa-001-s0-v3.6.9-14-g7005d128a/spike.patch`, never
  landed) counts split records by shape and role and sizes B1 for each
  append. Nothing counts the key groups a divided leaf holds.

## 2. The candidates `[design]`

All three keep the rightmost leaf's rule (BD-Q11 (a)) and the median's
fallbacks; they differ only on a leaf with a right sibling.

- **C0 - today**: the median.
- **C1 - the insertion point, as on the rightmost leaf**: `cut =
  incoming_at` where `incoming_at > 0` and the moving half fits; the
  incoming key opens the new leaf with every key above it. The old leaf
  stays full. The group's next key sorts above the separator into the new
  leaf, below the next group's keys there: still a division, but each
  leaves one full leaf behind rather than two half-full.
- **C2 - just above the incoming key**: `cut = incoming_at + 1` where
  `incoming_at + 1 < merged.size()` and both halves fit; the incoming key
  stays as the old leaf's top key and every key above it moves. The
  separator becomes the next group's lowest key, so **the group's next key
  sorts above everything in the old leaf and takes the append split**, and
  the appends after it fill their new leaves whole.

`[assumed]` C2 is the one expected to move the volume: after one division
per group boundary, a group's growth is appends. The risk is BD-Q11's own
reason in the other direction: an id arriving out of order at
`cores > 1` lands below the full old leaf's top and divides it again.
Hence one core and four.

**What it does not propose**: any change to a split's record, to the
append split, to the rightmost leaf's rule, to an internal node's division
(`PromoteSeparator`), to a compaction, to a secondary index's division
(`src/storage/index/index_tree.cpp`), or to scenario 5's keys.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | **Most of scenario 5's mid-chain divisions are of a leaf holding two key groups**, with the incoming key the top of its own group (KG-518's reading) | S0 counts such divisions under half of the mid-chain divisions in either of `S5_1`, `S5_4`; the order then closes after S0, KG-518 restated with the count, and S1 is not opened |
| H2 | **Under C2 (or C1), scenario 5's whole log a commit is at least 2 % smaller** than under C0 (Q2) | S1 reads both C1 and C2 under 2 % at one core or at four |
| H3 | The cut costs nothing elsewhere: the commit wait, throughput and the server's CPU a commit do not rise, the clustered relations' leaf pages do not grow, and the insert cells `AI`, `RI` do not read worse | S1 or S3 reads any of these above C0 outside the A/A spread |
| H4 | **No answer changes** `[quiet-wrong]`: a cut anywhere in `(0, merged.size())` with both halves fitting keeps invariants 2 to 4 and today's epoch rule, and the record and redo are untouched | S2's argument finds a reader (descent, a range scan, a Waystone trail, a Cabin hint, a purge, a restore) that depends on the median |

## 4. Rules

- **R1. Measure before building.** S1 opens only on S0's reading of H1; S2
  only on S1's reading against Q2 and the operator's own word on Q3.
- **R2. No record format moves.** A candidate that needs a new record kind
  or a field is out of this order.
- **R3. Invariants 2, 3 and 4 and the epoch rule hold for every cut**
  (`heap-and-tuple.md` §4.1); the cut is only ever `0 < cut <
  merged.size()` with both halves passing `FitOneLeaf`, else the median as
  today.
- **R4. Judged by the whole log a commit** in scenario 5 (GA-R2's form),
  then the split records and bytes by shape, the clustered relations' leaf
  pages, the commit wait, throughput and the server's CPU a commit; the last
  run of a repeated cell collects its waits through ASH.
- **R5. Zero overhead at one core**: the cut is one comparison on a path
  that already divides; S3 reads one core.
- **R6. No `[quiet-wrong]` item is adopted on a standing go-ahead**: Q3 and
  H4's argument are the operator's own marks.
- **R7. The method is the operator's** (`CLAUDE.md`, Working Rules).
- **R8. The budget**: 25 minutes a stage, 80 the close (`CLAUDE.md`).
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`.

## 5. Items for the operator (BTREE-AA-002-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 and S1, then a stop for Q3 | (b) S0 only; (c) whole, if S1 meets Q2 and Q3 is marked | |
| Q1 | What S0 counts, and how. | BTREE-AA-001's spike rebased, plus, at each division of a leaf with a right sibling, by relation: the groups the merged run holds (key div 10^9 for `s5_order_lines`, div 10^7 for `s5_orders` and `s5_new_orders`, div 10^5 for `s5_customers`, the others as one group), whether the incoming key is its group's top in the run, and `incoming_at` against `merged.size()`. Cells `S5_1`, `S5_4` (`group`), `AI`, `RI` beside them, as BTREE-AA-001-S0's; method `DEV-ASIS` - the question is bytes and counts, which no device setting moves | (b) scenario 5 only | |
| Q2 | What saving opens the build. | **2 % of scenario 5's whole log a commit, at one core and at four** | - | **(a) 2 %** `[operator]`, 2026-12-04: *"make the Q2 bar 2 %"* (§12 of the day's marks). `[design]`: BTREE-AA-001's 5 % is not moved by this mark; its B1 would miss 2 % too (0.36 to 0.55 %) |
| Q3 `[quiet-wrong]` | Which cut is built, and BD-Q11 restated for it. | the candidate S1 reads best on the whole log, if it meets Q2 and H3; BD-Q11 (a) restated as "the rightmost leaf at the insertion point; any other leaf as Q3 names" | (b) none: the order closes after S1 | |
| Q4 | Whether S1 also sizes BTREE-AA-001's B1 under C2. | yes, the spike's B1 sizing kept on, so the appends C2 makes are priced for a later B1 - no B1 is built here | (b) no | |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | §1 re-read at the opening commit; Q1's count from a spike that is not landed; H1 answered; a stop if H1 is refuted | `instructions/v3.6.0/btree-aa-002-s0-census.md`; `bench/<version>/results-btree-aa-002-s0-<describe>.md` |
| **S1** | C1 and C2 behind a spike switch (an environment variable read once at start, in the spike build only), C0 the same binary with the switch off; arms interleaved with an A/A, cells as S0's, one core and four; H2 and H3 answered on the whole log a commit, split records and bytes by shape, leaf pages, and (informational under `DEV-ASIS`) the commit wait, throughput and CPU; B1 sized under C2 if Q4 (a). A stop for Q3 | `bench/<version>/results-btree-aa-002-s1-<describe>.md` |
| **S2** | the build of Q3's cut: `btree.cpp`'s cut and its comment, `heap-and-tuple.md` §4.1, H4's argument written; cells: each cut rule on a constructed leaf (two groups, the incoming at a group's top, at the run's top, at slot 0, a moving half that does not fit), invariants 2 and 3 and the epoch checked after each, a range scan across the cut, the crash rig cut at the division; the suite | code; `heap-and-tuple.md` §4.1; the raft mark restating BD-Q11 |
| **S3** | the close: the opening commit against the closing one, interleaved with A/A, `group` and `strict`, one core and four, scenario 5 and the insert cells (H2, H3, R5); KG-518 struck or restated; KG-519 restated with the divisions that remain | `bench/<version>/results-btree-aa-002-s3-<describe>.md`; `known-gaps.md` |

`[PROPOSED]` tag groups: {S0, S1}, {S2, S3}; none from `dev`
(`rule-dev-branch.md` rule 6).

`[design]` Size: S0 and S1 are one spike (BTREE-AA-001's, rebased, plus a
counter and a switch) and about 30 minutes of runs together; S2 is one cut
expression, its comment, one spec paragraph and its cells.

## 7. What BTREE-AA-002 does not do

- Change a split's record, the append split, a compaction, an internal
  node's division, or a secondary index's division.
- Change the rightmost leaf's rule (BD-Q11 (a)).
- Build B1 or B2 (BTREE-AA-001's; KG-519's).
- Change scenario 5's keys or the write fetch's image.

## 8. What must be met first, and what waits for it

- Nothing blocks S0 or S1: no engine code lands in either.
- S2 changes no format and waits for no format event; it waits for Q3.
- KG-519's order, if written, reads the divisions this order leaves.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-04

Written on `btree-aa-002-mid-chain-cut` from `f745a9bd8`, documents only.
§1 read at `f745a9bd8`; BTREE-AA-001-S0's results file and census are
quoted for every figure and nothing was run for this order.
