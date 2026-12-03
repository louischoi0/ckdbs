# GF-S1: a paced body build takes nothing off the commit's wait in four cells, the arm's one-core cell has its whole signature with 26 inline syncs (H1 not determined), and at 4 and 8 cores the arm's rate follows the flushes it waits out

[benchmark] Measured 2026-12-03, 00:04 to 00:30 (KST), on `wf-gf` for
`instructions/v3.6.0/workorder-gf-segment-body-off-the-commits-sync.md`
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

| cell | arm | cores, durability | rate | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | `app.lock_wait` an operation | `sched.run_queue` an operation | `commit.wal_flush` an operation | failed | checks | server alive at return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | A | 1 cores, `group` | 2,299 tps | 5,287 µs | 6,353 µs | 11,641 µs | 0.57 ms | 6.68 ms | 7.93 ms | 23.08 ms | 50.89 ms | 1545.59 ms | 214 µs | 352 µs | 1,131 µs | 10,829 µs | 0 failed | 5 of 5 | yes |
| c1-arm | arm | 1 cores, `group` | 1,913 tps | 1,118 µs | 745 µs | 1,864 µs | 0.73 ms | 4.39 ms | 14.73 ms | 37.06 ms | 66.63 ms | 168.89 ms | 239 µs | 2,781 µs | 3,107 µs | 2,221 µs | 0 failed | 5 of 5 | yes |
| c1-aw | A-w | 1 cores, `group` | 2,749 tps | 3,960 µs | 4,707 µs | 8,667 µs | 0.65 ms | 6.79 ms | 7.85 ms | 20.34 ms | 31.54 ms | 831.23 ms | 216 µs | 356 µs | 1,155 µs | 8,504 µs | 0 failed | 5 of 5 | yes |
| c1-armw | arm-w | 1 cores, `group` | 1,855 tps | 1,165 µs | 821 µs | 1,986 µs | 0.72 ms | 4.66 ms | 14.85 ms | 38.26 ms | 74.49 ms | 222.55 ms | 239 µs | 2,835 µs | 3,117 µs | 2,285 µs | 0 failed | 5 of 5 | yes |
| c1-a2 | A | 1 cores, `group` | 2,690 tps | 4,172 µs | 4,887 µs | 9,059 µs | 0.43 ms | 6.64 ms | 7.74 ms | 21.01 ms | 41.81 ms | 675.54 ms | 211 µs | 350 µs | 1,133 µs | 8,813 µs | 0 failed | 5 of 5 | yes |
| c1-p | P | 1 cores, `group` | 2,554 tps | 3,607 µs | 5,034 µs | 8,641 µs | 0.40 ms | 6.98 ms | 8.18 ms | 26.80 ms | 58.25 ms | 477.08 ms | 221 µs | 364 µs | 1,179 µs | 9,321 µs | 0 failed | 5 of 5 | yes |
| c4-a1 | A | 4 cores, `group` | 4,592 tps | 2,824 µs | 1,225 µs | 4,049 µs | 0.10 ms | 1.63 ms | 3.57 ms | 17.01 ms | 34.15 ms | 663.47 ms | 347 µs | 529 µs | 743 µs | 4,100 µs | 0 failed | 5 of 5 | yes |
| c4-arm | arm | 4 cores, `group` | 3,496 tps | 614 µs | 399 µs | 1,013 µs | 0.13 ms | 2.13 ms | 5.51 ms | 22.16 ms | 45.39 ms | 186.70 ms | 836 µs | 1,570 µs | 1,145 µs | 1,340 µs | 0 failed | 5 of 5 | yes |
| c4-p | P | 4 cores, `group` | 3,240 tps | 5,319 µs | 1,616 µs | 6,935 µs | 0.11 ms | 2.02 ms | 5.14 ms | 25.86 ms | 63.58 ms | 460.05 ms | 354 µs | 471 µs | 683 µs | 7,161 µs | 0 failed | 5 of 5 | yes |
| c4-a2 | A | 4 cores, `group` | 2,408 tps | 6,125 µs | 4,253 µs | 10,378 µs | 0.12 ms | 1.91 ms | 5.07 ms | 31.52 ms | 103.14 ms | 1376.90 ms | 345 µs | 447 µs | 619 µs | 10,737 µs | 0 failed | 5 of 5 | yes |
| c8-a1 | A | 8 cores, `group` | 2,392 tps | 6,389 µs | 4,106 µs | 10,494 µs | 0.10 ms | 1.75 ms | 4.79 ms | 27.44 ms | 94.26 ms | 1361.71 ms | 585 µs | 448 µs | 353 µs | 10,823 µs | 0 failed | 5 of 5 | yes |
| c8-arm | arm | 8 cores, `group` | 2,418 tps | 2,380 µs | 1,413 µs | 3,794 µs | 0.08 ms | 2.18 ms | 7.33 ms | 39.62 ms | 104.36 ms | 578.23 ms | 2,523 µs | 1,785 µs | 730 µs | 4,380 µs | 0 failed | 5 of 5 | yes |
| c8-p | P | 8 cores, `group` | 2,346 tps | 6,986 µs | 3,726 µs | 10,712 µs | 0.09 ms | 2.63 ms | 11.08 ms | 37.50 ms | 87.69 ms | 395.72 ms | 604 µs | 465 µs | 359 µs | 10,968 µs | 0 failed | 5 of 5 | yes |
| c8-a2 | A | 8 cores, `group` | 2,167 tps | 6,786 µs | 5,352 µs | 12,138 µs | 0.10 ms | 1.92 ms | 6.90 ms | 26.82 ms | 100.90 ms | 2691.11 ms | 584 µs | 425 µs | 324 µs | 12,289 µs | 0 failed | 5 of 5 | yes |
| c4s-a1 | A | 4 cores, `strict` | 3,904 tps | 2,292 µs | 1,026 µs | 3,318 µs | 0.08 ms | 2.22 ms | 4.10 ms | 18.31 ms | 51.94 ms | 439.58 ms | 371 µs | 2,339 µs | 650 µs | 3,146 µs | 0 failed | 5 of 5 | yes |
| c4s-arm | arm | 4 cores, `strict` | 3,441 tps | 537 µs | 364 µs | 901 µs | 0.10 ms | 2.84 ms | 6.03 ms | 21.43 ms | 48.97 ms | 288.79 ms | 845 µs | 2,213 µs | 991 µs | 1,203 µs | 0 failed | 5 of 5 | yes |
| c4s-a2 | A | 4 cores, `strict` | 2,446 tps | 4,399 µs | 1,680 µs | 6,080 µs | 0.09 ms | 2.25 ms | 5.18 ms | 26.99 ms | 110.83 ms | 1566.27 ms | 374 µs | 4,284 µs | 636 µs | 5,960 µs | 0 failed | 5 of 5 | yes |
| c4s-p | P | 4 cores, `strict` | 1,730 tps | 6,534 µs | 2,406 µs | 8,940 µs | 0.08 ms | 3.44 ms | 11.91 ms | 63.34 ms | 198.87 ms | 813.84 ms | 381 µs | 7,358 µs | 450 µs | 8,233 µs | 0 failed | 5 of 5 | yes |

