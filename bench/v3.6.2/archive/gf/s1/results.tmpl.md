# GF-S1: a paced body build takes nothing off the commit's wait in four cells, the arm's one-core cell has its whole signature with 26 inline syncs (H1 not determined), and at 4 and 8 cores the arm's rate follows the flushes it waits out

[benchmark] Measured 2026-12-03, 00:04 to 00:30 (KST), on `wf-gf` for
`instructions/v3.2.0/workorder-gf-segment-body-off-the-commits-sync.md`
GF-S1. **A** is the stage's base binary at `8a5b2fb88`
(`v3.6.2-33-g8a5b2fb88`; its build inputs do not differ from
`a20f3c1cc`, GE's closing code). **S** is one spike binary on the branch
`gf-s1-spikes`, cut from `8a5b2fb88` and never merged (GF-R9), at
`36c60e45c`: GE-S3's arm, the "-w" switch and the paced build P, each off
unless its environment variable is set. No engine source changed on
`wf-gf` in this stage.

**One pass, 18 cells of 22 planned, and it is weaker than the order asks
in one way that matters**: the device was probed and waited for before
each *group* of cells, not before every cell as GF-R8 says. The second A
run of a 4-core group therefore ran on whatever the two cells before it
left the device in, and the A/A spread at 4 cores is 91 % of the rate
and 156 % of the two spans in `group` (60 % and 83 % in `strict`). What
is read below is read against that.

## Stamp

- **Binaries**: `kds_server` built `Release` with frame pointers by GC's
  recipe (`bench/v3.5.3/archive/gc/build.sh`'s flags; `-j16`), both in one
  build tree on disk, S by rebuilding the two files that differ. A: sha256
  `51f2df5a...`, 38 s, 183 objects; S: `90e5140d...`, 9 s, 4 objects;
  eqbench `release`, `cda601dd...` (GE's copy, built at `a20f3c1cc`;
  `tools/eqbench` does not differ at `8a5b2fb88`), in every cell
  (`archive/gf/s1/binaries-sha256.txt`, `binaries-describe.txt`; each
  cell's own in its `binaries.txt`).
- **What S is** (`archive/gf/s1/spikes.diff`, 135 lines over
  `src/wal/file_log_device.cpp` and `src/server/expeditor.cpp`):
  - **arm**: `KDS_GE_BODY_POOL_DIR` set - GE-S3's arm as `arm.diff` has
    it: `BuildBody` takes a 64 MiB file by a hard link from a pool made
    before the builds (`launchers/s1_pool.sh`: 40 files, 2,561 MiB, 8.8 s)
    and writes no body. **No form of R**: a pooled body is not zeroed
    after its first use, it is not crash-safe, and nothing it wrote is
    mounted again; before each arm cell the first 64 KiB of every pooled
    body is zeroed (40 writes of 64 KiB, each synced), outside the window,
    as in GE-S3's second pass.
  - **A-w, arm-w**: `KDS_GF_NO_INLINE_SYNC` set - the one call that turns
    FA-S4's policy on (`WalManager::SyncGroupInlineWhileFast`,
    `src/server/expeditor.cpp:2081`) is left out, so no `group` sync is
    the reactor's by that policy.
  - **P**: `KDS_GF_PACE=datasync` - `Prewrite` calls `fdatasync` after
    each 1 MiB of zeros; the closing `fsync` stays. The
    `sync_file_range` form is in S (`KDS_GF_PACE=range`) and **was not
    run**: one P cell a group is what the minutes held.
  - S notes each body it builds or takes, and each build's end, in
    `<cell>.bodies`. A is the base binary and notes nothing. **S with no
    variable set was never run against A**, so that S's own code (two to
    four `getenv` calls a body, one a start, one static's test a MiB of a
    built body) costs nothing is `[assumed]`.
  - A start of S under each switch, before the pass
    (`launchers/s1_smoke.sh`): on the idle device one 64 MiB body was
    built in 18 ms as the base builds it, 55 ms with `fdatasync` after
    each 1 MiB and 13 ms with `sync_file_range`; one start each.
- **Host**: Intel Core Ultra 7 270K Plus (24 CPUs, P and E cores), Linux
  7.3.6. The server on CPUs `0..cores-1`, the harness and every reader on
  CPUs 16-23 (`archive/ge/cell.sh`, unmodified).
- **Device**: one physical device, `nvme0n1` (Sandisk Optimus 5100
  500GB) under LVM `fedora-root`, xfs; the data file and the log in one
  fresh directory a cell on it (`device.txt`), the arm's pool on the same
  filesystem.
- **Cell**: eqbench scenario 5 (`--seed 1`, 8 warehouses, 50 alone
  operations a kind, 10 s warm-up, 30 s mix), 32 terminals,
  `buffer_pool_frames = 262144`, `ash_interval_ms = 100`; a sample a second
  of the span views and `sys.meta` (`archive/ge/gesample.py`) and of the
  block device's row of `/proc/diskstats` (`archive/ge/devsample.py`). A
  table is the mix's timed window, deltas between its first and last
  sample.
- **The pass** (`archive/gf/s1/launchers/s1_run.sh`, `progress`,
  `watchdog`; the rules it is read by were written before any cell ran,
  `plan.md`): five groups in order - one core (`A`, arm, A-w, arm-w, `A`,
  P), 4 cores (`A`, arm, P, `A`), 8 cores (`A`, arm, P, `A`), 4 cores
  `strict` (`A`, arm, `A`, P), 4 cores `relaxed` (`A`, arm, `A`, P) - each
  cell run once. Before each group the lone syncer's probe
  (`launchers/s1_probe.sh`, GE-S2's `syncbench`, 6 s; under 33,000 syncs:
  75 s and again, twice at most); a time gate before each cell.
- **Cut, by the time gate and by the plan**:
  - **the whole `relaxed` group** (four cells): 55 s were left when it
    came up, after 165 s between the first probe's reading and the third's
    before the 4-core group (two waits of 75 s) and 82 s before `strict`
    (one);
  - **P's `sync_file_range` form**, every cell;
  - **a second run of every arm cell**: each of arm, A-w, arm-w and P is
    one run a group, A two;
  - **the body with no data write** (`FALLOC_FL_ZERO_RANGE`), named in
    the order's §2 as optional.
- **Not as the order says**: **the probe was before each group, not
  before every cell** (GF-R8), as GE-S3's launcher had it. The cells'
  order inside a group is fixed, so an arm's place and the device's state
  are not separated: the arm always ran second, straight after the
  group's first A; P ran third (4 and 8 cores), last (`strict`, one core).
- **Lock**: every build and the pool under `mlock build`, the pass under
  `mlock measure`; **waited 0 s** for each (`lock-waits.txt`).
- **Time**: 1,419 s of the stage's 1,500 (23.7 of 25 minutes): the pool
  8.8 s, A's build 38 s, S's build 9 s, the smoke starts 7 s, the pass
  1,356 s (`times.log`). **The suite was not executed in this stage**:
  no build input differs from `a20f3c1cc`, where GE's closing run read
  5,852 of 5,852 (`git diff a20f3c1cc 8a5b2fb88` over everything but
  `docs/`, `bench/`, `instructions/` is empty).
- **Waits**: every cell ran `ash_interval_ms = 100` and is run once, so
  each is its own last run; `Waits (last run)` below. No cell's rate is
  set beside a run without the sampler.
- **Every cell**: 0 failed transactions, 5 of 5 checks, the server alive
  at return.

## What was found

"The two spans" are `w3_sync_wait` + `w4_sync` a commit. A group's A/A
spread is (max - min) / min over its two A runs.

1. **H1 is not determined by the rules written before the pass, and
   refuted by the order's §3 read alone, on one run.** The figures: the
   arm 1,913 tps against A's 2,299 and 2,690 (-16.8 % against A's lowest
   run, **0.2 points inside the 17.0 % spread**; -28.9 % against its
   highest); the arm-w 1,855 tps (-19.3 %, past the spread, by 52 tps);
   A-w 2,749 tps, 2.2 % over A's higher run.
   - **By `plan.md`**: both -w cells are void - its test was an inline
     count of 0, and they read 8 and 22 - and the arm's own fall is not
     beyond the spread. Not determined.
   - **By the order's §3** (the arm-w under A's lowest by more than the
     spread): refuted, on one run of each.
   - **The plan's void test was wrong as written**: the counter
     (`contention_syncs_inline`) counts every sync the owner's side makes
     (`src/wal/manager.cpp:251`), the policy's or not - 0 to 12 a window
     in the cells above one core, where the policy does not exist.
   - **CLA's reading, beside the rules and not one of them**: FA-S4's
     policy had already given nearly every sync to the writer in every
     one-core cell of this pass (26 to 44 inline a window with the policy
     on, 8 and 22 with its call left out), so "-w" changed little and the
     pair tests nothing here. **The arm's cell has its whole signature all
     the same** - item 2 - with 26 of its 38,505 syncs inline. So in this
     pass what the arm does at one core does not need the inline sync,
     against H1's premise ("the sync stays the reactor's"). GE-S3's arm
     cells, which fell 26 %, had 3,196 and 7,632 inline; this pass says
     nothing of them.
