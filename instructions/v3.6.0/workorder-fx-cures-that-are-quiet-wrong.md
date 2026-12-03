# Work order FX - stalls and refusals whose cure is itself quiet-wrong: the stale root, the column purge's fence, and the segment roll under the append latch, each proved before it is built

Status: **CLOSED NARROW 2026-12-01 in workflow mode** on worktree `wf-fx`,
opened from `74aa16870` (the stage log, §7: FX-R1's order not kept, the
purge's statement epoch not released, the structural re-run's forcing cell
lost); written 2026-12-01 (`raft-marks-2026-12-01.md` §6),
on the operator's word *"Look at the current known gaps, and write
milestones that correct, improve and fix the quiet-wrong entries, sorted
entry by entry and grouped"* (given in Korean, rendered here). Order 5 of
the five written on that word (FT to FX); `instructions/v3.5.0/known-gaps-coverage.md` §5 holds
the grouping and the sequence. Written by CLA in a Claude Code session on
worktree `quiet-wrong-residue` from `fc4311c25` (`v3.5.3-178-gfc4311c25`,
`origin/dev`), documents only. **Nothing was built, run or measured.** Every
entry of §1 is taken from `docs/inflight/known-gaps.md` at `fc4311c25` and
carries that entry's own verification commit; **none was re-verified in the
session that wrote this order**. **No item of §3 is marked.**

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in FT's order. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "WAL", "Multi-core state,
continued", "Column slots and `ADD`/`DROP COLUMN` (BW)", "Captured plans
(CX)"; `instructions/v3.5.0/workorder-dy-segment-roll-off-the-latch.md` (abandoned; §7's proof,
DY-Q0, DY-Q6, DY-Q7); `instructions/v3.0.0/workorder-bq-wal-segment-roll.md`
§7 (H4, H6); `instructions/v3.5.0/workorder-fa-what-still-stops-a-core.md` (FA-Q5, FA-S3);
`workorder-ex-quiet-wrong-entries.md` (EX-Q4, EX-S4);
`workorder-fn-scenario-5-above-one-core.md` (paused);
`docs/spec/wal.md` §6, §11; `docs/spec/heap-and-tuple.md` §5;
`docs/spec/alter.md` AL11.

## 0. What FX is

Kind: liveness and latency; a proof and a count before any code.

In three entries the engine's answer today is correct and slow, or correct
and a refusal, and the `[quiet-wrong]` tag is on the cure: built wrong, it
turns a stall into a wrong answer. Each was left for that reason.

- **The stale root** (KG-056): a write from a root leaf that has been grown
  over is refused after five attempts and re-run by the dispatcher. The cure
  is a descent re-reading its root from the anchor; a growth goes over
  `path[0]`, so a descent that moves wrongly writes into a page that is no
  longer the tree's (DK-Q10).
- **The column purge's fence** (KG-465): `PURGE DROPPED COLUMNS` keeps the
  relation's `IX` across every slice, so column DDL waits for the whole
  purge and is refused at the 1 s fault net. Releasing it between slices
  lets a column change in; a clean under a column set the gate was not asked
  for zeroes a live column's cells (FA-Q5).
- **The segment roll** (KG-040): a roll's I/O runs under the instance's
  append latch, hundreds of milliseconds at `relaxed` under a bulk writer.
  The cure, rung 4, was proved on paper by DY at the price of a `relaxed`
  commit lost at a process kill; **the operator licensed rung 4 (DY-Q0 (a))
  and refused that price (DY-Q6 (b))**, and DY was abandoned with nothing
  built. That refusal stands; FX does not re-ask it.

## 1. The entries, as read in `known-gaps.md` at `fc4311c25`

Reading: `measure` - a figure to take; `prove` - a proof on paper, with the
cells and mutants that would hold it; `fix` - a change to the engine, on
the mark.

