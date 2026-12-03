# GD-S3: the frame cache - a resident statement's frames reach the global allocator 0 times in a window at one core; at four cores 67 blocks in 145,552 statements, H4 not resolved there; no foreign free counted on a core; the simulation corpus is byte-identical with and without

[measured] Measured 2026-12-03, on `wf-gd` for
`instructions/v3.2.0/workorder-gd-coroutine-frame-cost.md` GD-S3, at
`85d92ba8e` (`v3.6.4-19-g85d92ba8e`). Counts are exact and are of this
host's toolchain; **no time is read in this file** - what a recycled
frame costs in ns, and M1 over the whole change, are GD-S4's. The previous
number for every census cell is GD-S1's
(`bench/v3.6.2/results-gd-s1-cuts-v3.6.2-48-g165faba7f.md`, at
`165faba7f`), same host, same driver, same counting executable source.

## Stamp

- **Host, toolchain, host patch**: as GD-S0's stamp - Android under PRoot,
  aarch64, four CPUs, Bionic, libc++, clang 21.1.8. The host hunks every
  build here carries, in no commit, are `archive/gd/s3/host-hunks.patch`
  (the Android port's and the suite's two).
- **What is measured**: `sched::CoroFrameCache` (`include/kds/sched/coro.hpp`,
  `src/sched/coro.cpp`): one cache a thread, 16 classes 128 B apart up to
  2,048 B, at most 64 idle blocks a class, 1,130,496 B a thread at most; a
  16-byte header names the owning cache; a block freed on another thread
  goes to the global allocator and is counted on the freeing thread.
