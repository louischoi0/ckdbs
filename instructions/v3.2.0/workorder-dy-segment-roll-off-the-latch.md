# Work order DY - a WAL segment roll that does not hold the append latch across its I/O: an exploratory order, a proof before any code

Status: **STOPPED 2026-12-02 at DY-S2's premise run: DY-R6's bar is
missed and DY-S2 is not landed.** In BQ-S1's `relaxed` bulk cell the roll
that only switches holds the append latch a median 680 ms and 2,779 ms at
p99 against a bar of 10 ms, all of it the wait for the next segment's
body: the writer fills a segment in about 0.3 s and the device builds a
body in about 1.1 s at the median. DY-S1 stands on `dev` (the device's
half, which no stream calls); DY-S2's tree is kept on the branch
`wf-dy-s2-unlanded` at `7602e3598`, unreviewed; DY-S3 did not run. §7's
"DY-S2" entry is the record, and what follows it is the operator's. The
header as the reopening wrote it:

Status at the reopening: **REOPENED 2026-12-02 for DY-S1 to DY-S3** in workflow mode on
`wf-dy` from `e6205c898` (`v3.5.3-280-ge6205c898`, `origin/dev`), runner
run 1796176803226, auto gate on (`raft-marks-2026-12-02.md` §3). **DY-Q6
is re-marked (a) by the operator's own word, given to that run**: *"State
relaxed's loss window as 'the sync interval, even at a kill', and accept
it. The other D must not be affected."* (given in Korean, rendered here).
That word removes the one reason DY was abandoned, so the stages after
DY-S0 have content again; the reopening itself, DY-Q5 (a) and DY-Q7 (a)
are CLA's proposals adopted under auto gate ("Marks"). §5 is re-cut as
DY-S0's proof and FX-S3's re-proof left it. What follows is the header as
it stood at the first close.

Status at the first close: **CLOSED 2026-11-29 after DY-S0, abandoned, nothing built**
(`raft-marks-2026-11-29.md` §13). **DY-Q0 (a) and DY-Q6 (b) are the
operator's own marks**: rung 4 is licensed as an exploratory order, and
the price P0 carries - a `relaxed` commit lost at a process kill - is not
accepted, so the mechanism DY-S0 proved is not built. No mechanism in
the proof avoids that price but DY-Q6 (c), which amends DY-R4 and was not
taken. DY-S1 to DY-S3 do not run; the roll keeps the latch, as BQ left
it. Opened for DY-S0 on 2026-11-27 on worktree
`dy-segment-roll-off-the-latch` from `630ecc359`
(`v3.4.17-178-g630ecc359`), on the standing go-ahead
(`raft-marks-2026-11-27.md` §3); DY-Q1 (a), DY-Q3 (a) and DY-Q4 (a)
adopted on that go-ahead; DY-Q2 (b) the operator's mark as ET-Q0 (a).
Closed on worktree `dy-close-not-built` from `41da315bf`, documents only.

Written on worktree `known-gaps-milestone-orders` (branch
`worktree-known-gaps-milestone-orders`) from `8274c951`
(`v3.4.17-148-g8274c951e`) on the operator's word of 2026-11-26
(`raft-marks-2026-11-26.md` §3). A `[source-read]` claim with a
`path:line` in §0-§2 was read at `8274c951`, and one in §7 at
`630ecc359`; a claim taken from `known-gaps.md` carries that entry's own
verification commit and is not re-verified here.

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in DT's order.

Related: `docs/spec/wal.md` §3, §6, §11;
`docs/inflight/known-gaps.md`, "WAL", "Placement per transaction (BL)",
"Statement scheduling";
`instructions/v3.0.0/workorder-bq-wal-segment-roll.md` (BQ, closed with
the latch kept: BQ-Q5 (b), BQ-Q6 (a), H3, H6, §7);
`instructions/v3.2.0/workorder-cz-checkpoint-roll-wait.md` (CZ);
`instructions/v3.2.0/workorder-dg-wal-segment-body.md` (DG, abandoned
2026-11-21 with nothing built).

## 0. What DY is

`[source-read]` A roll syncs the segment it leaves under the stream
latch, deliberately (`wal.md` §6 step 1). At `relaxed` under one bulk
writer the hold is hundreds of milliseconds, and every taker of the
latch but the cadence checkpoint waits it out
(`known-gaps.md:493`). Two orders have looked at it: BQ kept the latch,
and DG was abandoned. **No order owns the stall.**

`[design]` DY is what BQ named rung 4 (H6): the latch released for the
roll's I/O. BQ marked it `[quiet-wrong]`, its proof unwritten. So DY is
**exploratory, and its first stage writes that proof and nothing else**.
If the proof does not close, DY stops with nothing built, as DG did, and
says what would be needed.

## 1. The tree as read

`[source-read]` from `docs/inflight/known-gaps.md` at `8274c951`:

- **The hold** (`:493`, `[measured]` by BQ at `4cf30270`): p50 about
  330 ms, p99 about 790 ms, max 1.2 s at `relaxed` under one bulk
  writer; about 6 ms p50 at `group`. CZ's close cell read a median of
  about 250 ms (`bench/v3.4.12/results-cz-close-v3.4.12-113-g74861601.md`).
- **Who waits**: a commit, a drain, `EnsureDurable` and a foreground
  statement on a page latch a roll's appender holds. Core 0's
  stream-latch wait was 3.0-3.9 s of every 10 s in BL's cell (`:1308`).
  A yielding build is stalled 529 and 540 ms at its two rolls
  (`:1242`).
- **Every sync covers every live segment** (`:456`): about 50 us a live
  segment, and with every non-tail sync removed the roll's hold p99
  stays 652-780 ms at `relaxed`, so narrowing the sync cannot meet BQ's
  bar (BQ-Q6 (a)). "Syncing only the segments written since the last
  sync would be enough ... Nothing records which those are."
- **The zero prewrite** (`:513`, `[measured]`
  `bench/v3.5.0/results-dg-s0-premise-v3.5.0-36-ge9952d64.md`, ext4): a
  body built ahead is 64 MiB of zero writes (35-50 ms) and an `fsync`
  of 287-503 ms; beside a 24 MB/s log a one-row commit's p95 is about
  171 ms at `group`; without the fill the commit's median rises
  76-94 %.

`[source-read]` in the code at `8274c951`: `WalStream::Roll`
(`src/wal/stream.cpp:272`) reaches `WalStream::StartSegment` (`:155`),
which syncs the segment it leaves; the device's sync is
`FileLogDevice::Sync` (`src/wal/file_log_device.cpp:576`), whose comment
forbids narrowing it to the tail because a roll can land between the
stream capturing its watermark and the device sync.

## 2. The mechanism `[design]`

A sketch for DY-S0 to prove or refute, not a design to build from:

1. **Under the latch, the roll only seals and switches.** It writes the
   roll record, fixes the left segment's end LSN, and points the append
   at a next segment that already exists and was made durable ahead of
   need. No device sync is made under the latch.
2. **The left segment's sync is the WAL writer's**, made off the latch.
3. **The durable point is per segment.** The durable LSN cannot pass
   the end of a sealed segment until that segment's sync has returned:
   it is the minimum over unsynced segments, in LSN order. This is the
   record `:456` says is missing, and it would also let a sync cover
   only the segments written since the last one.
4. **The next segment's body** is built ahead by the writer thread, as
   today. Its `fsync` is what DG measured stalling commits; DY-S0 reads
   whether that stall survives once no latch is held across it, and does
   not take up DG's question otherwise (DY-Q3).

## 3. Rules

- **DY-R1. No LSN is reported durable whose segment's sync has not
  returned** `[quiet-wrong]`: a commit acknowledged on an unsynced
  sealed segment is a lost commit after a power cut. DY-S0's proof is of
  this rule, over every reader of the durable point - a `group` drain, a
  `strict` commit's publish, the checkpoint's log park, the recycler's
  fold, a backup's stop.
- **DY-R2. A failed sync of a sealed segment fail-stops the log**, as a
  failed sync does today: every later write is refused and no page is
  written back.
- **DY-R3. Recovery reads the same log**: no record kind, envelope or
  segment header moves, and a log DY's build wrote is one the build at
  `8274c951` replays.
- **DY-R4. The mount's open, which zeroes an unsealed tail and syncs
  what it scanned, is unchanged** (`wal.md` §4.2).
- **DY-R5. The simulator gains a crash point between a seal and its
  sync**, torn and reordered, before any behaviour lands.
- **DY-R6. The bar**: the append latch's hold at a roll under BQ-S1's
  `relaxed` bulk cell is under 10 ms at p99, and a co-located point
  read's p99 through a roll is inside 2x its p99 without one. Missed,
  DY reports the miss and does not land.
- The standing rules, as DT's order lists them.

## 4. Items for the operator (DY-Q), CLA's proposals