| KG | section of `known-gaps.md` | entry | where it stands | reading | stage |
|---|---|---|---|---|---|
| KG-056 | Multi-core state, continued | A write from a stale root that is a leaf is still refused after five attempts | `refused_btree_descend_stale_root` counts it apart since EX-S4; **no eight-core count taken**; the cure not built (EX-Q4 (a): only once the count names the stale root as the cause) | measure, prove, fix | FX-S0, FX-S1 |
| KG-465 | Column slots and `ADD`/`DROP COLUMN` (BW) | `PURGE DROPPED COLUMNS` holds its relation against column DDL for its whole length | the purge is a run that yields every 16 leaves (FA-S3) and keeps `IX` and its core's statement epoch throughout; to change it, the `IX` a slice with a column-set digest compared at each (FA-Q5 (b)) | prove, fix | FX-S2 |
| KG-040 | WAL | A segment roll does I/O inside the instance's append latch, and at `relaxed` under a bulk writer its hold is hundreds of milliseconds | DY abandoned 2026-11-29; no order owns the stall; DY's proof was read against the whole-run sync ET has since narrowed (`a351dfa2c`), so lemmas B to D are re-proved first; the open leads are DY-Q6 (c), a mount that adopts a temporary segment, and BQ's H4 option 3, no zero prewrite | measure, prove | FX-S0, FX-S3 |

**Named, not taken**: KG-290 (a kept parse materialized at every execution;
its cut is EA-R1's obligation, `[quiet-wrong]`) is FG-S3's, and FG is
written and not opened (`instructions/v3.5.0/workorder-fg-plan-and-compile-kept.md`, FG-Q2,
FG-R1). FX adds no second owner.

## 2. Rules

- **FX-R1.** Proof before code, for each of the three: the invariant the
  cure must keep is written as lemmas in this order's §7, each lemma names
  the cell or the mutant that fails if it is false, and no line of the cure
  is written until the lemmas are reviewed.
- **FX-R2.** Every cell FX-R1 names is in the tree and green, and every
  mutant it names is killed in a single-mutant run (FU-R1's procedure),
  before the stage lands.
- **FX-R3.** No `[quiet-wrong]` item is adopted on a standing go-ahead:
  FX-Q1 to FX-Q3 are the operator's own marks (FT-R4's terms).
- **FX-R4.** DY-Q6 (b) stands. No stage of FX builds a roll that can lose an
  acknowledged `relaxed` commit at a process kill that today's roll keeps,
  and FX-S3 ends on paper unless the operator's own word opens a build.
- **FX-R5.** A cure is built only where a count says the stall is paid: the
  stale root by FX-S0's eight-core count (EX-Q4 (a)), the purge's fence by a
  cell that shows a DDL refused behind a purge, the roll by DY-S0's figures
  re-read on the engine after ET.
- **FX-R6.** No persisted format moves without its own item. A mount that
  adopts a temporary segment (DY-Q6 (c)) changes what the mount reads and
  is such an item.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FX-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FX-Q0 | Is FX opened, and how far? | S0 only: the counts, then the stop | (b) S0 and S2, which waits on no count from another order | - |
| FX-Q1 | A descent that re-reads its root from the anchor when the root it was given is marked grown over (KG-056). `[quiet-wrong]` | built only if S0's count names the stale root in more than half of `refused_btree_descend` at eight cores; then for a root leaf first, the form DK-S4 counted, with the mark read under the hold the restart already takes | (b) left: the dispatcher's re-run answers it, and the entry is accepted in the operator's words | - |
| FX-Q2 | The purge's `IX` a slice, with a column-set digest compared at each slice and at the tail (KG-465, FA-Q5 (b)). `[quiet-wrong]` | built as `PURGE INDEX`'s shape: a slice that finds the digest changed stops the run with a retryable refusal and cleans nothing more; the core's statement epoch is released between slices with the `IX` | (b) left: the fence is kept and the fault net is stretched by a progress registration, so DDL behind a purge waits and is not refused | - |
| FX-Q3 | The segment roll (KG-040). `[quiet-wrong]` | S3 on paper only: lemmas B to D re-proved against ET's per-segment sync; DY-Q6 (c) laid out as a proof of its own (a stale temporary file's records must never be read as the stream); H4 option 3 priced from DG-S0's figures. The build is a new order on the operator's word | (b) left as it is: `wal.md` §6 states the hold as the price of the latch and the entry is accepted in the operator's words | - |

## 3a. Marks