- **Binaries**, all built at `85d92ba8e`:
  `build-release/` (`Release`, `-gline-tables-only`, `KDS_CORO_FRAME_CACHE`
  on by the option's default): `kds_server` sha256 `b5865809eab3f691...`,
  `kds_alloc_census` `27a959f1c98bed2e...`, `ckdbs-sim`
  `ec46a057f42f3c59...`, `ckdbs-sim-mc` `b591f287e24f9a3d...`;
  `~/bench-runs/gd/s3/off-build/` (`Release`,
  `-DKDS_CORO_FRAME_CACHE=OFF -DKDS_BUILD_TESTS=OFF`): `ckdbs-sim`
  `16b42ea77c21dd8e...`, `ckdbs-sim-mc` `954a28164e2cd8fb...`.
- **Servers and drivers**: `cores` 1 and 4, `buffer_pool_frames = 65536`,
  `durability = relaxed`, and `group` for `update1_group`.
  §A: `tools/gd_s3_h4.py`, K = 1,000 statements a session after a warm-up
  of 200, two sessions a core at four cores, 1,000 rows, one server for a
  core count's eight `relaxed` shapes and one for the `group` shape.
  §B: `tools/gd_census.py run` then `report`, as at GD-S0 and GD-S1 (34
  statement cells and two idle windows). §C:
  `tools/gd_s3_sim_identical.sh`.
- **The host's lock**: §A and §B ran under `mlock measure`, §C and the
  suite under `mlock build`. Waited: 1 s before §A, 0 s before §B and §C.
- **Waits (last run)**: not collected. No cell is a timed scenario cell.
- **Percentiles**: none; nothing here is a latency.
- **Time**: §A 303 s, §B 573 s (its reports, three times, about 45 s each,
  apart), §C 650 s: **25.4 minutes of cells against the stage's 25**, over
  by 0.4 and not lifted. Building, apart, in the session before this one:
  `Release` with the cache 485 s, `Release` without 573 s, the Debug tree
  2,048 s, and the header rebuilt across the three trees for two review
  rounds (about 100 minutes of building in all).
- **Cut from the design**: the suite was not run in a tree with the cache
  on (the push gate's tree is Debug, where the option is off): only
  `tests/coro_test.cpp` was built against the `Release` library (§D). The
  simulation comparison covers the committed seeds and the multi-core
  harness's seeds 1 to 20, not `scripts/sim.sh`'s date-derived fresh
  seeds. ASan and TSan builds were not made on this host: that the option
  is off under them is the CMake default's and `coro.cpp`'s `#error`, by
  reading.

## What it says

- **H4 holds at one core; at four cores it is not resolved.** At one
  core, in nine shapes of nine, a window of 800 to 1,000 statements
  recycled every frame it made (1.00 a write, 4.00 a point `SELECT` or
  point join, 8.00 the 201-row range) and made **0 global allocations for
  a frame** (§A). At four cores a window after its warm-up (8,000
  statements; 752 for `named`) made **0 to 25** (§A, where three cells'
  counts are lower bounds, a core unread; 0 to 22 in the census's run,
  §B). H4 is refuted by "a steady-state global allocation for a frame",
  and whether these windows were in steady state the readings do not
  say. What the code says (`coro.cpp`, `Allocate` and `Free`, by
  reading): a block of a class is given back to the global allocator
  only by a free that finds 64 idle, by a foreign free or at the
  thread's end, and a frame above 2,048 B never enters the cache; while
  none of those happens, a thread asks the global allocator for a block
  only when every block of that class it ever made is in use, so its
  count is the sum over classes of the most frames it had alive at once.
  None happened here: no core made more than 20 global frame allocations
  in its life, so no class held 64; foreign frees read 0; the largest
  block is 1,680 B. **Over the whole four-core run a core made 14 to 20
  global frame allocations while it recycled 39,634 to 69,636 frames;
  the one core, 12 against 28,668.** So each miss was a class's peak
  rising, by the construction and not by the readings: **no window at
  four cores showed the peak stop rising**, sessions move between cores
  (three cells of nine lost a core's reading to a move), and a window
  long enough to show it was not run.
- **GD-R4: 0 foreign frees on every core read.**
  `sched_coro_frame_foreign_frees` read 0 on every core in all 18 cells
  of §A, before and after. The counter is a reactor thread's: a frame
  freed by a thread that is no core is not in it. **The census adds
  nothing here**: it attributes a free only to a block allocated in the
  same window, a recycled block passes through no `operator delete`, and
  none of the 67 blocks made in a window was freed in it - its "0 frames
  freed on another thread" covers no free at all. (The frees on another
  thread §B's source tables count at four cores, 294 to 9,451 a cell, are
  of other allocations, as at GD-S0 and GD-S1.) GD-S0 and GD-S1, whose
  binaries freed every frame through the global allocator, counted 0 in
  34 cells each.
- **Idle memory**: the most a core held idle after any cell was
  **15,856 B**, 1.4 % of the 1,130,496 B bound; at one core 6,320 B (§A).
  The bound itself is `coro_test`'s cell
  `IdleMemoryNeverExceedsItsStatedBound` (§D), not this reading: no shape
  here comes near a class's cap of 64.
- **A statement's allocations**: a point `SELECT` makes **59.05** heap
  allocations at one core where it made 63.07 at GD-S1; the range 274.06
  where 282.17. **On a read at one core the fall is the frames**, to
  within 0.08. At four cores a read's total falls by up to 0.50 more than
  its frames (`join_point`; 0.17 to 0.19 the range): by site, the lock
  table's tenant vector grew less often a statement (1.42 to 0.94 at the
  listed sites of `join_point`, 1,000 rows), which is contention's and
  not this stage's. **On a write the total falls by 1.06 to 1.71 where
  GD-S1 counted 1.02 to 1.15 frames**, up to 0.57 a statement more than
  the frames: by site, allocations of the log's sync
  (`FileLogDevice::SyncTimed`, 0.43 to 0.52 a statement at GD-S1 and 0.22
  to 0.31 here, one core) and of the checkpoint's writeback, which fell
  inside GD-S1's windows more often - that run had the Debug tree
  compiling beside it, this one was alone on the host. Between the two
  commits `libkds` differs in `coro.hpp`, `coro.cpp` and seven lines of
  `sys.meta`'s output only.
- **Who misses** (§B): 30 of the census's 67 blocks are `DispatchAsync`'s
  (1,680 B, the 1,552 B frame's class and header), one a session a core
  meets for the first time while another's is alive; 17 are the
  checkpointer's (`ParkOnDataSyncTicket`, `CollectSliced`, `ParkOnLog`),
  a checkpoint's first run on a thread inside a window.
- [error] **The census could not see a frame in this binary, and its
  report was corrected, twice.** `tools/gd_census.py` knew a frame as
  `operator new` called by a coroutine's ramp for the frame's size; from
  this commit the ramp calls the promise's `operator new` and
  `sched::AllocateCoroFrame`, so the first report classed every miss
  "other" and its "0.00 frames a statement" answered nothing. The report
  now knows a frame by the promise's `operator new` in either build and
  labels a miss `[cache miss, block]` with the block's size; the review
  found the first correction naming the function a ramp was inlined into
  instead of the coroutine, and that is corrected too. The raw run is
  the same one, reported again. **A recycled frame is no allocation and
  is in no census**; how many were recycled is §A's counter. In a census
  of this binary "frames" are misses, "frame bytes" block bytes, and
  `share`'s frame columns are not to be read.
- **GD-R9: the simulation is the same run with the cache and without**:
  175 runs of 175 byte-identical in what the simulator prints (stdout and
  stderr), none failed (§C).
- **What this does not say**: anything about time. GD-S2 put a point
  `SELECT`'s four frames at 0.86 us of 709.9 us of server CPU on this
  host, 0.1 %, far under the rig's floor; C2's effect on M1 is expected
  inside the floor at the close, and a frame's price with and without the
  cache is GD-S4's.

## A. The cache's counters around each shape (`tools/gd_s3_h4.py`)

`sys.meta`'s `sched_coro_frame_*` fields are the reading session's core's.
A cell's figures are summed over the cores some connection read both
before and after the window; a core is missing where the placer moved
every connection that would have read it ("3 of 4"), and "recycled a
statement" is stated only where all were read. Each reading is itself a
statement on its core (the 1 above each multiple at one core). No cell
was vacuous: every core read recycled frames in its window.

| cores | shape | sessions | statements | cores read on both sides | frames recycled | recycled a statement | global frame allocations in the window | foreign frees | idle bytes after, most on a core |
|---|---|---|---|---|---|---|---|---|---|
| 1 | `point` | 1 | 1,000 | 1 of 1 | 4,001 | 4.00 | 0 | 0 | 2,352 B |
| 1 | `insert1` | 1 | 1,000 | 1 of 1 | 1,001 | 1.00 | 0 | 0 | 2,352 B |
| 1 | `named` | 1 | 800 | 1 of 1 | 801 | 1.00 | 0 | 0 | 2,352 B |
| 1 | `ixinsert` | 1 | 1,000 | 1 of 1 | 1,001 | 1.00 | 0 | 0 | 2,896 B |
| 1 | `update1` | 1 | 1,000 | 1 of 1 | 1,001 | 1.00 | 0 | 0 | 2,896 B |
| 1 | `named_point` | 1 | 1,000 | 1 of 1 | 4,001 | 4.00 | 0 | 0 | 2,896 B |
| 1 | `join_point` | 1 | 1,000 | 1 of 1 | 4,001 | 4.00 | 0 | 0 | 2,896 B |
| 1 | `range201` | 1 | 1,000 | 1 of 1 | 8,001 | 8.00 | 0 | 0 | 6,320 B |
| 1 | `update1_group` | 1 | 1,000 | 1 of 1 | 1,001 | 1.00 | 0 | 0 | 0 B |
| 4 | `point` | 8 | 8,000 | 3 of 4 | 21,872 | not stated | 21 | 0 | 9,760 B |
| 4 | `insert1` | 8 | 8,000 | 4 of 4 | 8,278 | 1.03 | 4 | 0 | 13,120 B |
| 4 | `named` | 8 | 752 | 4 of 4 | 756 | 1.01 | 0 | 0 | 13,120 B |
| 4 | `ixinsert` | 8 | 8,000 | 4 of 4 | 8,410 | 1.05 | 1 | 0 | 13,120 B |
| 4 | `update1` | 8 | 8,000 | 3 of 4 | 6,705 | not stated | 1 | 0 | 13,120 B |
| 4 | `named_point` | 8 | 8,000 | 4 of 4 | 32,090 | 4.01 | 0 | 0 | 13,120 B |
| 4 | `join_point` | 8 | 8,000 | 3 of 4 | 26,938 | not stated | 1 | 0 | 14,800 B |
| 4 | `range201` | 8 | 8,000 | 4 of 4 | 64,201 | 8.03 | 7 | 0 | 15,856 B |
| 4 | `update1_group` | 8 | 8,000 | 4 of 4 | 8,130 | 1.02 | 25 | 0 | 10,768 B |

`update1_group` runs on its own server; the reading there was taken with
that server's one `DispatchAsync` block in use, hence 0 B idle at one core.
Global frame allocations since the server's start, read at the end of
the eight `relaxed` shapes: 12 at one core; 20, 14, 16 and 16 on the
four cores.

## B. The census at `85d92ba8e` against GD-S1's (`tools/gd_census.py`)

"Frame blocks from the global allocator" is a count in the whole window,
not a statement's: every one is a block the cache did not have. None was
freed in its window; each is on a free list or in use after it. The last
column is the census's and covers no free (see GD-R4 above).

| cores | rows | shape | statements | GD-S1 frames a statement | frame blocks from the global allocator, in the window | GD-S1 all allocations a statement | all allocations a statement | change | frames freed on another thread |
|---|---|---|---|---|---|---|---|---|---|
| 1 | 1,000 | `point` | 1,000 | 4.01 | 4 | 63.07 | 59.05 | -4.01 | 0 |
| 1 | 1,000 | `insert1` | 1,000 | 1.05 | 0 | 50.64 | 49.30 | -1.34 | 0 |
| 1 | 1,000 | `named` | 800 | 1.06 | 0 | 43.30 | 41.88 | -1.42 | 0 |
| 1 | 1,000 | `ixinsert` | 1,000 | 1.08 | 0 | 53.80 | 52.46 | -1.34 | 0 |
| 1 | 1,000 | `update1` | 1,000 | 1.14 | 0 | 52.94 | 51.29 | -1.66 | 0 |
| 1 | 1,000 | `named_point` | 1,000 | 4.03 | 0 | 61.11 | 57.00 | -4.11 | 0 |
| 1 | 1,000 | `join_point` | 1,000 | 4.03 | 0 | 124.11 | 120.05 | -4.05 | 0 |
| 1 | 1,000 | `range201` | 1,000 | 8.06 | 0 | 282.17 | 274.06 | -8.11 | 0 |
| 1 | 10,000 | `point` | 1,000 | 4.03 | 0 | 63.13 | 59.07 | -4.06 | 0 |
| 1 | 10,000 | `insert1` | 1,000 | 1.08 | 0 | 50.76 | 49.55 | -1.21 | 0 |
| 1 | 10,000 | `named` | 1,000 | 1.14 | 0 | 43.46 | 41.75 | -1.71 | 0 |
| 1 | 10,000 | `ixinsert` | 1,000 | 1.10 | 0 | 53.90 | 52.52 | -1.38 | 0 |
| 1 | 10,000 | `update1` | 1,000 | 1.15 | 0 | 53.01 | 51.51 | -1.51 | 0 |
| 1 | 10,000 | `named_point` | 1,000 | 4.02 | 0 | 61.12 | 57.10 | -4.02 | 0 |
| 1 | 10,000 | `join_point` | 1,000 | 4.03 | 0 | 124.08 | 120.08 | -4.00 | 0 |
| 1 | 10,000 | `range201` | 1,000 | 8.06 | 0 | 282.21 | 274.12 | -8.09 | 0 |
| 1 | 1,000 | `update1_group` | 1,000 | 1.02 | 0 | 53.09 | 52.01 | -1.08 | 0 |
| 4 | 1,000 | `point` | 8,000 | 4.01 | 19 | 62.58 | 58.66 | -3.92 | 0 |
| 4 | 1,000 | `insert1` | 8,000 | 1.04 | 2 | 49.56 | 48.33 | -1.23 | 0 |
| 4 | 1,000 | `named` | 752 | 1.03 | 3 | 42.28 | 41.23 | -1.06 | 0 |
| 4 | 1,000 | `ixinsert` | 8,000 | 1.08 | 1 | 52.76 | 51.16 | -1.59 | 0 |
| 4 | 1,000 | `update1` | 8,000 | 1.07 | 0 | 51.08 | 49.57 | -1.51 | 0 |
| 4 | 1,000 | `named_point` | 8,000 | 4.01 | 0 | 60.75 | 56.80 | -3.96 | 0 |
| 4 | 1,000 | `join_point` | 8,000 | 4.02 | 2 | 122.49 | 117.97 | -4.52 | 0 |
| 4 | 1,000 | `range201` | 8,000 | 8.05 | 12 | 281.34 | 273.10 | -8.24 | 0 |
| 4 | 10,000 | `point` | 8,000 | 4.01 | 1 | 62.63 | 58.71 | -3.92 | 0 |
| 4 | 10,000 | `insert1` | 8,000 | 1.07 | 0 | 49.65 | 48.27 | -1.38 | 0 |
| 4 | 10,000 | `named` | 8,000 | 1.06 | 0 | 41.62 | 40.41 | -1.21 | 0 |
| 4 | 10,000 | `ixinsert` | 8,000 | 1.07 | 0 | 52.63 | 51.22 | -1.41 | 0 |
| 4 | 10,000 | `update1` | 8,000 | 1.06 | 0 | 51.21 | 49.76 | -1.45 | 0 |
| 4 | 10,000 | `named_point` | 8,000 | 4.01 | 1 | 60.72 | 56.83 | -3.88 | 0 |
| 4 | 10,000 | `join_point` | 8,000 | 4.02 | 0 | 122.55 | 118.04 | -4.51 | 0 |
| 4 | 10,000 | `range201` | 8,000 | 8.05 | 0 | 281.35 | 273.13 | -8.21 | 0 |
| 4 | 1,000 | `update1_group` | 8,000 | 1.03 | 22 | 51.72 | 50.55 | -1.17 | 0 |

In all: 67 blocks in 145,552 statements, in 10 windows of 36; by maker:

| coroutine | block | blocks |
|---|---|---|
| `kds::server::CommandDispatcher::DispatchAsync` | 1,680 B | 30 |
| `Run` | 400 B | 8 |
| `ParkOnDataSyncTicket` | 272 B | 7 |
| `CollectSliced` | 272 B | 7 |
| `ExecuteChain` | 1,424 B | 4 |
| `Execute` | 272 B | 4 |
| `CompleteSelect` | 272 B | 4 |
| `ParkOnLog` | 400 B | 3 |

A coroutine whose ramp is inlined is named unqualified, as the line table
names it. Recomputed from `archive/gd/s3/census-sites.json`, which lists
every frame site.

## C. The simulation corpus, cache on against cache off

`tools/gd_s3_sim_identical.sh build-release ~/bench-runs/gd/s3/off-build
~/bench-runs/gd/s3/sim`:
for each of the six committed seeds (`tests/testdata/sim_seeds.txt`), three
modes by three fault settings by three value profiles at 1,500 operations
and 2 iterations, the pair and the view differential; then `ckdbs-sim-mc`
seeds 1 to 20 with each seed's trace word. **`runs=175 differ=0
failed=0`**; the two builds' whole outputs, 98,701 bytes each, compare
equal. `archive/gd/s3/sim-runs.txt` lists the runs, `sim-output.txt` is
the output both builds printed.

## D. The promise's path with the cache on (`tests/coro_test.cpp`, `Release`)

The push gate's tree is Debug, where the option is off and the cache's
cells exercise `CoroFrameCache` directly while a `Coro`'s frame is a plain
allocation. `tests/coro_test.cpp` was therefore also compiled against
`build-release/libkds.a` (`archive/gd/s3/coro_test-release.sh`):
**25 cells of 25 pass** (`archive/gd/s3/coro_test-release.log`), the seven
`CoroFrameCacheTest` cells among them. In that binary
`ACoroFrameIsRecycledOnlyInABuildWithTheCache` takes its cache-on arm:
100 `Coro` tasks made and run to their end after a first recycle 100
frames with 0 global allocations and leave one block idle. In the Debug
suite the same cell takes its other arm (no frame recycled, none kept).
**The rest of the suite was not executed in a tree with the cache on.**

## Archive

`bench/v3.6.4/archive/gd/s3/`: `h4.json`, `h4.log` (§A); `census-tables.md`
(every window's sites), `census-sites.json`, `census.log` (§B; the raw stacks, 2.8 MB, are not kept); `sim-summary.txt`,
`sim-runs.txt`, `sim-output.txt` (§C); `coro_test-release.sh` and its log
(§D); `host-hunks.patch`.