## The log's syncs, the rolls and the bodies

| cell | arm | parked commits | log syncs | a log sync, mean | inline on the reactor (`contention_syncs_inline`) | the writer's (`contention_syncs_writer`) | of 8.2 to 16.4 ms | of 16.4 to 262 ms | of 262 ms and over | rolls | segments removed (`wal_segments_removed`), each reclaim's count | bodies noted in the window: pooled, built | a built body's build, each | a device write, mean | a cache flush, mean | flushes waited out a commit (`contention_wal_flush_wait_out_us`) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | A | 2,151/s | 4,188 syncs | 6,426 µs | 34 syncs | 4,149 syncs | 403 syncs | 104 syncs | 8 syncs | 6 rolls | 8 removed: steps of 1, 2, 1, 1, 2, 1 | not noted (A) | - | 34,182 µs | 1,699 µs | 0 µs |
| c1-arm | arm | 1,889/s | 38,505 syncs | 699 µs | 26 syncs | 38,469 syncs | 689 syncs | 56 syncs | 0 syncs | 6 rolls | 6 removed: steps of 2, 1, 1, 1, 1 | 5 pooled, 0 built | - | 2,287 µs | 404 µs | 0 µs |
| c1-aw | A-w | 2,689/s | 5,219 syncs | 5,155 µs | 22 syncs | 5,190 syncs | 312 syncs | 43 syncs | 7 syncs | 7 rolls | 7 removed: steps of 1, 2, 1, 1, 2 | 0 pooled, 8 built | 393 ms, 545 ms, 557 ms, 630 ms, 558 ms, 866 ms, 233 ms, 524 ms | 27,951 µs | 1,007 µs | 0 µs |
| c1-armw | arm-w | 1,795/s | 36,222 syncs | 744 µs | 8 syncs | 36,208 syncs | 711 syncs | 65 syncs | 0 syncs | 6 rolls | 7 removed: steps of 1, 2, 1, 1, 1, 1 | 5 pooled, 0 built | - | 3,043 µs | 433 µs | 0 µs |
| c1-a2 | A | 2,614/s | 5,071 syncs | 5,307 µs | 29 syncs | 5,035 syncs | 343 syncs | 78 syncs | 7 syncs | 7 rolls | 8 removed: steps of 2, 2, 1, 1, 2 | not noted (A) | - | 24,363 µs | 1,044 µs | 0 µs |
| c1-p | P | 2,670/s | 5,176 syncs | 5,203 µs | 44 syncs | 5,124 syncs | 536 syncs | 115 syncs | 1 syncs | 8 rolls | 8 removed: steps of 2, 2, 1, 2, 1 | 0 pooled, 8 built | 1031 ms, 589 ms, 863 ms, 925 ms, 1021 ms, 911 ms, 671 ms, 2396 ms | 16,591 µs | 1,510 µs | 0 µs |
| c4-a1 | A | 4,420/s | 55,356 syncs | 462 µs | 5 syncs | 55,331 syncs | 743 syncs | 78 syncs | 10 syncs | 12 rolls | not read (the field is core 0's; the sampler's session sat on another core) | not noted (A) | - | 5,303 µs | 327 µs | 2 µs |
| c4-arm | arm | 3,264/s | 68,848 syncs | 372 µs | 12 syncs | 68,831 syncs | 1039 syncs | 57 syncs | 0 syncs | 9 rolls | not read (the field is core 0's; the sampler's session sat on another core) | 10 pooled, 0 built | - | 1,352 µs | 334 µs | 542 µs |
| c4-p | P | 3,235/s | 29,184 syncs | 896 µs | 7 syncs | 29,168 syncs | 1095 syncs | 159 syncs | 2 syncs | 9 rolls | 4 removed: steps of 1, 3 (read in 15 of 28 samples, on core 0 only) | 0 pooled, 10 built | 448 ms, 611 ms, 328 ms, 2045 ms, 524 ms, 708 ms, 848 ms, 707 ms, 254 ms, 2498 ms | 8,684 µs | 776 µs | 1 µs |
| c4-a2 | A | 2,414/s | 20,369 syncs | 1,333 µs | 8 syncs | 20,354 syncs | 691 syncs | 166 syncs | 8 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | not noted (A) | - | 16,392 µs | 867 µs | 1 µs |
| c8-a1 | A | 2,371/s | 22,358 syncs | 1,159 µs | 0 syncs | 22,351 syncs | 732 syncs | 146 syncs | 9 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | not noted (A) | - | 20,064 µs | 808 µs | 2 µs |
| c8-arm | arm | 2,271/s | 33,313 syncs | 796 µs | 5 syncs | 33,292 syncs | 995 syncs | 149 syncs | 2 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | 7 pooled, 0 built | - | 7,427 µs | 728 µs | 2,191 µs |
| c8-p | P | 2,348/s | 20,333 syncs | 1,246 µs | 6 syncs | 20,320 syncs | 928 syncs | 279 syncs | 2 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | 0 pooled, 8 built | 1994 ms, 2541 ms, 1204 ms, 566 ms, 1199 ms, 690 ms, 246 ms, 1929 ms | 13,040 µs | 1,119 µs | 1 µs |
| c8-a2 | A | 2,169/s | 19,710 syncs | 1,346 µs | 3 syncs | 19,700 syncs | 791 syncs | 143 syncs | 8 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | not noted (A) | - | 17,497 µs | 891 µs | 1 µs |
| c4s-a1 | A | 3,608/s | 54,866 syncs | 463 µs | 0 syncs | 54,865 syncs | 837 syncs | 77 syncs | 7 syncs | 10 rolls | 6 removed: steps of 2, 1, 3 (read in 24 of 28 samples, on core 0 only) | not noted (A) | - | 4,996 µs | 321 µs | 1 µs |
| c4s-arm | arm | 3,171/s | 72,599 syncs | 347 µs | 7 syncs | 72,583 syncs | 938 syncs | 34 syncs | 0 syncs | 9 rolls | not read (the field is core 0's; the sampler's session sat on another core) | 10 pooled, 0 built | - | 1,139 µs | 304 µs | 531 µs |
| c4s-a2 | A | 2,341/s | 31,672 syncs | 819 µs | 0 syncs | 31,665 syncs | 922 syncs | 90 syncs | 6 syncs | 7 rolls | 8 removed: steps of 1, 2, 2, 1, 2 | not noted (A) | - | 9,840 µs | 576 µs | 1 µs |
| c4s-p | P | 1,596/s | 14,246 syncs | 1,836 µs | 0 syncs | 14,241 syncs | 852 syncs | 365 syncs | 0 syncs | 5 rolls | 8 removed: steps of 1, 2, 1, 2, 2 | 0 pooled, 6 built | 788 ms, 2034 ms, 1371 ms, 2344 ms, 3237 ms, 2510 ms | 17,579 µs | 1,548 µs | 1 µs |

