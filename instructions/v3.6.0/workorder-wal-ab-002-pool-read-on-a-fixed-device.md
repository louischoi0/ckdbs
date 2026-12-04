# Work order WAL-AB-002 - the body pool read on a device whose state is set, not met: Q10's build, and WAL-AB-001's questions asked again under a named measurement method

Status: **WRITTEN 2026-12-03; OPENED 2026-12-03; HANDED OVER 2026-12-03 inside S0; S0 LANDED NARROW 2026-12-03** - the rig verified, H1 not executed (Q12); **S1 LANDED 2026-12-03** - Q3 accepted under auto gate (§5); **S2 LANDED 2026-12-03** - Q10 built behind the option (§9); **S3 LANDED NARROW 2026-12-03** - `DEV-GATED` alone, a cut grid (§9). **CLOSED NARROW 2026-12-03** (S4) - the option's default stays off (Q6 (a)); KG-506, KG-511 and KG-514 restated, none struck; §2 moved to `bench/README.md` (Q7) (§9). **§9's last entry says where the work stands and what the next session does first.** Written on the operator's words, each
given in Korean and rendered here: *"This milestone has to be judged on a
device that never delays a write, independently of the device's writes. The
device's state is an independent variable."*; then *"Write the follow-up
milestone's work order that carries the milestone on with this measurement
method applied. And give the method a name, so that the operator decides
the method each time."* Written by CLA in a claude.ai session on a clone of
`origin/dev` at `9cdf7698`, documents only. **Nothing was built, run or
measured.** Then, the same day: *"Save the measurement methods' names in
CLAUDE.md and push"*, and *"Push the milestone too"* - §2's names are in
`CLAUDE.md` on `main`, and this order is on `dev`
(`raft-marks-2026-12-03.md` §13).

**OPENED 2026-12-03** (`raft-marks-2026-12-03.md` §14), on the operator's
invocation of `/go-ahead-achieving-milestone WAL-AB-002`, whose standing
word is *"go ahead until achieving milestone, I will follow CLA proposal
if decision needed, keep going in this session"*; worked by CLA in an
interactive session on the worktree `wal-ab-002-pool-read-fixed-device`,
cut from `0d2b49daf` (`origin/dev`). **Q0 (a), Q5 (a), Q6 (a) and Q8 to
Q11 are adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone); Q4 is adopted as revised against R2** (§5), **and the operator installed the rig the same day** (§9).
**Q1, Q2 and Q3 are not adopted**: Q1 closes another milestone, Q2 is the
operator's by `CLAUDE.md` ("the operator names the method"), and Q3's own
proposal is the operator's mark. **S0's rig is written and not run**: it
needs root, which this session does not hold (§9). **S1 is written**
(`wal-ab-002-s1-proof.md`): H2 holds on paper, for the operator's mark.
**Stopped at Q3 and Q4** - the order's own stops after S1.

**Follows WAL-AB-001** (`workorder-wal-ab-001-recycled-segment-body.md`,
open, no stage open, S5 on `dev`), under `docs/rules/rule-document-ids.md`
§2.4: WAL-AB-001 left to this order **Q10's build** (marked as proposed,
not opened, `raft-marks-2026-12-03.md` §12) and **every reading of S4 and
S5 that depends on the device**, which the operator's word above sets
aside. Inside this file `S0`, `R1`, `Q1`, `H1` are this order's.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree at
`9cdf7698`; `[measured]` quoted, with its file; `[recomputed]` CLA's
arithmetic in this session over an archive's raw samples, not reviewed;
`[design]` CLA's, unbuilt; `[assumed]` unverified; `[quiet-wrong]` where a
wrong choice turns a correct answer into a wrong one with no error.

