# Work order BTREE-AA-001 - where scenario 5's splits come from, and a split logged as what it changed: an append split's link and separator in place of three whole pages

Status: **CLOSED NARROW 2026-12-04 at S0.** Opened in workflow mode on
`wf-btree-aa-001` from `7005d128a`, runner run 1796358793697 (auto gate);
**S0 landed, H1 refuted**; S1, S2 and S3 not opened, nothing built; the
close (S4, narrowed) in runner run 1796360220052 wrote KG-518 and KG-519
and moved no spec (§9). Written 2026-12-04 (`raft-marks-2026-12-04.md` §2),
on the operator's words, given in Korean and rendered here: to CLA's answer
listing where the log could shrink besides the deltas - (1) the page images
against the checkpoint cadence, (2) where the splits come from, (3) the
undo append's logging and the record envelope - *"Write the milestones in
that order, then push."* This is step 2. Written by CLA in a claude.ai
session on `wal-log-volume-orders`, a branch of the session's clone, from
`887763b5` (`origin/dev`), documents only. **Nothing was built, run or
measured.** §1 is read in the tree at `887763b5`; every figure is quoted
from the file named beside it. Inside this file `S0`, `R1`, `Q1` are
`BTREE-AA-001-S0`, `-R1`, `-Q1`.

**Follows FY** (`instructions/v3.6.0/workorder-fy-packed-split.md`), under
`docs/rules/rule-document-ids.md` §3: a follow-up to a two-letter order is
a new id at `001`. **What FY left to it**: FY packed every page of a split
in its one record and laid P3 - the split as an operation - on paper only,
"a new order's, on the operator's word" (FY-Q4 (a)). This order reads where
the splits come from first, and narrows P3 to the one shape that moves no
row. **The category `BTREE` is new**; this commit adds its row to
`rule-document-ids.md` §4.

**Exploratory, measurement first.** A census (S0) before a proof (S1),
before any build.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `887763b5`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified; `[quiet-wrong]` where a
wrong choice turns a correct answer into a wrong one with no error.

Related: `docs/spec/heap-and-tuple.md` §4.1, §5; `docs/spec/wal.md` §5.2,
§8, §9, §10; `docs/spec/sys-views.md` (`leaf_divisions`);
`instructions/v3.6.0/workorder-fy-packed-split.md` (P1, P2, P3);
`bench/v3.5.3/results-fy-s0-v3.5.3-286-gff84c287d.md`;
`bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md`;
`tools/eqbench/src/scenarios/s5_orderentry.rs`.

## 0. What BTREE-AA-001 is