## The A/A spread a group

| group | A runs | rate | the two spans | p99 | server CPU an operation |
|---|---|---|---|---|---|
| c1 | 2 runs | 17.0 % | 28.5 % | 21.7 % | 1.2 % |
| c4 | 2 runs | 90.7 % | 156.3 % | 202.0 % | 0.5 % |
| c8 | 2 runs | 10.4 % | 15.7 % | 7.0 % | 0.3 % |
| c4s | 2 runs | 59.6 % | 83.2 % | 113.4 % | 0.7 % |

## Each arm against the group's A runs

| group | arm | rate | change | the two spans | change | p50 | p99 | change | max | server CPU an operation | change | `app.lock_wait` | `sched.run_queue` |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1 | A, mean of 2 | 2,495 tps | - | 10,350 µs | - | 7.84 ms | 46.35 ms | - | 1546 ms and 676 ms | 213 µs | - | 351 µs | 1,132 µs |
| c1 | arm | 1,913 tps | -23.3 % | 1,864 µs | -82.0 % | 14.73 ms | 66.63 ms | +43.7 % | 169 ms | 239 µs | +12.5 % | 2,781 µs | 3,107 µs |
| c1 | A-w | 2,749 tps | +10.2 % | 8,667 µs | -16.3 % | 7.85 ms | 31.54 ms | -32.0 % | 831 ms | 216 µs | +1.6 % | 356 µs | 1,155 µs |
| c1 | arm-w | 1,855 tps | -25.6 % | 1,986 µs | -80.8 % | 14.85 ms | 74.49 ms | +60.7 % | 223 ms | 239 µs | +12.3 % | 2,835 µs | 3,117 µs |
| c1 | P | 2,554 tps | +2.4 % | 8,641 µs | -16.5 % | 8.18 ms | 58.25 ms | +25.7 % | 477 ms | 221 µs | +3.9 % | 364 µs | 1,179 µs |
| c4 | A, mean of 2 | 3,500 tps | - | 7,214 µs | - | 4.32 ms | 68.64 ms | - | 663 ms and 1377 ms | 346 µs | - | 488 µs | 681 µs |
| c4 | arm | 3,496 tps | -0.1 % | 1,013 µs | -86.0 % | 5.51 ms | 45.39 ms | -33.9 % | 187 ms | 836 µs | +141.8 % | 1,570 µs | 1,145 µs |
| c4 | P | 3,240 tps | -7.4 % | 6,935 µs | -3.9 % | 5.14 ms | 63.58 ms | -7.4 % | 460 ms | 354 µs | +2.3 % | 471 µs | 683 µs |
| c8 | A, mean of 2 | 2,280 tps | - | 11,316 µs | - | 5.85 ms | 97.58 ms | - | 1362 ms and 2691 ms | 585 µs | - | 437 µs | 339 µs |
| c8 | arm | 2,418 tps | +6.1 % | 3,794 µs | -66.5 % | 7.33 ms | 104.36 ms | +7.0 % | 578 ms | 2,523 µs | +331.6 % | 1,785 µs | 730 µs |
| c8 | P | 2,346 tps | +2.9 % | 10,712 µs | -5.3 % | 11.08 ms | 87.69 ms | -10.1 % | 396 ms | 604 µs | +3.3 % | 465 µs | 359 µs |
| c4s | A, mean of 2 | 3,175 tps | - | 4,699 µs | - | 4.64 ms | 81.38 ms | - | 440 ms and 1566 ms | 373 µs | - | 3,311 µs | 643 µs |
| c4s | arm | 3,441 tps | +8.4 % | 901 µs | -80.8 % | 6.03 ms | 48.97 ms | -39.8 % | 289 ms | 845 µs | +126.7 % | 2,213 µs | 991 µs |
| c4s | P | 1,730 tps | -45.5 % | 8,940 µs | +90.3 % | 11.91 ms | 198.87 ms | +144.4 % | 814 ms | 381 µs | +2.1 % | 7,358 µs | 450 µs |

