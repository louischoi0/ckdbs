# Work order IO-AC-001 - a page written whole or not at all: the device's atomic write read where it exists, and what the page image costs set beside what would have to be true to stop owing it

Status: **CLOSED NARROW 2026-12-04 at S1** (the close: CLA's proposal,
adopted under auto gate, runner run 1796358527473;
`raft-marks-2026-12-04.md` §11). **S0 and S1 landed; S2 to S5 not
opened**: they wait for the operator's own word on Q1 and for IO-AB-001's
S4 (§8), and a new order takes them up. Opened 2026-12-04 to S0 and S1 (Q0
(a), CLA's proposal adopted under auto gate, runner run 1796357029877;
`raft-marks-2026-12-04.md` §8); Q1 answered "not now" under auto gate,
DB-Q4 (a) standing (§5; `raft-marks-2026-12-04.md` §9). Written 2026-12-03
(`raft-marks-2026-12-03.md` §2),
on the operator's words, each given in Korean and rendered here: *"What
direction should kdbs take?"*; then, to CLA's answer, which proposed four
steps - the log written direct, a completion queue in the reactor, the data
file opened direct, the device's atomic write - *"Write the milestones for
steps 1 to 4, one milestone each."* This is step 4. Written by CLA in a
claude.ai session on `direct-io-orders-and-document-ids`, a branch of the
session's clone, from `34c31605` (`origin/dev`), documents only. **Nothing
was built, run or measured.** §1 is read in the tree at `34c31605`.

Named under `docs/rules/rule-document-ids.md`. Inside this file `S0`, `R1`,
`Q1` are `IO-AC-001-S0`, `-R1`, `-Q1`.