`[measured]` After FY and GA, splits are **1,204 to 1,231 B a commit** in
scenario 5, about a fifth of the whole log (`results-ga-close-...md`, "By
class"; the whole log 5,626 to 5,976 B). A packed split record is 6,862 to
7,167 B there (`results-fy-s0-...md`, the table), against PostgreSQL's
splits at 3.0 % of its log (`results-ga-s0-v3.5.3-298-gd5eb5e2e4.md`).

`[measured]` **Most of a split's bytes are the pages it held, not the page
it created.** FY-S0's roles (scenario 5, `strict`, `pack`): the envelope's
page - the created leaf, by FY's own caveat - packs to a mean of 973 to
1,122 B; the held pages - the old leaf and the parent - to 2,840 to 2,859 B
each, about 1.9 of them a split (18,625 against 9,925 at one core;
23,198 against 12,339 at four).

`[source-read]` **An append split changes the old leaf by one link.** An id
above every key a full leaf holds takes the append split, which moves no
row (`src/storage/btree/btree.cpp:859-860`): it creates a leaf holding the
row (`:1222-1249`), promotes the separator into the parent
(`PromoteSeparator`, `:1277`), and writes the old leaf's
`next_page_id` (`:1290`). Then every page - the new leaf, each written
ancestor and the old leaf - is imaged whole into the one record
(`:1292-1297`; `include/kds/storage/log_page_image.hpp:77-122`). The old
leaf's whole packed image carries a 4-byte change, and the parent's carries
one separator entry.

`[source-read]` Scenario 5's keys make such splits likely: every relation
but `s5_history` is a btree keyed by a flat `int64` the client computes,
and the growing ones are keyed per district - `s5_orders` by
`district*10000000 + o_id`, `s5_order_lines` by `order*100 + number`,
`s5_new_orders` by the order's key (`s5_orderentry.rs:9-19`) - so each
district's newest leaf grows at its own upper end, mid-chain.
`[assumed]` That most of scenario 5's splits are such appends is not read;
`leaf_divisions` counts divisions only and "counts no append"
(`docs/spec/sys-views.md:530-531`, `:1066`).

**In one line**: read which relation and which shape each split is, and if
append splits carry the bytes, log one as its new leaf, its separator and
its link - one record still, replayed whole - behind a proof that redo over
the held pages' prior bytes yields today's pages.

## 1. The tree as read `[source-read]`, at `887763b5`

- **Three shapes reach the split record**: an append split, a leaf
  division (median cut, or the insertion point on the rightmost leaf,
  `btree.cpp:862-869`, `:932-933`), and a compaction of a leaf with
  retired slots, logged as one image (`:786-800`). An internal node grows
  by a right-split that moves nothing where the separator sorts above every
  entry, else divides (`:659-685`).
- **The record**: `storage::LogBtreeSplit` images every page the split
  wrote, the anchor too where a root grew, into one `PACKED_BTREE_SPLIT`
  (37) or `BTREE_SPLIT` (30), and stamps each (`log_page_image.hpp:46-122`).
  **One record is what makes a split replay whole or not at all** (BD-R12;
  the order of the two publishing writes, separator before link, H9, is
  argued at `btree.cpp:1251-1276`).
- **Redo** lays each page of a split as an image through its own page-LSN
  gate and the heal of a torn page (`wal.md` §10, FY).
- **The write fetch's image**: a frame owes one from its fault-in and every
  writeback copy (`wal.md` §8). `[assumed]` A held page whose write fetch
  paid an image and which the split then images again pays twice in one
  interval; S0 counts it.
- **Counters**: `leaf_divisions` and `leaf_compactions` per relation and
  index (`sys-views.md:530-531`); `SHOW META`'s by-kind tally of split
  records and bytes (FY-S0's print). No counter names an append or a role.

## 2. The candidates `[design]`

**B0 - today's record**, the control.

**B1 - an append split as its changes.** For an append split only, one
record - a new kind - carries: the new leaf as today's packed image (it is
a created page, and its image is small); for each written ancestor, the
separator inserted (key, child, the slot it took) where the ancestor took
the right-split that moves nothing or a plain insert, and its packed image
where it divided; the old leaf's new `next_page_id`; and the anchor's image
where a root grew. Redo applies each part through its page's own LSN gate,
in the record's order, all or nothing as today.

**B2 - a division as an operation** (FY's P3): on paper only, as FY left
it; its record would be about 64 B and the row, and its obligation the
largest (the division's code frozen as a format, a torn leaf with no record
to heal from).

**What it does not propose**: any change to where a leaf divides or to the
H9 order, to a division's or a compaction's record, to a secondary index's
split (`src/storage/index/index_tree.cpp`) unless S0 shows its share
calls for it (Q1), to the write fetch's image.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | Most of scenario 5's split bytes are append splits | S0's census reads appends under half the split bytes; the order then closes after S0 with the census, and B1 is not built |
| H2 | Under B1 an append split's record is under a fifth of today's packed record in scenario 5 | S0's spike reads it above |
| H3 | **Redo of a B1 record yields, byte for byte, the pages today's record yields** `[quiet-wrong]`: the old leaf and each ancestor redo meets are exactly the pages the split read, because every change to them between their last image and the split is a record stamped on them | S1's proof finds an order of records - a torn page's heal, a compaction, a division of the same ancestor, a catalog anchor's growth, a restore over an incremental chain, two splits under one parent in one checkpoint interval - under which a page differs |
| H4 | The saving shows in the whole log a commit (GA-R2's form), and the commit wait and the server's CPU a commit do not rise | S3 reads the log inside the A/A spread, or either above it |
| H5 | A statement that splits by division or compaction, and a split that falls back to B0, pay nothing | any such cell reads above A outside the floor |

## 4. Rules

- **R1. Measure before building.** S1 opens only on S0's reading and the
  operator's word (Q0, Q2).
- **R2. One record, whole or not at all** (BD-R12): B1 is one record whose
  every part is applied or none is; the H9 order of the two publishing
  writes is unchanged.
- **R3. Byte for byte** `[quiet-wrong]`: after redo every page is the page
  today's record would have laid, for every order H3 lists. The proof
  comes before the code.
- **R4. A part that cannot be applied ends recovery by name and changes no
  page**: a separator whose slot the ancestor cannot take, a link onto a
  page that is not a leaf, a payload that is not exactly one encoding.
- **R5. The format event is its own item**: a new record kind beside 30
  and 37; this build reads every older kind; an older build refuses the new
  one at redo by name, as FY's kind 37 is refused (`wal.md` §10); what a
  backup or PITR over it needs. Not while another format event is open
  (§8).
- **R6. Never longer**: a split whose B1 record is not shorter than B0's is
  logged as B0.
- **R7. Judged by the whole log a commit** (GA-R2), then the commit wait,
  throughput and the server's CPU a commit; the last run of a repeated
  cell collects its waits through ASH.
- **R8. No `[quiet-wrong]` item is adopted on a standing go-ahead**: Q3 and
  the proof's acceptance are the operator's own marks.
- **R9. The method is the operator's** (`CLAUDE.md`, Working Rules).
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants
  (2, 3 and 4 above all), `docs/rules/rules.md`, `bench/README.md`.

## 5. Items for the operator (BTREE-AA-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 only: the census and a spike that is not landed, then a stop | (b) through S1's proof; (c) whole, if S0 meets Q2 | **(c)** `[operator]`, the runner's prompt of run 1796358793697 (2026-12-04): "the whole milestone, every stage ... in the order's written order"; R1 still holds - S1 opens only on S0's reading against Q2. S0 refuted H1, so per §3 the order closes after S0 (`btree-aa-001-s0-census.md` §4) |
| Q1 | What S0 counts. | every split record of scenario 5 at one core and four, `group`, by relation or index, by shape (append, division, compaction, internal right-split, internal division, root growth) and by page role with its packed bytes; FY-S0's ascending and random insert cells beside it; whether a held page also paid a write-fetch image in the same interval | (b) scenario 5 only | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796358793697), at S0's opening; by relation for clustered trees, secondary-index splits as one class (the spike reads no index oid); Method `DEV-ASIS`, CLA's proposal, adopted under auto gate (runner run 1796358793697); the method is the operator's to revisit (R9) |
| Q2 | What saving opens the build. | B1 is built if S0's spike shows the whole log a commit at least 5 % smaller in scenario 5 - FY-Q1's bar for the split, kept | (b) GB-R5's 1 %; (c) another number, the operator's | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796358793697), at S0's opening. S0 read 0.36 to 0.55 %: missed (it would miss (b)'s 1 % too) |
| Q3 `[quiet-wrong]` | Whether a B1 part lets redo check the page it is applied to. | each ancestor's part carries the separator it expects at the slot below and the old leaf's part its prior `next_page_id`; redo compares and refuses by name | (b) no check: the page-LSN gate and S1's proof | |
| Q4 | B2. | stays on paper | (b) S0's spike prices it beside B1 | |
| Q5 | The format event. | one new record kind, after WAL-AB-001's close and not with WAL-AC-001's open | (b) landed with WAL-AC-001's or WAL-AE-001's format event, as one | |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | §1 re-read at the opening commit; the census of Q1 from a spike that is not landed; B1's record built in the spike beside each append split and its bytes counted, not logged; H1 and H2 answered; a stop | `instructions/v3.6.0/btree-aa-001-s0-census.md`; `bench/<version>/results-btree-aa-001-s0-<describe>.md` |
| **S1** | the proof of H3 and R3, record order by record order; B1's layout, its checks (Q3), its fallback (R6) and its refusals (R4). A stop for Q3 and the proof's mark | `instructions/v3.6.0/btree-aa-001-s1-proof.md` |
| **S2** | the build: the codec, the append split's writer, redo's applier, the kind's name and tally, the format event (R5). Cells: every append shape rebuilt byte for byte against B0's pages; the crash rig cut at every record; a torn old leaf and a torn parent healed from their images and then applied; two appends under one parent in one interval; a root growth; the checks' mismatches refused by name; a split that falls back | code; `wal.md` §5.2, §10; `heap-and-tuple.md` §5 |
| **S3** | the opening commit against the closing one, interleaved with A/A, `group` and `strict`, one core and four, scenario 5 and the insert cells; H4 and H5 answered | `bench/<version>/results-btree-aa-001-s3-<describe>.md` |
| **S4** | the close: `wal.md` and `heap-and-tuple.md` stating what an append split logs, KG entries for what S0 found unbuilt, a sys counter for appends if S0 showed one is needed (its own item) | specs, `known-gaps.md` |

`[PROPOSED]` tag groups, fixed here before a stage lands: {S0, S1},
{S2, S3}, the close.

## 7. What BTREE-AA-001 does not do

- Change where a leaf divides, the H9 order, or the split's holds.
- Log a division or a compaction any other way (B2 stays on paper).
- Change the write fetch's image (WAL-AD-001 reads its volume).
- Change the key layout of scenario 5 or of any relation.

## 8. What must be met first, and what waits for it

- Nothing blocks S0 and S1: no engine code lands in either.
- **S2 is a format event and waits** for WAL-AB-001's close and for any
  other open format event (WAL-AC-001's, WAL-AE-001's) unless Q5 (b)
  merges them.
- FY is closed; its P3 stays its own paper.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-04

Written on `wal-log-volume-orders` from `887763b5`, documents only. §1 read
at `887763b5`; FY-S0's, GA-S0's and GA's close results files are quoted
for every figure and nothing was run for this order.

### BTREE-AA-001-S0 landed 2026-12-04

[refuted] H1, on `wf-btree-aa-001` from `7005d128a`
(`v3.6.9-14-g7005d128a`), runner run 1796358793697 (auto gate). Census
`btree-aa-001-s0-census.md`; results
`bench/v3.6.9/results-btree-aa-001-s0-v3.6.9-14-g7005d128a.md`
(`DEV-ASIS`, `group`, cells `S5_1`, `S5_4`, `AI`, `RI`; `strict` cut). In
scenario 5's mix, **append splits carry 1.8 to 2.6 % of the split bytes and
median divisions of mid-chain leaves 87.9 to 89.5 %**. The appends are the
load's: `s5_order_lines` divides 5,845 and 12,444 times over the process.

[verified] H2, same run and files: B1 would log an append split in 0.040 to
0.057 of B0's bytes, and R6 never fired. **But it saves 0.36 to 0.55 % of
scenario 5's whole log, so Q2's 5 % bar is missed.** Re-plan, by §3's H1
row: **S1, S2 and S3 are not opened; the order closes after S0**. The close
(S4, narrowed) moves no spec and writes `known-gaps.md` entries for the
median division of a mid-chain leaf as scenario 5's main split source and
for the parent imaged whole in every split (census §4). Q3, Q4 and Q5 stay
unmarked, as nothing needs them. Q0, Q1 and Q2 are marked. The spike
(`bench/v3.6.9/archive/btree-aa-001-s0-v3.6.9-14-g7005d128a/spike.patch`)
was not landed.

[verified] S0's gates: critics-developer, two passes. The first pass, on
the spike after the first run, made two count fixes, both applied and
re-run: heap page growth no longer counted as an index split, and a pure
duplicate image told apart from a heal base. The second fix turned the
first pass's 8 to 10 % "imaged twice" into about 0.1 %. Rejected:
re-packing removal and two cosmetic cuts. The second pass, on the landing
documents, corrected four figures and three citation bounds (census §6).
**Suite not executed**: no build input
changed; the stage lands documents and `tools/` scripts, which the suite
neither builds nor runs. The last green run is 5902/5902 at `906f9f021`,
whose build inputs are `7005d128a`'s (`git diff --stat` empty over `src`,
`include`, `tests`, `CMakeLists.txt`). Overhead not measured; measured at
the milestone's close.