2. **What the one-core arm looks like, its cause not determined.** The
   commit's wait fell from 8.8 and 10.8 ms an operation to 2.2 ms, and the
   operation got longer (p50 14.7 ms against 7.7 and 7.9): `app.lock_wait`
   2,781 µs an operation against 350 and 352, `sched.run_queue` 3,107 µs
   against 1,131 and 1,133, server CPU 239 µs against 211 and 214; 57 % of
   parked commits waited through three or more syncs against 0 %; the log
   synced 38,505 times against 4,188 and 5,071, 699 µs a sync, which is
   the whole window in syncs back to back. **The server's own threads but
   the writer were on a CPU 45 % of the window** (46 and 55 % in A) while
   ASH read 69 % of the sampled sessions as on a CPU or runnable (17 and
   20 % in A) - a sampled state that also holds a session between two
   statements of its transaction. **The writer's thread, on the reactor's
   CPU (KG-499), took 77,020 timeslices against 8,372 and 10,168.** What
   the reactor's thread waits on when it is off the CPU with work queued
   was not sampled.
3. **P, as `fdatasync` after each 1 MiB, took nothing off the two spans
   in any of its four cells.** 8,641 µs at one core (A: 9,059 and
   11,641), 6,935 µs at 4 cores (A: 4,049 and 10,378), 10,712 µs at 8
   (A: 10,494 and 12,138), 8,940 µs in `strict` (A: 3,318 and 6,080).
   Against the A runs' mean the falls are 16.5 %, 3.9 %, 5.3 % and
   -90.3 %; only the one-core cell is under its group's lowest A, by
   4.6 %, inside that group's 28.5 % spread. **What P did do**: the syncs
   of 262 ms and over went from 6 to 10 a window to 0 to 2, the class of
   16.4 to 262 ms rose in three cells of four (115, 279 and 365 syncs
   against 77 to 146 in those groups' A runs; 159 at 4 cores against 78
   and 166), and a body's build took 246 ms to 3.2 s (32 bodies) where the
   base's build, noted in the one A-w cell, took 233 to 866 ms (8
   bodies). **H3 by the rule: not determined** - standing at 8 cores
   (P's fall 5.3 %, inside the 15.7 % spread, against the arm's 66.5 %),
   not determined at 4, where the A/A spread of 156 % is larger than any
   fall. In no cell is P's fall half the arm's.