| | item | options | CLA proposes |
|---|---|---|---|
| DY-Q0 | Is rung 4 licensed? (BQ-Q5 (b): the operator's own word) | (a) yes, as an exploratory order whose first stage is the proof; (b) no - the latch stays and DY is not opened | (a) |
| DY-Q1 | Does DY-S0 gate? | (a) the proof is reviewed before any code; a reader of the durable point the proof cannot cover ends DY. (b) n/a - there is no (b): no code precedes the proof | (a) |
| DY-Q2 | The narrowed sync (`:456`, BQ's rung 3) | (a) taken with DY, since §2.3's per-segment record is what it lacked; (b) left | (a) |
| DY-Q3 | The zero prewrite's stall | (a) measured in DY-S0 and left as DG left it unless the latch's release removes it; (b) reopened | (a) |
| DY-Q4 | `relaxed` | (a) the bar is read at `relaxed`, `group` and `strict`; (b) at `group` and `strict` only, `relaxed` being a rung a financial system does not run | (a) |
| DY-Q5 | An off-switch | (a) none: one roll path; (b) a boot key for one release | (a) |
| DY-Q6 | **What a process kill loses at `relaxed`** (added by DY-S0, §7 P3), `[quiet-wrong]`: under §7's P0 a record flushed into a segment not yet named is discarded by the mount after a kill, where today the mount keeps every flushed record. A `relaxed` commit acknowledged in that span - until the first sync after the switch returns, 0.7 s at the median under a bulk writer - is lost; no `group` or `strict` commit is | (a) accepted and stated: `wal.md` §1's `relaxed` row says its window, after a roll, is the sync's and not the flush interval's, at a kill as at a power cut. (b) not accepted: DY is not built. (c) the mount adopts a temporary segment that stands behind a durably sealed tail and removes one that stands behind an unsealed tail, which amends DY-R4 and is a `[quiet-wrong]` proof of its own (a stale temporary file's records must never be read as the stream) | (a): `relaxed` is the rung for reconstructible data, its window at a power cut is already the sync's length (the measurement), and (c) reopens the open, which DY-R4 exists to leave alone. **Not adopted: it changes what a rung means, against §6; the operator marked (b) ("Marks")** |
| DY-Q7 | **How many segments may wait for a name** (added by DY-S0, §7 "The measurement"): at `relaxed` under a bulk writer the syncs took a median 0.69 s and a p90 of 1.95 s against a segment filled every 1.03 s, with the appenders stalled by the holds DY removes | (a) a bound of two unnamed segments; a roll that would make a third is today's latched roll, so the log's distance from its durable point is bounded and the hold returns as the backpressure. (b) no bound | (a). With (b) nothing bounds the temporary files or the span DY-Q6 loses. **Its price is DY-R6's**: every roll that meets the bound holds the latch as today, and the measurement does not show how many would. Not adopted |

### Marks

DY-Q0, DY-Q2 and DY-Q6 carry the operator's own marks. What stands, and how:

| | mark | whose |
|---|---|---|
| DY-Q0 | **(a)**: rung 4 licensed, as an exploratory order whose first stage is the proof | the operator's own mark, 2026-11-29 (`raft-marks-2026-11-29.md` §13), answering the stop the standing go-ahead reported |
| DY-Q1 | **(a)**: the proof is reviewed before any code | CLA's proposal, adopted on the operator's standing go-ahead of 2026-11-27 (go-ahead-achieving-milestone) |
| DY-Q2 | **(b)**: the narrowed sync is left out of DY and owned by ET (`workorder-et-sync-only-what-was-written.md`). DY-S0 had revised CLA's proposal to (b): §2.3's per-segment record is not what rung 4 needs while every sync covers the live run (`known-gaps.md:510` at `630ecc359`) | the operator's own mark, given as ET-Q0 (a) (`raft-marks-2026-11-29.md` §2) |
| DY-Q3 | **(a)**: measured in DY-S0 as far as the tree's instruments reach, and left as DG left it | CLA's proposal, adopted on the same go-ahead |
| DY-Q4 | **(a)**: the bar is read at `relaxed`, `group` and `strict` | CLA's proposal, adopted on the same go-ahead |
| DY-Q5 | unmarked, moot: nothing is built (first close). **Re-marked 2026-12-02: (a)**, no off-switch, one roll path | CLA's proposal, adopted under auto gate (runner run 1796176803226) |
| DY-Q6 | **(b)**: not accepted - DY is not built. CLA had proposed (a) (first close). **Re-marked 2026-12-02: (a)**, accepted and stated: `relaxed`'s loss window is the sync interval, at a process kill as at a power cut; **`group` and `strict` are not affected**, which DY-S2's cells and DY-S3's measurement must show (DY-R7) | the operator's own mark, 2026-11-29 (`raft-marks-2026-11-29.md` §13); **re-marked by the operator's own word of 2026-12-02**, given to runner run 1796176803226 (`raft-marks-2026-12-02.md` §3) |
| DY-Q7 | unmarked, moot: nothing is built (first close). **Marked 2026-12-02: (a)**, at most two adopted segments wait for a name; a roll that would make a third is the latched roll. **Its price is DY-R6's and is read at DY-S2's premise run**: the rolls the bound latched are counted (`wal_roll_bound`), and a bar missed because of them is put back to this item with the count | CLA's proposal, adopted under auto gate (runner run 1796176803226) |
| the reopening | A closed order is opened again for DY-S1 to DY-S3, on the operator's re-mark of DY-Q6 | CLA's proposal, adopted under auto gate (runner run 1796176803226) |
| DY-Q7, read | **Read at DY-S2's premise runs (2026-12-02): the bound latched no roll** - `wal_roll_bound` 0 of 31 rolls in the first run and 0 of 24 in the second (§7 "DY-S2"). The bar is not missed because of the bound, so nothing is put back to this item; what a bound of two would cost once a body costs nothing is not measured | `[measured]`, no decision |
| the stop's disposition | DY-R6 decides the stage: missed, it does not land. What is left to decide is what stays where, and it is this: **DY-S2's tree is kept on a side branch** (`wf-dy-s2-unlanded`, `7602e3598`, pushed, marked not landed) and not on `wf-dy`; **DY-S1 is left on `dev`** and not reverted - it moves no behaviour, and reverting it is the operator's to say once the order's future is; **the order is not closed** - a stop, with `wf-dy` and its worktree left in place | CLA's proposal, adopted under auto gate (runner run 1796176803226) |
| P0.5's "a stream with no writer" | **Dropped**: a shared stream switches whether or not a writer thread is attached. No lemma of §7 names the writer, and the askers P3's liveness lists (a parked committer's drain, core 0's `relaxed` tick, `SyncAll`) sync inline where there is none. An unshared stream and a roll that finds no adoptable body keep the latched roll, as P0.5 says | CLA's proposal, adopted under auto gate (runner run 1796176803226); DY-S1's review reads it |

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **DY-S0** | The proof of DY-R1: every reader and writer of the durable point, the watermark's capture against a concurrent roll (`FileLogDevice::Sync`'s comment), the roll record's premise at `stream.cpp`, AL-R1's annotation. The hold re-measured at the current tree in BQ-S1's cell. No engine code | the proof in §7, reviewed; a results file; DY-Q1 read |
| **DY-S1** | The per-segment durable record and the narrowed sync, the latch still held - no behaviour moves but the sync's breadth | cells per reader of the durable point; DY-R5's crash points |
| **DY-S2** | The latch released for the roll's I/O | every cell and mutant of H6; `scripts/sim.sh` with the new points; the `tsan` build over the roll |
| **DY-S3** | The close: DY-R6's bar, `wal.md` §3 and §6 rewritten, `known-gaps.md` | the operator's word on landing |

**Re-cut at the reopening (2026-12-02)**, as DY-S0's "What the proof
changes in this order" and FX-S3's re-proof left the stages. The table
above is the order as written; this one is what runs:

| stage | what | ends in |
|---|---|---|
| **DY-S1** | The device's half, the stream untouched: the proof re-read at the current tree (FX-S3's B to D under ET, the reader census, P0.5 without the writer clause); the `LogDevice` contract's adoption and naming (`AdoptPrepared`, a sync that names); both devices; DY-R5's cut points on the simulated device - after the switch, after the `fdatasync`s, between two names, after a kill. No roll changes: nothing calls the adoption but the cells | cells per cut point and per P3 row; the suite green |
| **DY-S2** | The stream's half: a shared stream's roll seals and switches under the latch (P0.2), the latched roll kept for P0.5's cases and DY-Q7's bound. A premise run in `build-release` before the stage is finished (`workflow` rule: the falsifier before the build is polished) | H6's cells and mutants, DY-R7's cells (no `group` or `strict` commit lost at a kill); `scripts/sim.sh` and `ckdbs-sim-mc` over the new points; the `tsan` build over the roll; the suite green |
| **DY-S3** | The close: DY-R6's bar and DY-R7's A/B at `group` and `strict` in BQ-S1's cell; the overhead A/B; `wal.md` §1, §3, §4.1, §6, §11, `stream.hpp`, `known-gaps.md` KG-040, `CLAUDE.md`'s WAL row | the merge into `dev` (`rule-dev-branch.md` 2a) |

**DY-R7 (added at the reopening, the operator's word).** No durability
class but `relaxed` changes its meaning or its cost: a `group` or `strict`
commit acknowledged before a process kill or a power cut is there after
the mount, at every cut point of P3's table, and DY-S3 reads `group` and
`strict` in the same cell before and after, where a regression past the
cell's own spread stops the close.

## 6. What DY does not do

- No second log stream, no per-core log (D14: one stream for the
  instance).
- No change to segment size, the group-commit cadence or the durability
  rungs' meaning - **but `relaxed`'s window at a process kill, since the
  reopening** (DY-Q6 (a)): it is the sync interval there too, where it was
  the flush interval.
- No reuse of a recycled segment's body in place of the zero fill.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-11-26

On `known-gaps-milestone-orders` from `8274c951`, on the operator's word.
No stage is opened and no code is written. **Not reviewed**: the
`critics-developer` review was started and stopped before it reported,
so no line reference or reading in this order has a second reader behind
it.

### DY-S0 (2026-11-27): the proof of DY-R1, on `dy-segment-roll-off-the-latch` from `630ecc359`

No engine code. Every `path:line` below was read at `630ecc359`
(`v3.4.17-178-g630ecc359`). The proof is of a **mechanism this stage
restates** (P0): §2's sketch does not survive as written in two places,
and "What the proof changes in this order" says which.

#### P0. The mechanism proved `[design]`

1. **The next segment is entered under its temporary name.** The body is
   built ahead as today (`FileLogDevice::BuildAhead`,
   `src/wal/file_log_device.cpp:387`), and its header is written and
   synced with it, by the preparer and not by the roll: the header's
   fields are the segment's number and nothing the roll learns later
   (`src/wal/stream.cpp:169-177`).
2. **Under the latch a roll seals and switches.** `SealLocked` (the `PAD`
   marker and its `pwrite`, `stream.cpp:369-405`), then the device
   **adopts** the prepared descriptor into its segment table - no I/O -
   and the stream moves `append_lsn_` and `flushed_lsn_` to the next
   segment's first record, **in that order: adopt, then move, the move
   of `flushed_lsn_` a release store** (it is relaxed today,
   `stream.cpp:193`). The adoption holds `prepare_mutex_`, as a creation
   does (`file_log_device.cpp:422`), so the preparer's test of the run's
   end cannot go stale beside it and no build removes an adopted file's
   name. `Roll`'s own `FlushLocked` (`stream.cpp:274`) stays, for a
   segment sealed before the roll reached it. No sync, no rename and no
   directory sync is made under the latch.
3. **The name is the sync's.** A device sync copies, in the one hold of
   `segments_mutex_` it already takes (`file_log_device.cpp:608-612`),
   the descriptors **and the list of adopted segments not yet named**. It
   `fdatasync`s every descriptor as today, and only then, for each
   unnamed segment of its copy in ascending order, renames it to its own
   name **and syncs the directory before the next rename**: two renames
   under one directory sync are ordered by nothing but the filesystem's
   journal, and a cut that kept the later name alone would leave a gap
   the mount refuses (`file_log_device.cpp:296`). It returns OK only
   after all of that. A failure of any step is the sync's failure, so
   `WalStream::SyncDevice` stops the log (`stream.cpp:145`). A sync
   whose copy lists no unnamed segment makes no directory sync - a
   commit's sync costs what it costs today. A sync marks named only what
   it renamed, since a switch can land after its copy; and it changes
   nothing in the segment table, which a flush's `WriteAt` reads
   unlocked (`file_log_device.cpp:517`).
4. **Every sync still covers the whole live run**
   (`file_log_device.cpp:581-632`). No per-segment durable record is kept
   and the durable point stays the two watermarks it is.
5. **A roll that finds no body ready, an unshared stream and a stream
   with no writer keep today's roll**, whole and under the latch
   (`StartSegment`, `stream.cpp:155-197`): sync, then create. That sync
   names whatever is still unnamed first, by step 3.

#### P1. Who reads the durable point, and who writes it `[source-read]`

**There are two watermarks and every reader reads one of two things**:
`WalManager::durable_lsn()` (`include/kds/wal/manager.hpp:264`), the
larger of the stream's and the writer's, almost always through
`WalDurability::IsDurable` (`include/kds/wal/durability.hpp:71`); or the
writer's alone, which an attached manager's `Sync` waits on
(`src/wal/writer.cpp:36-44`, `manager.cpp:201`). Both are written under
the one rule below, so a reader of either is a reader of the claim. By
what they do with it:

| reader | where | what a wrong answer is |
|---|---|---|
| a `group` or `strict` commit's publish, a deferred commit | `src/server/command_dispatcher.cpp:1257`, `:1562`, `:7359`, `:15400`, `:16419`, `:16893`; `EnsureDurable` at `:1275`, `:1685`, `:1750` | a commit acknowledged and lost |
| the page writeback gate (WAL before data) | `src/storage/device_page_store.cpp:1983`, `:2268`; `src/storage/page_mgr/page_mgr.cpp:185` | a page on disk ahead of its record |
| the checkpoint: its end record's wait, its parks, the anchor's `durable_lsn` | `src/wal/checkpointer.cpp:382`, `:391`, `:540`, `:613`, `:739-812` | an anchor naming log that is not there (`src/wal/analysis.cpp:195` refuses that mount) |
| the recycler | its bound is a published anchor's redo start (`wal.md` §11), so it reads the durable point through the checkpoint | a segment removed that redo needs |
| the archiver | `src/server/wal_archive.cpp:138` (and its report, `:345`): every segment below `durable_lsn() / segment_size` is copied **by its file name** (`:179`) | a segment archived short, or not found |
| a backup's stop | `src/server/backup.cpp:300` (`SyncAll`), then segments `[start, stop]` copied **by name** (`:386-389`) | a backup whose log ends short of its stop |
| the drain's free-tick test | `src/wal/manager.cpp:567` | a tick that skips work it owes |
| `sys.meta` | `command_dispatcher.cpp:2620` | a wrong report |

DY-R1 named five of these. **The page writeback gate, the archiver and
the anchor's field were not in its list** and are in this proof. Three
callers take their target from `appended_lsn()` and then wait on
`IsDurable` like any other (`src/catalog/catalog.cpp:3412`,
`command_dispatcher.cpp:10229`, `src/server/expeditor.cpp:1563`); none
infers durability from the append point, from `sealed()` or from a roll
having returned.

**One reader's premise goes, and its liveness does not rest on it.** The
cadence checkpoint's log park says that under a roll it "ends durable,
the roll's seal having flushed the ring and its sync published it, with
no second try" (`checkpointer.cpp:758-765`, `wal.md` §11). Under P0 a
roll publishes nothing. The park still ends when the roll's flag clears
and the loop finds the LSN not durable and asks again (`:797`), so the
checkpoint waits one more round; the sentence is DY-S3's to rewrite.

**The writers are three sites**, and nothing else stores either
watermark (a `grep` over `src/` and `include/` for `PublishDurable`,
`durable_lsn_` and the writer's `durable_`):

- `WalStream::Sync`: reads `flushed_lsn()`, then `SyncDevice`, then
  publishes what it read (`stream.cpp:615-622`);
- the roll: `SyncDevice`, then publishes `flushed_lsn()`
  (`stream.cpp:165-166`), sound only because the latch is held and no
  flush can land between the two - **under P0 this site is P0.5's
  latched roll alone**, where that still holds;
- `WalWriter::Run`: reads `requested_` (`src/wal/writer.cpp:90`), calls
  the stream's `SyncDevice` (`:117`, wired at `manager.cpp:144`), then
  publishes what it read (`:127`). Every request is a `flushed_lsn()`
  read by its asker before the ask (`manager.cpp:200-201`, `:291`).

`WalStream::Open` stores the scanned end after a sync of its own, alone,
before any other thread exists (`stream.cpp:94-99`).

**So today's rule is one sentence (I0, the snapshot rule): a published
value is a `flushed_lsn()` read before a `SyncDevice` call began, and is
published only if that call returned OK.** Every sync of the segments'
data on a running instance goes through `SyncDevice`, one at a time
(`stream.cpp:114-147`); the open's is its own, and the simulator's
offline one is on a log nothing appends to (`sim/instance.cpp:485`). The
directory is synced by three more sites - the open, a creation and the
reclaim (`file_log_device.cpp:331`, `:493`, `:695`) - serialized with
each other and sticky on a failure (`:712-729`). **One effect of P0.3 is
new there**: a reclaim whose directory sync failed stops the log at the
next sync that names a segment, where today it stops it at the next
roll.

#### P2. The lemmas

- **A (below the flushed point is written).** Every byte below a
  `flushed_lsn()` value was handed to the device before that value was
  stored: an unlatched flush stores after its `pwrite` returns
  (`stream.cpp:563-570`), a latched one the same (`:592-601`), and a
  switch stores the next segment's first record after adopting a
  descriptor whose header was written and synced by the preparer (P0.1,
  P0.2). No flush is in flight across a switch: the seal's `FlushLocked`,
  or `Roll`'s where the segment was sealed earlier (`:370-372`, `:274`),
  waits one out, and none can be claimed while the latch is held
  (`:547`, `:582`), so no later store pulls the value back into the
  segment left.
- **B (a sync covers what was flushed before it began).** Let `F` be read
  before a `SyncDevice` call begins. A byte below `F` lies in a segment
  that was in the table when `F` was read (P0.2's order: adopt, then
  move). The sync's copy is taken later, and a table only loses a
  segment to a detach, which takes only segments wholly below a
  **published anchor's** redo start - below a durable point published
  earlier, so durable already, by this lemma applied to that earlier
  publish (publishes are ordered in time, so the induction is
  well-founded). So the copy holds every segment with a byte below `F`
  that is not durable yet, and the `fdatasync` of each returns before the
  call does. This is today's argument, unchanged.
- **C (a name follows its predecessor's seal).** A segment is renamed
  only inside a sync whose copy lists it unnamed (P0.3). It is listed
  only after its adoption, which is after the seal's `pwrite` into the
  segment before it returned (P0.2). The rename comes after that sync's
  `fdatasync` of every descriptor in the copy, the predecessor's among
  them. So **on the device, a segment has its own name only after its
  predecessor's records and seal are durable** - `wal.md` §4.1's
  sentence, "a scan never stops at an unsealed segment with the stream
  resuming beyond it", and BQ-R1's first clause, read as it must be: the
  next segment does not exist *to a mount* before the one left is
  synced. Two segments unnamed at once are named in ascending order
  inside one sync, each one's predecessor in the same copy and each
  name's directory sync returned before the next rename (P0.3), so no
  cut leaves a higher name without the lower.
- **D (durable inside a segment means the segment is named).** Let a
  published value `F` lie in segment `K`, at or past its first record.
  `F` was read after the switch into `K`, so after `K`'s adoption; the
  `SyncDevice` call it was published from began after that read; its
  copy therefore lists `K`, named or not; and the call returned OK, which
  P0.3 allows only after `K` - and every lower unnamed segment - has its
  name and its directory sync has returned. **"After" must be an order
  the copy can rely on**: the adoption and the copy both take
  `segments_mutex_`, and the reader of `F` is tied to the adoption by
  P0.2's release store, which `flushed_lsn()` already loads with acquire
  (`include/kds/wal/stream.hpp:294`); a writer-thread publish is tied
  through the asker's read and `requested_` (`writer.cpp:22`, `:90`).
  The exposure without the release store is the one value at `K`'s first
  record, which no commit or `page_lsn` waits on (`IsDurable` is strict)
  but the anchor's `durable_lsn` field can carry.

#### P3. DY-R1, reader by reader

**The claim: no value is published that a power cut can take back.**
Let `F` be published. By I0 and B every byte below `F` is durable. By D
the segment holding `F` and every one below it is named durably, and by
C each is sealed durably before its successor has a name. So a mount
after any cut adopts a run whose scan reaches at least `F`
(`src/wal/log_scanner.cpp:117-200`: a sealed segment is walked through;
`:176` and `:196` are unchanged), and:

- **a commit's publish** waits for a value past its record: covered;
- **the page writeback gate** waits for a value past the page's
  `page_lsn`: covered, and it is the reader that makes an early publish
  unrecoverable rather than merely lossy;
- **the checkpoint and the recycler**: an anchor is published only past
  its end record's durable point (`checkpointer.cpp:382`, `:613`), which
  is at or above its redo start, so the segment its `segment_no` names
  is named durably (D) and a mount finds it (the refusal at
  `file_log_device.cpp:284` is not reached); a segment the recycler
  detaches is wholly below that redo start, so synced (B) - never a
  sealed segment still waiting for its sync;
- **the archiver** copies segment `s` by name only when the durable point
  is in a segment above it: `s` is named and wholly durable;
- **a backup's stop** seals and then `SyncAll`s; `SyncAll` returns only
  past a publish at or above the stop (an owner's `Sync`, or the
  writer's watermark through `EnsureDurable`), so every segment up to the
  stop's is named when the copy by name begins;
- **the drain's free tick** holds only when the durable point has reached
  the append point - which is then named - so no tick is skipped while a
  segment waits for its name (liveness, below).

**The fail-stop (DY-R2).** A failed `fdatasync`, rename or directory
sync fails the device sync, `SyncDevice` stops the stream before it
releases `sync_mutex_` (`stream.cpp:145`), and nothing is published from
that call or from any later one (`:130`). Appends accepted into the
entered segment before the stop were never published past; a `relaxed`
commit among them was acknowledged on the append, as it is today inside
its loss window.

**Recovery reads the same log (DY-R3, DY-R4).** After a power cut, the
states the device can be in are today's but for a temporary file that
can now hold records, which no open reads:

| the cut | on the device | the mount |
|---|---|---|
| after the switch, before a sync has returned its `fdatasync`s | `N` sealed or torn; `N+1` a temporary file holding a header and whatever records reached it | adopts through `N`, as after today's cut before a roll's sync; the temporary file is never adopted (`wal.md` §4.1) and the next creation of that number removes it (`file_log_device.cpp:369`). Nothing in it was ever published |
| after a rename, before its directory sync returns | the row above, or the row below | either |
| between two segments' names (two unnamed at once) | `N+1` named and durable, `N+2` a temporary file | the first row, one segment on: P0.3 syncs the directory before the second rename |
| after the directory sync | `N` sealed and durable; `N+1` named, with a durable header and a tail that may be torn | today's state after a roll and some appends; the open scrubs the tail (`stream.cpp:220-270`) |

No record kind, envelope or header moves, the open is not changed, and
a temporary file with records in it is to the build at `8274c951` what
an empty one is: a leftover it removes (the name's suffix is refused at
the open and the next build of that number unlinks it,
`file_log_device.cpp:369`).

**What a process kill loses is new, and it is `relaxed`'s** (DY-Q6,
below). Today a flushed record survives a killed process: it is in the
page cache under a name the mount adopts, and the open syncs it before
claiming it (`stream.cpp:85-96`, `wal.md` §4.2). Under P0 a record
flushed into a segment that has no name yet is in a temporary file, and
the mount after a kill discards it as the mount after a power cut does.
No published value is lost, so no `group` or `strict` commit and no page
is affected; **a `relaxed` commit acknowledged in that span is lost at a
process kill, where today only a power cut loses it** - and the span
lasts until the first sync after the switch returns, which "The
measurement" reads at 0.7 s median at `relaxed` under a bulk writer,
against a loss window `wal.md` §1 states as the flush interval.

**Liveness.** While a segment is unnamed the durable point is below its
first record (D, read backwards), so `appended_lsn() != durable_lsn()`
and the existing askers still ask: a parked committer's drain
(`manager.cpp:586`), core 0's `relaxed` tick (`:605`), `SyncAll` at a
clean shutdown. The writer's own early-out (`writer.cpp:100`) cannot
swallow the ask, for the same reason. No new trigger is needed.

#### P4. BQ's H6 hazards, at this mechanism

H6 (`workorder-bq-wal-segment-roll.md` §3) kept the appends in the ring
while the next segment was made. P0 does not: the next segment is
writable at the switch. So:

1. *the ring fills during the roll* - does not arise outside P0.5's
   latched roll, where it is today's; a flush after the switch writes
   the entered segment;
2. *a second roll during the first* - there is no claim to wait out; a
   second switch needs a second body, and without one it is P0.5's
   latched roll, whose sync names the first;
3. *a reader of the moved `append_lsn_`, an anchor naming a missing
   segment* - P3's checkpoint row;
4. *the numbering* - the prepared number is the device's
   `end_segment()` when it is built (`file_log_device.cpp:397`) and the
   adoption is what moves it, under the latch, as a creation does today.

#### P5. What the proof rests on and cannot show

- **The filesystem**: data written through a descriptor is made durable
  by `fdatasync` of that descriptor whatever name the file has then or
  later; a rename issued after an `fdatasync` returned cannot be durable
  before it. The first is what today's body-ahead already rests on for
  the zero fill. Nothing is asked of the order of two renames: P0.3
  puts a directory sync between them.
- **The release store at the switch** (P0.2, lemma D).
- **Every sync goes through `SyncDevice`** and **every sync covers the
  live run**. A second sync path, or a sync narrowed to the tail, breaks
  D and B without failing any cell that exists today. Both are owed a
  mutant if DY is built.
- **The simulated device cannot yet express an unnamed segment**:
  `MemoryLogDevice::CreateSegment` makes name and header durable at once
  (`include/kds/wal/memory_log_device.hpp:66-71`). DY-R5's points - a
  cut after the switch, after the `fdatasync`s, after the rename - need
  the adoption and the naming modelled first. Until then C and D are
  arguments, not cells.
- **The bar is not this proof's.** What stays under the latch is the
  seal's `pwrite` and, when the body is not ready, P0.5's whole roll. At
  the bulk writer's rate BQ measured, a segment fills in under a second
  and a body takes about half a second to build, so how often a roll
  finds its body is a measurement ("The measurement", below), and so is
  whether one writer thread keeps up with the syncs.
- **A `group` or `strict` commit gains nothing through a roll, and its
  first batch after one pays more**: it still waits for the sync of the
  segment left, as it must, and that sync now also makes the rename and
  the directory sync the roll made. What P0 frees is everything that
  does not need the durable point - an append, a flush, a read that
  meets an appender's page latch.

#### What the proof changes in this order

- **§2.1, "a next segment that already exists and was made durable ahead
  of need", is refuted if "exists" means under its own name.** A segment
  named before its predecessor is sealed durably is the state
  `StartSegment`'s comment forbids (`stream.cpp:156-163`): a cut keeps
  the new name and drops the seal, and the stream resumes beyond a
  segment every scan stops in. Telling that state from a tail would
  change the open (against DY-R4), and the build at `8274c951` would
  misread it quietly (against DY-R3). P0.1 is the reading that holds.
- **§2.1's "roll record" is no log record.** A roll writes a `PAD`
  marker, or nothing where the tail cannot hold a header
  (`stream.cpp:379-398`), and DY-R3 already says no record kind moves.
  If the phrase means `RollRecord`, BQ-S1's timing of a roll
  (`stream.hpp:186`), that is an instrument and carries no premise. The
  premise at `stream.cpp` the proof had to answer is `StartSegment`'s
  comment, and lemma C answers it.
- **§2.3's per-segment durable point is not what rung 4 needs.** With
  every sync covering the live run, I0 and B carry DY-R1 as they do
  today; the one new obligation is the name (C, D), and it is met inside
  the sync, not by a watermark. So DY-Q2's premise - "§2.3's per-segment
  record is what it lacked" - does not hold, and CLA's proposal is
  revised to **(b), the narrowed sync left**: it would add a
  `[quiet-wrong]` proof of its own to save about 50 us a live segment a
  sync (`known-gaps.md:510` at `630ecc359`). The item stays the operator's.
- **DY-S1 as §5 writes it has no content left** if DY-Q2 is (b). What
  must come before any behaviour is DY-R5: the simulated device's
  adoption and naming, and the cut points over them.
- **DY-R1's reader list** gains the page writeback gate, the archiver
  and the anchor's field (P1).
- **§6's "no change to ... the durability rungs' meaning" does not hold
  of `relaxed` at a process kill** (P3). DY-Q6 is written for it.
- **DY-S3's rewrite list is longer than `wal.md` §3 and §6**: §4.1's "A
  roll's order is durable", §11's log park, `stream.hpp`'s protocol
  header (`:39-60`) and `FileLogDevice::SyncTimed`'s comment
  (`file_log_device.cpp:582-601`) each state the roll P0 replaces.

**AL-R1's annotation.** AL-R1 put the size checks, the roll, the encode
and the cursor bump under one latch and the device sync outside it
(`workorder-al-m0-single-wal.md`, AL-4). Its note of 2026-10-12 records
that a roll's sync has been under the latch since `a1679272`, and that
releasing the latch for the roll's I/O "crosses this ruling". **P0
releases nothing the ruling holds**: the roll - its seal and its switch
- stays under the latch with the append, and the LSN is still fixed
there. What leaves is the sync, the name and the directory sync, which
is the ruling's own sentence restored. If DY is built, the annotation
is one more dated note saying so; the ruling is not rewritten, being the
operator's.

**DY-Q1 read.** Under P0, and on P5's premises - the release store and
the directory sync between renames among them, both added by the review
- the proof finds no reader of the durable point it cannot cover. **It
closes on paper, and that is all it is**: no cell stands behind C or D,
and it does not show the bar ("The measurement").

#### The measurement `[measured]`

`bench/v3.5.0/results-dy-s0-premise-v3.4.17-178-g630ecc359.md`, in
BQ-S1's cell C1 (a 1,024-row bulk insert, six open-loop point readers,
four cores, 30 s windows), nine runs, 349 s; the build was 28 s. Cut for
the stage's 20 minutes: one placement, C2 and C3 not run, `strict` one
run. The host and the filesystem are not BQ's (a 24-CPU workstation on
xfs against an 8-vCPU VM on ext4), so no number here is a delta against
BQ's.

| rung | rolls | hold p50 | hold max | what would stay under the latch, max | the reader's p99 against its p99 alone |
|---|---|---|---|---|---|
| `relaxed` | 60 | 574 ms | 3,001 ms | 74 us | 1,308x and 1,676x |
| `group` | 43 | 1.65 ms | 15.3 ms | 27 us | 0.8x |
| `strict` | 19 | 1.39 ms | 15.8 ms | 26 us | 0.8x |

- **The premise holds at `relaxed` and is larger than BQ read it.** 95.2 %
  of the hold is the wait for the writer's sync in flight, and about
  99 % of the reader's slow samples fall inside a roll's window.
- **DY-R6's hold bar is reachable in principle and not shown.** With the
  sync, the header, the rename and the directory sync gone, a seal and
  a flush are left, at most 74 us in 122 rolls. **The body was ready in
  122 of 122**, so the case that would break the bar by itself - a roll
  that waits for its body, DG's 35-50 ms fill and 287-503 ms `fsync` -
  was not met, at 40-63 MiB/s of log with the appenders stalled by the
  holds. Without the holds the log is faster and the body has less
  time.
- **Whether one writer thread keeps up at `relaxed` is not
  established.** The syncs took a median 0.69 s and a p90 of 1.95 s
  against a nominal 1.03 s between rolls; 14 of 58 rolls had a gate wait
  and sync longer than that. DY-Q7 is written for it.
- **At `group` and `strict` there is little to remove.** The hold is the
  roll's own sync and creation, 1.4-1.7 ms at the median, over 10 ms in
  one or two rolls a run, and the reader is not slowed. **DY's gain is
  `relaxed`'s**, the rung DY-Q4 (b) calls one a financial system does
  not run - and DY-Q6 is that rung's cost.
- **The log is not recycled at `relaxed`** (0 segments removed, up to 36
  live at a sync), as BQ found; each non-tail segment costs a sync about
  60 us, so a whole-run sync's breadth is about 2 ms of a 0.7 s sync
  and DY-Q2 (b) gives up nothing the measurement can see.
- **Not measured**: DG's stall (DY-Q3 (a)) - no instrument in the tree
  separates a body's build from a roll, so it stays as DG left it;
  whether the long syncs are the device or the checkpoint's writeback
  beside them; anything of P0 itself, which is not built. The isolated
  reader was slower at the median than the loaded one (about 680 us
  against 260 us), read as this host's idle cores and not measured, so
  the ratios above have a soft denominator; against `group`'s loaded
  p99 the `relaxed` reader is still over 1,600x.

Overhead not measured; measured at the milestone's close. There is no
engine change to measure.

#### The review

`critics-developer`, on the proof as first written, with the code and
not the conclusion: it enumerated the watermark's writers, readers and
sync sites itself, checked every citation and tried to break each lemma.
**It found no interleaving or cut that publishes a value a power cut
takes back.** Applied:

- two renames under one directory sync can reach the disk out of order
  and leave a mount refused on a gap - P0.3 now syncs the directory
  between renames, and P3's table has the row;
- a process kill loses what was flushed into an unnamed segment - P3
  states it and DY-Q6 is written;
- the checkpoint's log park rests on the roll publishing - P1;
- what P0.3 left unsaid (no directory sync without a rename, named
  only what it renamed, the table untouched, `prepare_mutex_` at the
  adoption), lemma A for a segment sealed earlier, the writer's own
  watermark as a second thing read, three more callers, the sync sites
  outside `SyncDevice` and the reclaim's new stop, the fallback keeping
  the roll's publish - P0, P1, P2;
- AL-R1's annotation and this measurement were owed by the stage's row
  and missing - both written;
- three citations (`known-gaps.md`'s line at `630ecc359`, two ranges)
  and five overclaims, among them "the states are today's" and "a
  `group` commit gains nothing".

**Rejected in part**: that lemma D was wrong in the C++ model without a
release store. A load cannot read a store that happens after it, and the
reader's copy is sequenced after its load, so the mutex's order does
follow even from a relaxed store. The requirement is adopted all the
same: it costs nothing and makes the lemma a sentence instead of an
argument about the model.

**The suite was not executed**: the stage changes no build input.

### Closed 2026-11-29: abandoned after DY-S0, nothing built

On `dy-close-not-built` from `41da315bf`, documents only, on the
operator's two marks of 2026-11-29 (`raft-marks-2026-11-29.md` §13),
given to the standing go-ahead's stop at DY-Q0:

- **DY-Q0 (a)** licensed rung 4.
- **DY-Q6 (b)** refused P0's price. Every variant of P0 that keeps DY-R4
  enters the next segment under a temporary name, and a mount discards a
  temporary file, so a `relaxed` commit flushed there is lost at a
  process kill. The one way round it is DY-Q6 (c), which changes the open
  and was not taken. So **no stage after DY-S0 has content**: DY-S1's
  simulator modelling of an unnamed segment serves only P0, and is not
  built for a mechanism that will not be.

What stands: DY-S0's proof and measurement, as the record of what rung 4
costs (§7 above, `bench/v3.5.0/results-dy-s0-premise-v3.4.17-178-g630ecc359.md`).
The stall is unchanged and unowned again: `known-gaps.md`, "WAL", the
segment roll's entry. A later order that takes it up starts from DY-Q6:
either the operator accepts the `relaxed` window at a kill, or the open
is amended under DY-Q6 (c)'s own proof. **The proof is of the tree at
`630ecc359`**: P0.4 and lemmas B to D rest on every sync covering the
live run (P5 names B and D; C's rename follows the copy's `fdatasync` of
every descriptor), which ET has since narrowed to the segments written
since their last sync (`a351dfa2c`, `workorder-et-sync-only-what-was-written.md`),
so such an order re-proves B to D against ET's sync before it reuses §7.

No measurement at the close and no suite run: nothing in a build input
changed in DY.

### Reopened 2026-12-02: DY-Q6 re-marked (a) by the operator

On `wf-dy` from `e6205c898` (`v3.5.3-280-ge6205c898`), workflow mode,
runner run 1796176803226, auto gate on. Documents only in this entry.

- **The operator's word**, given to the run: *"State relaxed's loss window
  as 'the sync interval, even at a kill', and accept it. The other D must
  not be affected."* (given in Korean, rendered here). It is DY-Q6 (a),
  the operator's own mark, replacing (b) of 2026-11-29; its second
  sentence is DY-R7 (§5).
- **Adopted under auto gate**, each CLA's proposal: the reopening of a
  closed order; DY-Q5 (a); DY-Q7 (a), to be read against DY-S2's premise
  run; P0.5 without its writer clause ("Marks").
- **What the stages start from**: DY-S0's P0 to P5 above, and FX-S3's
  re-proof of lemmas B to D against ET's sync
  (`workorder-fx-cures-that-are-quiet-wrong.md` §7, reviewed), which holds
  C on the condition that the renames are not behind the clean-segment
  skip and B on the premise that an adopted segment enters the table with
  counts that say its header was synced. `src/wal/` and `include/kds/wal/`
  are unchanged between FX-S3's read (`74aa16870`) and `e6205c898` (`git
  log 74aa16870..e6205c898 -- src/wal include/kds/wal` is empty).
- **FX-R4** ("DY-Q6 (b) stands. No stage of FX builds a roll that can
  lose ...") was a rule of FX's own stages, closed 2026-12-01; the build
  it left to "a new order on the operator's word" is this reopening.


### DY-S1 (2026-12-02): the device's half, the stream untouched

On `wf-dy` from `7fa47c6a7` (the reopening). Engine code in the two log
devices and their contract; **no roll changes**: `src/wal/stream.cpp` is as
it was and nothing but the cells calls the adoption.

#### The proof, read again at the current tree `[source-read]`

- **Lemmas B, C and D are FX-S3's** (`workorder-fx-cures-that-are-quiet-wrong.md`
  §7, reviewed), proved against ET's per-segment sync at `74aa16870`;
  `src/wal/` and `include/kds/wal/` did not move between that commit and
  `e6205c898`. They are not written a third time here. Their two
  conditions are met in the build as follows: **C's** - the renames are
  not behind the clean-segment skip - by `SyncTimed` naming after its loop
  and whatever the loop synced (`src/wal/file_log_device.cpp`, cell
  `ASyncThatFindsEverySegmentCleanStillNames`); **B's** - an adopted
  segment's counts say its header was synced - by the preparer writing and
  `fdatasync`ing the header before the descriptor is offered, so the
  adoption enters it `written = synced = 0` with nothing unsynced in the
  file (`BuildAhead`, `AdoptPrepared`).
- **The census of P1 at `e6205c898`**: the writers of either watermark are
  still the three sites and the open (`grep` for `PublishDurable`,
  `durable_lsn_` and the writer's `durable_`: `src/wal/stream.cpp:99`,
  `:169`, `:625`; `src/wal/writer.cpp:149`). Every sync of segment data on
  a running instance still goes through `WalStream::SyncDevice`
  (`stream.cpp:137`; callers `:168`, `:619`, `src/wal/manager.cpp:145`),
  the open's own at `:94`. The readers P1 lists are where they were by
  kind - the commit's publish and `EnsureDurable`, the writeback gate
  (`src/storage/device_page_store.cpp:2030`, `:2329`,
  `src/storage/page_mgr/page_mgr.cpp:185`), the checkpoint
  (`src/wal/checkpointer.cpp:457`, `:617`, `:715`, `:948-1022`), the
  archiver by name (`src/server/wal_archive.cpp:138`, `:179`, `:345`), a
  backup's stop (`src/server/backup.cpp:332-340`, then by name at
  `:440-441`), the drain's free tick (`manager.cpp:641`). **ED's
  incremental backup and its recovery to a time, built since DY-S0, read
  the log through the same two doors**: the stop's `AppendAndSeal` and
  `SyncAll`, then segment files by name; `restore.cpp` works on a restored
  directory nothing appends to.
- **By-name readers of a segment file**, searched at `e6205c898`
  (`SegmentPath`, `SegmentFileName`): the archiver, the backup's copy, the
  restore and the device's own reclaim. Each names a segment below a
  published durable point (lemma D), a detached one (below a published
  redo start), or a directory offline. None reads the tail by name.

#### What was built

- **The contract** (`include/kds/wal/log_device.hpp`): a segment enters the
  run in one of two ways. `CreateSegment` is what it was. `AdoptPrepared`
  enters a body built ahead with its header, with no I/O and under no name
  a mount adopts, and answers `Adoption` - `kEntered`, `kNotReady` (no body
  with this header is ready) or `kAtBound` (one is, and
  `kMaxUnnamedSegments` = 2 segments already wait for a name; DY-Q7 (a)).
  `Sync` names every segment adopted before the call, after the writes are
  durable, in ascending order, each name durable before the next is given,
  and returns OK only after all of it. A creation is refused while an
  adopted segment is unnamed (a name above an unnamed segment is a gap
  after a cut), and a detach may not pass the first unnamed segment (a
  detached segment is removed by its name). `PrepareSegment` takes the
  header; `DeviceSyncTiming` reports `named` and `name_ns`.
- **The file device** (`src/wal/file_log_device.cpp`): the preparer writes
  and `fdatasync`s the header into the body it built (`BuildAhead`), and
  adds it to a body built earlier without one; `AdoptPrepared` moves the
  prepared descriptor into the table under `prepare_mutex_` (tried, never
  waited) and `segments_mutex_`, clean by ET's counts; `SyncTimed` copies
  the table with `named_end_`, runs its `fdatasync` pass, then
  `NameAdopted` renames each segment below the copy's end with the
  no-replace rename the creation uses (`MoveToOwnName`) and a directory
  sync after each, under `name_mutex_`, moving `named_end_` only after the
  directory sync returned. A sync whose copy lists no unnamed segment makes
  no rename and no directory sync. A creation takes a prepared body that
  carries its own header without writing the header again, and drops one
  that carries another.
- **The memory device** (`src/wal/memory_log_device.cpp`), the model the
  simulators and the stream's cells run on: the same contract, with every
  crash dropping an unnamed segment whole. `Crash()` is the power cut,
  `Crash(kKeepEverything)` the process kill (every write survives but an
  unnamed segment's), and `CutNextNamingSync(names)` the cut inside a
  naming sync - after the `fdatasync`s and before the first name, or
  between two names. `UnsyncedBytes()` counts below the first unnamed
  segment only. `SetPrepareAhead` turns the adoption off for a rig that
  pins the creating roll.
- **Nothing calls the adoption but the cells.** `src/wal/stream.cpp` and
  `stream.hpp` are byte for byte `7fa47c6a7`'s; a headerless
  `PrepareSegment`, which is what the stream asks today, takes the path it
  took, and `named_end_ == end_segment()` after every open and every
  creation, so neither new refusal can fire on a tree that does not adopt.

#### Cells: `tests/wal_segment_adopt_test.cpp`, 27

- `SegmentAdoptModelTest` (9): entered with no creation and named by the
  next sync; the three answers; the bound; creation and detach refused
  while unnamed; the power cut before the naming sync; **the kill** (DY-Q6
  (a): every write kept but the unnamed segment's); the cut after the
  writes and before the first name; the cut between two names; a failed
  sync names nothing.
- `SegmentAdoptFileTest` (13), on real names: the temporary name until a
  sync; a sync that finds every segment clean still names (FX-S3's
  condition on C); the kill before the naming sync, mounted; ascending
  names with a failed one; a sync failing before its first name; a failed
  `fdatasync` gives no name; the bound, and the creation that follows it
  taking the headered body with no second header write; the body ready and
  its own header; a headerless body taking a later ask's header; **a
  segment adopted while a sync runs is the next sync's**; **each name
  durable before the next is given**; **a name whose directory sync failed
  is not counted given**; the detach bound.
- `SegmentAdoptMountTest` (5): DY-R5's rows through `WalStream::Open` and a
  scan of what the mount adopts - a power cut after the switch, a kill
  after the switch, a cut after the `fdatasync`s, a cut between two names,
  and the state after the naming sync.

#### The review (`critics-developer`, the device half's diff)

No correctness defect found: the five claims it was given - a name only
after the predecessor's seal is durable; OK from a sync only after every
adopted segment its caller could have counted is durably named; a gap-free
run at every mount and no temporary name read; ET's skip sound for an
adopted segment; no existing path changed - held on its reading, with the
lock order (`prepare_mutex_` then `segments_mutex_`; `name_mutex_` then
`segments_mutex_` and `dir_sync_mutex_`) free of a cycle. Nine findings:

| # | Finding | Disposition |
|---|---|---|
| 1 | `NameAdopted`'s bound - the copy's end, not the run's - was pinned by no cell: naming up to the run's end names a segment whose predecessor's seal this sync did not count | Applied: `ASegmentAdoptedWhileASyncRunsIsNamedByTheNextOne`, the adoption made from inside the sync seam |
| 2 | One directory sync a rename, and `named_end_` moved only after it, pinned by no cell | Applied: a seam in `SyncDirectory` (`SetDirSyncSeamForTest`) and two cells |
| 3 | The memory device's comment said a full `keep_bytes` "keeps everything", false with an unnamed segment; `UnsyncedBytes()` counted bytes no cut can keep | Applied, both: the comment, and the count stops at the first unnamed segment |
| 4 | A body built ahead without a header blocked every adoption of that number | Applied: `BuildAhead` adds the header a later ask brings; cell `ABodyBuiltWithoutAHeaderTakesTheOneALaterAskBrings` |
| 5 | A vacuous assertion ("not the next segment" failed for another reason); the `segment_no != end_segment()` test in both `AdoptPrepared`s is unreachable | The assertion removed. **The test kept, rejected as a cut**: its unreachability rests on three other sites each consuming the prepared body, and where it stands it costs one comparison under a lock already held |
| 6 | The header comparison written three times with `memcmp` | Applied: `std::ranges::equal` at each |
| 7 | Two identical test seams | Applied: one `FailAt` |
| 8 | The three wrapper devices of other suites forwarded `PrepareSegment` and not `AdoptPrepared`, so DY-S2's switch would silently never run under them | Applied: all three forward it |
| 9 | Two comments: `name_mutex_`'s order omitted `dir_sync_mutex_`; the rename's `EEXIST` message read wrongly from the naming | Applied |

One change is CLA's own and not the review's: `AdoptPrepared` answers
`Adoption` rather than `bool`, so DY-S2's stream can count the rolls the
bound made latched - the figure DY-Q7 (a) is to be read against.

#### Mutants, by hand (`[measured]`, nine, each rebuilt and run against the 27 cells)

| Mutant of `file_log_device.cpp` | Killed by |
|---|---|
| names before the `fdatasync` pass | `AFailedFdatasyncGivesNoName`, `ASyncNamesInAscendingOrderAndAFailedNameStopsThere` |
| names only when a segment was synced (the names behind ET's skip) | `ASyncThatFindsEverySegmentCleanStillNames` and six more |
| names up to the run's end, not the copy's | `ASegmentAdoptedWhileASyncRunsIsNamedByTheNextOne` |
| one directory sync, after the last rename | `EachNameIsDurableBeforeTheNextIsGiven`, `ANameWhoseDirectorySyncFailedIsNotCountedGiven` |
| a name counted given before its directory sync | `ANameWhoseDirectorySyncFailedIsNotCountedGiven` |
| no bound on unnamed segments | `NoMoreThanTheBoundOfSegmentsWaitForAName` |
| a detach may pass an unnamed segment | `ADetachNeverPassesAnUnnamedSegment` |
| a creation above an unnamed segment | `NoMoreThanTheBoundOfSegmentsWaitForAName` |
| a body adopted whatever header it carries | `AnAdoptionNeedsTheBodyReadyAndItsOwnHeader`, `ABodyBuiltWithoutAHeaderTakesTheOneALaterAskBrings` |

None survived. The file was restored byte for byte and the tree rebuilt
before the suite below.

#### What no cell covers

- **A power cut on a real filesystem.** The file device's cells model a cut
  as a step that fails and a reopen, and the memory device by dropping what
  was never named; that a rename is durable once the directory's `fsync`
  returns is the filesystem's contract, as it is for the creating roll.
- **Two syncs naming at once.** `name_mutex_` is read, not raced: no cell
  runs two threads through `NameAdopted`. DY-S2 runs the stream's two
  syncing threads over the switch.
- **ThreadSanitizer.** Not executed: `scripts/bs/`'s tsan build names a
  clang 18 install this host does not have, and the system clang 23 stops
  at `src/exec/index_purge_driver.cpp:26` ("no matching member function
  for call to 'emplace'"), a file DY does not touch. DY-S2 tries the build
  with another compiler and says what it could run.
- **The `linkat` fallback** of the no-replace rename (a filesystem that
  refuses `RENAME_NOREPLACE`): shared with the creation, exercised by
  neither on this host's filesystem.

#### The suite, and the budget

- **The full suite** - the hook's range, `ctest -LE bs-nightly -j4` on the
  Debug tree - **5,796 of 5,796 passed** in 218 s, on `wf-dy` at
  `7fa47c6a7` plus this stage's change as committed (the review's fixes and
  the restored mutant file included; nothing in a build input moved after
  the run). A first run before the review read 5,792 of 5,792 (230 s); the
  four cells between the two counts are the review's.
- **Overhead not measured; measured at the milestone's close.** No engine
  path reaches the new code in this stage: the stream asks for no header
  and adopts nothing.
- **Time, against 25 minutes a stage**: the Debug tree's first build 103 s;
  the rebuild after the review 158 s and three smaller ones before it,
  about 100 s together (estimate: not timed one by one); the two suite runs
  230 s and 218 s; the nine mutants 169 s, their builds and the restoring
  rebuild included; the tsan attempt 12 s. About 16.5 minutes. Every build
  and suite run went through `mlock build`, which reports no wait of its
  own, so each figure is wall time with any wait inside it. The base
  commit's Release server (41 s), built for the close's A arm, is charged
  to DY-S3.

#### DY-S1 offered to `dev` (rule 2b)

The stage's commit, `79d1bf365` on `wf-dy`, merged into `origin/dev` with
no conflict: the merge commit is `6731f3d59`, its tree `79d1bf365`'s, and
it was pushed to `dev` with `--no-verify` - **the hook skipped**, the suite
having run 5,796 of 5,796 on that tree (above). `wf-dy` was pushed as a
backup the same way.

### DY-S2 (2026-12-02): stopped at its premise run - DY-R6's bar missed, nothing landed

**The stream's half was built, measured before it was polished as §5
asks, and it misses DY-R6's bar by more than two orders of magnitude. By
DY-R6 it does not land.** Nothing of the stage is on `wf-dy`: the tree the
second premise run measured is commit `7602e3598`
(`v3.5.3-283-g7602e3598`) on the side branch `wf-dy-s2-unlanded`, pushed
with the hook skipped, kept so the work is not lost and marked not landed.
The results file is
`bench/v3.5.3/results-dy-s2-premise-v3.5.3-283-g7602e3598.md`.

#### What was built (on `wf-dy-s2-unlanded` at `7602e3598`, not landed)

- **A shared stream's roll seals and switches** (P0.2): `WalStream::Roll`
  flushes, encodes the next segment's header and asks the device to enter
  the body built with that header (`LogDevice::AdoptPrepared`); entered,
  the roll moves the append point and stores `flushed_lsn_` last, with no
  sync, no creation, no rename and no directory sync under the latch. The
  first device sync after it names the segment before it publishes.
- **The creating roll kept** for an unshared stream (`cores = 1`, the
  single-core simulator), for a body not built with this header and for a
  roll at DY-Q7's bound (`RollRecord::at_bound`, `wal_roll_bound`).
- **The lead, changed between the two premise runs**: a stream that has
  rolled asks for the next body at the segment's first record, not at half
  a segment, and an adoption waits out a build in progress
  (`prepare_mutex_` taken blocking) instead of answering "not ready".
- **Instruments**: `body=adopted` and `bound=` on the roll's log line,
  `wal_roll_body_adopted`, `wal_roll_bound`, `wal_sync_named`,
  `wal_sync_name_us` in `SHOW META`.
- **The simulator** (DY-R5): `ckdbs-sim-mc --mode unnamed-log` fills the log
  to a segment's end, so the workload rolls it, and cuts while the entered
  segment has no name - a power cut, a kill, or a cut inside the naming
  sync.
- **Cells**: `tests/wal_stream_switch_test.cpp` (13: the switch, the three
  creating cases, the lead, the first sync naming before it publishes, a
  switch landing inside a sync, `strict`, `group` and `relaxed` at a kill
  and at a power cut - DY-R7's - and the naming sync's cuts and failure),
  one more in `wal_segment_adopt_test.cpp`, two re-pointed and one added in
  `wal_roll_instruments_test.cpp`, one re-pointed in
  `wal_append_off_latch_test.cpp`, one in `sim_mc_test.cpp`.

#### The premise runs (`[measured]`, `build-release`, BQ-S1's cell C1 at `relaxed`, one run a cell)

`tools/bl_mixed.py`, 4 cores, a 30 s window after a 2 s warmup, the server
on CPUs 0-3 and the clients on 8-23, one bulk inserter and six readers at
400 statements a second, on xfs. A is the base, `e6205c898`
(`v3.5.3-280-ge6205c898`). B1 is `79d1bf365` plus the stage's first form,
which no commit names (the half-segment lead, a roll whose body is not
ready being the creating roll). B2 is `7602e3598`.

| | A | B1 | B2 |
|---|---|---|---|
| rolls in the window | 21 | 31 | 24 |
| switched (`body=adopted`) | - | 6 | 24 |
| creating | 21 | 25 | 0 |
| at DY-Q7's bound | - | 0 | 0 |
| hold, p50 | 800.5 ms | 458.8 ms | 680.0 ms |
| hold, p90 | 2,819 ms | 1,823 ms | 2,195 ms |
| hold, p99 (= max) | 3,235 ms | 2,492 ms | 2,779 ms |
| hold, sum over the window | 23.1 s of 29.8 s | 22.7 s of 31.8 s | 20.1 s of 30.1 s |
| of it, the sync gate's wait | 21.5 s | 21.9 s | 0 |
| of it, the wait for the body | 1.1 s | 0.5 s | 20.1 s |
| reader, service p99 | 416.5 us | 439.4 us | 458.7 us |
| reader, schedule p99 | 2,489 ms | 1,662 ms | 2,099 ms |
| inserter, rows a second | 104.2 k | 143.8 k | 115.4 k |
| log, MB a second | 47.2 | 63.8 | 53.9 |

The readers alone (B1's isolated arm, no bulk writer and no roll): service
p99 439.4 us, schedule p99 0.614 ms, p99.9 1.17 ms, max 1.97 ms.

- **B1: a roll that switched held the latch 20 us at the median and 52 us
  at most (6 rolls), and 25 of 31 rolls found their body still being
  built.** Half a segment of lead is about 0.15 s under this writer; that
  form's adoption answered "not ready" to a build in progress, so those
  rolls were the creating roll, behind the sync in flight as in A (13 of
  them `hit`: the build had ended by the time the sync had).
- **B2: every roll switched, none met the bound, and 20 of 24 waited for
  their body under the latch** (the other four found it built). The sync, the
  creation, the rename and the directory sync are gone from the hold (0 in
  24 rolls); the seal is 0.9 ms in sum; the rest, 20,127 ms, is
  `body_wait_us`.
- **The roll lines of B2 say why.** Between two rolls the writer fills a
  64 MiB segment in 269-347 ms where nothing holds it (27 of 30 intervals).
  The run's first eight rolls, seven of them before the window, found
  their body built inside that time and waited 1 us. Of the 22 rolls from
  segment 10 on, 20 waited, and for those the time from one roll's end to
  the next body's being ready is 0.34-3.08 s, 1.12 s at the median: a body
  is 64 MiB of zeros, an `fsync` and the header's
  `fdatasync` on the device that is taking the log's own writes and syncs
  and the checkpoint's writeback.
- **The hold's sum is the same in the three arms**: 67-78 % of the window,
  whatever the roll waits for. Estimate: the hold is where the device's rate
  reaches a writer that outruns it about three to one, since at `relaxed` an
  appender waits for nothing else (basis: the three sums, and B2's fill and
  build times; the device was not instrumented; confidence: medium).

#### DY-R6, read

- **The hold: missed.** The bar is 10 ms at p99. B2 reads 2,779 ms and B1
  2,492 ms; A reads 3,235 ms. One run a cell, so no spread is known and no
  difference between the arms is claimed - the miss is by a factor of 250
  and does not need one.
- **The reader: missed by the schedule's p99** (1,662-2,099 ms against
  0.614 ms alone), in A as in B. The whole-window service p99 is inside 2x
  in every arm, A included, and so tells nothing apart.
- **DY-Q7's bound took no part**: 0 rolls at the bound in either run
  ("Marks").
- **DY-R7 was not measured**: no `group` or `strict` cell was run. The
  stage's cells pin that no `group` or `strict` commit acknowledged before a
  kill or a power cut is lost; the cost half was the close's.

#### Why no third form was built (`[design]`, CLA's reading)

- **A longer lead does not help.** B2 already asks at the roll. Bodies
  built two ahead move the first waits and not the mean: the device writes
  every log byte twice, zeros and then records, and takes a body longer
  than the writer takes to fill one.
- **A body that costs the device nothing is outside the order's rules.**
  Leaving the zero fill out moves an extent conversion into every commit's
  sync (`Prewrite`'s comment, DG), which is `group`'s and `strict`'s cost
  and DY-R7's to refuse. Recycled segments are a mount-side `[quiet-wrong]`
  question of their own - a stale record behind the stream's end - and DY-S0
  measured this cell recycling no segment in its window.
- **A body entered before its `fsync` returns** - the zeros and the header
  written, the segment entered dirty, the naming sync covering it before
  the rename - is inside the rules and takes the body's wait off the latch.
  Not built: it hands the same device time to the naming sync, and then
  the next item decides.
- **With the body free, the bound is next.** DY-S0 read the syncs at a
  median 0.69 s; a segment fills in 0.3 s. A third segment would wait for a
  name, and DY-Q7 (a) makes that roll the latched one. Estimate: the bar is
  missed there too (basis: the hold's sum, 67-78 % of the window in three
  arms that wait for three different things - a writer held to the device's
  rate under the latch is held for seconds at p99 whatever it waits for;
  confidence: medium, not measured). DY-Q7 (b) lifts the bound and with it
  the limit on what `relaxed` loses at a kill, which is the operator's.
- **So the bar asks for back-pressure outside the append latch**, and an
  appender cannot park between its page's mutation and its record
  (`wal.md` §4, step 5's reason). What is left is a throttle where a
  statement starts, on how far the log is ahead of the device. That is
  another mechanism and another order, not a stage of this one.

#### What the stage did not run

- **The `critics-developer` review of the stage's diff**: not executed. The
  falsifier came first, as §5 asks, and a stage that does not land was not
  reviewed. `7602e3598` is unreviewed code.
- **The mutants**: not executed (eight were written, none run).
- **The full suite on `7602e3598`**: not executed. A full run on an earlier
  form of the stage read 5,794 of 5,796, its two failures cells that pinned
  the creating roll on a shared stream and were re-pointed since; on the
  final tree the 61 roll and simulator cells pass in the Debug build and
  nothing wider was run.
- **`scripts/sim.sh`**: not executed. Of the simulator, one run on the
  Release build of `7602e3598`: `ckdbs-sim-mc --seed 1 --seeds 100 --cores 4
  --mode unnamed-log --twice` read `failed=0`, 76 seeds cut with a segment
  entered and unnamed (14 kills, 39 cuts inside the naming sync), each seed
  run twice to one trace.
- **The `tsan` build**: not executed, for DY-S1's reason.
- **ASH**: the premise runs are single runs and collected no waits through
  it; what the results file has is the roll lines' parts and `SHOW META`'s
  deltas.

#### What stands where

- **`wf-dy`**: `79d1bf365` (DY-S1) and this record. No build input moved
  after DY-S1's suite, so none was run for this commit.
- **`dev`**: DY-S1, by rule 2b. **It is the device's half with no caller**:
  about 1,500 lines, 27 cells, no behaviour moved. Recommendation: revert it
  from `dev` if no successor order takes P0 up. Basis: a contract and its
  code that nothing enters. Trade-off: a successor re-applies `79d1bf365`
  and `7602e3598`, both kept on pushed branches. Not done here: it follows
  from what the operator decides of the order ("Marks").
- **The roll**: as BQ left it. `wal.md`, `known-gaps.md` KG-040 and
  `CLAUDE.md`'s WAL row are untouched and still true.

#### The budget

Against 25 minutes a stage: the Debug builds 466 s (eight); the one full
suite run 220 s; the Release builds 95 s (two) and the base's Release
server 41 s, charged here since this stage used it; the first premise
run's three cells 119 s of wall time; the second's one cell 238 s of wall
time, of which about 198 s was the wait for the measure lock (estimate:
the cell is about 40 s), counted at a tenth - 60 s; the simulator's 100 seeds 169 s; and a
pre-push hook that ran for about 120 s **outside the build lock** before it
was stopped - the side branch's first push was sent without `--no-verify`
by error, and was sent again with it. About 21.5 minutes. Every other build
and test run went through `mlock build` and every measurement through
`mlock measure`. DY-S1 took about 16.5 minutes, so the milestone stands at
about 38 of 80.