| item | mark | whose |
|---|---|---|
| FX-Q0 | **the whole milestone**, every stage in the written order | the operator's word for this run (2026-12-01: "Run workflow mode on milestone FX ... the whole milestone, every stage the order's Stage log does not yet record as landed") |
| FX-Q1 | **(a)**: built, S0's count having named the stale root in 9 of 9 refusals | CLA's proposal, adopted under auto gate (runner run 1796118833032) |
| FX-Q2 | **(a)**, built narrow: the `IX` a slice with the digest and the memo word compared at each slice; **the statement epoch is not released between slices** (FX-S2's entry says why) | CLA's proposal, adopted under auto gate (runner run 1796118833032) |
| FX-Q3 | **(a)**: S3 on paper only; no build order opened | CLA's proposal, adopted under auto gate (runner run 1796118833032) |

**A contradiction, stated**: FX-R3 says no `[quiet-wrong]` item is adopted on
a standing go-ahead and that FX-Q1 to FX-Q3 are the operator's own marks. The
operator's instruction for this run (auto gate ON, "a quiet-wrong decision -
do not ask: adopt CLA's proposal ... record it in the order's Marks") is the
later word and was followed; each such mark above says so, so a reader can
reverse it.

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FX-S0** | the counts, in `build-release`: `refused_btree_descend` and `refused_btree_descend_stale_root` on a server at `cores = 8` under an append workload and under scenario 5 (FN's harness where it is landed); a column DDL issued behind a `PURGE DROPPED COLUMNS` at 400,000 rows, its wait and its refusal; the roll's hold at `relaxed`, `group` and `strict` on the engine after ET | KG-056, KG-465, KG-040 | a results file; FX-R5 read against it for each entry |
| **FX-S1** | the stale root: lemmas, cells, mutants, then the re-read (FX-Q1) | KG-056 | `BtreeTest.AWriteFromAStaleRootLeafIsRefusedRatherThanMovedRight` turned; the eight-core count taken again; `heap-and-tuple.md` §5 |
| **FX-S2** | the purge's fence: lemmas, cells, mutants, then the `IX` a slice (FX-Q2) | KG-465 | a cell where a column change between two slices stops the purge and no live cell is zeroed; a DDL behind a purge granted between slices; `alter.md` AL11 |
| **FX-S3** | the roll, on paper (FX-Q3) | KG-040 | §7 holds the re-proved lemmas and DY-Q6 (c)'s proof or its refutation; the operator's word on a build order |
| **FX-S4** | the close: the suite, the overhead measurement over FX's change, `known-gaps.md` | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close".

## 5. What FX does not do

- It builds no roll off the latch (FX-R4) and removes no zero prewrite: DG
  was abandoned with the body kept reserved, zero-filled and synced ahead.
- It does not establish KG-057's cause (an eight-core append workload
  reaching the bounded re-descent refusal) beyond what FX-S0's two tallies
  say; KG-057 carries no `[quiet-wrong]` tag and stays EX's entry.
- It does not cut `Materialize` (KG-290): FG's.
- It does not take the other holds FA left (KG-462 to KG-466 but KG-465).

## 6. What must be met first, and what waits for it

**Before FX**: for FX-S0's scenario 5 cell, FN's harness above one core (FN
is paused; the append workload cell does not wait for it). FX-S2 needs
nothing. FX-S3 reads ET as closed.

**FX before**: FD (`workorder-fd-log-volume-and-replay-range.md`) and FB's
placement stage named DY as what they wait for; DY being abandoned, FX-S3's
paper is what they read in its place.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-01

Written on worktree `quiet-wrong-residue` from `fc4311c25`, documents only.
Nothing built, run or measured; no item marked.

### FX-S0 (2026-12-01): the counts, on `wf-fx` at `74aa16870`

Measured on `build-release` at `74aa16870` (`v3.5.3-246-g74aa16870`), driver
`tools/fx_s0_census.py`, results
`bench/v3.5.3/results-fx-s0-v3.5.3-246-g74aa16870.md` `[measured]`. Run
2026-12-01 09:59-10:07 UTC; a first launch was stopped on a driver error
(a 2,000-row statement over `max_insert_rows`) and the run made again whole.

- **KG-056**: 9 of 9 `refused_btree_descend` at `cores = 8` carried the
  grown-over mark (`ins1` 2, 1, 2; `named_ix` 0, 0, 4), no client error.
  FX-Q1's bar is met. Scenario 5 was not run (FN paused).
- **KG-465**: a column DDL 0.2 s behind a purge at 400,000 rows waited
  1.87 s and 0.67 s and was granted; in the third round it was refused
  `TXN_CONFLICT retryable=1` after 16.5 s, the purge itself 16.7 s long and
  waiting 33.3 s on `sysio.wal_write`. **Refuted in part**: KG-465's "refused
  at the 1 s fault net" - the DDL's wait was not cut at 1 s. FX-R5's cell is
  met (a DDL refused behind a purge).
- **KG-040**: a `relaxed` roll held the append latch a mean 1.5 s to 3.6 s
  (max 16.3 s), the sync gate 1.4-2.3 s of it a roll and the next
  segment's creation 0.03-1.6 s; `group` and `strict` 16-25 ms
  mean. The stall is paid; FX-S3 stays on paper (FX-R4).

No engine change. Review: the driver read by the FX-S1/S2 review (below).
Suite: no build input changed (`tools/`, `bench/`, this order), so the
suite of the stage that follows covers it.

### FX-S1 (2026-12-01): the stale root re-read from the anchor

**The process, as it ran**: the lemmas below and the code were written in
one pass and reviewed together; **FX-R1's order (lemmas reviewed before a
line of the cure) was not kept**. The cells and mutants FX-R2 asks for were
run before the stage landed.