## The readings as the script printed them from plan.md's rules

- **H1, the figures**: A's lowest run 2,299 tps, A/A spread 17.0 %, so the line is 1,907 tps. The arm 1,913 tps (not under the line; -16.8 % against A's lowest; 26 of its 38,505 log syncs inline), the arm-w 1,855 tps (under the line; -19.3 % against A's lowest; 8 inline), the A-w 2,749 tps (+19.6 % against A's lowest; 22 inline).
- **H1 by plan.md's rules: not determined - the -w cells are void by the plan's test (inline syncs not 0: c1-armw 8, c1-aw 22), and the arm's own fall is not beyond the spread.** By the order's section 3 alone (the arm-w under A's lowest run by more than the spread): refuted.
- **H2, `strict`**: rate: A 3,904.3 and 2,445.93 tps, spread 59.6 %, band 987.56 to 6,232.23, the arm 3,441.03 tps - inside; p99: A 51.94 and 110.83 ms, spread 113.4 %, band -6.95 to 236.48, the arm 48.97 ms - inside. Not moved.
- **H2, `relaxed`**: not determined - cut (0 A runs, 0 arm runs).
- **H2 not determined** as a whole (a cell cut); what ran is above.
- **H3, c4**: A's mean 7,214 µs (runs 4,049 µs and 10,378 µs; spread 156.3 %), the arm 1,013 µs (fall 86.0 %), P 6,935 µs (fall 3.9 %; not determined (the arm's fall is inside the A/A spread)). A third or more beyond the spread: the arm no, P no.
- **H3, c8**: A's mean 11,316 µs (runs 10,494 µs and 12,138 µs; spread 15.7 %), the arm 3,794 µs (fall 66.5 %), P 10,712 µs (fall 5.3 %; P's fall is under half the arm's). A third or more beyond the spread: the arm yes, P no.
- **H3 not determined** as a whole; each core count is above.