### BTREE-AA-001 closed narrow 2026-12-04 (S4, narrowed)

[verified] The close, on `wf-btree-aa-001` at `95109b395` (`origin/dev`
fast-forwarded in, bringing WAL-AE-001-S2), runner run 1796360220052 (auto
gate). Narrowed per §3's H1 row: **no spec moves**, since nothing was built;
`docs/inflight/known-gaps.md` gains **KG-518** (median divisions of mid-chain
leaves carry scenario 5's split bytes, with the census's district-boundary
reading as `[assumed]` and its falsifier) and **KG-519** (a leaf split's
record images the parent whole; B2 on paper), each registered in
`instructions/v3.5.0/known-gaps-coverage.md` §4. **No sys counter for
appends**: S4's row makes it its own item if S0 showed one needed, and S0
needed the spike's shape counters, not a permanent one - CLA's proposal,
adopted under auto gate (runner run 1796360220052). Q3, Q4 and Q5 stay
unmarked.

[verified] Gates. critics-developer on the close documents: five fixes
applied (the two coverage rows; the verified-at commit `7005d128a`, not the
census's landing commit; KG-519's citation moved to `PromoteSeparator`,
`btree.cpp:651-653`, from the append path; KG-519's title narrowed to a
leaf split, as a compaction and a heap growth image no parent; the median
cut stated as inferred from the halves' sizes). Three cuts applied: KG-238
cited for the uncounted cut, the cut rule cited by `heap-and-tuple.md` §4.1
rather than by code line, KG-032 cited beside KG-519. Rejected: moving
KG-518 beside KG-238 (it would separate it from KG-519, and the file allows
either place), and trimming the S0 figures from the `index.md` and
`milestones.md` rows (the house pattern of GD's and GF's rows). **Suite
5908/5908** at `95109b395` (`ctest -LE bs-nightly -j4`, Debug, g++,
279 s), run because the merge brought WAL-AE-001-S2's build inputs, whose
merged tree no one had run. **Overhead A/B not executed**: this milestone
changed no build input (`git diff 7005d128a f2daf7eb1` over `src`,
`include`, `tests`, `CMakeLists.txt` is empty), so its A and B are one
engine; the inputs that differ between the opening and closing commits are
WAL-AE-001-S2's, which that milestone measures. **No tag**:
`rule-dev-branch.md` rule 6 (no tags from `dev`; no superblock move), which
also voids §6's proposed tag groups.