4. **The arm's two spans are under the lowest A run in every group, and
   at 4 and 8 cores its rate is inside the A/A spread in this pass.** The
   spans: 1,864 µs (one core), 1,013 µs (4), 3,794 µs (8), 901 µs
   (`strict`), 64 to 79 % under the lowest A run of each group; beyond
   the group's spread at one core and at 8, not at 4 (86.0 % against A's
   mean, spread 156.3 %) or in `strict` (80.8 %, spread 83.2 %). **The
   parked wait whole fell less, 55 to 76 %**: `w1_drain` + `w2_flush` +
   `w5_resume` rose from 58 to 150 µs a commit to 378 to 903 µs, 17 to
   30 % of the arm's wait. The rate: 3,496 tps at 4 cores between A's
   2,408 and 4,592; 2,418 tps at 8 against 2,167 and 2,392; 3,441 tps in
   `strict` between 2,446 and 3,904. **Server CPU an operation is 2.3 to
   4.3 times A's** - 836 µs against 345 and 347 at 4 cores, 2,523 µs
   against 584 and 585 at 8, 845 µs against 371 and 374 in `strict` -
   **and it tracks the flushes waited out** (KG-511): 542, 2,191 and
   531 µs a commit in the three arm cells against 1 to 2 µs in every A
   and P cell above one core. KG-511's line (353.6 µs + 0.88 x the
   wait-out; fitted after the fact on 16 `group` cells at 4 cores of GE's
   two binaries, wait-outs of 0.7 to 376 µs) gives 831 and 821 µs for the
   two 4-core arm cells that read 836 and 845 - **an extrapolation**: past
   the fitted range, another binary, and one of the two cells `strict`.
   Its slope on the 8-core A runs' 585 µs gives 2,513 µs against the
   2,523 µs read, the 4-core slope on an 8-core cell. A correlation in
   both passes, not a profile. At one core the wait-out is 0 in every
   cell. The longest transaction is 169 to 578 ms in the arm against 440
   to 2,691 ms in A.