## Waits (last run)

Every cell is run once and is its own last run. `sys.ash` at 10 Hz over
the timed window, 32 sessions; the exact figures are eqbench's
`sys.wait_stats` deltas over the mix, an operation. The sampler never shows ON_CPU: a
session on a CPU, runnable, or between two statements of its transaction
reads `cpu.on_cpu` (`docs/spec/sys-views.md` §6.7).

| cell | window | ASH samples (late) | by class | top events | `commit.wal_flush` by core | exact, an operation: `commit.wal_flush` | `sched.run_queue` | `app.lock_wait` |
|---|---|---|---|---|---|---|---|---|
| c1-a1 | 28 s | 8,980 samples (31 late) | Commit 79 %, CPU 17 %, Application 2 %, System I/O 2 % | commit.wal_flush 79 %, cpu.on_cpu 17 %, app.lock_wait 2 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | core 0: 79 % | 10,829 µs | 1,131 µs | 352 µs |
| c1-arm | 28 s | 8,951 samples (260 late) | CPU 69 %, Application 17 %, Commit 14 %, System I/O 0 % | cpu.on_cpu 69 %, app.lock_wait 17 %, commit.wal_flush 14 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 14 % | 2,221 µs | 3,107 µs | 2,781 µs |
| c1-aw | 28 s | 8,876 samples (0 late) | Commit 71 %, CPU 24 %, Application 3 %, System I/O 1 % | commit.wal_flush 71 %, cpu.on_cpu 24 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 71 % | 8,504 µs | 1,155 µs | 356 µs |
| c1-armw | 28 s | 8,969 samples (131 late) | CPU 67 %, Application 17 %, Commit 15 %, System I/O 0 % | cpu.on_cpu 67 %, app.lock_wait 17 %, commit.wal_flush 15 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 15 % | 2,285 µs | 3,117 µs | 2,835 µs |
| c1-a2 | 28 s | 8,915 samples (0 late) | Commit 76 %, CPU 20 %, Application 3 %, System I/O 1 % | commit.wal_flush 76 %, cpu.on_cpu 20 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 76 % | 8,813 µs | 1,133 µs | 350 µs |
| c1-p | 28 s | 8,902 samples (63 late) | Commit 75 %, CPU 21 %, Application 3 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 21 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 75 % | 9,321 µs | 1,179 µs | 364 µs |
| c4-a1 | 28 s | 8,463 samples (0 late) | Commit 62 %, CPU 29 %, Application 8 %, System I/O 1 % | commit.wal_flush 62 %, cpu.on_cpu 29 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 15 %, core 1: 16 %, core 2: 16 %, core 3: 16 % | 4,100 µs | 743 µs | 529 µs |
| c4-arm | 28 s | 8,706 samples (51 late) | CPU 65 %, Application 18 %, Commit 16 %, System I/O 0 % | cpu.on_cpu 65 %, app.lock_wait 18 %, commit.wal_flush 16 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | core 0: 4 %, core 1: 4 %, core 2: 4 %, core 3: 5 % | 1,340 µs | 1,145 µs | 1,570 µs |
| c4-p | 28 s | 8,579 samples (0 late) | Commit 73 %, CPU 21 %, Application 6 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 21 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 19 %, core 1: 17 %, core 2: 20 %, core 3: 17 % | 7,161 µs | 683 µs | 471 µs |
| c4-a2 | 28 s | 8,741 samples (9 late) | Commit 80 %, CPU 15 %, Application 4 %, System I/O 1 % | commit.wal_flush 80 %, cpu.on_cpu 15 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 18 %, core 1: 18 %, core 2: 20 %, core 3: 24 % | 10,737 µs | 619 µs | 447 µs |
| c8-a1 | 28 s | 8,653 samples (0 late) | Commit 85 %, CPU 10 %, Application 4 %, System I/O 1 % | commit.wal_flush 85 %, cpu.on_cpu 10 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 10 %, core 1: 11 %, core 2: 12 %, core 3: 9 %, core 4: 12 %, core 5: 10 %, core 6: 10 %, core 7: 11 % | 10,823 µs | 353 µs | 448 µs |
| c8-arm | 28 s | 8,687 samples (362 late) | CPU 51 %, Commit 34 %, Application 14 %, System I/O 1 % | cpu.on_cpu 51 %, commit.wal_flush 34 %, app.lock_wait 14 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 4 %, core 1: 4 %, core 2: 4 %, core 3: 4 %, core 4: 4 %, core 5: 4 %, core 6: 4 %, core 7: 5 % | 4,380 µs | 730 µs | 1,785 µs |
| c8-p | 28 s | 8,542 samples (0 late) | Commit 83 %, CPU 12 %, Application 4 %, System I/O 1 % | commit.wal_flush 83 %, cpu.on_cpu 12 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 8 %, core 1: 11 %, core 2: 9 %, core 3: 15 %, core 4: 10 %, core 5: 10 %, core 6: 9 %, core 7: 10 % | 10,968 µs | 359 µs | 465 µs |
| c8-a2 | 28 s | 8,523 samples (26 late) | Commit 84 %, CPU 11 %, Application 3 %, System I/O 1 % | commit.wal_flush 84 %, cpu.on_cpu 11 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 10 %, core 1: 12 %, core 2: 12 %, core 3: 10 %, core 4: 10 %, core 5: 10 %, core 6: 11 %, core 7: 10 % | 12,289 µs | 324 µs | 425 µs |
| c4s-a1 | 28 s | 8,485 samples (0 late) | Commit 47 %, Application 31 %, CPU 21 %, System I/O 0 % | commit.wal_flush 41 %, app.lock_wait 31 %, cpu.on_cpu 21 %, commit.ceiling_wait 7 %, sysio.wal_write 0 % | core 0: 11 %, core 1: 10 %, core 2: 10 %, core 3: 9 % | 3,146 µs | 650 µs | 2,339 µs |
| c4s-arm | 28 s | 8,655 samples (186 late) | CPU 56 %, Application 25 %, Commit 19 %, System I/O 0 % | cpu.on_cpu 56 %, app.lock_wait 25 %, commit.wal_flush 13 %, commit.ceiling_wait 5 %, sysio.wal_write 0 % | core 0: 3 %, core 1: 3 %, core 2: 3 %, core 3: 3 % | 1,203 µs | 991 µs | 2,213 µs |
| c4s-a2 | 28 s | 8,668 samples (29 late) | Commit 53 %, Application 34 %, CPU 12 %, System I/O 1 % | commit.wal_flush 48 %, app.lock_wait 34 %, cpu.on_cpu 12 %, commit.ceiling_wait 5 %, sysio.wal_write 1 % | core 0: 12 %, core 1: 11 %, core 2: 11 %, core 3: 14 % | 5,960 µs | 636 µs | 4,284 µs |
| c4s-p | 28 s | 8,769 samples (0 late) | Commit 49 %, Application 41 %, CPU 9 %, System I/O 1 % | commit.wal_flush 43 %, app.lock_wait 41 %, cpu.on_cpu 9 %, commit.ceiling_wait 6 %, sysio.wal_write 1 % | core 0: 10 %, core 1: 11 %, core 2: 11 %, core 3: 11 % | 8,233 µs | 450 µs | 7,358 µs |