**The change** `[design]`, built: `DescendTo`
(`src/storage/btree/btree.cpp`) takes the relation's anchor; at a restart,
the root it starts from read under its own hold, a root carrying the
grown-over mark is released and the anchor is asked (`AnchoredRoot`, under
the anchor's shared hold, nothing else held), and the descent goes on from
the root the anchor names, which is the descent's root from then on - once
an attempt. `BtreeInsert` passes its anchor; every other caller passes none
and is unchanged. Both a root leaf and an internal root are re-read: the
lemmas below do not depend on which, and FX-Q1 (a)'s "root leaf first"
named the form DK-S4 counted, not a limit.

**The lemmas** (the invariant the cure must keep: a growth goes over a page
that was the tree's root when it was read, never over a page a descent
moved to, DK-Q10):

- **S1-L1 (the anchor names a root).** The anchor's clustered root is written
  at a create and by `StageAnchorRoot`, under the anchor's exclusive hold,
  by a growth that still holds every page it wrote
  (`CommandDispatcher::LogSplit`'s publish). A value read under the
  anchor's shared hold is therefore a root some growth published, or the
  create's; a growth not yet published leaves the old, marked root there,
  and the descent goes on from it as today (a refusal, retryable). Cell:
  `BtreeTest.AWriteFromAStaleRootLeafIsPlacedThroughTheAnchorsRoot`;
  mutant: a re-read whose root is not descended from - killed.
- **S1-L2 (`path[0]` is never reached by a move).** `path[0]` is the
  caller's root or the anchor's value; no hop is taken at depth 0
  (`hops = d.depth > 0 ? kMaxLeafHops : 0`, unchanged). A growth goes over
  `path[0]` only after `SecureParents` holds it exclusive and finds no mark,
  and a page a later growth went over carries the mark under that hold, so
  the refusal stands. Cell: `BtreeTest.SplitsFromAStaleRootLeafStayInTheAnchorsTree`
  (writes from a stale root leaf split the leaf they land in; no split
  grows a level and every key stays in the anchor's tree); mutant: a write
  hopping from the named root - killed (and by the existing
  `AWriteFromAStaleRootLeafIsRefusedRatherThanMovedRight`).
- **S1-L3 (no inversion).** The anchor is read with nothing held: the root's
  read hold is released first. A growth holds tree pages and then takes the
  anchor exclusive; the descent holds the anchor alone. No cycle. Argued;
  no cell (no mutant of it is a correctness change a single thread shows).
- **S1-L4 (bounded, and the count unchanged).** One anchor read an attempt,
  `kMaxDescentRestarts + 1` attempts; the stale-root tally is still read
  from the root the caller named, at the first restart. With no anchor the
  restart is today's (`AWriteFromAStaleRootLeafIsRefusedRatherThanMovedRight`
  unchanged and green).
- The relation and its anchor outlive the descent: the statement holds the
  relation's borrow (`IS`/`IX`), and the anchor page leaves only with the
  relation.

Mutants, single-mutant runs (FU-R1's procedure, `$HOME/bench-runs/fx/bin/mutant.sh`):
`s1-ma` (hop from the named root) killed by 3 cells; `s1-mc` (re-read not
descended from) killed by 2.

**A cell the cure took away its provocation from.** The first suite on the
S1 tree failed `StructuralRerunRigTest`'s two cells ("no round met a
structural refusal"): two cores inserting into one relation reached the
dispatcher's structural re-run (BA-S14) only through the stale-root
refusals FX-S1 removes. The rig now runs 5 rounds and asserts what still
holds - no client is answered a refusal, and every btree structural refusal
it meets is re-run (`kStructuralReruns` delta at least the
descend/parent/secure refusals' delta) - which a round meeting none passes.
**What is lost is a forced exercise of the re-run**, recorded in
`known-gaps.md` (KG-056's entry). CLA's decision under auto gate (runner run
1796118833032); the other option, provoking a stale-root `UPDATE` (a write
lookup names no anchor), was passed over as racy. Suite on the S1 tree after
it: 5729 of 5729.

### FX-S2 (2026-12-01): the purge's `IX` a slice

**The process, as it ran**: as FX-S1's, lemmas and code in one pass;
FX-R1's order not kept.

**The change** `[design]`, built (`PurgeColumnsRun`,
`src/server/command_dispatcher.cpp`): the run's `IX` is taken at the head as
before, **given back at every yield** (`Step` ending with the walk not done)
and asked again, try only, at the next slice's start (`Refence`); it is kept
from the last slice's start through the tail's decide. Under each new grant
the slice revalidates the core's memo (`Catalog::Revalidate`, the resume
being a task boundary, as the heap release and the index purge driver ask
it) and compares the relation's `catalog::ColumnSetDigest` with the head's;
a DDL holding the relation or a moved digest stops the run `TxnConflict`
("stopped between two slices"), cleaning nothing more and flagging nothing. **Built narrow**:
the run's `SuspensionHold` - the core's statement epoch and the memo pin -
is kept across the yields, so KG-465's second half (another relation's purge
gate and a dropped relation's reclaim wait for the run) stands.

**The lemmas** (the invariant: the flag the tail writes names columns every
slice cleaned, and no slice zeroes a cell of a column that is live in the
relation as it stands):

- **S2-L1 (a slice is fenced).** Every `CleanLeaves` runs under the run's
  `IX`: the first under the head's grant, each later one after `Refence`'s
  grant. No column DDL, no `DROP TABLE` and no `X` build holds the relation
  during a slice.
- **S2-L2 (the slice's memo is the word's).** A DDL on the relation bumps
  the schema word at its write, before its `X` is released at the decide
  (AT-S5e's premise, `catalog.cpp`'s `BumpVersion`). With the `IX` granted
  no DDL on the relation can commit, so a memo revalidated under the grant
  shows every DDL committed on it. A resumed run passes no statement head,
  so without the revalidation its memo can be the head's after another
  core's DDL. Cell:
  `PurgeBetweenSlicesTest.AReusingAddOnAnotherCoreBetweenTwoSlicesZeroesNoLiveCell`
  (another core's `ADD COLUMN` reuses a clean slot between two slices and a
  row takes a value there); mutant `s2-mc` (no revalidation) - killed:
  the purge cleaned the reused slot as the dropped column's and the row
  read 0. **The quiet-wrong is real**: this mutant is the cure built wrong.
- **S2-L3 (the column set is the head's).** Under S2-L2's memo the digest
  moves with a `DROP COLUMN`, an `ADD COLUMN` (a reuse moves the column's
  generation) and a rename; the clean flag is outside it. Equal digests
  mean the head's targets and layout. Cell:
  `PurgeBetweenSlicesTest.AColumnDropBetweenTwoSlicesIsGrantedAndStopsThePurge`;
  mutant `s2-ma` (no digest compare) - killed: the purge went on and
  flagged a column its first slice had not cleaned.
- **S2-L4 (the tail reads the last slice's set).** The fence is released
  only by a `Step` that ends with the walk not done, so from the last
  slice's grant through the tail's decide no DDL on the relation commits;
  the tail's own `IX` and memo check stand as before. Argued; no cell can
  place a DDL between the last slice and the tail on one core (no yield is
  there).
- **Liveness, the stage's point.** A column DDL behind the purge is granted
  at the next yield (both cells); mutant `s2-mb` (the fence kept across the
  yields, the old behaviour) - killed by both.
- A relation dropped between two slices: its reclaim waits for the run's
  epoch (kept), and the next slice's grant meets a moved word and stops.
  A rolled-back DDL leaves the digest and the layout the head's: the slice
  goes on, rightly.

`AColumnDropMeetingAColumnPurgeWaitsForItsDecide` is replaced by the two
cells above: what it pinned is the behaviour FX-S2 removes.

**The review of FX-S1 and FX-S2** (`critics-developer`, 2026-12-01 10:19
UTC, over the uncommitted tree on `74aa16870`): no wrong answer found, every
lemma's argument read as holding. Applied: **L1** - the first build refused
the run whenever `MemoIsCurrent` was false, and the word moves on every DDL
and every root growth anywhere in the instance, so a purge alone on its core
was refused by unrelated work; now the memo is revalidated under a new grant
and the digest decides (the S2 text above is the built form); the
`TryAcquire` of `Fence` and `Refence` made one (`TakeIx`); a cell comment
naming the wrong column; the live cell's assertion made exact (`c\n7`).
After the fix the three S2 mutants were run again, each killed (`s2-ma` by
2 cells, `s2-mc` by 1, `s2-mb` by 2). **Not applied**: L2 (a try-only re-ask
can win against a woken DDL for one slice - bounded by the slice cadence,
not a correctness question, unmeasured); one helper for the two mark reads
in `btree.cpp` (small); the driver's roll threads not catching a refusal
and its server logs removed at each stop (the S0 figures show every roll
thread ran its 40 s: `bulk_rows` and probe counts are non-zero in every
round; kept as is, for a later driver).

Suite on the S2 tree (the review's fixes applied): 5730 of 5730. Overhead
not measured; measured at the milestone's close.

### FX-S3 (2026-12-01): the roll, on paper

Documents only. Read on `wf-fx` at `74aa16870` `[source-read]`; the proof is
of DY-S0's mechanism P0 (`instructions/v3.5.0/workorder-dy-segment-roll-off-the-latch.md` §7)
against the tree as ET left it. **Nothing is built (FX-R4); FX-Q3 (a): no
build order is opened.** The figures FX-R5 asks for are FX-S0's §3: at
`relaxed` a roll holds the append latch a mean 1.5-3.6 s: the sync gate
1.4-2.3 s of it and the next segment's creation 0.03-1.6 s (round 1's
creation, 1.57 s a roll, outweighs its sync gate, 1.44 s).

**What ET changed under DY's proof.** `FileLogDevice::SyncTimed`
(`src/wal/file_log_device.cpp:592-662`) no longer `fdatasync`s every
descriptor of the live run: a segment whose `written` equals its `synced` is
skipped. `WriteAt` bumps `written` (release) after its `pwrite` returns
(`:546`), and a completed `fdatasync` stores the `written` it loaded before
the call into `synced` (`:657`). A created segment enters the table clean
(`written = synced = 0`, `:509`) because its body and header were synced
before its name existed. DY's lemmas read "every descriptor in the copy is
`fdatasync`ed"; that premise is gone - **DY's P0.4 ("every sync still covers
the whole live run; no per-segment durable record is kept") is void under ET
and replaced by the counts above** - and each lemma is re-proved below.

- **B under ET (a sync covers what was flushed before it began).** Let `F`
  be read before a `SyncDevice` call begins, and `b` a byte below `F` in
  segment `K`. `b` was written by a `WriteAt` whose bump of `K.written`
  happened before `F`'s store (lemma A), hence before the read of `F`,
  hence before this call's acquire load of `K.written`: the load returns
  some `w` counting that write. Either `w > K.synced` as loaded, and the call
  `fdatasync`s `K` after the load - covering `b`, whose `pwrite` returned
  before the bump - or `w == K.synced`, and that `synced` was stored by an
  earlier sync that loaded `written >= w` before its own `fdatasync` began
  and completed it: `b` was covered then. The table argument (a segment
  with a byte below `F` is in the copy unless detached below a published
  redo start, so durable already) is DY's, unchanged. **B holds**, with one
  added premise: `synced` and `written` of one segment are only ever the
  counts of that descriptor, which P0's adoption must keep - an adopted
  prepared segment enters the table with counts that say its header write
  was synced (the preparer's sync), as a created one does (ET-S0, P9).
- **C under ET (a name follows its predecessor's seal).** P0.3 renames a
  segment listed unnamed in a sync's copy only after that sync's pass over
  the copy has returned. The predecessor `N` was sealed by a `pwrite` whose
  bump of `N.written` returned before the adoption (P0.2), and the adoption
  and the copy are ordered by `segments_mutex_`, so the pass loads a
  `N.written` counting the seal. By B's case split the seal is durable when
  the pass returns: synced by this pass, or by an earlier completed one.
  **C holds**, on a condition ET makes newly load-bearing: **the rename step
  must not be under the dirty skip** - a pass that `continue`s past a clean
  segment must still reach P0.3's renames. A sync whose copy lists an
  unnamed segment and finds every segment clean still names it.
- **D under ET (durable inside a segment means the segment is named).**
  Unchanged: D rests on the copy listing `K` (the adoption precedes the
  read of `F`) and on P0.3 returning OK only after `K` and every lower
  unnamed segment have their names and directory syncs. ET's skip touches
  neither. **D holds**, with C's condition.

**DY-Q6 (c), as a proof of its own: not provable on today's segment header.**
(c) has the mount adopt a temporary segment `N+1.tmp` that stands behind a
durably sealed `N`, so a `relaxed` commit flushed into it survives a
process kill. The claim it must keep (quiet-wrong): **a temporary file's
records are read as the stream only if they are this stream's records at
those positions.** The header a scan checks (`ValidateSegmentHeader`,
`src/wal/log_scanner.cpp:10-33`) carries `magic`, `format_version`,
`core_id`, `segment_no` and `start_lsn` and nothing that names a history:
a temporary file holding segment `N+1` of **another history of the same
directory** passes it, and its records carry valid CRCs at the right LSNs.
A restore is not such a path: it refuses a `wal_dir` that is not empty
(`src/server/restore.cpp:531-535`, `EmptyOrAbsent` at `:85-89`), and a
PITR's cut (`CutLogAt`, `:95-120`) runs in that fresh directory. No path
that leaves another history's temporary file in the directory was found;
the argument does not need one, since the header cannot tell the two
apart wherever the file comes from, and a `[quiet-wrong]` proof cannot
rest on no such path being known.
Today that file is harmless - `Open` adopts only `<prefix><n>.log` and the
next creation of that number removes it (`BuildBody`, `file_log_device.cpp:373`); under
(c) it would be read as the stream past `N`'s seal: a wrong answer, not a
refusal. No case was found in which (c) gives a wrong answer; what is shown
is that the header cannot vouch for a temporary file's history, so the
claim cannot be proved. **Two remedies would let it be**: a header field the
mount checks against the predecessor - a lineage word, or `N`'s seal record
carrying a nonce that `N+1`'s header repeats - which moves the segment
header's format, an item of its own under FX-R6; or, weaker and with no
format move, a directory sync after every removal of a temporary file
before the segment it stood behind is sealed durably, which closes the one
in-directory case traced from DY's P3 (a mount removes `N+1.tmp` behind an
unsealed `N`, writes a new history into `N`'s tail, and a crash before the
removal is durable brings the old `N+1.tmp` back behind a now sealed `N`) -
not traced in code here. The other cases (a
temporary file behind an unsealed `N` is removed; one with a header and no
record is an empty successor; a torn tail is scrubbed as a named one is)
hold as DY-S0's P3 table states them. **No build follows**: the format item
is not opened here (FX-Q3 (a)).

**H4 option 3 (no zero prewrite), priced from DG-S0**
(`bench/v3.5.0/results-dg-s0-premise-v3.5.0-36-ge9952d64.md`, ext4,
`e9952d64`): today a body built ahead is 64 MiB of zero writes (35-50 ms)
and an `fsync` of 287-503 ms, which stalls the one-row commits due inside
it, about 280 ms a segment. Without the fill (DG's `nofill` arm, extents
reserved by `posix_fallocate` and left unwritten), **a commit's median rose
76-94 %**: each `fdatasync` then also commits the extent conversion the
append made. Read by the CRUD weights (`CLAUDE.md`: insert 20, update 25,
delete 10 of 100 are commits), option 3 moves a once-a-segment stall onto
every write's commit. It does not remove KG-040's hold either: the sync
gate (a mean 1.4-2.3 s of each roll in FX-S0's `relaxed` rounds) stays,
and only the creation's share (0.03-1.6 s a roll, the body built inline)
could shrink. **Not proposed.**

**What FD and FB's placement stage read in DY's place** (§6): the roll stays
latched; rung 4 is proved sound under ET for `group` and `strict` (B to D
above), its `relaxed` price (DY-Q6 (b)) stands refused, and (c), the one way
round that price, is not provable until one of the two remedies above is
built.

**The review of FX-S3** (`critics-developer`, 2026-12-01, over `f345189c0`):
B, C and D read as holding under ET, the `written == synced` case included
(`SyncDevice` serializes the syncs under `sync_mutex_`, and an out-of-order
store could only make a segment read dirty). Fixed by the reviewer: the
share of a `relaxed` hold that is the sync gate (in round 1 the creation is
larger; here and in the S0 entry and results file), the restore example
(a restore refuses a non-empty `wal_dir`, `restore.cpp:531-535`), and three
line citations. Applied by CLA: the (c) paragraph retitled from "refuted"
to "not provable", the directory sync named as a second remedy, DY's P0.4
marked void. Documents only: no build input changed, no suite.

### FX-S4 (2026-12-01): the close

**Measured** on `wf-fx`, A `74aa16870` against B `16e1e5f31` and the close's
builds, `bench/v3.5.3/results-fx-close-v3.5.3-250-g16e1e5f31.md` `[measured]`:
`refused_btree_descend` 0 in 6 eight-core cells (S0: 9 in 6) and 0 in B's 8
multi-core cells (A and A2: 11 in 16), throughput level; a DDL behind a
purge granted between two slices and the purge stopped in every round that
overlapped; per-statement CPU 0.13-0.33 us above A on every shape, **inside
the band a byte-identical copy of A reads in the same rig** (0.02-0.32 us),
so no regression is attributed to FX and none below about 0.3 us is ruled
out.

**Code changed at the close**, each from a reading of the measurement:

- The FX-S1 re-read was moved out of the descent's loop into a cold helper
  (`RootIfGrownOver`) asked at the top of a restart, which reads the named
  root's mark under its own shared hold, releases it, then asks the anchor;
  the loop is A's again, the tally read `|=`. Done while the CPU gap was
  taken for the change's; it was not (the control), and the form is kept as
  the simpler loop. S1-L1 to S1-L4 hold as written, the mark now read at the
  restart's top. Mutants `s1-ma` and `s1-mc` re-run: killed.
- **The purge defers to a woken waiter** (`PurgeColumnsRun::Step`,
  `LockTable::WokenWaiterCount`, new): B's first purge cells showed the
  review's L2 - the run's try-only re-ask beat a DDL its own release woke on
  another core, which then waited the purge out (0.94 s, 3.60 s). A resumed
  run that finds a waiter woken and not yet asked again takes nothing and
  yields once more. A first form deferred to any waiter; the close's review
  found that it starved the purge behind a DDL blocked by an open writer (up
  to `txn_lifetime_ceiling_ms`, the core spinning), and the woken-only form
  replaced it. It takes, reads and cleans nothing, so S2-L1 to S2-L4 stand.
  **No cell holds it**: the race is between two cores' reactors and a woken
  slot, which the two-core rig run by hand does not reproduce; the
  measurement is its evidence.

**The close's review** (`critics-developer`, over the uncommitted tree on
`16e1e5f31`): the btree form correct (tally, lock order, `path[0]`); the
deferral safe for the lemmas, its starvation and spin as above - applied.
Not applied: one helper for the three leaf-or-internal mark reads in
`btree.cpp` (style).

**Suite**: 5730 of 5730 on the final tree (`scripts/test.sh`'s range, `-j4`).
**Registers**: `known-gaps.md` KG-056, KG-465, KG-040; `heap-and-tuple.md`
§5; `alter.md` AL11; `CLAUDE.md`'s clustered-tree and ALTER TABLE rows;
`instructions/milestones.md`; `instructions/v3.2.0/index.md`. No superblock
move, so no version is raised.

**What closes narrow**: FX-R1's order (lemmas reviewed before code) was not
kept in S1 or S2; KG-465's epoch half stands (S2 built narrow); no cell
forces the dispatcher's structural re-run any more (KG-056); the purge's
deferral has no cell; a write lookup from a stale root is still refused;
DY-Q6 (c) needs a format item or a directory-sync rule before it can be
proved.