**This order re-opens a decision the operator has made.** DB-Q4 was
marked (a): "A switch: none: the protection is always on", against (b) "a
boot key that turns it off for a data device that writes 8 KiB atomically -
a way to be wrong by configuration"
(`instructions/v3.4.0/workorder-db-torn-page-healing.md`, DB-Q4; `wal.md` §10: "There is no
switch"). **Nothing here changes that mark.** The order is a census and a
paper (S0, S1) that put the question back to the operator with figures;
its build stages exist only past the operator's own mark on Q1.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `34c31605`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified.

Related: `docs/spec/wal.md` §10 (torn-page protection, DB, DH, FY);
`instructions/v3.4.0/workorder-db-torn-page-healing.md` (DB-Q1, DB-Q2,
DB-Q4, DB-R2); `instructions/v3.4.0/workorder-dh-page-image-volume.md`;
`workorder-fy-packed-split.md`; `workorder-ga-fixed-length-row-in-the-log.md`;
`docs/spec/backup.md` B5, B9b; `docs/spec/page.md` §10;
`workorder-io-ab-001-data-file-direct.md` (the mode this order needs);
`scripts/bs/nightly.sh` (the power-loss cells).

## 0. What IO-AC-001 is

`[source-read]` A page is 8 KiB and a device's sector is smaller, so a
write-out cut by a power loss can leave a page half new. The engine's
answer is DB's: "a frame owes an image from its fault-in and from every
writeback copy, and the write fetch pays it" (`wal.md` §10); the header's
CRC32C detects a torn page and the image heals it at recovery. DH packed
the image ("a full leaf of small-integer rows packs to about 0.40 of a
page"), FY packed a split's pages. What remains is still log volume a
commit's sync carries.

`[assumed]` Linux has since gained a write that the device completes whole
or not at all: `pwritev2` with `RWF_ATOMIC` on a file opened direct, where
`statx` reports an atomic write unit that covers the write. It exists
only for direct I/O, only on kernels and file systems recent enough, and
only on devices that report the unit. CLA has not read the kernel source
for it and has not read any device; S0 does both.

**If the unit covers a page, a write-out of that page cannot tear, and the
image DB owes for it protects against nothing on that device.** That is
DB-Q4 (b)'s case, and DB-Q4 (b)'s objection stands in full: a guarantee
taken from configuration is a way to be wrong.

**What IO-AC-001 is for, in one line**: to say, from the source and the
device and not from an argument, whether the guarantee can be *read from
the volume at mount and enforced on every write*, what the image costs
where it could be dropped, and to put both to the operator.

## 1. The tree as read `[source-read]`, at `34c31605`

- **Who logs an image**: the write fetch (`FetchPinned` for write) for a
  frame that owes one; an index build's tree, a split's pages, a catalog
  chain's link edit, a Bound Cabin chain's old tail (`wal.md` §10).
- **Which frames**: a whitelist of logged page types less a registry of
  unlogged owners (DB-Q2).
- **Images are off through the whole mount** and switched on at its end
  (DB-R2 `[quiet-wrong]`).
- **Who reads an image**: redo, which "holds a page that fails its
  checksum poisoned ... until an image in the replay range recreates it"
  (`wal.md` §10); a backup's check, which passes a torn copied page "only
  if a whole-page record of it" lies in the backup's log (`backup.md`
  B9b).
- **A server copy does not lean on images**: its copy is fenced against
  the engine's own writes (`backup.md` B5).
- **Write-out** is `pwrite` of a coalesced run from scratch
  (`src/storage/file_page_device.cpp:139`; `page.md` §8, §9); nothing
  asks the device for atomicity.
- **`PAGE_INIT` and a split's record also heal** a page (`wal.md` §10):
  they are records of work, not of protection, and no candidate here
  touches them.

## 2. The candidates `[design]`

**C1 - read and enforce.** On a data file opened direct (IO-AB-001), the
mount reads the file's atomic write unit. Where it covers `kPageSize`,
write-out issues every page as an atomic write - a run split so that no
write exceeds the unit - and a refused atomic write is a failure of the
guarantee, handled as R3 says. Where the guarantee holds for a mount, the
write fetch owes no image for a page whose last write-out was atomic.

**C2 - enforce, keep the images.** Atomic writes issued wherever the unit
allows, nothing dropped. It buys no log volume; it makes a torn page of a
logged class a device fault rather than an expected event, and prices the
atomic write itself. A measurement arm, and a possible resting place.

**C3 - today**, the control.

**What stands between C1 and correctness**, each for S1's paper:

- **A volume that moves.** A data file written atomically on one device is
  copied, restored or snapshotted onto a device with no unit. Pages there
  are whole (they were written whole); the next mount reads no unit and
  owes images again. The log must say from which LSN to which no image
  was owed, or recovery cannot tell a page that needs no image from one
  whose image is missing.
- **A guarantee that stops.** An atomic write refused mid-run.
- **A device that reports what it does not do.**
- **The mount itself**, where images are off (DB-R2) and the mount's own
  writes are not atomic today.
- **A snapshot backup** (path D) taken of a state a crash would leave.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | The measuring host's data-file stack reports an atomic write unit that covers 8 KiB | S0's `statx` and the queue's limits report none or a smaller one; the order then closes narrow after S1, on paper, as GE's D did for want of a second device |
| H2 | The images the write fetch logs are a share of the log's bytes on the scenario cells large enough to move a commit's sync | S0's count from DH's, FY's and GA's close files and a fresh cell puts them under 5 % of bytes `[PROPOSED]` |
| H3 `[quiet-wrong]`-adjacent | **For every reader of an image, S1 names what stands in its place under C1, or that nothing can** - redo's heal, a backup's check, a restore, a point-in-time recovery, an incremental chain | S1 finds a reader with no stand-in; C1 is then not offered for that case |
| H4 | An atomic write of one page costs no more than a plain direct write of it | S3's probe reads it above the spread |
| H5 | Under the power-loss cells, a volume written with C2 shows no page failing its checksum over the nightly run's cuts | one does; the device's report is then false on this host and C1 is not offered there |
| H6 | C1 lowers `w3_sync_wait` + `w4_sync` and raises throughput on the write-heavy scenario cells outside the spread | S4 reads inside it |

## 4. Rules

- **R1. DB-Q4's mark stands until the operator re-marks it** (Q1). No
  stage past S1 opens without that word.
- **R2. Nothing is dropped on a setting alone.** An image is not owed
  only where all of these hold for the mount: the data file is direct; the
  unit read from the file at mount covers a page; every write-out is
  issued atomic; and the operator's key asks for it (Q2). Any one absent,
  the engine images as today.
- **R3. A guarantee that stops is survived, not assumed away.** The paper
  states, before any code, what happens to a page when its atomic write is
  refused: it is not written until an image of it is durable in the log,
  and images are owed from that instant for the rest of the mount.
- **R4. The log says where images were not owed.** How - a record, a
  superblock field - is a format event and the operator's (Q3); a build
  that predates it must refuse such a log by name and never mis-read it
  (DH-R3's standard).
- **R5. DB's machinery is not removed**: the checksum, the poisoned page,
  the heal at an image, a `PAGE_INIT` or a split, and the mount's refusal
  of a tear it cannot heal all stay, compiled and tested, in every mode.
- **R6. A torn page under C1 is a refusal, never an answer**: the CRC
  still detects it; what is lost is the heal. The paper says so in those
  words, and the manual does if C1 is built.
- **R7. Unlogged classes, page 0 and the maps are untouched** - they are
  not imaged today.
- **R8. No constant without its measurement**; H2's bar is `[PROPOSED]`.

## 5. Items for the operator (IO-AC-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 and S1 - a census and a paper, no engine code - then a stop | (b) not opened until IO-AB-001 closes | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796357029877), not the operator's word |
| Q1 `[quiet-wrong]`-adjacent | DB-Q4, again: may an image ever not be owed? | the operator's own mark, on S1's paper; CLA proposes no answer here | - | **not now: the image stays owed; DB-Q4 (a) stands** (S1 paper §8), CLA's proposal, adopted under auto gate (runner run 1796357914789), not the operator's word and not a re-mark of DB-Q4 |
| Q2 | If Q1 allows it: who asks. | a boot key the operator sets, effective only where R2's other three conditions hold, and reported in a `sys` view with the reason where they do not | (b) automatic wherever the volume reports the unit | |
| Q3 | If Q1 allows it: where the log says so (R4). | a new record kind at the mount's end, a named format event as kind 35 was | (b) a superblock field, which moves `kSuperBlockVersion` and with it `y` | |
| Q4 | Where it is measured. | a host whose data device reports the unit, named by the operator, as GE-Q1 named a second device; until then H1 decides whether S3 and S4 can run at all | (b) a virtual device that emulates the unit, for the code path only | |
| Q5 | C2 as a resting place. | if Q1 stays as DB marked it, C2 is still offered at the close on H4's and H5's figures | (b) nothing built | |
| close | With S2 blocked, is the milestone held open or closed narrow? | closed narrow at S1: S0 and S1 landed, S2 to S5 not opened, taken up by a new order once the operator marks Q1 and IO-AB-001's S4 lands | (b) held open, a stage waiting on a written-not-opened order | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796358527473), not the operator's word |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the census, no engine code. The kernel's atomic-write conditions read in the source at the host's version - block layer, the host's file system, what `statx` reports and what refuses. The host's data device and every layer above it. The images' share of log bytes and of commit-path sync bytes, from DH's, FY's and GA's close files and one fresh scenario cell. Every reader of an image. H1, H2 answered | `instructions/v3.6.0/io-ac-001-s0-census.md` |
| **S1** | the paper: §2's five cases and H3's readers, each with what stands in an image's place or the statement that nothing does; R3's sequence; what the log must say (R4). A stop for Q1 | `instructions/v3.6.0/io-ac-001-s1-paper.md` |
| **S2** | past Q1 and IO-AB-001's S4: C2 - atomic write-out, the unit read at mount, the split of a run, a refused write; no image dropped | code; `page.md` §8, §13 |
| **S3** | C2 measured: the atomic write's price; the power-loss cells. H4, H5 answered; a stop | `bench/<version>/results-io-ac-001-s3-<describe>.md` |
| **S4** | past Q1 (a yes), Q2, Q3: C1 - the key, the log's statement, the write fetch's test, R3's fall-back; cells for each of §2's five cases; the write-heavy grid, interleaved, the last run with ASH. H6 answered | code; `wal.md` §10; `bench/<version>/results-io-ac-001-s4-<describe>.md` |
| **S5** | the close: `wal.md` §10 and `backup.md` restated, the manual, `known-gaps.md` | specs, `manual/server/`, `known-gaps.md` |

`[PROPOSED]` tag groups, fixed here before a stage lands: {S0, S1},
{S2, S3}, {S4}, the close.

## 7. What IO-AC-001 does not do

- Change DB-Q4's mark, or build anything that drops an image, without
  the operator's own word.
- Touch `PAGE_INIT`, a split's record or any record of work.
- Shrink an image further (DH's and FY's ground).
- Add a doublewrite area (`wal.md` §10 rejects it).
- Open the data file direct (IO-AB-001).

## 8. What must be met first, and what waits for it

- Nothing blocks S0 and S1.
- S2 waits for IO-AB-001's S4 and for Q1; S4 for Q1 to Q3 and, for its
  measurement, Q4's host.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-03

Written on `direct-io-orders-and-document-ids` from `34c31605`, documents
only. §1 read at `34c31605`. **The kernel's atomic write is described in
§0 from CLA's general knowledge, tagged `[assumed]`**: no kernel source, no
device and no results file was read for it.

### S0 - landed 2026-12-04

[verified] H1 holds at the file and is refuted at the device: on the
host's data-file stack (XFS, `reflink=1`, LVM over `nvme0n1`) `statx`
reads `atomic_write_unit_min` 4,096, `_max` 4,194,304, `_max_opt` 0, and
an 8 KiB `RWF_ATOMIC` write at a page's offset is taken; the drive and
`dm-0` report 0 in every atomic limit. The unit is XFS's copy-on-write
(`fs/xfs/xfs_mount.h:487`, `xfs_file.c:796-866` at `v7.3.6`), not the
device's. §0's "only on devices that report the unit" is wrong for XFS
with reflink. A buffered atomic write is refused `EOPNOTSUPP`, so the
engine cannot issue one before IO-AB-001; tmpfs refuses every atomic
write. Census `instructions/v3.6.0/io-ac-001-s0-census.md` §2, §3; probe
`bench/io_ac_001_atomic_probe.cpp`, output in
`bench/v3.6.9/archive/io-ac-001-s0-v3.6.9-6-g324066468/`.

[verified] H2 holds against its 5 % bar: page images are 7.5 to 9.5 %
of scenario 5's log (`DEV-TMPFS`), 10.4 to 14.5 % (`DEV-GATED`), 15 to
19 % (GA's close, every image kind), 96 % verbatim under DH's pool
pressure. Not shown to move the commit's sync on scenario 5 with the
working set in the pool (WAL-AD-001-S1's no-image cells: inside the A/A
pair at one core, 3.7 % past it at four on one run, against a pair 32 %
apart); under pool pressure DH's no-image arm ran 24 % above the packed
engine. Census §4.

[discarded] A fresh cell for S0, not run: WAL-AD-001-S0's and -S1's fourteen
cells were measured on 2026-12-04 at `906f9f021`, whose build inputs are
this stage's (`324066468`); they stand as the order's fresh cell. CLA's
substitution, adopted under auto gate (runner run 1796357029877).

[experiment] Every reader of an image named, read in the source (census §5): mount redo,
a backup's log check (B9b: at STOP for path B and D alike, at a restore's
layout and at `--verify-backup`), a restore's mount, PITR; an incremental
(B16) reads the image's stamp only; path B's copier reads none, its STOP
check does. `backup.md` B5 ("its checks still refuse a torn copied
page") disagrees with B9b and the code, which pass one the log rebuilds;
left for S1. The order's §6 paths `instructions/v3.2.0/` corrected to `instructions/v3.6.0/`.

[verified] Review (`critics-developer`) applied: census §5's reader list
widened (B9b at STOP and at a restore's layout; the gate in `WalkDataFile`),
§4's no-image reading and the S0 rows restated to the base arm, DH's B as
two rounds, FY's close addressed, three line citations. Not applied: the
probe's output gaps (an `Extents` errno printed as a count, `dio_*` shown
without the mask bit, a silent setup failure), so the source stays the
archived binary's; the `milestones.md` row's place in the sort.

Unverified: the drive's `NAWUPF`/`NABO` (no root); `DEV-FIXED`'s stack;
Fedora's patches over `v7.3.6`. No engine file changed; no build input
changed, so the suite was not re-run for this stage.

### S1 - landed 2026-12-04

[verified] H3 on paper (`instructions/v3.6.0/io-ac-001-s1-paper.md` §3):
readers 2 to 8 of S0's census §5 have a stand-in under C1, readers 4 to 6
(B9b, a restore's mount, PITR) only if **an open backup owes images as
today**, with START either completing a checkpoint after the switch or
the write-out imaging a frame dirtied in C1's window (§2.5). Reader 1,
redo's heal, has none: under C1 a torn page is a refused mount, never a
wrong answer (R5, R6), so C1's whole cost is a guarantee reported and not
kept (§2.3). §2's five cases, R3's sequence (§5) and R4's statement (§4)
written; which guarantee counts (§6): both, named in the log.

[error] Found in review and fixed before landing: R3 as first written
imaged the writeback copy taken before the refusal, after its hold was
released; a record of the page logged in between would be erased by redo
laying the image and stamping its LSN (`[quiet-wrong]`). The image is now
appended in the hold that re-takes the copy written plain.

[hypothesis] R4 as written is not met by a record that names no page: an
older build's redo skips a `kInvalidPageId` record of any kind
(`src/wal/redo.cpp:546-549`) and analysis passes an unknown kind, so it
replays past rather than refuses. Left to Q3 (paper §4).

[verified] `docs/spec/backup.md` B5 corrected to B9b and the code: path B's
STOP check passes a torn copied page where the backup's log rebuilds it.
Census §5 row 7 corrected (an image's stamp raises `page_lsn`).

[paused] Q1 marked "not now" under auto gate (runner run 1796357914789),
DB-Q4 (a) standing; Q2, Q3 not reached; Q4, Q5 unmarked. S2 waits for
IO-AB-001's S4 (IO-AB-001 written, not opened).

Review (`critics-developer`): applied - R3's lost update, §2.5's backup
condition (the closing record against `D` was impossible and unneeded;
the real gap is a frame dirtied in the window and written plain during a
path D copy), §4's older-build claim, §2.3's kernel quote, reflink copies
moved to the point-in-time case, an unreachable case marked `[assumed]`,
reader 7's site list, the 96 % line. Not applied: leaving Q1 unmarked -
the runner's standing auto gate adopts CLA's proposal, and the one
adopted leaves DB-Q4's mark untouched, which R1 and §7 permit; the
deduplication of the verdict's restatements beyond §8's. Documents only,
no build input changed: suite not re-run (5902/5902 on `906f9f021`'s
inputs, which are this branch's).

### The close - closed narrow 2026-12-04, at S1

[stopped] Closed narrow at S1: S0 (`ed1885b47`) and S1 (`9bc65fefc`)
landed; S2 to S5 not opened. S2 waits for IO-AB-001's S4 (IO-AB-001
written, not opened, `milestones.md`) and for the operator's own word on
Q1, without which R1 keeps every stage past S1 shut. H4 to H6 are
unanswered (S3, S4 not run), so Q5's C2 "on H4's and H5's figures" has no
figures; Q2 to Q5 and R4's choice (S1 paper §4) pass to the order that
takes S2 up. The close is CLA's proposal, adopted under auto gate (runner
run 1796358527473), §5 row "close"; `raft-marks-2026-12-04.md` §11.

[verified] No build input moved, so the close gates stand on an earlier
run. Base `324066468` to the close: the branch adds documents, a results
archive and `bench/io_ac_001_atomic_probe.cpp`; `dev`'s commits merged in
(`38109d09d`, `3779a3dc1`) are documents. `906f9f021` to the base adds
only `tools/wal_ad_001_*.py`. No `CMakeLists.txt`, test or
`scripts/test.sh` names the probe or the scripts. **Suite: not executed at
the close**; it stands at 5902/5902 on `906f9f021`. **Overhead A/B: not
executed**: the opening and the closing commits build the same engine.
**Tag: none**: `kSuperBlockVersion` did not move (44), and
`docs/rules/rule-dev-branch.md` rule 6 takes no tag on `dev` but a
superblock close's `y`; the {S0, S1} group's `z` is taken, if at all, on
`main`, which the operator merges (rule 8).

[verified] Review (`critics-developer`) of the close applied: the
`tools/*.py` scripts attributed to their own range, not `dev`'s merge;
`milestones.md`'s status spelled `closed-narrow`, the file's vocabulary;
the entry cut to two tagged notes. Not applied, outside this close: the
§6 group {S4} of one stage, and the WAL-AB-003 and WAL-AB-004 rows' status
spelling.