Related: `bench/v3.6.4/results-wal-ab-001-s4-v3.6.4-34-gc93ee5bab.md`,
`-s5-`; `docs/inflight/known-gaps.md` KG-506, KG-511, KG-514; `CLAUDE.md`
on `main` at `12263787` ("The ukjin host's NVMe slows after back-to-back
writes"); `instructions/v3.6.0/gf-s2-proof.md` (P1 to P8);
`instructions/v3.6.0/wal-ab-001-s1-proof.md`; `bench/README.md`.

## 0. What WAL-AB-002 is

`[measured]` S4 and S5 were run on a device that was not one device. The
ukjin host's NVMe reads 81,480 syncs in 6 s after a rest and 55 to 66 % of
that after 3 to 5 cells run back to back; idle alone returns it in 67 s; it
is not TRIM and not heat (`CLAUDE.md`, `main`). S5's probes read 53,549,
35,915, 35,878 and 11,158: **no cell of S5 began on a rested device**. The
same binary ranged 2,181 to 4,129 tps at 4 cores and 1,353 to 3,109 at 8,
and the rate's rank correlation with the device's mean flush was -0.96
(S5's file).

`[operator]` The device's state is an independent variable. The milestone
is judged on a device that never delays a write on its own account.

`[design]` What that sets aside, and what it leaves:

| WAL-AB-001's reading | depends on the device's state | stands |
|---|---|---|
| H1, H2, H8 (the proofs) | no | yes |
| H3 (the tag's CPU) | no | yes |
| W's server CPU an operation is A's | no | yes |
| the pool hands over its oldest file (KG-514's cause in the engine) | no | yes |
| KG-514's size (64 to 177 µs a write) | yes: the device's read | as this host's only |
| H4 (the 262 ms class), H6, the rate, the slowest transaction | yes | **no: asked again here** |
| H5, H7 | not by the device; by the sampler and one round | asked again here |

`[design]` **The purpose is restated.** WAL-AB-001's one line - "the 262 ms
class and the second-long transaction gone at two cores and above" - names
an effect of the body's 64 MiB write and `fsync` contending with a commit's
sync on one device. On a device that never delays, that contention may not
exist, and then the line has nothing to read. What the pool takes away that
is the engine's own, whatever the device:

1. the bytes: `[recomputed]` in S5's `r1c4-a1` the log rolled 22 segments,
   1.4 GiB of bodies zeroed beside 1.4 GiB of log, of 3.96 GiB the device
   took in the cell - a built body writes every log byte twice;
2. the zeroing's CPU and its `fsync`, once a segment;
3. what a roll costs the commits that meet it.

**What WAL-AB-002 is for, in one line**: Q10 built, and the pool read as
bytes, CPU and the roll's cost at each level of a device whose delay is
set - with the device's level a column of every table and never a cause
found afterwards.

**What it does not promise**: that the pool pays. A fixed device may show
that it does not, and the close is then narrow with the option off.

## 1. The tree as read `[source-read]`, at `9cdf7698`

- A built body is reserved, zeroed in chunks and `fsync`ed
  (`src/wal/file_log_device.cpp:196-226`); a log write is a buffered
  `pwrite` and the sync an `fdatasync` (`:816`, `:936-957`).
- `TakePooled` hands over `pool_.front()`, the oldest
  (`src/wal/file_log_device.cpp:493`); P5's "oldest" is at
  `include/kds/wal/file_log_device.hpp:320` (S5's file).
- The pool's counts print on core 0 only; a sampler's session moves cores
  (S4 and S5: 13 of 26 lines read at best).
- The checkpoint's cadence is 5 s by default
  (`include/kds/server/expeditor.hpp:204`).

## 2. Measurement methods, named `[design]`

A results file's Stamp carries a row **Method** with one of these names
and, for `DEV-FIXED`, its level. **A figure is compared only with figures
of the same method and level.** Which method a measuring stage runs under
is the operator's, asked when the stage opens (Q2); no stage picks its own.

| name | the device | the device's state is | reads | cannot read |
|---|---|---|---|---|
| **`DEV-FIXED`** | a memory-backed `null_blk` device with XFS on it, made new for every cell, its completion delay set (`completion_nsec`, `irqmode=2`) `[assumed]` | set by the rig: a level `L0` (no delay), `L100` (100 µs), `L1000` (1 ms) | the engine's own cost at a known device cost; A against B with the device held | what a real drive's cache, queue and flush do; durability across a power cut |
| **`DEV-GATED`** | the host's NVMe | admitted: a cell starts only on a probe at or above 90 % of the rested reading, after 90 s idle (`CLAUDE.md`'s proposal) | the engine on a real drive that began rested | a drive that fills its cache inside a cell (`CLAUDE.md`: unverified) |
| **`DEV-ASIS`** | the host's NVMe, probed and run whatever it reads (S4, S5: gate at 33,000) | met, and reported | nothing across cells; kept as the name of what S4 and S5 were | - |
| **`DEV-TMPFS`** | the log on tmpfs (GE-Q1's floor, `bench/v3.6.2/archive/ge/cell.sh`'s `[wal-dir]`) | absent | a floor with no device | a sync's cost, a body's write |

`DEV-FIXED`'s levels are the independent variable: every claim is made at
a level, and a claim "at every level" needs every level run.

## 3. The hypotheses `[design]`, and what would refute each

B is `c93ee5bab`'s pool as built; **B'** is B with Q10. A is the pool off
on the same commit as B' (one binary's source, the option off), so the
arms differ by the pool alone - S5's 17-commit confound is not repeated.

| id | hypothesis | refuted if |
|---|---|---|
| H1 | `DEV-FIXED` is a method: at each level two A cells of one group agree within 5 % in rate, p50 and p99 (re-marked 2026-12-04, §14 Q-b and §15 of `raft-marks-2026-12-04.md`, from "rate and server CPU an operation"; WAL-AB-003-S0's reading stands as taken), and a probe before each of 12 cells run back to back reads within 5 % of the first | either is wider - then S0 stops and no stage measures under it |
| H2 `[quiet-wrong]` | The pool may hand over its newest file: every lemma of `gf-s2-proof.md` and `wal-ab-001-s1-proof.md` that names the take's order holds with "newest" for "oldest" | a lemma's argument uses the order (a body's age bounding what residue it holds; E1's placement) |
| H3 | With Q10, a taken body is in the page cache when the log reaches it: no second whose tail is a taken body has a `flush_write` mean over 10 µs, at any level | one such second in B' beyond A's own count |
| H4 | B' writes fewer bytes to the device a commit than A, by the built bodies' share | B' is inside A's A/A interval at any level |
| H5 | B' costs nothing: throughput and every transaction type's p50 and p99 inside A's interval at every level and core count (re-marked 2026-12-04, §14 Q-b of `raft-marks-2026-12-04.md`, from "B' costs no CPU: server CPU an operation inside A's interval"; server CPU is reported and refutes nothing) | throughput below, or a p50 or p99 above, A's interval at any |
| H6 | A roll costs a commit less in B' than in A: `w3_sync_wait` + `w4_sync` a commit in a roll's second against the other seconds | the two arms' roll seconds read the same at every level - then the pool buys bytes only |
| H7 | The pool fills from retirement: fewer than one body in ten is built after the first checkpoints, read on every core's counts | more are built |
| H8 | One core is A's: no pool file after a one-core run, every `cores = 1` cell inside the interval (WAL-AB-001's H7, short of its span clause by 116 µs at S4) | any one-core cell moves |

WAL-AB-001's H4 and the slowest transaction are **reported at every level,
with no bar**: whether the 262 ms class exists on a device that does not
delay is a finding of S3, not an assumption of this order.

## 4. Rules

- **R1. The method is proved before it measures** (H1), and the rig is
  kept in the archive with its verification's output.
- **R2. The device's level is set, recorded and tabled**; a cell whose
  device was not made new, or whose level was not read back from the
  device, is not a cell.
- **R3. A proof before the take's order changes** (H2); the operator's own
  mark (Q3), as WAL-AB-001's Q1 was.
- **R4. WAL-AB-001's R3, R5 to R7 and R10 hold here unchanged**; R7's
  cells run again with Q10 in, each red with its guard out.
- **R5. Correctness is not read on `DEV-FIXED`.** The suite, the
  simulation corpus and the crashable device's cells are where it is
  read, as today; a `DEV-FIXED` cell's own checks ("5 of 5") are reported
  and prove nothing about a power cut (§7).
- **R6. No claim across methods or levels**, and none inside an A/A
  interval.
- **R7. The counts are read whole**: the pool's counts are summed over
  cores before any cell that answers H7.
- **R8. `bench/README.md`'s five rules and the host's time budget hold**;
  a level is cut before a round is.

## 5. Items for the operator (WAL-AB-002-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 and S1, documents and a rig, then a stop | (b) whole | **(a)**, adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone); the opening itself is the operator's invocation (`raft-marks-2026-12-03.md` §14) |
| Q1 | What becomes of WAL-AB-001? | it closes narrow on what is on `dev` - the format, the pool behind an option that is off - with Q7 and Q8 carried here as Q5 and Q6, and the tag of {S3, S4} raised at that close | (b) it stays open and this order's stages are entered in its log | **not adopted**: closing WAL-AB-001 and raising its tag is another milestone's close and a tag, outside this milestone's standing word; left to the operator |
| Q2 | **The method of each measuring stage**, asked at the stage's opening. | S3 under `DEV-FIXED` at `L0`, `L100`, `L1000`; one `DEV-GATED` pass at the close, reported beside it and deciding nothing | (b) `DEV-GATED` alone; (c) another set of levels; (d) both as bars | **(b) `DEV-GATED` alone, on a grid cut to the stage budget**, CLA's proposal, adopted under auto gate (runner run 1796339225596) - not an operator mark. (a) cannot run: `DEV-FIXED`'s `sudo -n /usr/local/sbin/kds-devfixed` is refused in the runner's session (read again 2026-12-03 23:07 UTC), and H1, which gates it (R1, Q12), is unrun. The operator may reverse it: S3's `DEV-FIXED` levels then run in a session that may use the rig, after H1 |
| Q3 `[quiet-wrong]` | H2: is the proof of "newest" accepted? | the operator's own mark on S1's document | - | **accepted**, CLA's proposal, adopted under auto gate (runner run 1796310693298) - not the operator's own mark that R3 names; the authority is the runner's prompt for that run, which reaches a `[quiet-wrong]` item. S1's document (`wal-ab-002-s1-proof.md`): H2 holds, §3 lists the one route possibly made easier (KG-513). The operator may reverse it: S2's take from the newest is then turned back to the oldest, and the preparer's read (Q9) stands alone |
| Q4 | `DEV-FIXED` needs root on the host (`modprobe null_blk`, configfs, `mkfs.xfs`, `mount`) and RAM for the device. | the operator runs a set-up script once a session; the device is 12 GiB of the host's 32 `[assumed]` | (b) a `sudoers` line for the rig's script | **revised, then adopted** (adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone)): (a)'s premise does not hold against R2 - a device made new for every cell needs root at every cell, not once a session. **Revised proposal**: the operator runs `install-devfixed.sh` once, which puts a root-owned copy of the rig's script at `/usr/local/sbin/kds-devfixed` and one `sudoers` line for that copy alone; the copy takes a level and a cache mode from closed lists and no path or size; the device is 8 GiB (`size`), memory-backed, its pages given back on removal (`discard`), mounted at the root-owned `/mnt/kds-devfixed`. The host reads 30 GiB, 19 available (`free -g`, 2026-12-03), not 32. **Constraint**: a passwordless root command on the host; **effect**: anyone running as `ukjin` can make, mount and remove that one device. Installing it is the operator's act (sudo asks a password): a stop |
| Q5 | The threshold (WAL-AB-001's Q7). | two cores and above; a two-core cell in S3 | (b) a boot key | **(a)**, adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone) |
| Q6 | The close's bar, restated without the tail. | the option's default turns on only if H3, H5, H7 and H8 hold at every level and H4 or H6 holds at `L0`; otherwise the pool stays off and the close is narrow | (b) the 262 ms class as a bar at a named level; (c) a rate bar | **(a)**, adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone) |
| Q7 | Do the method names of §2 become the tree's? | at this order's close, §2 moves to `bench/README.md` as a rule, and every later order names its method | (b) this order's only | **the names are the tree's, 2026-12-03**, `[operator]`: saved in `CLAUDE.md` on `main` (`raft-marks-2026-12-03.md` §13); whether `bench/README.md` takes §2's table at the close: **yes, (a)**, CLA's proposal, adopted under auto gate (runner run 1796340631473) - moved at S4 as the section "A measurement names its method" |
| Q8 | (added at S0) `DEV-FIXED`'s cache mode: does the device carry a volatile cache, so that a sync sends it a flush? | **`wt`**, write-through (`cache_size = 0`): no flush is sent, and a sync waits on its writes' completions alone - one delay a sync, the level | (b) `wc`, a 1 GiB volatile cache and a flush the device completes; (c) both, a column | **(a)**, adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone); S0's verification reads both modes, so (b) and (c) stay open to the operator with figures |
| Q9 | (added at S1) Where is a taken body read? | by the preparer, in `BuildAhead`, before the header; an inline take is not read | (b) also inline; (c) `posix_fadvise(WILLNEED)` | **(a)**, adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone) (`wal-ab-002-s1-proof.md` §6) |
| Q10 | (added at S1) What does a failed read do? | the body is dropped as a failed build is; the roll builds or takes inline | (b) the body is offered unread | **(a)**, adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone) |
| Q11 | (added at S1) How is the read shown? | a count `read` in `BodyPoolCounts`, beside `taken` | (b) no count; a cell's `mincore` | **(a)**, adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone) |
| Q12 | (added at S0's landing) The runner's session refuses the rig's root command under auto gate, so H1 cannot run there. Does S0 land without H1? | S0 lands **narrow**: the verification's results file and the rig; H1 not executed and carried as a gate that S3 cannot open under `DEV-FIXED` without (R1 unchanged); S1 is written and S2 still waits for Q3; neither needs a `DEV-FIXED` cell | (b) S0 stays open and the run stops until a session may run the rig | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796309004180) - the authority is the runner's prompt for that run, not an operator mark; the operator may reverse it to (b) |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the rig, no engine code. `DEV-FIXED` set up and verified on the host's kernel: data written is read back after a remount; the delay applies to a write **and to a flush** (if a flush is not delayed, the fallback is `dm-delay` over a RAM disk, and §2 is corrected); the device's memory beside `MemFree` and what it does to `kswapd`'s reclaim (KG-514's unknown); H1's two tests. `cell.sh` takes the device as an argument. A stop for Q2 and Q4 | `bench/<version>/results-wal-ab-002-s0-<describe>.md`; the rig under its archive |
| **S1** | the proof: H2, over P5 and every lemma that names the take; the preparer's read of a taken body written as it will be built, and what a crash between the take and the read leaves. A stop for Q3 | `instructions/v3.6.0/wal-ab-002-s1-proof.md` |
| **S2** | Q10 built behind `KDS_WAL_SEGMENT_POOL`: the take from the newest, the preparer's read; the counts summed over cores (R7); R7's cells of WAL-AB-001 again; the suite and the corpus with the option on at two cores and four | code; `wal.md` §4.1, §11 |
| **S3** | the measurement under Q2's method: scenario 5, `group`, 32 terminals, `cores` 1, 2, 4, 8; arms A, B, B' and A again in a group, the order turned each round, three rounds; every level. H3 to H8; the 262 ms class and the slowest transaction reported by level | `bench/<version>/results-wal-ab-002-s3-<describe>.md` |
| **S4** | the close: Q6's bar; the option's default; KG-506, KG-511 and KG-514 struck or restated, each with its method and level; Q7; the tag | specs, `known-gaps.md`, the close's results file |

`[PROPOSED]` tag groups: {S0, S1}, {S2, S3}, the close.

## 7. What WAL-AB-002 does not do

- **Test durability on `DEV-FIXED`.** A memory-backed device keeps what is
  written while it exists - a server killed and started again recovers
  from it, and a cell's checks run - and loses all of it with the device
  or the power. Whether an acknowledged commit survives a power cut, and
  what a torn write leaves, are read where they are read today.
- Move a format: no header, record or superblock field changes.
- Build C5 (WAL-AB-001's Q6, marked (a)).
- Explain the host's reclaim, or change a `vm.` setting: S0 records what
  the rig does to it and no more.
- Speak for a real drive: `DEV-GATED`'s pass is reported, not a bar,
  unless Q2 says otherwise.

## 8. What must be met first, and what waits for it

- Nothing blocks S0 and S1 but Q0 and Q4.
- WAL-AC-001's build is a format event and "waits for WAL-AB-001's
  close"; by Q1 (a) that close no longer waits for this order.
- WAL-AA-001 (the log written direct) removes the page cache from the
  log's write and with it KG-514's mechanism; if it opens first, H3 is
  restated against it.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-03

Written from `9cdf7698` on the operator's words above. `[recomputed]`
figures are from `bench/v3.6.4/archive/wal-ab-001-s5-v3.6.4-34-gc93ee5bab/`
(`r1c4-a1.dev.jsonl`, `.side.jsonl.gz`). `null_blk`'s attributes and its
treatment of a flush are `[assumed]` and are S0's first test. Not opened.

### Opened 2026-12-03; S0's rig written, not run; S1 written; stopped at Q3 and Q4

On `wal-ab-002-pool-read-fixed-device`, from `0d2b49daf`
(`v3.6.5-26-g0d2b49daf`), under the operator's standing go-ahead
(go-ahead-achieving-milestone). Documents and the rig's scripts only: **no
build input changed**, so the suite was not run again and no reading of it
is claimed; overhead not measured (measured at the milestone's close).

- **S0 - the rig, written; its verification not executed.**
  `bench/v3.6.5/archive/wal-ab-002-s0/rig/`: `devfixed.sh` (the device
  made new - `null_blk` through configfs, memory-backed, 8 GiB, 4 KiB
  blocks, `irqmode=2` with `completion_nsec` at `L100` and `L1000`,
  `irqmode=0` at `L0`; XFS with `discard`; a read-back line of every
  attribute and the queue's `write_cache`), `install-devfixed.sh` and
  `remove-devfixed.sh` (Q4 as revised), `flushprobe.py` (a sync's latency
  with the device's flushes and writes a sync from `/proc/diskstats`, and a
  64 MiB body's cost), `s0_verify.sh` (each mode and level: read-back, the
  delay on a write and on a flush, data read back after a remount, the
  device's memory and the reclaim counters around 4 GiB written and
  removed) and `s0_h1.sh` (H1: 12 A cells back to back, 4 a level, each on
  a device made new with a probe before it, GE's `cell.sh` unmodified -
  it already takes `[wal-dir]` and `[data-dir]`, which `s0_h1.sh` puts on
  the device). **Run here**: `flushprobe.py` against the host's NVMe as a
  smoke of the script (200 syncs: p50 110.7 to 110.8 µs, 1.0 flush and
  2.0 writes a sync on `nvme0n1`, 0 flushes seen on the LVM volume above
  it) - not a `DEV-FIXED` figure and not a measurement of anything this
  order asks. **Not run**: every line of S0's verification and H1. `sudo
  -n` asks a password on this host, and `null_blk` is not loaded
  (`modinfo` finds it at `kernel/drivers/block/null_blk/`, with
  `memory_backed`, `cache_size`, `completion_nsec`, `irqmode` and
  `discard`). **What runs once the operator installs the rig**:
  `s0_verify.sh <dir>`, then a release build of this tree's A copied to a
  binary directory, then `mlock measure -- s0_h1.sh <run-dir> <bin-dir>
  1500` - about 18 minutes of cells inside S0's 25-minute budget, the
  build outside it.
- **S1 - written** (`instructions/v3.6.0/wal-ab-002-s1-proof.md`): H2
  holds - no lemma of GF's proof or WAL-AB-001's uses the take's order; one
  route, KG-513's case (WAL-AB-001's H8), may be made easier to meet with no
  bound moving, `[quiet-wrong]`, listed for Q3; the preparer's read adds no
  state a crash can leave. Q9 to Q11 added and adopted. Its §5 names S2's
  guards.
- **The review** (`critics-developer`, over S0's scripts and S1's
  document): **applied** - the device's name read from sysfs
  (`/dev/kdsfixed` where the kernel names a configfs disk after its
  directory, else `/dev/nullb<index>`; which one 7.3 uses is unverified and
  is the first thing the install reads); the device name's extraction no
  longer passes an unmatched line through; `down` retries a busy unmount
  for 5 s after a killed server; in S1, the body's age under a stack-like
  take (no lemma bounds it; up to `kMaxPooledBodies - 1` files stay until
  the next open), lemma K's `m = n - 2` and its line at this tree
  (`stream.cpp:416-420`), "pooled last" for "retired last", "easier to
  name" softened to "may be, not shown", the H8 condition stated exactly,
  and §5's guards pointed at fixtures that exist or a seam S2 adds; this
  order's "Related" path to GF's proof. **Not changed, carried to S0's
  results file**: `completion_nsec` is a latency, not a rate - up to the
  queue depth (64) is in flight, so a 64 MiB body at `L1000` is not 1 ms a
  request; the "after-remove" memory read follows XFS's asynchronous
  discard by 2 s, and "after-down" is the one that reads the device's
  memory given back; `s0_h1.sh` cannot see that `<bin-dir>` was built
  with the pool off, which the build step states. Nothing rejected.
- **Stopped** at the order's stops after S1: **Q4** (the rig's install,
  the operator's act) and **Q3** (the proof, the operator's own mark). S2
  opens on Q3; S0's verification and H1 run on Q4's install. Q1 and Q2 are
  left to the operator.

### Handed over 2026-12-03, inside S0: the rig installed and verified; H1 not run

On the operator's word, given in Korean and rendered here: *"Do not go on
directly; write the handoff, and write what it starts from into the
milestone document"*, then *"I will resume the session with the milestone
runner."* Written by CLA on `wal-ab-002-pool-read-fixed-device`; this entry
and the archive beside it are the commit that follows `8548683d1` (the merge
of `origin/main`, which brought no change). **The standing go-ahead
(go-ahead-achieving-milestone) was this session's word**; what the next
session may adopt is what its own prompt says.

**Where the work stands**

| stage | state |
|---|---|
| S0 | **in progress, not landed.** The rig is written (`016be785b`), **installed by the operator** and **verified** (below). **H1 is not run**, and S0's results file is not written |
| S1 | written (`wal-ab-002-s1-proof.md`, `016be785b`); **waits for Q3**, the operator's own mark; nothing of S2 starts before it |
| S2 to S4 | not opened. S3 also waits for Q2, the method, asked of the operator when it opens |

- **Q4's install, done by the operator** 2026-12-03 14:35:59 UTC: a
  self-contained `scratch.sh` CLA wrote in the main checkout's root
  (untracked, not in the tree), carrying `devfixed.sh` as it stands at
  `016be785b`. `/usr/local/sbin/kds-devfixed` reads sha256 `29da8034...`,
  equal to the rig's `devfixed.sh`
  (`bench/v3.6.5/archive/wal-ab-002-s0/verify/rig-sha256.txt`). `sudo -n
  /usr/local/sbin/kds-devfixed ...` runs without a password as `ukjin`.
- **The device's name on this kernel (7.3.6-300.fc45) is `/dev/kdsfixed`**
  (`/sys/block/kdsfixed`; no `nullb*`): the review's open question, settled.
- **S0's verification, run** (`s0_verify.sh` under `mlock measure`,
  14:36:26 to 14:37:01 UTC, 35 s of S0's 25-minute budget; raw output in
  `bench/v3.6.5/archive/wal-ab-002-s0/verify/`, method `DEV-FIXED`, the rig
  at `016be785b`, the tree `v3.6.5-27-g016be785b`). `[measured]`, 2,000
  syncs of a 4 KiB `pwrite` + `fdatasync` a row:

  | mode | level | sync p50 (p0 - p99), µs | flushes a sync | 64 MiB body, ms | read back after a remount |
  |---|---|---|---|---|---|
  | `wt` | L0 | 1.9 (1.8 - 2.2) | 0.0 | 15.4 | same |
  | `wt` | L100 | 104.1 (102.7 - 108.6) | 0.0 | 16.1 | same |
  | `wt` | L1000 | 1,014.1 (1,004.5 - 1,023.2) | 0.0 | 31.5 | same |
  | `wc` | L0 | 77.0 (6.1 - 216.0) | 1.0 | 23.8 | same |
  | `wc` | L100 | 207.5 (206.8 - 222.1) | 1.0 | 24.9 | same |
  | `wc` | L1000 | 2,048.7 (2,013.7 - 2,285.8) | 1.0 | 38.1 | same |

  **The delay applies to a write and to a flush**: write-through sends no
  flush and a sync is one level; with the cache a sync is a write and a
  flush, two levels. `dm-delay` is not needed and §2 stands. **Memory**:
  4 GiB written took 4.6 to 7.6 GiB of `MemFree` (the device's pages and
  the file's page cache together), and every `down` gave it back (`MemFree`
  after each `down` above the reading before its `up`, or 25 MiB short of
  it once); kswapd scanned
  0.4 to 0.9 M pages during a `wt` fill and 0 to 0.1 M during a `wc` one,
  `pgscan_direct` moved by 41 pages once. The "after-remove" reading follows
  XFS's asynchronous discard by 2 s and is not the device's memory given
  back; "after-down" is.

**What the next session does first, in order**

1. `EnterWorktree` with `path` =
   `/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-002-pool-read-fixed-device`
   (branch `wal-ab-002-pool-read-fixed-device`); `git fetch origin`, and
   `git merge origin/dev` if `dev` moved. Check `sudo -n
   /usr/local/sbin/kds-devfixed status` reads `devfixed: none` (a device
   left up is taken down with `down`).
2. **Build arm A** (the pool off, the default) in `build-release` under the
   lock: `mlock build -- cmake -S . -B build-release
   -DCMAKE_BUILD_TYPE=Release` then `cmake --build build-release --target
   kds_server`; `eqbench` by `cargo build --release` in `tools/eqbench`.
   Copy both to `~/bench-runs/wal-ab-002/s0/bin-a/` (`bench/README.md`
   rule 3). `KDS_WAL_SEGMENT_POOL` is off unless set
   (`CMakeLists.txt:318`); state it in the results file, since `s0_h1.sh`
   cannot see it.
3. **Run H1** in the background with the 60 s watchdog watched:
   `/home/ukjin/workspaces/orchestration/bin/mlock measure --
   bench/v3.6.5/archive/wal-ab-002-s0/rig/s0_h1.sh
   ~/bench-runs/wal-ab-002/s0/h1 ~/bench-runs/wal-ab-002/s0/bin-a 1500`
   (cache mode `wt`, Q8): 12 cells of A at 4 cores, 4 a level, about 18
   minutes; the build counts against S0's budget (25 minutes, 35 s spent).
4. **Write S0's results file**,
   `bench/v3.6.5/results-wal-ab-002-s0-<git describe>.md`: the Stamp's
   Method row `DEV-FIXED`, by level; the verification above; H1's two
   tests (the cells within 5 % in rate and in server CPU an operation at
   each level; each probe within 5 % of its level's first p50) with the
   full percentile table and waits (`bench/README.md`); the three notes
   carried from the review (`completion_nsec` is a latency and not a rate;
   the "after-remove" reading; A's build flag). Archive the run's raw
   output under `bench/v3.6.5/archive/wal-ab-002-s0/`.
5. `critics-developer` over the results file; commit; offer to `dev`
   (`rule-dev-branch.md` rule 2b). **S0 lands there** - or, if H1 is
   refuted, S0 stops and nothing measures under `DEV-FIXED` (R1).
6. **Then stop**: S2 waits for Q3, S3 for Q2. Q1 is the operator's.
   Nothing is tagged, nothing goes to `main`.

**Nothing is uncommitted** in the worktree after this entry's commit.

### STAGE S0 landed narrow, 2026-12-03 (runner run 1796309004180, auto gate on)

[verified] On `wf-wal-ab-002` from `4dae55e9e`. The rig is verified as a
device, and the method is **not proved: H1 was not executed**
(Q12, CLA's proposal, adopted under auto gate).

- **Results file**: `bench/v3.6.5/results-wal-ab-002-s0-v3.6.5-27-g016be785b.md`
  (method `DEV-FIXED`, `wt` and `wc` at `L0`, `L100`, `L1000`). It reads the
  verification above from its raw files. Two corrections to the handoff
  entry are in it, with their evidence. First, after `down` the
  `MemFree` reading was short twice, by 212 MiB and by 25 MiB, not once.
  Second, the device's name is shown only by `/sys/block/kdsfixed`; the
  absence of `nullb*` was not recorded.
- **H1 not executed.** Each cell runs `sudo -n
  /usr/local/sbin/kds-devfixed`, and the runner's session refuses it as a
  privileged command held under auto gate. No cell was run on any other
  device (R2). Arm A was not built, since nothing would run it. H1 stays
  §9's handoff steps 2 and 3. It is a gate: no stage measures under
  `DEV-FIXED` until it is run and holds.
- **Review** (`critics-developer`, over the results file and Q12). Every
  figure matches `verify.jsonl`. **Applied**: rounding of six cells;
  units in bare cells; the `wc` `L0` spread no longer put on the driver,
  since `/proc/diskstats` accounts about 4 µs a request against a 77 µs
  p50; the `wc` writes-per-sync overlap stated as unexplained; queue
  depth 64 tagged `[assumed]`; the memory gain after `down` traced to the
  host's page cache (`Cached`) falling, and not to "other processes";
  kswapd's `wt`/`wc` difference stated as confounded with run order; the
  Stamp's checkout `8548683d1`, whose tree is identical to `016be785b`'s;
  §5 of the results file pointing at this section instead of restating it;
  the `up` memory read's label; Q12's wording, so that S2 still waits for
  Q3 and the authority is named as the runner's prompt. **Not applied**:
  per-row host load in `s0_verify.sh`, left for its next run (a rig
  change with no run to test it); renaming the results file to the run's
  describe (`-30-g8548683d1`), since the Stamp explains the name and the
  trees are identical; a line on why `wc` is tabled (Q8's options (b) and
  (c) are named in §5 Q8 already).
- **Suite**: `scripts/test.sh`'s range (Debug build, `ctest -LE
  bs-nightly -j4`) on this tree. **5,918 of 5,918 passed, 0 failed**;
  3 disabled and 2 skipped by their own guards; 294 s; 14:44:20 to
  14:50:55 UTC under `mlock build`. No build input changed in this stage.
  Overhead not measured; it is measured at the milestone's close.
- **Next**: S1 is written; under the run's auto gate its stop is Q3,
  which the next session adopts or holds as its prompt says. Left
outside the tree, on purpose: `scratch.sh` in the main checkout's root, and
`~/bench-runs/wal-ab-002/` (the probe's smoke directory and `s0/verify/`,
whose files are copied into the archive).

### STAGE S1 landed, 2026-12-03 (runner run 1796310693298, auto gate on)

[verified] On `wf-wal-ab-002` from `e3e0e3b7b`, documents only. H2
holds: no lemma of GF's proof or WAL-AB-001's uses the order in which the
pool hands over its files; GF (a2) step 3 is the one argument that names
it, and its verdict under C1' is lemma F's, which does not.

- **Q3 accepted**, CLA's proposal, adopted under auto gate (runner run
  1796310693298) - `[quiet-wrong]`, and not the operator's own mark that
  R3 names; the authority is the runner's prompt. Marked in §5 and in the
  proof's preamble. The operator may reverse it; S2's take then stays the
  oldest.
- **Review** (`critics-developer`, an independent read of the proof
  against the tree; `src`, `include` and `tests` are unchanged from
  `0d2b49daf`, so every cited line was checked as it stands). Verdict: H2
  holds as written. **Applied** in `wal-ab-002-s1-proof.md`: the pinning
  test's range `:243-263` for `:248-261`; the failed read's precedent is
  the failed header write (`file_log_device.cpp:584-588`), not `:577-578`,
  and `BuildBody` does not report whether it took or built - S2 adds it;
  lemma K's `m = n - 2` "can be met", not "the common case"; GF §4.7's
  exposure window lengthens for a file left at the pool's front (its
  statement unchanged); §4's cost line corrected - a take holds
  `prepare_mutex_` today for a rename, an open and the header only, so a
  creating roll that meets a cold read blocks on it (`:662-667`); §5's
  memory-device guard names the segment pooled last (a batch over the
  bound pools its lowest numbers, `memory_log_device.cpp:269-270`,
  `file_log_device.cpp:1061-1062`) and runs one retire sequence on both
  devices; §5's "read precedes the offer" guard restated as a cost guard,
  asked with a header (the stream's ask is headerless, `stream.cpp:591`).
  CLA re-read `:525-535`, `:574-590`, `:660-668` and
  `memory_log_device.cpp:266-271`: the new citations hold. **Not
  applied**: the `read` count proves the code path, not that pages are
  cached - left to Q11 (b), a `mincore` cell; §0 item 2 and §2's age
  paragraph restate §3 and the table - kept, as a summary for the mark.
- **Suite not run again**: no build input changed in this stage, and the
  suite ran 5,918 of 5,918 on the same build inputs at `7e0999216`
  (S0's entry; `git diff 7e0999216 e3e0e3b7b` is empty). Overhead not
  measured; it is measured at the milestone's close.
- **Tag group** {S0, S1} closes here under §6's `[PROPOSED]` groups, which
  no mark fixed; no tag is raised for it in this stage (the groups were
  not fixed before the first stage landed, as `CLAUDE.md` requires).
- **Next**: S2, the build of Q10 behind `KDS_WAL_SEGMENT_POOL` per §6 and
  the proof's §1 and §5. H1 still gates any `DEV-FIXED` cell (Q12).

### STAGE S2 landed, 2026-12-03 (runner run 1796310939264, auto gate on)

[implemented] On `wf-wal-ab-002` from `219f9c6b4`. Q10 is built behind
`KDS_WAL_SEGMENT_POOL` as the proof's §1 writes it. It is off by
default, and on only at two cores and above.

- **The take is the newest** (P5'). `FileLogDevice::TakePooled` and
  `MemoryLogDevice::TakeBody` pop `pool_.back()`. P5's text is updated
  in `log_device.hpp`, `file_log_device.hpp`, `memory_log_device.hpp`
  and `wal.md` §4.1, which also names `wal-ab-002-s1-proof.md` as the
  argument for the order.
- **The preparer's read** (Q9 (a)). `BuildBody` reports whether it took
  a pooled body or built one (`bool* taken`). `BuildAhead` reads a taken
  body whole under `prepare_mutex_` before the header is written
  (`ReadWhole`, 1 MiB `pread`s into one buffer that is discarded, EINTR
  retried, a short file refused). An inline take by the creating roll is
  not read.
- **A failed read** (Q10 (a)) drops the body the way a failed header
  write does: the temporary name is unlinked and nothing is prepared,
  and the roll then takes or builds inline.
- **The count** (Q11 (a)). `BodyPoolCounts::read` counts taken bodies
  that were read whole and then offered. It stays 0 on the memory
  device, which models no page cache.
- **R7** is met by printing `SHOW META`'s pool block, with
  `wal_pool_read` added, **on every core**. It used to print on core 0
  only. There is one device for the instance; a peer's attached manager
  reaches it through the shared stream, and `body_pool()` takes the
  device's own lock. So the instance's count is one number and is read
  whole wherever a session lands: there is nothing to sum.
  `client-manual.md` is updated to match.
- **KG-513** gets the newest-first line the proof's §3 asked for, and
  **KG-514** now names the build, with H3 left to S3.
- **The guards** (proof §5), in `tests/wal_body_pool_test.cpp`, are 33
  cells, 6 of them new:
  - `ThePoolIsBoundedAndHandsOutItsNewestFirst`, the cell that pinned
    the oldest, now turned to the newest;
  - `TheMemoryDeviceTakesTheSameSegmentsBytesAsTheFileDevice`, one
    retire sequence with a batch over the bound, run on both devices;
  - `ABodyTakenAheadIsReadWholeAndABuiltOneIsNot`;
  - `ATakenBodyIsNotOfferedWhileThePreparerReadsIt`, where a creating
    roll on a second thread waits out the read and enters the body that
    was read;
  - `ABodyReadAheadIsTheOneTheAdoptionEnters`;
  - `ATakenBodyWhoseReadFailsIsDroppedAndTheRollBuilds`, through a new
    seam `SetReadSeamForTest`;
  - `ATakenAndReadBodyLeftByACrashIsNeverAdopted`, which pins a state
    and is not a guard.

  `AnAdoptedSegmentWithATakenBodyIsNamedAsABuiltOneIs` is turned to the
  newest-first inodes.
- **Each guard taken out alone turns its cells red**, run on the
  reviewed tree (`~/bench-runs/wal-ab-002/s2/guards2.log`):
  - the file take from the front: 3 cells;
  - the memory take from the front: 1 cell;
  - the read skipped: 3 cells;
  - a failed read offered: 1 cell.

  WAL-AB-001's R7 cells (C1 to C16) are in the same file and passed in
  every run.
  **Correction**: the first run of that script copied the mutated memory
  device over its own backup and left the source taking the front. The
  later green reading (33 of 33) is from after the fix, and the guard
  table above is from the run after it.
- **Review** (`critics-developer`, report-only while the suite ran). It
  found no correctness bug: the lock order `prepare_mutex_` →
  `segments_mutex_` holds everywhere, the failed path cleans up, and the
  peer-core claim is verified. **Applied**:
  - `ReadGate` is declared before the device in the seam cells, so a
    failed assertion cannot leave the preparer waiting on a destroyed
    condition variable;
  - `read` is counted only for a body that was offered, so a read body
    whose header write failed no longer counts;
  - a stale assertion message is fixed;
  - the hold cell's comment overclaimed, so a discriminating roll was
    added and the original flow kept as its own cell;
  - the read and header failures share one cleanup;
  - `BuildBody`'s flag became an optional pointer, which drops a dummy
    local;
  - the read's error text is built once;
  - `ReadWhole` says that a shutdown waits out a cold read;
  - the crash-leftover cell says it pins a state.

  **Not applied**: `readahead(2)` in place of the read loop, because it
  only starts the I/O and Q9 asks for a whole read.
- **Suite** (`scripts/test.sh`'s range, Debug, `ctest -LE bs-nightly
  -j4`, under `mlock build`):
  - Before the review: 5,923 of 5,923, 281 s, 15:24 to 15:29 UTC.
  - On the reviewed tree: 5,923 of 5,924. The failure was
    `ExpeditorTest.OnConflictDoUpdateRefusesARowItsViewCannotSee`,
    `bind() failed: Address already in use`. That is KG-022's
    probe-and-release port window, now shown rather than suspected and
    recorded in the entry. The cell is one-core and pool-free.
  - Re-run on the same tree: **5,924 of 5,924 passed, 0 failed**, 281 s,
    15:50 to 15:55 UTC.
  - 3 cells are disabled and 2 skipped by their own guards.
- **Corpus** (`scripts/sim.sh` with `SIM_BIN=build/ckdbs-sim`, the Debug
  simulators of the reviewed tree): **299 runs, 0 failures**. Bodies
  taken:
  - one-core pooled backup: 4, 1, 5, 0, 3 and 2 on the six committed
    seeds;
  - multi-core pooled, 8 seeds twice: 64 at two cores and 68 at four.
- **Cut for the time budget, and owed to S3**: the end-to-end smoke with
  the option on, in a Release `-DKDS_WAL_SEGMENT_POOL=ON` server, at two
  cores and four. It is the only run of the `#ifdef` and of the read
  against a real server. Its script is ready at
  `~/bench-runs/wal-ab-002/s2/smoke/smoke.py` (WAL-AB-001-S3's, adapted):
  it checks `wal_pool_read` > 0 and ≤ `taken`, and that every one of 32
  sessions prints the pool block. S3 builds that binary as arm B' and
  runs the smoke before its first cell. The corpus does not stand in for
  it, because the simulators run `MemoryLogDevice`. The suite was also
  not run in an option-on build; the option changes only
  `expeditor.cpp`'s choice of `BodyPool`.
- **Time**: builds and tests ran 15:18 to 15:55 UTC, 37 minutes against
  the 25-minute stage budget. The overrun is the suite re-run after the
  review and the re-run after KG-022's failure, both of which gate the
  stage. No time was spent waiting for the lock.
- Overhead not measured; it is measured at the milestone's close.
- **Next**: S3. Q2, the method, is CLA's proposal under auto gate when S3
  opens. H1 still gates any `DEV-FIXED` cell (Q12), and the rig's
  `sudo -n` is refused under auto gate.

### STAGE S3 landed narrow, 2026-12-03 (runner run 1796339225596, auto gate on)

[measured] On `wf-wal-ab-002` at `7c5b194c4` (`v3.6.5-36-g7c5b194c4`),
under **`DEV-GATED`**, on a grid cut to the stage budget. Results file:
`bench/v3.6.5/results-wal-ab-002-s3-v3.6.5-36-g7c5b194c4.md`, and its
archive beside it.

- **Q2 (b)**, CLA's proposal, adopted under auto gate (§5). `DEV-FIXED`
  cannot run in the runner's session: `sudo -n
  /usr/local/sbin/kds-devfixed status` was refused again at 23:07 UTC.
  H1 is still unrun, and it still gates every `DEV-FIXED` cell (R1, Q12).
- **S2's owed smoke ran**: B' in Release at 2 and 4 cores, both
  `ok: true`. `wal_pool_taken` and `wal_pool_read` were 3 = 3, 32 of 32
  sessions printed the pool block, and every acknowledged row was
  present after a `SIGKILL`.
- **Cells.** A (the pool off) and B' (on) were built from this one commit
  in 45 s. There were five cells, each started after 90 s idle and a
  probe at or above 73,332 syncs: c4 A, B', A, then c2 B', A. Every cell
  was gated, and c2-bp needed a second probe. **Cut**: 1 and 8 cores,
  arm B, rounds 2 and 3, and every `DEV-FIXED` level.
- **Readings.**
  - At 4 cores, **H4 holds** with one B' cell: 16.49 KiB a transaction
    (an estimate) against A's [18.66, 19.44]. The data file's syncs are a
    confound that was not separated.
  - **H5 holds** at 4 cores: 346 µs against A's [345, 350].
  - **H7 is not decided**: the 28 s window opens before the pool fills.
  - **H3, H6 and H8 were not executed.**
  - B''s rate at 4 cores was 6,088 tps against A's [6,295, 6,319]. Q6 has
    no rate bar, and the default arm is unchanged.
  - Log syncs of 262 ms and over: 1 (B') against 5 in each A cell at
    4 cores, and 0 against 5 at 2 cores. This is reported with no bar
    (§3).
- **Review** (`critics-developer`, over the file and its archive): every
  figure matched the raw files. **Applied**:
  - H7 was turned from "refuted" to "not decided" (the fill phase);
  - `s3_summ.py` now reads the gzip side files and the pool's counts in
    the window, so the table is regenerated from the archive;
  - KiB a transaction is labelled an estimate, with its span stated;
  - H4 gets the data-file confound, the one-cell caveat and the share
    check (512 MiB of bodies against 450 and 592 MiB fewer bytes);
  - the probe note is corrected from "four cells" to three plus the
    smokes;
  - the rate paragraph no longer calls the rate a bar.

  Nothing was rejected.
- **Suite not run again**: this stage changed no build input. Its
  changes are `bench/` and `instructions/` only, and the suite ran 5,924
  of 5,924 on the same build inputs at `7c5b194c4` (S2's entry).
  Overhead not measured; it is measured at the milestone's close.
- **Time**: 23:07 to 23:29 UTC, which is 22 minutes against the
  25-minute budget. That covers 45 s of builds, the 822 s pass and the
  analysis. There was no lock wait.
- **Next**: S4, the close. Under Q6 (a) the pool's default stays off,
  because H3, H6 and H8 are unread and H7 is undecided. The close is
  narrow.

### STAGE S4 landed - the milestone closed narrow, 2026-12-03 (runner run 1796340631473, auto gate on)

[measured] On `wf-wal-ab-002` from `5bf86c886`, documents and a
measurement only; no build input changed.

- **Q6 (a) applied: the option's default stays off.** H3, H6 and H8 are
  unread, H7 is undecided, and no `DEV-FIXED` level ran, so the bar is not
  met. `CMakeLists.txt`'s `KDS_WAL_SEGMENT_POOL` stays OFF.
- **KG-506, KG-511 and KG-514 restated**, each with its method
  (`DEV-GATED`, no level) and S3's file; **none struck** (one cell an arm).
- **Q7 (a)**, CLA's proposal, adopted under auto gate (runner run
  1796340631473): §2's table is `bench/README.md`'s section "A measurement
  names its method". **Q1** (WAL-AB-001's close) stays unmarked; it is
  another milestone's close and tag, and nothing here depends on it.
- **The close's overhead A/B**
  (`bench/v3.6.5/results-wal-ab-002-close-v3.6.5-38-g5bf86c886.md`, method
  `DEV-TMPFS`, chosen under auto gate because `DEV-FIXED` is refused and
  `DEV-GATED`'s rests did not fit): the opening `4dae55e9e` against the
  closing build inputs `7c5b194c4`, both pool off, at 4 cores, three cells
  each, interleaved and with the order turned. Server CPU an operation was
  348 to 351 µs at the opening and 346 to 353 µs at the close. The rate was
  8,921 to 9,028 tps at the opening and 8,726 to 9,117 tps at the close.
  **The ranges overlap, so no regression is read.** Cut: 1, 2 and 8 cores,
  `strict` and `relaxed`.
- **Review** (`critics-developer`): every figure matched `gesumm.md` and
  S3's file. **Applied**:
  - KG-514 no longer sets S3's `DEV-GATED` CPU beside WAL-AB-001's
    `DEV-ASIS` figures (R6);
  - the Lock row cites `progress`;
  - KG-511 reads "no CPU cost", not "no wait-out cost";
  - a cross-method "previous number" bullet was dropped;
  - the budget figure now cites §9.

  **Not applied**: shrinking `CLAUDE.md`'s method list to a pointer at
  `bench/README.md`. `CLAUDE.md` is the operator's file and is left
  unchanged.
- **Suite not run again.** No build input changed: S3 and S4 touched
  `bench/`, `docs/` and `instructions/` only. It ran 5,924 of 5,924 at
  `7c5b194c4` (S2's entry).
- **Time**: 23:30 to 23:40 UTC, about 10 minutes. That covers the opening
  build (39 s), the six cells and the review. There was no lock wait.
  The milestone spent about 76 of its 80 minutes.
- **Tag**: `kSuperBlockVersion` did not move, so `y` is not raised. The
  close takes `z`: `v3.6.6` on this entry's commit.
- **Left for the operator**:
  - the rig (`sudo -n kds-devfixed`), so that H1 and then S3's
    `DEV-FIXED` levels can run;
  - Q1;
  - a longer cell for H7, one whose window opens after the pool fills.