5. **H2: `strict` not moved by the rule, whose band shows only a move
   past 60 %; `relaxed` not run.** The arm's `strict` rate (3,441 tps) is
   between A's two runs (2,446 and 3,904 tps) and its p99 (49.0 ms) is
   5.7 % under the lower of A's (51.9 and 110.8 ms); the rule's band is
   988 to 6,232 tps and up to 236.5 ms. **H2 is not determined.**
6. **GF-Q4**: `wal_segments_removed` stepped by 1, 2 or 3 between
   samples a second apart (47 steps in the 10 cells where the sampler's
   session sat on core 0; `sys.meta` prints the field there only), against
   5 to 12 rolls a window. A step can hold two reclaims, and one step of 3
   spans unread samples.

**GF-Q1's bar, read and not marked** (it carries no mark):

| form | the spans fall a third at 4 and 8 cores, beyond the spread | no `strict` or `relaxed` cell moved | the one-core rate not lower beyond its spread |
|---|---|---|---|
| P (`fdatasync` a MiB) | **no**: 3.9 % and 5.3 % | `strict` inside the rule's band, which shows only a move past 60 %; -45.5 % against A's mean, as the group's last cell; `relaxed` not run | not lower (2,554 tps between A's two) |
| the arm, no form of R, as R's ceiling `[assumed]` | 8 cores yes (66.5 % against 15.7 %); 4 cores not shown in this pass (86.0 % against a spread of 156.3 %; shown in GE-S3) | `strict` inside the same band; `relaxed` not run | **not beyond the spread here** (-16.8 % against A's lowest, spread 17.0 %; the arm-w -19.3 %); **lower in GE-S3** (-26 % on two pairs, both arm runs under every A run of any pass) |

**No form is shown to clear the bar.** P as measured fails its first
clause. The arm's one-core clause rests on GE-S3's two pairs - this
pass's one run is inside its spread by 0.2 points - with no cause found,
and at 4 and 8 cores what it takes off the commit's wait comes with a
cost GF does not take (KG-511).

## The cells

{{table: A cell a row, in the order run}}

## The log's syncs, the rolls and the bodies

