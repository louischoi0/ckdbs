# Work order WAL-AD-001 - the page images a commit pays, by what re-armed them, against the checkpoint cadence: a measurement before any setting or code moves

Status: **CLOSED 2026-12-04** at S2 (runner run 1796356724589, auto gate):
H1, H2 verified; H3's log verified, its wait refuted by the letter at one
core and 30 s on one run; H4 refuted as written at one core; H5 holds in
the window; Q4 marked keep 5,000 ms, CLA's proposal, not the operator's
word (§5, `raft-marks-2026-12-04.md` §7). No engine code landed.
**OPENED 2026-12-04, whole** (Q0 (a), §5's marks; runner run
1796353327171, auto gate), on `wf-wal-ad-001` from `906f9f021`. Written
2026-12-04 (`raft-marks-2026-12-04.md` §2),
on the operator's words, given in Korean and rendered here: to CLA's answer
listing where the log could shrink besides the deltas - (1) the page images
against the checkpoint cadence, (2) where the splits come from, (3) the
undo append's logging and the record envelope - *"Write the milestones in
that order, then push."* This is step 1. Written by CLA in a claude.ai
session on `wal-log-volume-orders`, a branch of the session's clone, from
`887763b5` (`origin/dev`), documents only. **Nothing was built, run or
measured.** §1 is read in the tree at `887763b5`; every figure is quoted
from the file named beside it. Inside this file `S0`, `R1`, `Q1` are
`WAL-AD-001-S0`, `-R1`, `-Q1`.

**A new milestone at `001`** (`docs/rules/rule-document-ids.md` §2.3): it
follows no order. It reads what DB, DH and FD left standing; IO-AC-001
(written, not opened) asks the converse question - what would have to be
true to stop owing images at all.

**Measurement only.** No engine code lands; a counter a stage needs is a
spike that is not landed (R2). Whether a default moves is the operator's
word on S1's figures (Q4).

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `887763b5`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified; `[quiet-wrong]` where a
wrong choice turns a correct answer into a wrong one with no error.

Related: `docs/spec/wal.md` §8 (flush order), §10 (images), §11 (checkpoints), §14;
`docs/spec/eviction.md` EV2, EV5; `docs/spec/page.md` §8;
`instructions/v3.4.0/workorder-db-torn-page-healing.md`;
`instructions/v3.4.0/workorder-dh-page-image-volume.md`;
`bench/v3.5.3/results-fd-s1-v3.5.3-99-gedbfd3066.md` (the replay range);
`bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md` (the log by class);
`instructions/v3.6.0/workorder-io-ac-001-page-written-whole.md`;
`instructions/v3.6.0/workorder-wal-ab-002-pool-read-on-a-fixed-device.md`
§2 (the methods).

## 0. What WAL-AD-001 is

`[measured]` In GA's close, scenario 5 at one core, `group`, arm B, the
log is 5,626 B a commit, of which **page images are 821 B (14.6 %)**; at
four cores 1,077 to 1,145 B (`results-ga-close-v3.6.2-13-g7e8e60776.md`,
"By class"). GA-S0 counted 9,808 images in KDS's one-core window, 7.8 % of
its log, against **5 in PostgreSQL's** over the same scenario, where no
checkpoint fell inside 20 s (`results-ga-s0-v3.5.3-298-gd5eb5e2e4.md`).

