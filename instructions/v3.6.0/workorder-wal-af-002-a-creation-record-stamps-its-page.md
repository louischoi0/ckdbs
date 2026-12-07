# Work order WAL-AF-002 - a page's creation record stamps it: the publish leaves a page created after its run's begin record

Status: **CLOSED NARROW 2026-12-07**, untagged (§8, S3), opened 2026-12-07 (Q0 (a)
under auto gate, runner run 1796655116265, on `wf-wal-af-002` from
`2a966a511`); S0, S1, S2 and S3 landed. Narrow: the close's suite is not
green, its one red cell pre-existing and filed (§8, S3). **Follows
WAL-AF-001** (`workorder-wal-af-001-data-file-sync-beside-the-log.md`),
whose close left this: the publish under `checkpoint_publish = needed`
writes every page created and not yet written, about 17 % of a run's
pages, because the store cannot tell a creation below the run's begin
record, which must be written, from one above it, which the anchor
replays (its §6 S4 point 8, §8's S4 log, KG-533, KG-534).

Written by CLA in a Claude Code session on worktree
`wal-af-001-data-sync-pacing`, branch `wal-af-002-creation-record-reclsn`,
from `f754a3d31` (`origin/dev`, `v3.6.22-2-gf754a3d31`), documents only.
**Nothing was built or run for this order**: the operator's words of
2026-12-07, given in Korean and rendered here, were *"Write the next
milestone with the creation-position recLSN method"*, *"Push to dev right
away"*, *"From now on only read documents here; do not build or test"* and
*"A bench is running in another session"*
(`raft-marks-2026-12-07.md` §8). Inside this file `S0`, `R1`, `Q1` are
`WAL-AF-002-S0`, `-R1`, `-Q1`.

**Source**: WAL-AF-001's S4 review (B1) and its revision; this session's
answer to the operator on the method, which proposed the log's durable
position read at a frame's creation. **This order proposes the creation
record's own LSN instead** (Q1), and section 6 says why the proposal
moved.

Tags: `[source-read]` at `f754a3d31` with `path:line`; `[measured]` with
the file; `[design]` CLA's proposal, unbuilt; `[assumed]` unverified;
`[operator]` the operator's word.

## 0. What WAL-AF-002 is

One change to what a frame's recLSN says, and the cells that should have
stood under WAL-AF-001's filter before it landed:

1. **The record that creates a page stamps it.** `PAGE_INIT` is the one
   record kind that names a page and stamps none; each site that logs one
   stamps the page with the record's LSN before it can suspend, and the
   stamp audit's exemption for the kind goes. A created frame's recLSN is
   then at most its creation's LSN, which is the premise the publish's
   filter rests on and the one B1 broke.
2. **The publish stops writing a creation its anchor replays.** A frame
   whose creation was stamped is no longer read as "never landed"; the
   filter's own comparison decides it: below the begin record, written;
   at or above it, left for the next run's snapshot.
3. **The crash cells first.** A filtered publish, a crash after its
   anchor, a mount: on a fresh page id and on a reused one. They pass
   under WAL-AF-001's mark and must pass after the change (KG-534).

Nothing else of the checkpoint moves: no setting, no record kind, no
superblock version, no default.

## 1. Survey

### 1.1 What the code holds `[source-read]`

- **`PAGE_INIT` stamps no page.** `Stamps` answers false for
  `RecordType::kPageInit` alone (`src/wal/stamp_audit.cpp:32-49`); the
  comment gives the reason as "stamped by the record that first fills it,
  or never".
- **A created frame is dirty with recLSN 0 and the mark `never_landed`**
  (`src/storage/device_page_store.cpp:889`, set in `InsertFrame` for
  `Inserting::kCreate`; `Frame::never_landed`,
  `include/kds/storage/device_page_store.hpp:1095`). The mark is cleared
  where a copy of the frame reaches the device
  (`device_page_store.cpp:2426`, `CleanCopiedLocked`).
- **A publish's dirty table reads a never-landed frame as recLSN 0**
  (`WalkedRecLsn`, `device_page_store.hpp:1552-1555`), and the publish
  writes a page iff `publish_all`, or its recLSN is 0, or it is below the
  run's begin record (`src/wal/checkpointer.cpp:805`).
- **A stamp keeps the minimum.** `StampPageLsn` writes `page_lsn`, marks
  the frame dirty and lowers both `rec_lsn` and `stamped_since_copy` to
  the LSN where it is lower or they are 0
  (`device_page_store.cpp:1926-1957`). A clean the generation skips sets
  `rec_lsn` to `stamped_since_copy` where one exists, and a clean that
  holds sets it to 0 (`device_page_store.cpp:2420-2437`).
- **The redo start skips a recLSN of 0.** A run's start computes
  `RedoStartFrom(begin_lsn_, dirty)` (`checkpointer.cpp:350`;
  `include/kds/wal/analysis.hpp:166-167`), so a created, unstamped page in
  the snapshot gives it nothing.
- **Redo creates a page it does not hold from its `PAGE_INIT`**
  (`src/wal/redo.cpp:576-583`, `CreateAt`), heals a torn one from it
  (`redo.cpp:556-575`), and leaves `page_lsn` at the record's LSN after
  every record it applies (`redo.cpp:638-641`). So a page replayed from
  its `PAGE_INIT` carries that LSN, where the same page at run time
  carries 0 until its first row.
- **One emitter, seven sites.** `wal::LogPageInit`
  (`include/kds/wal/log_page_init.hpp`) returns the record's LSN. Its
  callers: `src/exec/assertion_build.cpp:153`,
  `src/catalog/catalog.cpp:361` and `:1567`,
  `src/exec/wal_row_log.cpp:37` and `:87`, and `src/txn/undo_log.cpp:27`
  (reached from `:119` and `:139`). The helper's comment names one caller
  that already takes the LSN to stamp: the undo log's reclaim arm.
- **Three places publish a fresh frame**: `PublishFreshPage`'s callers at
  `device_page_store.cpp:1635`, `:1692` and `:1782`. Which of redo's
  `CreateAt` and `CreateOverTorn` each serves is S0's to read.
- **What the store knows of the log** is `wal::WalDurability`
  (`include/kds/wal/durability.hpp`): `durable_lsn`, `EnsureDurable`,
  `stopped` and the write fetch's image. The log's append position is
  `WalManager::appended_lsn` (`include/kds/wal/manager.hpp:268`), not on
  that interface.
- **The page classes.** Headerless pages are the Waystone directory's
  interior pages only, and recovery never replays onto one
  (`docs/spec/page.md` §1, lines 22-24). Waystone entry pages are headered
  and unlogged; the var-heap is headered and logged
  (`include/kds/base/common.hpp:57-97`). **Two texts disagree**: the stamp
  audit's comment calls a var-heap body "headerless" with no `page_lsn`
  (`stamp_audit.cpp:35-36`). Which holds is unverified; S0 reads it.

### 1.2 What WAL-AF-001 read `[measured]`

`workorder-wal-af-001-data-file-sync-beside-the-log.md` §8, S4's spike
(`DEV-GATED`, scenario 5, 8 cores, `checkpoint_interval_ms = 5000`, spread
50, one rep an arm; raw under `~/bench-runs/wal-af-001/s4/` and `s4r/`,
outside the tree):

| | `all` | `needed`, before the review | `needed`, as landed |
|---|---|---|---|
| the publish's pages, estimate | about 36 % of a run's | about none | about 17 % |
| a run's wall, ms | 2,525 | 1,318 | 2,531 |
| checkpoint pages written a commit booked | 0.776 | 0.641 | 0.581 |
| a commit's wait inside a run over outside | 1.80 | 2.17 | 1.56 |

No arm is ranked by its rate (one binary read 6,588 and 4,561 ops/s in two
spikes). The middle column is a filter unsound at one core. **What the
17 % is made of is not read**: new leaves, undo pages, catalog and
var-heap pages are all creations, and which carry a `PAGE_INIT` and which
are created by another record (a split's) is S0's census.

### 1.3 What a left page costs and saves `[design]`

A page the publish leaves is in the next run's snapshot, and that run's
steps write it. So leaving a page saves a write only where the page is
dirtied again between this publish and that step; otherwise the write
moves from the publish to the next run. What moves with it: the run ends
earlier (the publish's batches are paced over the second half of the
spread), and the anchor is published earlier. The size of each is the
measurement's to read; section 2 states them as hypotheses, not as gains.

## 2. The hypotheses `[design]`

Read at S3 under the method the operator names (Q6).

- **H1**: the publish's share of a run's pages falls from about 17 % to
  under 3 % on WAL-AF-001's S4 cell. Refuted above 10 %: the creations
  the publish writes are then mostly not `PAGE_INIT`'s, and Q4 decides
  what is done about the rest.
- **H2**: checkpoint pages written a commit do not rise. Refuted by a
  rise over 5 % at interleaved arms.
- **H3**: a commit's `w3 + w4` inside a run over outside one does not
  rise, and no transaction type's p99 rises by more than 10 %.
- **H4**: the anchor's redo start is no further below its begin record
  than one period more than before (the anchor's `redo_start_lsn` beside
  its `checkpoint_lsn`; `sys.checkpoints` carries neither). Refuted if a
  created page holds the redo start across two runs.

## 3. Rules

- **R1. The claim is WAL-AF-001's, unchanged**: a page the publish leaves
  loses nothing at a crash after the run's anchor - every change of it the
  device lacks is at or above the redo start. S2 changes what makes it
  true for a created page, not what is claimed.
- **R2. A recLSN of 0 keeps its meaning**: no record describes the frame,
  and the publish writes it before the maps (`page.md` §5, BI-Q12). An
  unlogged class's page is never stamped by this order and is written as
  now.
- **R3. A site that forgets costs a write, never a page.** The mark
  `never_landed` stays; a creation stamp or a landed copy clears it, and
  a frame neither reached reads recLSN 0 in a publish's table as now (Q3).
- **R4. The audit checks the sites.** With the exemption gone, a
  `PAGE_INIT` appended and not stamped before a suspension is reported in
  debug builds, as for every other kind (`wal/stamp_audit.hpp`).
- **R5. Redo's and restore's creations are not this path.** A page
  created by replay is stamped as redo stamps (`redo.cpp:638-641`); S2
  adds nothing there, and the mount's synchronous checkpoint lands it.
- **R6. `checkpoint_publish = all` and the synchronous publish are as
  built.** No setting is added: the change is under `needed`.
- **R7. The cells come before the change** (S1 before S2): a crash cell
  that passes only after S2 is a cell S2 wrote for itself.

## 4. Items (WAL-AF-002-Q), CLA's proposals

Marked at S0 under auto gate (runner run 1796655116265), each in its row; Q6 is marked when S3 opens. A proposal is CLA's and decides nothing until marked.

| item | question | options | CLA's proposal and reason | mark |
|---|---|---|---|---|
| Q0 | Whether the order opens | (a) now; (b) after C02 is read at `v3.6.22` (KG-533) | (a), with S0 read-only: the census costs no build, and S1's cells close a `[quiet-wrong]` gap whether or not S2 follows. S2 and S3 want the host quiet | (a), CLA's proposal, adopted under auto gate (runner run 1796655116265), 2026-12-07 |
| Q1 `[quiet-wrong]` | Where a created frame's recLSN comes from | (a) its creation record's LSN, stamped at the site that logs it; (b) the log's durable position read in `InsertFrame` (`WalDurability::durable_lsn`); (c) the append position, on a widened interface | (a): it is exact, it removes the exemption B1 came from rather than working beside it, the audit then checks every site, and an unlogged class's page keeps recLSN 0 with no rule about its class (R2). (b) and (c) give every created frame a bound, an unlogged one's included, so the publish would leave an unlogged page the maps name, and what each unlogged class's mount does with a page allocated and never written would have to be read and decided first; the store does not know a frame's class at its creation. (b) is also loose by the unsynced tail | (a), with the census's C1 and C4 (`wal-af-002-s0-census.md` §4), CLA's proposal, adopted under auto gate (runner run 1796655116265), 2026-12-07 |
| Q2 `[quiet-wrong]` | What the creation's stamp writes | (a) a whole stamp: `page_lsn`, the dirty mark, recLSN; (b) recLSN alone | (a), if S0 confirms a `PAGE_INIT`'s page always has a header: the frame then carries what redo leaves after the same record (`redo.cpp:641`), and the page comes under the write-ahead gate - today a created page's bytes can reach the device before its `PAGE_INIT` is durable. The cost: a created page's writeback waits on the log as every other page's does. (b) if a `PAGE_INIT`ed class has no header | (a): every `PAGE_INIT`ed class is headered (census §3.1); `page_lsn` kept as a maximum (census C2), CLA's proposal, adopted under auto gate (runner run 1796655116265), 2026-12-07 |
| Q3 | Whether `never_landed` stays | (a) stays, cleared by a creation stamp or a landed copy; (b) removed | (a): R3. One bit in the frame's padding | (a), with the copy's clear narrowed to a copy that carries a `page_lsn` (census C4), CLA's proposal, adopted under auto gate (runner run 1796655116265), 2026-12-07 |
| Q4 | A page created by a record other than `PAGE_INIT` (a split's new page, if S0 finds one) | (a) that record's stamp is the creation's, where the record is replayed whole; (b) left never-landed, written by the publish | By S0's census: (a) where such pages are over a tenth of the creations a publish writes, else (b) | (a), widened: every whole-page record's stamp clears the mark for the pages it carries (census C1, §5), CLA's proposal, adopted under auto gate (runner run 1796655116265), 2026-12-07 |
| Q5 | The steps taking the whole spread once the publish is near empty | (a) not in this order; (b) a stage after S2 | (a): it changes what `checkpoint_spread_percent` means for a run and wants its own reading (KG-533) | (a), CLA's proposal, adopted under auto gate (runner run 1796655116265), 2026-12-07 |
| Q6 | S3's method and cell | (a) C02 on the measuring host; (b) `DEV-GATED`, WAL-AF-001's S4 cell, three reps an arm, interleaved; (c) `DEV-FIXED` | The operator names it when S3 opens (`CLAUDE.md`, "A measurement names its method"). CLA's proposal is (b) for H1 to H4 and (a) for the close if the session may run it | (b) for H1 to H4, its three reps an arm read as the close's interleaved A/B too (Q7); (a) only if it fits the budget, CLA's proposal, adopted under auto gate (runner run 1796659472378), 2026-12-07 |
| Q7 | The close's verification | (a) the rule: the suite, and the interleaved A/B of the closing commit against the opening one; (b) no A/B, as WAL-AF-001 | (a): WAL-AF-001's waiver was that order's | (a), CLA's proposal, adopted under auto gate (runner run 1796655116265), 2026-12-07 |

## 5. Stages

| stage | what | gate |
|---|---|---|
| **S0** | The census, read-only, written to `wal-af-002-s0-census.md`: every creation path and the record that creates its page; which `PAGE_INIT` sites can stamp before a suspension; the header of every `PAGE_INIT`ed class (the two texts of §1.1); what redo, restore and a backup's copy do with a created page; what else reads a frame's recLSN | the census answers Q2's and Q4's conditions; a class found that cannot be stamped stops the order here for the operator |
| **S1** | The crash cells of KG-534: a filtered task publish, a crash after the anchor, a mount, on a fresh id and on a reused one; a page created after the begin record and stamped; a page of an unlogged class. Tests only | review; the subsystem's suites; each cell read red once under a mutation that leaves the page (the mark switched off) |
| **S2** | The creation's stamp at each site (Q1, Q2), the audit's exemption removed (R4), the mark cleared by it (Q3), Q4 as marked; `wal.md` §8 item 3 and §11, `page.md` §8, the audit's comment | review, `[quiet-wrong]`; the subsystem's suites and S1's cells; the simulators' crash runs |
| **S3** | The reading of H1 to H4 (Q6), and the close: `known-gaps.md` (KG-533's sentence, KG-534), the register, `CLAUDE.md` if a row's sentence moves; the full suite; the A/B (Q7) | review; suite; the measurement |

Four stages: one `z` tag at the close, on the operator's word for the
push.

## 6. The design `[design]`

**Why the creation's record, and not the position at the frame's
creation.** The session's first answer was to set a created frame's
recLSN in `InsertFrame` to a lower bound of the log's position. It is
sound for a logged page and needs no site to change. It was dropped as
the proposal for one reason: it gives a bound to every created frame, and
a frame of an unlogged class would then be left by the publish while the
maps written after it name its id. Today recLSN 0 is what keeps such a
page in the publish (R2). Keeping that under a store-side bound needs the
frame's class at its creation, which the store does not have - the caller
formats the page afterwards. The creation record's LSN has no such case:
only a page that has a creation record is stamped.

**S2, in order.**

1. `DevicePageStore` gains the creation's stamp - `StampPageLsn`'s work
   (Q2) and `never_landed` cleared, under the same hold.
2. Each `LogPageInit` site calls it with the LSN the helper returns,
   before anything that can suspend. The helper stays storage-free.
3. `Stamps(RecordType::kPageInit)` answers true.
4. The publish's table and the filter are untouched: `WalkedRecLsn` reads
   a frame whose mark is cleared by its recLSN.

**Why a left page loses nothing.** Take a frame the publish leaves under
`needed`: its mark is cleared and its recLSN is at or above the run's
begin record.

- The mark was cleared by a landed copy: the device holds the creation,
  and WAL-AF-001's argument applies as written (its §6 S4 points 1 to 3).
- The mark was cleared by the creation's stamp at LSN `L`: recLSN is a
  minimum over stamps, so recLSN is at most `L`, so `L` is at or above the
  begin record, which the anchor's redo start never exceeds. Redo meets
  the `PAGE_INIT` and creates the page (`redo.cpp:576-583`) or, on a
  reused id whose old image the device holds, formats it whole under the
  `page_lsn` gate; every later record of the page follows it in the
  replay.
- B1's page - created while the start's walk yielded, below the begin
  record - is stamped at an `L` below the begin record and is written.

**What else moves.**

- **The redo start** reads a created page in the snapshot at its
  creation's LSN where it read nothing. It is the same or lower. A
  snapshot's pages are written by that run's steps, so no creation holds
  it past the run (H4).
- **The write-ahead gate** covers a created page under Q2 (a).
- **The frame at run time and after replay agree** on `page_lsn` for an
  empty created page under Q2 (a).

**What is not yet known**, and S0 reads: whether every `PAGE_INIT` site
holds its page from the creation to the point a stamp can be made;
whether a page is ever created and logged on two different cores; the
var-heap's header (§1.1); how a split creates its new page and what the
record that carries it stamps.

## 7. What WAL-AF-002 does not do

- It adds no setting and moves no default; `checkpoint_spread_percent`'s
  meaning is as WAL-AF-001 left it (Q5).
- It does not change what an unlogged class's page does in a publish.
- It does not build the continuous writer or the direct data file
  (WAL-AF-001's Q12 (b), (c)).
- It does not read C02 for WAL-AF-001's three defaults; KG-533 stands
  until that reading exists.
- It moves no superblock version and adds no record kind.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-07

Written from `f754a3d31` on the operator's word, documents only, and
pushed to `dev` on the word. Not opened: Q0 is unmarked. The premises of
§1.1 were read in the tree at that commit; nothing was built, no test and
no measurement was run, on the operator's word (a bench was running in
another session on the host).

### S0 - 2026-12-07, landed

[verified] The census is `wal-af-002-s0-census.md`, on `wf-wal-af-002`
from `2a966a511`, read-only: nothing built, run or measured. The S0 gate
holds: no class was found that cannot be stamped, since every `PAGE_INIT`ed
class is headered and the audit comment that called the var-heap headerless
is wrong. Q2's condition reads (a), and Q4 reads (a) by the paths. The
OLTP scenarios create every data page by a split record (a btree leaf or
node, a heap's growth, an index split), which already stamps.

[error] `[quiet-wrong]` The census's review found that KG-534's assumed
premise (4) is false. A writeback copy of a just-created zeroed frame
clears `never_landed` (census §4 C4, `[source-read]`, no cell yet), which
leaves a WAL-AF-001 gap open at `2a966a511`. KG-534 is amended. S1 owes
the cell, and S2's fix is the census's C4: a copy clears the mark only when
it carries a `page_lsn`.

[hypothesis] The review widened C1. Every whole-page record's stamp
(`PAGE_INIT`, image, page list) may clear the mark for the pages it
carries, so S2 needs no list of created pages. C5 notes that redo's undo
page differs from the live one outside `page_lsn`.

Marks under auto gate: Q0, Q1, Q2, Q3, Q4, Q5 and Q7, each recorded in its
row. Q6 is marked when S3 opens.

Review: `critics-developer` over the census, and a second reader over the
creation sites. Applied: line citations, the hold column, C3's erasers,
C4, C1's widening, and the two-core answer (C6). Rejected: none.

Suite not executed. The stage changes documents only (the census,
`known-gaps.md` and this order), and no build input moved. Overhead was
not measured; it is measured at the milestone's close.


### S1 - 2026-12-07, landed

[verified] `[quiet-wrong]` The census's C4 is real, read by a cell on
`wf-wal-af-002` (code at `2a966a511`, Debug): a writeback copy of a
just-created zeroed frame, then the creator's format and an unstamped
`PAGE_INIT` inside the start's walk, then the first row's stamp above the
begin record. The publish under `needed` leaves the page, and after a crash
past the anchor the mount reads it as page type 0 on a fresh id and on a
reused one (`ZeroedCopyCrashTest`, its two `InTheWalk` variants). KG-534's
premise (4) is false by a cell now, not by reading only.

[implemented] `tests/checkpoint_publish_crash_test.cpp`, the order's crash
cells. Each runs one cadence run under `needed`, creates a page in the
start's walk (below the begin record) or after the begin record, on a fresh
id or on a freed id whose old bytes the device holds, then crashes after the
anchor (the store's frames dropped, the log made durable) and mounts (the
store reopened, `Analyze` and `Redo` from the anchor). There are 5 suites
and 4 variants each, 20 cells:
- `UndoPageCrashTest`: `UndoLog::Append`, a `PAGE_INIT` site that stamps;
- `HeapChainGrowthCrashTest`: `heap::ChainInsert` with
  `exec::LogChainInsert`, a `PAGE_INIT` site that does not stamp;
- `SplitRecordCrashTest`: `LogBtreeSplit`, a page-list record;
- `UnloggedPageCrashTest`: a Waystone page, which R2 keeps written;
- `ZeroedCopyCrashTest`: C4's window.

Readings (`[measured]`, `kds_tests --gtest_filter='Kg534/*'`, raw output not
kept):

| build | red cells |
|---|---|
| the code as is | 2 of 20: C4's two walk variants |
| M1, `never_landed` never set (the order's named mutation) | the same 2, and the B1 cell `CheckpointDataSyncTest.APageCreatedDuringTheStartsWalkIsWrittenByThePublish` |
| M2, the publish leaves every page | 12: every walk variant and every Waystone variant |
| M2 and M3, with redo skipping `PAGE_INIT` and whole-page records | 20 of 20 |

M1 alone cannot redden a cell whose creation is stamped below the begin
record (the filter writes it) or replayed (R1's claim). M2 is the mutation
that leaves the page outright, and M3 shows the after-begin cells see a lost
creation. The undo cell also checks its page's type: on a reused id under
M2 and M3, the UNDO_WRITE replays onto the id's old heap page, and
`UndoLog::Read` reads the record whatever the page's class.

[hypothesis] Redo's `ApplyUndoWrite` lays an undo record on a page of
another class (a heap page, above) without refusing it. This is outside
this order and unverified as reachable outside a lost creation.

Decision, CLA's proposal, adopted under auto gate (runner run
1796656056571): `ZeroedCopyCrashTest` is committed instantiated
`DISABLED_Kg534`, because the stage lands on `dev` and its two red cells
would redden the suite there. S2 enables it with C4's fix, and that is the
only edit S2 makes to an S1 cell (R7).

Review: `critics-developer` over the cells. Applied:
- `RunFilteredRun` asserts the cells' premise: an empty snapshot (redo
  start equal to the begin record), a walk creation's records at or below
  the redo start, an after-begin creation's above it, and no publish before
  `after_begin`;
- the run's failures are fatal (`ASSERT_NO_FATAL_FAILURE`), with the anchor
  returned through an out-parameter;
- `KeystoneIdOfPayload` replaces a hand-written decode;
- the `Variant` struct, an explicit default and an unused include are cut.

Rejected: a shared test-support header for `MakeTuple` and `TurnUntil`. It
would change files outside this stage; the copies are recorded here. After
the fixes, all 20 cells were read again with the disabled ones run: 18
green and C4's two walk cells red.

Suite, `[measured]`: `ctest -LE bs-nightly -j4`, Debug, on the stage's final
tree, under `mlock build`. 6,125 of 6,126 passed in 301 s; 4 were disabled
(C4's) and 2 skipped. **One failed**:
`DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
68 vs 40, 5 of 5 when run alone. It is already filed as
`docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`
from WAL-AF-001 with the same reading, and this stage changes no engine
code. So the stage closes narrow on it. The run before the review's fixes
read the same, 6,125 of 6,126 in 320 s.

Overhead was not measured; it is measured at the milestone's close.

### S2 - 2026-12-07, landed

[implemented] `[quiet-wrong]` On `wf-wal-af-002` from `bbd4691fd`, runner
run 1796657326794, Debug. A page's creation record stamps it, and the
publish under `needed` leaves a created page its anchor replays:
- `PageStore::StampWholePage`, the stamp of a record that carries its page
  whole (`PAGE_INIT`, a page image, every page of a page-list record):
  `page_lsn` kept as a maximum (census C2), recLSN and `stamped_since_copy`
  as a minimum, and in `DevicePageStore` the frame's `never_landed` cleared
  (C1) and a frame not resident answered OK (C3);
- `storage::LogCreatedPage` (`log_page_image.hpp`): the `PAGE_INIT`
  appended and stamped whole, taken by the catalog's chain growth and
  `CREATE TABLE`'s four roots (the var-heap root now logged under a hold)
  and by the Bound Cabin growth; the undo log's two arms stamp whole;
  `LogChainInsert` and `LogSpill` stamp whole only after their row's or
  value's record, because the row or value is in the page before its
  `PAGE_INIT` and the page is not held there (a `page_lsn` set first would
  let a copy land it under the creation's LSN alone, and redo then skips
  the `PAGE_INIT` over it);
- `LogFullPageImage`, `AppendPageList` and the write fetch's owed image
  stamp whole; `AppendPageList`'s `copied` parameter is gone with the
  `NotFound` it excused;
- `CleanCopiedLocked` clears the mark only for a copy whose bytes carry a
  `page_lsn` (C4);
- the stamp audit's `PAGE_INIT` exemption is removed (R4);
- `wal.md` §11 item 3 and the relation-root note after §5.2's ordering
  rules, `page.md` §8, and the comments of `redo.cpp`, `stamp_audit`,
  `log_page_init.hpp` and the checkpoint target;
- `ZeroedCopyCrashTest` is instantiated `Kg534` (the R7 rename).

[error] S1's cell file at `bbd4691fd` did not compile: a local `reused` in
five cells shadowed the accessor `reused()` in its own initializer. S1's
recorded suite reading cannot have included the file as committed (its
object was built at 15:16 UTC, the commit is 15:28 UTC). The local is
renamed `reused_id`; no cell's logic moved. `dev` carried the
non-compiling test from S1's push until this stage lands.

[verified] All 20 `Kg534` cells are green, C4's two walk cells among them
(red at S1). Changed beside them, each to the new contract:
- `CheckpointDataSyncTest`'s fixture creates its pages with a logged,
  stamped `PAGE_INIT`: unlogged creations landed with `page_lsn` 0 now
  keep their mark, and `ThePublishLeavesAPageItsAnchorDoesNotNeed` read
  the extra write;
- `ExecSuspendAuditTest.ARecordAppendedAndNotYetStampedIsUnsafeToSuspendUnder`
  now expects a `PAGE_INIT` to be owed a stamp, cleared by `StampWholePage`;
- two `ExecSuspendAuditTest` cells reset the thread's stamp notes first.
  Run in one process after `SuperBlockAnchorTest`, whose cells append
  `HEAP_INSERT`s they never stamp, they read the leftover note. That is an
  order dependence that predates this order and that ctest's one process a
  cell hides.

Review: `critics-developer` over the diff; no page-losing defect. Applied:
- F1, the spill's whole stamp moved after its `VARHEAP_APPEND`, where the
  draft's early stamp let a copy land a value with no record (a leaked
  slot);
- F2, the var-heap root logged under a hold, so its stamp's byte write
  races no writeback copy;
- F3, the stale texts in `wal.md`, the checkpoint target and
  `stamp_audit.hpp`;
- cut 2, `AppendPageList`'s dead `copied`;
- cut 1 in part, the repeated argument trimmed in four comments.

Rejected:
- cut 3, a `min_key` parameter on `LogCatPageInit`, which is 4 lines in a
  function S2 touches only for the stamp;
- cut 4, which the reviewer also proposed to leave.

Suite, `[measured]`: `ctest -LE bs-nightly -j4`, Debug, the final tree,
under `mlock build`: 6,129 of 6,130 in 301 s. The one failure is
`DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
68 vs 40, as at S1 and filed
(`docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`).
The stage closes narrow on it. The run before the review's fixes read the
same failure, plus the audit cell since updated.

Simulators, `[measured]`, on the final tree:
- `scripts/sim.sh 4`: 299 runs, 0 failures;
- `ckdbs-sim-mc --seeds 300 --twice`: 189 crashed, 0 failed;
- `--seeds 120 --cores 4 --sessions 8 --mount-cores 0`: 95 crashed, 0
  failed.

Before the review's fixes they read the same.

Overhead was not measured; it is measured at the milestone's close.

### S3 - 2026-12-07, landed: the reading and the close

[measured] On `wf-wal-af-002` at `a0beb0592` (code), runner run
1796659472378. Q6 (b) was marked under auto gate (its row): `DEV-GATED`,
WAL-AF-001's S4 cell, with `log_level = info` so each run's `publish_left`
and each anchor's `redo_start` are logged. The opening commit `2a966a511` and
`a0beb0592` were built as Release binaries, and four interleaved pairs were
run. Those pairs are also the close's A/B (Q7 (a)). Results:
`bench/v3.6.22/results-wal-af-002-s3-close-v3.6.22-16-ga0beb0592.md`, raw
under `bench/v3.6.22/archive/wal-af-002-s3/`.

- **H1 held.** Per run, the publish's pages are 0.0 to 0.1 % of a run's
  pages, against 8.8 to 10.4 % at the opening commit. The publish leaves
  99.8 % of its table, against 74 to 77 %.
- **H2 held.** Checkpoint pages written a commit: 0.628 against 0.675 by
  the mean (-7.0 %).
- [refuted] **H3's first clause is refuted.** A commit inside a run waits
  1.97 times one outside, against 1.68, by the mean. Why: with the publish
  near empty, a run ends with its steps at half the spread (1.28 to 1.36 s
  against about 2.5 s). The run keeps only the dense step half, and the
  share of the window inside a run falls from about 50 % to about 26 %.
  This is the case Q5 (a) kept out of this order. Across the window a
  commit's `w3 + w4` falls by the mean from 4,045 to 2,897 us. H3's second
  clause holds: no type's p99 median rises by more than 10 %.
- **H4 held.** The redo start sits about one period below the begin record
  in both arms (0.96 to 1.03 periods). No anchor's redo start falls below the
  previous run's begin record: 0 of 117.
- **The A/B: no regression.** No B cell is outside A's spread on rate or on
  any type's p50 or p99. B's median is 4,818 ops/s against A's 3,971
  (+21.3 %), and its mix p99 median is 23.49 ms against 32.98. A gain is
  read on the arm's median, not on every cell, and none is claimed for this
  correctness change. Server CPU an op is 1,025 against 1,136 us by the
  mean, a diagnostic only.
- **Waits**, from the last run of each arm: `commit.wal_flush` is 51.3 % of
  ASH samples at B and 61.7 % at A, and CPU is 35.6 % and 27.9 %.

Cut: C02 for the close, which did not fit the budget. Time:
- 22.5 minutes for the build and three pairs;
- the fourth pair, 6 minutes more, taken after the review (below). That is
  28.5 minutes against the stage's 25, 3.5 over, inside the milestone's 80;
- the suite, 5 minutes.

No lock wait.

Review: `critics-developer` over the results file, `known-gaps.md` and Q6's
mark, with every figure checked against the raw outputs. Applied:
- the H4 table counted the stop's synchronous anchors. `s3summ.py` now drops
  every anchor whose redo start equals its begin, and the verdict stands;
- the H3 mechanism was wrong. The steps are paced to half the spread in both
  arms (`checkpointer.cpp:716-724`, unchanged between the commits); what
  changed is that the run loses the publish's half;
- seven figures corrected (a p50 change, H2's means, H3's ratio, the CPU
  sentence's order, H1's run gap 2.2 s, the bracket's coverage, a word);
- KG-534 names the premise the copy's clear rests on (a creator formats
  before it logs), run by the cells and checked by no audit;
- KG-533 names the commit its new sentences were read at.

M1, the review's open reading: with three reps, close3 read below A's rate
spread and above it on four types' p50. Decision, CLA's proposal, adopted
under auto gate (runner run 1796659472378): run a fourth pair rather than
pick a reading. With four reps, A's spread holds every B cell under either
reading, and the file says so.

Not edited: the stale "Disabled until S2" comment at
`tests/checkpoint_publish_crash_test.cpp:488-489`. A test file is a build
input, and the close's suite was run on this tree; it goes with the next
change to that file.

Close:
- `known-gaps.md`: KG-533's sentence on the two forms (the first built, the
  second unbuilt and read), and KG-534 rewritten to its state after S2;
- the register (`instructions/v3.6.0/index.md`, `instructions/milestones.md`);
- `CLAUDE.md`'s WAL row is unchanged: its sentence ("its publish writing what
  its anchor needs") does not move.

Suite, `[measured]`: `ctest -LE bs-nightly -j4`, Debug, on `a0beb0592`'s
build inputs (S3 changes none), under `mlock build`. 6,129 of 6,130 passed
in 306 s. The one failure is
`DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
68 vs 40, as at S1 and S2 and filed
(`docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`).
The close is narrow on it.

Version: `kSuperBlockVersion` is unmoved
(`include/kds/server/superblock.hpp` unchanged since `2a966a511`), so `z`
is due: `v3.6.23` on the close's merge into `dev`. That is the highest
`v*` tag, `v3.6.22`, plus one; BTREE-AC-001's close left `v3.6.23`
uncreated. **Not created**: the runner's auto-gate guard refused the
session's annotate command as a history-changing command, and that is
recorded with msync. The close stays untagged until a session or the
operator annotates the dev merge that lands it.