**In every A and P cell the sessions wait for the log** (`Commit` 62 to
85 % of the samples in `group`; 47 to 53 % in `strict`, where
`app.lock_wait` is 31 to 41 %); **in every arm cell they are on a CPU,
runnable or between statements** (51 to 69 %) **or waiting for a lock**
(14 to 25 %), with `Commit` at 14 to 34 %. `strict` adds
`commit.ceiling_wait`, 5 to 7 %.

## The server's threads over each window

| cell | window | thread | on a CPU | of the window | waiting for a CPU | timeslices |
|---|---|---|---|---|---|---|
| c1-a1 | 27 s | kds_server (8 threads) | 12.52 s | 46.4 % | 2.13 s | 33,069 slices |
| c1-a1 | 27 s | kds-wal-writer (1 threads) | 0.07 s | 0.3 % | 11.93 s | 8,372 slices |
| c1-a1 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-arm | 27 s | kds_server (8 threads) | 12.19 s | 45.2 % | 0.35 s | 50,686 slices |
| c1-arm | 27 s | kds-wal-writer (1 threads) | 0.23 s | 0.9 % | 9.34 s | 77,020 slices |
| c1-arm | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-aw | 27 s | kds_server (8 threads) | 15.67 s | 58.0 % | 2.03 s | 29,812 slices |
| c1-aw | 27 s | kds-wal-writer (1 threads) | 0.09 s | 0.3 % | 15.67 s | 10,451 slices |
| c1-aw | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-armw | 27 s | kds_server (8 threads) | 11.60 s | 42.9 % | 0.37 s | 48,819 slices |
| c1-armw | 27 s | kds-wal-writer (1 threads) | 0.21 s | 0.8 % | 8.97 s | 72,486 slices |
| c1-armw | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-a2 | 27 s | kds_server (8 threads) | 14.92 s | 55.2 % | 1.91 s | 29,971 slices |
| c1-a2 | 27 s | kds-wal-writer (1 threads) | 0.09 s | 0.3 % | 14.88 s | 10,168 slices |
| c1-a2 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-p | 27 s | kds_server (8 threads) | 15.90 s | 58.9 % | 2.46 s | 37,012 slices |
| c1-p | 27 s | kds-wal-writer (1 threads) | 0.09 s | 0.3 % | 14.05 s | 10,320 slices |
| c1-p | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4-a1 | 27 s | kds_server (11 threads) | 43.33 s | 160.5 % | 2.03 s | 950,587 slices |
| c4-a1 | 27 s | kds-wal-writer (1 threads) | 0.52 s | 1.9 % | 1.59 s | 116,839 slices |
| c4-a1 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4-arm | 27 s | kds_server (11 threads) | 78.71 s | 291.5 % | 1.16 s | 535,772 slices |
| c4-arm | 27 s | kds-wal-writer (1 threads) | 0.55 s | 2.1 % | 0.81 s | 148,697 slices |
| c4-arm | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4-p | 27 s | kds_server (11 threads) | 32.29 s | 119.6 % | 1.37 s | 782,634 slices |
| c4-p | 27 s | kds-wal-writer (1 threads) | 0.31 s | 1.1 % | 0.89 s | 61,753 slices |
| c4-p | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4-a2 | 27 s | kds_server (11 threads) | 23.38 s | 86.6 % | 1.10 s | 563,132 slices |
| c4-a2 | 27 s | kds-wal-writer (1 threads) | 0.22 s | 0.8 % | 0.62 s | 42,968 slices |
| c4-a2 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c8-a1 | 27 s | kds_server (15 threads) | 39.38 s | 145.8 % | 0.82 s | 3,404,158 slices |
| c8-a1 | 27 s | kds-wal-writer (1 threads) | 0.24 s | 0.9 % | 0.20 s | 47,404 slices |
| c8-a1 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c8-arm | 27 s | kds_server (15 threads) | 163.92 s | 607.1 % | 0.43 s | 1,782,844 slices |
| c8-arm | 27 s | kds-wal-writer (1 threads) | 0.30 s | 1.1 % | 0.12 s | 70,095 slices |
| c8-arm | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c8-p | 26 s | kds_server (15 threads) | 38.83 s | 149.3 % | 0.64 s | 2,890,274 slices |
| c8-p | 26 s | kds-wal-writer (1 threads) | 0.23 s | 0.9 % | 0.15 s | 43,842 slices |
| c8-p | 26 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c8-a2 | 27 s | kds_server (15 threads) | 35.29 s | 130.7 % | 0.77 s | 2,930,251 slices |
| c8-a2 | 27 s | kds-wal-writer (1 threads) | 0.22 s | 0.8 % | 0.18 s | 41,867 slices |
| c8-a2 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4s-a1 | 27 s | kds_server (11 threads) | 38.98 s | 144.4 % | 1.86 s | 1,118,342 slices |
| c4s-a1 | 27 s | kds-wal-writer (1 threads) | 0.50 s | 1.9 % | 1.16 s | 117,227 slices |
| c4s-a1 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4s-arm | 27 s | kds_server (11 threads) | 78.12 s | 289.3 % | 1.18 s | 677,635 slices |
| c4s-arm | 27 s | kds-wal-writer (1 threads) | 0.58 s | 2.1 % | 0.73 s | 158,149 slices |
| c4s-arm | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4s-a2 | 27 s | kds_server (11 threads) | 25.60 s | 94.8 % | 1.23 s | 713,664 slices |
| c4s-a2 | 27 s | kds-wal-writer (1 threads) | 0.31 s | 1.2 % | 0.71 s | 68,002 slices |
| c4s-a2 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4s-p | 27 s | kds_server (11 threads) | 17.82 s | 66.0 % | 0.73 s | 482,662 slices |
| c4s-p | 27 s | kds-wal-writer (1 threads) | 0.17 s | 0.6 % | 0.35 s | 31,005 slices |
| c4s-p | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |

At one core every thread of the server is on CPU 0, the writer's among
them (KG-499): in A, A-w and P it waits 11.9 to 15.7 s of the 27 s for
that CPU over 8,372 to 10,451 timeslices; in the two arm cells 9.0 and
9.3 s over 72,486 and 77,020.

## The device

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c1-a1, its window | 27 s | 870 writes/s | 47.19 MiB/s | 34,182 µs | 173 flushes/s | 1,699 µs | 29.4 % of the time | 66.2 % of the time |
| c1-arm, its window | 27 s | 3,287 writes/s | 24.04 MiB/s | 2,287 µs | 1,450 flushes/s | 404 µs | 58.6 % of the time | 63.0 % of the time |
| c1-aw, its window | 27 s | 925 writes/s | 52.01 MiB/s | 27,951 µs | 210 flushes/s | 1,007 µs | 21.2 % of the time | 55.6 % of the time |
| c1-armw, its window | 27 s | 3,172 writes/s | 25.75 MiB/s | 3,043 µs | 1,358 flushes/s | 433 µs | 58.8 % of the time | 64.7 % of the time |
| c1-a2, its window | 27 s | 907 writes/s | 51.49 MiB/s | 24,363 µs | 207 flushes/s | 1,044 µs | 21.6 % of the time | 57.7 % of the time |
| c1-p, its window | 27 s | 947 writes/s | 51.91 MiB/s | 16,591 µs | 222 flushes/s | 1,510 µs | 33.5 % of the time | 62.3 % of the time |
| c4-a1, its window | 27 s | 5,412 writes/s | 92.13 MiB/s | 5,303 µs | 2,006 flushes/s | 327 µs | 65.7 % of the time | 88.8 % of the time |
| c4-arm, its window | 27 s | 6,263 writes/s | 48.77 MiB/s | 1,352 µs | 2,555 flushes/s | 334 µs | 85.4 % of the time | 94.0 % of the time |
| c4-p, its window | 27 s | 3,285 writes/s | 69.02 MiB/s | 8,684 µs | 1,082 flushes/s | 776 µs | 84.0 % of the time | 93.5 % of the time |
| c4-a2, its window | 27 s | 2,662 writes/s | 54.10 MiB/s | 16,392 µs | 779 flushes/s | 867 µs | 67.6 % of the time | 94.8 % of the time |
| c8-a1, its window | 27 s | 2,726 writes/s | 56.23 MiB/s | 20,064 µs | 818 flushes/s | 808 µs | 66.1 % of the time | 96.5 % of the time |
| c8-arm, its window | 27 s | 3,459 writes/s | 33.96 MiB/s | 7,427 µs | 1,252 flushes/s | 728 µs | 91.2 % of the time | 98.8 % of the time |
| c8-p, its window | 27 s | 2,702 writes/s | 56.35 MiB/s | 13,040 µs | 789 flushes/s | 1,119 µs | 88.3 % of the time | 96.5 % of the time |
| c8-a2, its window | 27 s | 2,542 writes/s | 52.51 MiB/s | 17,497 µs | 734 flushes/s | 891 µs | 65.4 % of the time | 96.9 % of the time |
| c4s-a1, its window | 27 s | 5,160 writes/s | 79.78 MiB/s | 4,996 µs | 2,037 flushes/s | 321 µs | 65.3 % of the time | 88.8 % of the time |
| c4s-arm, its window | 27 s | 6,456 writes/s | 46.54 MiB/s | 1,139 µs | 2,709 flushes/s | 304 µs | 82.3 % of the time | 93.3 % of the time |
| c4s-a2, its window | 27 s | 3,382 writes/s | 56.38 MiB/s | 9,840 µs | 1,154 flushes/s | 576 µs | 66.5 % of the time | 92.6 % of the time |
| c4s-p, its window | 27 s | 1,881 writes/s | 39.28 MiB/s | 17,579 µs | 529 flushes/s | 1,548 µs | 81.9 % of the time | 95.8 % of the time |