{{table: The log's syncs, the rolls and the bodies}}

## The A/A spread a group

{{table: The A/A spread a group}}

## Each arm against the group's A runs

{{table: Each arm against the group's A runs}}

## The readings as the script printed them from plan.md's rules

{{table: The readings, by plan.md's rules}}

## Waits (last run)

Every cell is run once and is its own last run. `sys.ash` at 10 Hz over
the timed window, 32 sessions; the exact figures are eqbench's
`sys.wait_stats` deltas over the mix, an operation. The sampler never shows ON_CPU: a
session on a CPU, runnable, or between two statements of its transaction
reads `cpu.on_cpu` (`docs/spec/sys-views.md` §6.7).

{{table: Waits (last run)}}

**In every A and P cell the sessions wait for the log** (`Commit` 62 to
85 % of the samples in `group`; 47 to 53 % in `strict`, where
`app.lock_wait` is 31 to 41 %); **in every arm cell they are on a CPU,
runnable or between statements** (51 to 69 %) **or waiting for a lock**
(14 to 25 %), with `Commit` at 14 to 34 %. `strict` adds
`commit.ceiling_wait`, 5 to 7 %.

## The server's threads over each window

{{table: The server's threads over each window}}

At one core every thread of the server is on CPU 0, the writer's among
them (KG-499): in A, A-w and P it waits 11.9 to 15.7 s of the 27 s for
that CPU over 8,372 to 10,451 timeslices; in the two arm cells 9.0 and
9.3 s over 72,486 and 77,020.

## The device

{{table: The device's own counters over each cell's window}}

{{table: The device's state by the lone syncer}}

The first A of the 4-core and the `strict` group began after a probe of
80,472 and 62,617 syncs in 6 s, each after one or two waits of 75 s; the
second A of each began with no wait, after two cells. The device wrote
5.0 to 5.3 ms a write and flushed in 321 to 327 µs in the first A of each
and 9.8 to 16.4 ms and 576 to 867 µs in the second. The 8-core group
began on a probe of 34,732 syncs, just over the line, and both its A runs
read alike (10.4 % apart in rate).

## Against the earlier runs of the same shapes (GE-S3)

GE-S3's A is `3ddad5856` and its arm `7b5b8b8f9`
(`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`,
two runs an arm, 4 commits and one milestone's close before this file's
A; between the two A binaries `include/kds/wal/commit_span_log.hpp`'s
layout differs and nothing else of the engine). Another pass on another
day of the device; a row here is context and no delta is a result.

| shape | figure | GE-S3, A (two runs) | this pass, A (two runs) | GE-S3, arm (two runs) | this pass, arm (one run) |
|---|---|---|---|---|---|
| 1 core, `group` | rate | 2,960 tps on the mean (2,628 to 2,969 tps over all passes) | 2,299 tps, 2,690 tps | 2,009 tps, 2,371 tps | 1,913 tps |
| 4 cores, `group` | rate | 3,288 tps, 3,127 tps | 4,592 tps, 2,408 tps | 3,343 tps, 3,554 tps | 3,496 tps |
| 4 cores, `group` | the two spans | 7,127 µs, 8,085 µs | 4,049 µs, 10,378 µs | 1,846 µs, 1,097 µs | 1,013 µs |
| 4 cores, `group` | server CPU an operation | 343 µs to 347 µs | 345 µs, 347 µs | 810 µs to 863 µs | 836 µs |
| 8 cores, `group` | rate | 3,072 tps, 2,708 tps | 2,392 tps, 2,167 tps | 4,430 tps, 4,591 tps | 2,418 tps |
| 8 cores, `group` | the two spans | 7,724 µs, 9,013 µs | 10,494 µs, 12,138 µs | 3,386 µs, 3,847 µs | 3,794 µs |
| 8 cores, `group` | server CPU an operation | 585 µs, 581 µs | 585 µs, 584 µs | 830 µs, 681 µs | 2,523 µs |
| 4 cores, `group` | flushes waited out a commit | 1.8 µs, 4.8 µs | 2 µs, 1 µs | 634 µs, 522 µs | 542 µs |
| 8 cores, `group` | flushes waited out a commit | 7.7 µs, 1.0 µs | 2 µs, 1 µs | 192 µs, 0.8 µs | 2,191 µs |
| 1 core, `group` | flushes waited out a commit | 0 µs, 0 µs | 0 µs, 0 µs | 0 µs, 0 µs | 0 µs |

The wait-out rows of GE-S3 are read here from its archive
(`archive/ge/s3/<cell>/gcsamples.jsonl.gz`, `contention_wal_flush_wait_out_us`
over the window by the parked commits, as `s1_summ.py` and GE's
`close2/covar.py` divide it); GE-S3's file did not print them.

**The 8-core arm is where the two passes part, and the wait-out is what
parts with it**: its spans are GE-S3's (3,794 µs against 3,386 and 3,847)
and its rate is not (2,418 tps against 4,430 and 4,591). GE-S3's two
8-core arm cells waited out 192 and 0.8 µs of flushes a commit at 830 and
681 µs of server CPU an operation; this pass's waited out 2,191 µs at
2,523 µs. At 4 cores the arm waited out 522 to 634 µs in both passes, and
its rate was inside the A runs in both. **The same arm, with the same
pool, read 0.8 µs and 2,191 µs at 8 cores**, so the pooled bodies being
out of the page cache does not by itself make the wait-out; what does is
not read (the device wrote 7.4 ms a write in this pass's cell and 3.1 to
3.5 ms in GE-S3's).

## What is not established

- **Why the one-core operation gets longer with the arm**, and whether
  its rate falls beyond a spread: one run here, inside the spread by 0.2
  points. The lock wait, the run queue's wait, the syncs a commit waits
  through and the writer's timeslices all rise, and which is cause and
  which effect is not separated.
- **H2**: `relaxed` was not run, and `strict`'s band is 59.6 % wide.
- **H3 at 4 cores**, and every 4-core reading that needs the spread (the
  Stamp's "Not as the order says").
- **P's `sync_file_range` form**, and whether P's stretched build
  (0.25 to 3.2 s a body) is itself what raised the 16.4 to 262 ms class.
- **What makes the arm wait flushes out** - 0.8 to 2,191 µs a commit
  at 8 cores over three cells of two passes - and so whether a form of R
  would. Not profiled in either pass.
- **Whether P's or the arm's place in a group moved its reading**: each
  ran once, at a fixed place.
- **That S with no switch set equals A.**

## What this says about the engine

The two spans are not the bound on the rate that they look like. With
the body's build off the device the parked wait fell 55 to 76 %, and the
sessions met what stood behind it: at one core a longer operation by lock
and run-queue waits; at 4 and 8 cores 0.5 to 2.2 ms a commit of spinning
behind another thread's log write (KG-511), with server CPU an operation
at 2.3 to 4.3 times A's. Pacing the build moved the longest syncs into the
next class down and left the wait where it was. Removing the body's build
(KG-506) alone bought, in this pass, a shorter longest transaction (169
to 578 ms against 440 to 2,691 ms) and no rate; in GE-S3's 8-core cells,
where the flushes waited out stayed under 200 µs a commit, it bought
56 %.