`[source-read]` **KDS owes an image on a different rule from PostgreSQL's**:
a frame owes one from its fault-in and from every writeback copy, and the
write fetch pays it (`docs/spec/wal.md` §10, "Adopted with the checksum
decision"); "the volume follows the writeback rate - the checkpoint's
cadence and the pool's pressure". PostgreSQL's full-page write is owed once
a checkpoint per page. `checkpoint_interval_ms` is 5,000 by default
(`include/kds/server/config_file.hpp:18`); one cadence run an interval, the
cores in turn (`CLAUDE.md`, the WAL row; `wal.md` §11).

**What no file has read**: which writebacks re-armed the images a commit
pays - a cadence run's, the background writeback's or an eviction's - and
how the images, the commit wait, the replay range and the mount move with
the interval. CLA's answer named the interval as the cheapest lever without
these; this order reads them before anyone moves it.

**In one line**: the images a commit pays are attributed to the writeback
that re-armed them, and scenario 5 is run at four intervals with the mount
timed after each, so that the operator decides the default on figures.

## 1. The tree as read `[source-read]`, at `887763b5`

- **The image rule** is `wal.md` §10 as quoted in §0: owed from fault-in and
  from every writeback copy, paid by `FetchPinned` for write once the latch
  is granted, packed where the page shrinks (DH), stamped so that it is in
  every replay range that could need it. A split's pages are imaged in its
  own record besides (FY).
- **The counters**: `pool_fetch_images` and `pool_fetch_image_bytes` in
  `sys.meta` (`wal.md` §14, "Observability") count the write fetch's images
  and their bytes. No counter names the writeback that re-armed a frame.
- **A cadence run** writes back every page dirty at its snapshot, paced in
  steps of 64 pages, then publishes (`wal.md` §11, steps 1 to 3). The
  background writeback task and the on-demand sweep keep the free-frame
  reserve (`eviction.md` EV2, EV5).
- **The replay range**: `[measured]` at eight cores, the 5 s default and
  50 s of an update load, the mount replayed 40.6 to 47.1 s of load, about
  `cores + 1` intervals, and took 0.81 to 1.43 s
  (`results-fd-s1-v3.5.3-99-gedbfd3066.md`, "R"). `[design]` If the range
  scales with the interval as FD-S1 read it, a 30 s interval at eight cores
  replays about 270 s of load; S1 measures it rather than assuming.
- **The bench pool**: `tools/eqbench/servers.sh:75` writes
  `buffer_pool_frames = 65536` (512 MiB). Whether scenario 5's working set
  fits it, and so whether eviction re-arms anything, is S0's to read.

## 2. What is measured `[design]`

**A1 - attribution.** A spike, not landed, tags each frame with the cause
of its last writeback (cadence run, background writeback, on-demand sweep,
shutdown or mount) and, at the write fetch that pays the image, counts the
image and its bytes under that cause. Fault-in is its own cause.

**A2 - the interval.** Scenario 5 at `checkpoint_interval_ms` 5,000
(today's), 30,000, 300,000 and 0 (no cadence), the build unchanged.

**A3 - the mount.** After each A2 cell, a `kill -9` at the end of the load
and a mount on the same files, timed as FD-S1 timed it.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | Most of scenario 5's page images are re-armed by cadence runs, not by eviction or fault-in | A1 attributes under half the image bytes to cadence runs |
| H2 | The image bytes a commit fall at least in proportion to the interval up to the point where the working set's pages are re-dirtied inside one interval anyway | A2's 30 s cell reads under a third off the 5 s cell's image bytes a commit |
| H3 | The whole log a commit falls by the image bytes taken out (GA-R2's form), and the commit wait does not rise | A2 reads the whole log a commit inside the A/A spread, or the wait above it |
| H4 | The mount's time and the replayed records grow about linearly with the interval at a given core count, as FD-S1's `cores + 1` reading predicts | A3 reads the replay range outside 0.8 to 1.2 times `(cores + 1) × interval` |
| H5 | A longer interval leaves the log's disk footprint bounded by the recycler as today, with no refusal and no ring-full stall | A2 reads a ring-full stall, a refusal, or the WAL directory above the device's headroom |

## 4. Rules

- **R1. Measure only.** No default, setting or code lands. A finding that
  calls for code is a new order's, on the operator's word.
- **R2. A spike is not landed.** A1's tag lives on a branch of the run and
  is deleted with it; its overhead is stated and every cell of A2 and A3
  runs on the unmodified build.
- **R3. The method is the operator's** (`CLAUDE.md`, Working Rules): S1's
  cells run under the method Q2 names, and a figure is compared only with
  figures of the same method and level.
- **R4. Judged by the whole log a commit first** (GA-R2), then the commit
  wait, throughput, the server's CPU a commit, the replayed records and the
  mount's time.
- **R5. The last run of a repeated cell collects its waits through ASH**,
  and the results file states them.
- **R6. Durability is not traded silently** `[quiet-wrong]`: every A3 mount
  counts the rows the closing check counts; a cell whose mount refuses or
  whose count is short stops the order for the operator.
- **R7. The budget**: 25 minutes a stage, 80 the close (`CLAUDE.md`); the
  300 s cell is cut to fit and the results file says how.
- The standing rules: `CLAUDE.md`'s Session Workflow, `bench/README.md`.

## 5. Items for the operator (WAL-AD-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | whole: S0 and S1, both measurement | (b) S0 only | (a), CLA's proposal, adopted under auto gate (runner run 1796353327171), 2026-12-04 |
| Q1 | The cells. | scenario 5 at one core and four, `group`, the bench's default pool and warehouses; A2's four intervals; A3 after each | (b) also eight cores, for FD-S1's comparison; (c) also a pool under the working set, to read eviction's share | (a), CLA's proposal, adopted under auto gate (runner run 1796353327171), 2026-12-04 |
| Q2 | The method (`DEV-*`). | `DEV-GATED` for A2 and A3, since the image bytes reach the device; `DEV-TMPFS` once for A1, to read attribution without the device | (b) `DEV-FIXED` at `L100` once WAL-AB-002-S0 has verified the rig | (a), CLA's proposal, adopted under auto gate (runner run 1796353327171), 2026-12-04 |
| Q3 | What a mount may cost. | no bar set here: S1 reports the mount against the interval and Q4 decides | (b) a bar now, the operator's number | (a), CLA's proposal, adopted under auto gate (runner run 1796353327171), 2026-12-04 |
| Q4 | Whether the default moves. | decided on S1's figures by the operator; CLA's results file proposes a value with its mount and its image bytes side by side | - | **keep 5,000 ms** (S1's results file, "Q4"), CLA's proposal, adopted under auto gate (runner run 1796356724589), 2026-12-04 (`raft-marks-2026-12-04.md` §7) |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | §1 re-read at the opening commit; the working set against the pool for Q1's cells; A1's spike and its cells; H1 answered; a stop | `bench/<version>/results-wal-ad-001-s0-<describe>.md`; the spike's branch named in it |
| **S1** | A2 and A3, interleaved with an A/A pair at 5 s; H2 to H5 answered; the proposal Q4 is asked on | `bench/<version>/results-wal-ad-001-s1-<describe>.md` |
| **S2** | the close: `wal.md` §10's sentence on what the volume follows restated with the figures, `known-gaps.md` where a finding has no order, and Q4's mark recorded | `wal.md`, `known-gaps.md`, the raft marks |

`[PROPOSED]` tag group: the close only (three stages, no engine change).

## 7. What WAL-AD-001 does not do

- Change the image rule, the checkpoint, the writeback or the default.
- Measure the device's atomic write (IO-AC-001).
- Measure a split's own images (BTREE-AA-001) or a row record's (WAL-AC-001).

## 8. What must be met first, and what waits for it

- Nothing blocks S0 and S1: no engine code lands.
- `DEV-FIXED` (Q2 (b)) waits for WAL-AB-002-S0's rig.
- A host another order's measurement holds is shared by turns, and the
  results file states the turns.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-04

Written on `wal-log-volume-orders` from `887763b5`, documents only. §1 read
at `887763b5`; GA's, GA-S0's and FD-S1's results files are quoted for
every figure and nothing was run for this order.

### S0 landed 2026-12-04

[verified] H1 holds on Q1 (a)'s cells: in scenario 5's 20 s mix at one core
and four, `group`, 65,536 frames, `DEV-TMPFS`, checkpoint copies re-armed
100 % of the image bytes the write fetch paid (30.6 to 31.3 MB at one
core, 81.3 to 83.3 MB at four, 3 runs each; one 184-byte image the spike
labelled "shutdown flush" is a checkpoint publish's `Flush()`); fault-in,
the background drain and the on-demand sweep re-armed 0 B. On `wf-wal-ad-001` at `906f9f021`
(`v3.6.9-2-g906f9f021`); `bench/v3.6.9/results-wal-ad-001-s0-v3.6.9-2-g906f9f021.md`.

- **§1 re-read** at `906f9f021`: stands as written at `887763b5`.
- **The working set against the pool**: 19.3 to 19.6 k frames at one core,
  39.7 to 40.2 k at four, of 65,536; nothing reclaimed, nothing queued for
  eviction; the volume is made inside the run, so no fault-in owes an
  image. H1's reach is these cells: a pool under the working set (Q1 (c))
  or a volume mounted over data is not read.
- **The spike** (R2): branch `wal-ad-001-s0-spike`, commit `7f3fd4192`,
  never landed, kept as `archive/wal-ad-001-s0-v3.6.9-2-g906f9f021/spike.patch`;
  no overhead readable against the base arm at three runs.
- `[measured]` about 3,000 images a cadence run at one core and 7,200 at
  four (4 runs in the 20 s window at both, one a period for the instance):
  the images are a count an interval, not a commit, so at a fixed interval
  they fall per commit as throughput rises. S1's H2 reads what a longer
  interval takes off.
- **Review** (`critics-developer`): the attribution's thread-local pairing
  is sound (every counted image is preceded on its thread by its own clear
  site, with no suspension between). Applied: the driver read
  `checkpoint_*` from whichever core a connection landed on and
  differenced point readings - now every core is read and
  `checkpoint_runs` summed (re-run once at four cores, `check.jsonl.gz`);
  the figure that rested on it (pages a run copied) is withdrawn from the
  results file; the driver now removes a failed cell's tmpfs log. Read
  into the results: the spike's "shutdown flush" bucket holds the
  checkpoint publish's `Flush()`; the tick's `MaintainFreeReserve` drain
  would read "other" (0 B here). Not applied: re-scoping the spike (it is
  not landed and neither mislabel moves H1); the cuts to the driver's
  docstring and unused `arm` parameter (the parameter is the signature
  `fy_s0.server` is called with).
- **Suite**: 5902/5902 at `-j4` (`ctest -LE bs-nightly`, Debug) on the
  tree at `906f9f021`; this stage changes no build input (`tools/`,
  `bench/`, `instructions/` only).
- Not landed: engine code (R1). Landed: the results file, its archive,
  `tools/wal_ad_001_s0.py`.

### S1 landed 2026-12-04

[measured] A2 and A3 on Q1 (a)'s cells under `DEV-GATED`, one run a cell, a
45 s mix, intervals 5,000 / 30,000 / 0 / 5,000 (the A/A pair bracketing) at
one core and four. On `wf-wal-ad-001` at `d00c1f838` (`v3.6.9-3-gd00c1f838`,
the build inputs of `906f9f021` unmodified);
`bench/v3.6.9/results-wal-ad-001-s1-v3.6.9-3-gd00c1f838.md`.

- **R6 met**: every `kill -9` mount came up and every census (every
  relation's count and the closing check's sums) matched; eqbench's checks
  passed in all 8 cells.
- **H2 [verified]**: 30 s took 83 % (one core, 98 B against 577 to 601) and
  85 % (four, 123 B against 792 to 851) of the image bytes a commit off.
- **H3**: the log a commit fell by the image bytes to within 11 B (5,107
  against 5,575 to 5,599 B; 5,152 against 5,829 to 5,884 B), outside the A/A
  spread - verified; the commit wait at one core and 30 s read 792 us, 5 %
  above the A/A's 319 to 752 us - refuted by the letter on one run, the A/A
  itself spanning 2.4 times; inside at four cores. Server CPU a commit flat.
- **H4 [refuted] as written** at one core (5 s replay 0.46 and 0.98 of
  `(cores + 1) × interval`; an idle tail before the kill confounds it); 0.92
  to 0.93 at four; at 30 s the 45 s run replayed whole (a floor). The mount
  is linear in replayed records, 0.26 to 0.36 s a million: 0.40 to 1.76 s at
  5 s, 1.62 and 3.40 s at 30 s, 1.76 and 3.62 s at 0.
- **H5 holds in the window**: no roll stall, no refusal; the WAL directory
  at most 1,280 MiB.
- **Cut (R7)**: the 300 s cell (in a 45 s mix it is the 0 cell); a mix long
  enough for 30 s's steady state; repeats beyond the A/A pair. About 23 min
  of the 25, no lock wait.
- **Q4 proposal** (the results file): keep 5,000 ms - nothing a commit pays
  reads different at 30 s while the mount is estimated about six times
  longer at four cores at steady state. Q4's mark is S2's.
- **Review** (`critics-developer`): applied - the driver ran a cell on a
  failed gate (now stops, exit 4), could re-read a stale probe line, counted
  a census refused on both sides as equal, and deleted a differing census's
  files; the tabulator lacked the writing-share factor (now from eqbench's
  kinds, 0.920 to 0.921); eight figures corrected, H3's wait verdict stated
  by the letter, the four-core 30 s whole-run replay attributed to the
  anchor's warm-up (`wal.md` §11), the idle-tail confound added to H4.
  Not applied: recording the anchor and the idle tail before the kill (a
  re-run past the budget); sharing eqbench's run loop with `ga_s0`/`fy_s0`
  (touches closed orders' tools); `cpu_s`/heartbeat cuts (cosmetic).
- **Suite**: not re-run - no build input changed (`tools/`, `bench/`,
  `instructions/` only); 5902/5902 at `-j4` on the build inputs of
  `906f9f021` (S0's run).

### S2 landed 2026-12-04 (the close)

[verified] The close, documents only, on `wf-wal-ad-001` from `70de2ddbc`
(runner run 1796356724589, auto gate).

- **Q4 marked**: keep `checkpoint_interval_ms` at 5,000 - CLA's proposal
  from S1's results file, adopted under auto gate, not the operator's word
  (§5; `raft-marks-2026-12-04.md` §7).
- **`docs/spec/wal.md` §10** (this order cited the image rule as §8 from
  its writing; it was §10 at `887763b5` too, corrected here): the sentence
  on what the image volume follows restated with S0's and S1's figures -
  with the working set in the pool and a volume made in the run the
  cadence re-arms all of it, a count an interval; 577 to 851 B a
  commit, 10 to 15 % of the log, at 5 s; 30 s takes 83 to 85 % off for a
  longer replay range; the mount linear in records replayed.
- **`known-gaps.md` KG-034**: S1's replay range (between about one and
  `cores + 1` intervals, by where the kill falls), the 30 s interval's
  steady range unmeasured, and the WAL directory's growth with no cadence;
  no order owns reading them at steady state.
- **Close measurement**: none applies - no engine code or build input moved
  across the milestone (`906f9f021` to this commit: `tools/`, `bench/`,
  `instructions/`, `docs/` only), so there is no overhead to read.
- **Suite**: not re-run - no build input changed; 5902/5902 at `-j4` on the
  build inputs of `906f9f021` (S0's run).
- The spike branch `wal-ad-001-s0-spike` (`7f3fd4192`, local only, never
  pushed) is **not deleted**: the runner's auto gate refused `git branch -D`
  as a history-destroying command. R2's deletion is owed by hand; its patch
  stays in S0's archive.
- Tag: `v3.6.10` on this stage's landing commit, the close only (§6's
  group; no superblock move, so no `y`).
- **Review** (`critics-developer`): applied - the image rule is `wal.md`
  §10, not §8 (corrected in this order's Related line, §0, §1, §6 and in
  the marks); §10's new sentence scoped to a volume made in the run and
  S0's method named; the §7 mark's basis stated as the A/A reading per core
  count rather than "no change"; H3's and H4's refutations scoped to one
  core in the Status line; KG-034's idle tail stated for every 5 s kill,
  and "nothing recycles" bounded by another path's checkpoint; the index
  row's stale Q4 clause and the 300 s cell removed. Not applied: cutting
  the figures out of `wal.md` §10 (§6 asks that sentence restated with
  the figures).