```
00:07:29 (KST) lone syncer: 52768 syncs in 6.0 s, 8.2 ms and over 156; device: 52798 flushes, 108 us a flush, 259 us a write
00:13:23 (KST) lone syncer: 13931 syncs in 6.0 s, 8.2 ms and over 284; device: 13976 flushes, 428 us a flush, 45407 us a write
00:14:47 (KST) lone syncer: 29198 syncs in 6.0 s, 8.2 ms and over 119; device: 29238 flushes, 199 us a flush, 6192 us a write
00:16:08 (KST) lone syncer: 80472 syncs in 6.0 s, 8.2 ms and over 0; device: 80500 flushes, 69 us a flush, 173 us a write
00:20:02 (KST) lone syncer: 34732 syncs in 6.0 s, 8.2 ms and over 241; device: 34813 flushes, 171 us a flush, 21167 us a write
00:24:37 (KST) lone syncer: 11206 syncs in 6.0 s, 8.2 ms and over 266; device: 11247 flushes, 539 us a flush, 65085 us a write
00:25:59 (KST) lone syncer: 62617 syncs in 6.0 s, 8.2 ms and over 61; device: 62648 flushes, 89 us a flush, 1882 us a write
00:29:59 (KST) lone syncer: 13036 syncs in 6.0 s, 8.2 ms and over 346; device: 13073 flushes, 455 us a flush, 75387 us a write
```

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
