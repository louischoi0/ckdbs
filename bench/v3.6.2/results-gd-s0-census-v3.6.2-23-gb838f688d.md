# GD-S0: the census - a resident point `SELECT` over KWP makes 65 heap allocations, 6 of them coroutine frames (4,168 B); a one-row write makes 43 to 55, 2 of them frames; no frame is freed by a thread other than its maker

[measured] Measured 2026-12-02, on `wf-gd` for
`instructions/v3.2.0/workorder-gd-coroutine-frame-cost.md` GD-S0, at
`b838f688d` (`v3.6.2-23-gb838f688d`) with this stage's uncommitted census
files and the host's local port patch (below). No engine source changed in
this stage. Counts are exact; the one timed figure (§6) is this host's and
is not set beside any figure in the order. **Two census runs were made**:
14:53 to 15:09 UTC with the counting allocator as first written, and 16:47
to 16:58 UTC after the review's two fixes to it (an allocation in flight at
a window's edge is waited for; the alignment pad is kept in the block's
header). Every count in this file is the second run's; the first run's
files are not in the archive, and its per-statement figures differ from
these in the second decimal only (`point`, one core, 1,000 rows: 65.01
then, 65.07 now).

## Stamp

- **Host**: a Samsung SM-S926N (aarch64, 4 of 10 CPUs allowed to the
  session, 11.5 GB), Android with Termux under PRoot
  (`6.17.0-PRoot-Distro`), data on `f2fs`. **Not the host of the order's
  figures**: every system call is intercepted by PRoot, the C library is
  Bionic (its allocator, not glibc's - the order's §0 names glibc's) and the
  C++ library is libc++ (`std::__ndk1`). The counts below are of this
  toolchain: clang 21.1.8, `-O3 -DNDEBUG`,
  `--target=aarch64-unknown-linux-android33`.
- **The host patch**: the tree does not build on Bionic as committed.
  `~/bench-runs/fm/android-host.patch` (four files: the Android target flag
  and `android-execinfo` in `CMakeLists.txt`, `RWF_NOWAIT` in
  `file_page_device.cpp`, an `atomic_ref<const T>` spelling in
  `page_latch.hpp`, thread affinity in `expeditor.cpp`) was applied in the
  worktree for every build of this stage and is in no commit. It adds or
  removes no coroutine and no allocation site the tables name.
- **Binaries**: `build-release/` configured `Release` with
  `-gline-tables-only` (line tables for the symboliser; clang's code
  generation does not depend on `-g`). `kds_alloc_census` sha256
  `b2ac62580b39822d...`: `src/server/main.cpp` and
  `bench/gd_alloc_census.cpp`, linked to the same `libkds.a` as
  `kds_server` (`96c359ef8e6f4ee9...`), which §6's CPU figure is read on.
  Binaries were run from the build tree, not from copies (bench rule 3 not
  followed; one build tree, one binary, no A/B).
- **Servers**: `cores` 1 and 4, `buffer_pool_frames = 65536`,
  `durability = relaxed` (M1's setting) and `group` for the one cell that
  asks it; ports 15771 to 15774 and 15781; no `reactor_cpus`.
- **Load**: single test cells of the Debug tree ran beside the census run
  (the diagnosis of the suite's failures, in the order's Stage log);
  `/proc/loadavg` reads a constant under PRoot and is not recorded. A count
  does not depend on load. §6's CPU reading and its replay were taken with
  no compiler or test process alive.
- **Waits (last run)**: not collected. No cell is a timed scenario cell; the
  census server runs an unwinder in every allocation.
- **Time**: the first census run 937 s, one smoke run 14 s, a first full
  run lost at 304 s (the driver's `update1` at 4 cores had eight sessions
  write the same rows; the engine's refusal was right and the driver now
  gives each session its own rows), §6's CPU reading and first replay
  497 s, the second census run 642 s and its report 45 s, the second
  replay 98 s: **42.3 minutes of cells**. Building: `Release`
  749 s and Debug 3,124 s, both from nothing (the worktree had no build
  tree). **The stage is over its 25 minutes** on the cells alone, and by
  more than an hour with the builds; nothing was cut, and the order's
  Stage log says so.

## 1. How it was counted (GD-Q1, as carried out)

- **The executable is the server.** `kds_alloc_census` replaces the global
  `operator new`/`operator delete` (every form) with a pair that records,
  for each allocation, its call stack (12 return addresses, the unwinder's),
  its size and the allocating thread, and for each free whether the freeing
  thread is the allocating one. A window is opened and closed over a FIFO.
  **No engine source carries a tag**: GD-Q1 (a) asked for a tag the promise
  sets; a frame is instead recognised afterwards, so the engine measured is
  the engine as it ships (the order's §5a records the change).
- **It is driven over KWP**, by `tools/gd_census.py`, not through the
  simulator's `Dispatch`: H1 is a statement "over KWP", and the simulator's
  front door makes neither `DispatchAsync`'s frame nor the task. Per cell:
  the relation created and loaded, 200 warm-up statements a session, then
  1,000 counted statements a session; one session at `cores = 1`, eight at
  `cores = 4` (every reactor thread made frames in every 4-core cell).
- **A coroutine frame** is an allocation whose caller is a coroutine's ramp
  and whose size is that coroutine's frame size. The coroutines are the
  binary's own list: every ELF symbol with a `.resume` sibling (44). A frame
  size is read from the disassembly two ways - the constant at the ramp's
  `operator new`, and at the `.destroy` clone's last `operator delete(p, n)` -
  which agree wherever both were read. A ramp inlined into its caller is
  named by the line table's inlined function.
- **Not counted**: a direct `malloc`, `posix_memalign` or `mmap` (the buffer
  pool, libc, OpenSSL).
- **Per statement** is the window's count over the window's statements. A
  figure that is not a whole number carries the server's own tasks (the
  checkpoint's coroutine ran in several windows) and containers that grow
  once in many statements.
- **`perf` was not run**: the host has no `perf` and no counters reach a
  PRoot guest. §6 is what stands in for it, and is a floor, not a sample.

## 2. Allocations per statement, every cell

Every site of a window is in the totals. **Two byte columns**: "all bytes"
is every allocation of the window, and carries blocks a statement does not
make - `PlanStats::Merge`'s 126,976 B, a few a window, and a container's
one growth in many statements - which is why it moves between two cells of
one shape; "bytes at listed sites" is the sites a statement meets at least
once in fifty, the ones `archive/gd/s0/sites.json` and the per-site tables
(`archive/gd/s0/tables.md`, 1,000 rows) list, and is what §4 and §6 use.
`named` at 1,000 rows has a smaller warm-up and count than the other
cells (800 counted statements at one core, 752 at four): the shape inserts
into the rows the load left free, and 1,000 rows leave fewer.

| cores | rows | shape | statements | frames a statement | other allocations a statement | all a statement | frame bytes a statement | all bytes a statement | bytes a statement at listed sites | frees on another thread | of them frames | frames not freed in the window |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | - | idle 2.0 s | 0 | 0 frames in all | 2 allocations in all | 2 in all | - | - | - | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `point` | 1,000 | 6.01 frames | 59.05 allocations | 65.07 allocations | 4,173 B | 18,211 B | 10,122 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `insert1` | 1,000 | 2.00 frames | 49.29 allocations | 51.29 allocations | 1,888 B | 5,255 B | 4,673 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named` | 800 | 2.10 frames | 42.12 allocations | 44.22 allocations | 1,918 B | 9,409 B | 4,535 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `ixinsert` | 1,000 | 2.08 frames | 52.54 allocations | 54.62 allocations | 1,912 B | 9,105 B | 4,773 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1` | 1,000 | 2.00 frames | 51.28 allocations | 53.28 allocations | 1,888 B | 5,602 B | 5,094 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `named_point` | 1,000 | 6.01 frames | 57.06 allocations | 63.07 allocations | 4,173 B | 14,002 B | 10,187 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `join_point` | 1,000 | 8.02 frames | 120.05 allocations | 128.06 allocations | 4,541 B | 21,283 B | 17,306 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `range201` | 1,000 | 8.04 frames | 274.10 allocations | 282.14 allocations | 4,965 B | 65,190 B | 53,918 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `point` | 1,000 | 6.02 frames | 59.07 allocations | 65.09 allocations | 4,173 B | 14,389 B | 10,124 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `insert1` | 1,000 | 2.08 frames | 49.49 allocations | 51.57 allocations | 1,913 B | 9,120 B | 4,708 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named` | 1,000 | 2.00 frames | 41.74 allocations | 43.74 allocations | 1,888 B | 4,884 B | 4,500 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `ixinsert` | 1,000 | 2.09 frames | 52.60 allocations | 54.69 allocations | 1,914 B | 10,508 B | 6,556 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `update1` | 1,000 | 2.08 frames | 51.48 allocations | 53.56 allocations | 1,913 B | 9,390 B | 5,128 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `named_point` | 1,000 | 6.00 frames | 57.00 allocations | 63.00 allocations | 4,168 B | 10,576 B | 10,195 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `join_point` | 1,000 | 8.01 frames | 120.03 allocations | 128.04 allocations | 4,540 B | 21,112 B | 17,315 B | 0 frees | 0 frames | 0 frames |
| 1 | 10,000 | `range201` | 1,000 | 8.03 frames | 274.10 allocations | 282.13 allocations | 4,961 B | 62,377 B | 53,931 B | 0 frees | 0 frames | 0 frames |
| 1 | 1,000 | `update1_group` | 1,000 | 2.00 frames | 52.01 allocations | 54.01 allocations | 1,888 B | 9,786 B | 5,079 B | 0 frees | 0 frames | 0 frames |
| 4 | - | idle 2.0 s | 0 | 0 frames in all | 2 allocations in all | 2 in all | - | - | - | 0 frees | 0 frames | 0 frames |
| 4 | 1,000 | `point` | 8,000 | 6.01 frames | 58.60 allocations | 64.61 allocations | 4,173 B | 14,653 B | 10,122 B | 2,872 frees | 0 frames | 0 frames |
| 4 | 1,000 | `insert1` | 8,000 | 2.03 frames | 48.41 allocations | 50.44 allocations | 1,899 B | 7,128 B | 4,664 B | 7,941 frees | 0 frames | 0 frames |
| 4 | 1,000 | `named` | 752 | 2.00 frames | 41.05 allocations | 43.05 allocations | 1,888 B | 4,988 B | 4,477 B | 576 frees | 0 frames | 0 frames |
| 4 | 1,000 | `ixinsert` | 8,000 | 2.04 frames | 51.37 allocations | 53.42 allocations | 1,902 B | 7,285 B | 4,727 B | 8,705 frees | 0 frames | 0 frames |
| 4 | 1,000 | `update1` | 8,000 | 2.04 frames | 49.82 allocations | 51.86 allocations | 1,902 B | 7,130 B | 5,036 B | 7,125 frees | 0 frames | 0 frames |
| 4 | 1,000 | `named_point` | 8,000 | 6.01 frames | 56.68 allocations | 62.69 allocations | 4,173 B | 12,542 B | 10,190 B | 3,226 frees | 0 frames | 0 frames |
| 4 | 1,000 | `join_point` | 8,000 | 8.02 frames | 117.81 allocations | 125.83 allocations | 4,545 B | 21,058 B | 17,250 B | 4,796 frees | 0 frames | 0 frames |
| 4 | 1,000 | `range201` | 8,000 | 8.03 frames | 273.15 allocations | 281.19 allocations | 4,969 B | 61,500 B | 53,886 B | 637 frees | 0 frames | 0 frames |
| 4 | 10,000 | `point` | 8,000 | 6.01 frames | 58.60 allocations | 64.61 allocations | 4,174 B | 12,568 B | 10,128 B | 3,269 frees | 0 frames | 0 frames |
| 4 | 10,000 | `insert1` | 8,000 | 2.05 frames | 48.40 allocations | 50.45 allocations | 1,906 B | 7,513 B | 4,681 B | 7,322 frees | 0 frames | 0 frames |
| 4 | 10,000 | `named` | 8,000 | 2.05 frames | 40.57 allocations | 42.62 allocations | 1,904 B | 7,221 B | 4,806 B | 8,812 frees | 0 frames | 0 frames |
| 4 | 10,000 | `ixinsert` | 8,000 | 2.04 frames | 51.33 allocations | 53.37 allocations | 1,900 B | 7,270 B | 4,734 B | 8,334 frees | 0 frames | 0 frames |
| 4 | 10,000 | `update1` | 8,000 | 2.05 frames | 49.85 allocations | 51.90 allocations | 1,904 B | 7,725 B | 5,388 B | 6,783 frees | 0 frames | 0 frames |
| 4 | 10,000 | `named_point` | 8,000 | 6.01 frames | 56.71 allocations | 62.71 allocations | 4,172 B | 12,121 B | 10,197 B | 3,386 frees | 0 frames | 0 frames |
| 4 | 10,000 | `join_point` | 8,000 | 8.02 frames | 118.22 allocations | 126.23 allocations | 4,545 B | 21,232 B | 17,285 B | 6,713 frees | 0 frames | 0 frames |
| 4 | 10,000 | `range201` | 8,000 | 8.03 frames | 273.13 allocations | 281.16 allocations | 4,968 B | 61,022 B | 53,894 B | 430 frees | 0 frames | 0 frames |
| 4 | 1,000 | `update1_group` | 8,000 | 2.02 frames | 50.63 allocations | 52.66 allocations | 1,897 B | 8,804 B | 5,034 B | 4,986 frees | 0 frames | 0 frames |

- **The row count does not move a count** beyond the first decimal. **The
  core count moves a one-row write by about one to one and a half
  allocations a statement** (`update1` 53.28 at one core, 51.86 at four;
  `insert1` 51.29 and 50.44, the smallest move, 0.85), the point join by
  two (128.06 and 125.83) and a point `SELECT` by half of one; no frame
  count moves with either.
- **`named_point` makes 2 fewer than `point`'s 65, and not through its kept
  chain**: 5 allocations in `kept_parse.cpp` and 4 in `step_chain.hpp`
  stand where `step_compiler.cpp`'s 7 were, two more, not fewer. The net 2
  come from what a PARSE no longer does for each statement: 3 fewer
  vector growths, 2 fewer in `frame_codec.cpp`, 1 each in `parser.cpp` and
  `schema.cpp`, against 1 more each in `kwp_session.cpp`, `row_codec.cpp`
  and `ast.hpp` (§4).
- **Idle windows** (2 s, no statement): 2 allocations at one core and 2 at
  four (`PlanStats::Merge`, 126,976 B each, 253,952 B a window; the table's
  byte cells for an idle row are left `-`, there being no statement to
  divide by), none a frame.

## 3. The frames

| shape | frames a statement makes (frame size in bytes), `cores = 1`, 1,000 rows |
|---|---|
| `point` | `DispatchAsync` (1,536), `ExecuteChain` (1,304), `RunStep` (416), `Run` (376), `AwaitStatementWaits` (352), `RunPointStep` (184) - **6 frames, 4,168 B** |
| `named_point` | `DispatchAsync` (1,536), `ExecuteChain` (1,304), `RunStep` (416), `Run` (376), `AwaitStatementWaits` (352), `RunPointStep` (184) - **6 frames, 4,168 B** |
| `join_point` | `DispatchAsync` (1,536), `ExecuteChain` (1,304), `RunStep` (416), `Run` (376), `AwaitStatementWaits` (352), 3 x `RunPointStep` (184) - **8 frames, 4,536 B** |
| `range201` | `DispatchAsync` (1,536), `ExecuteChain` (1,304), `RunWalkStep` (576), `RunStep` (416), `Run` (376), `AwaitStatementWaits` (352), `Execute` (200), `CompleteSelect` (192) - **8 frames, 4,952 B** |
| `insert1` | `DispatchAsync` (1,536), `AwaitStatementWaits` (352) - **2 frames, 1,888 B** |
| `named` | `DispatchAsync` (1,536), `AwaitStatementWaits` (352) - **2 frames, 1,888 B** |
| `ixinsert` | `DispatchAsync` (1,536), `AwaitStatementWaits` (352) - **2 frames, 1,888 B** |
| `update1` | `DispatchAsync` (1,536), `AwaitStatementWaits` (352) - **2 frames, 1,888 B** |
| `update1_group` | `DispatchAsync` (1,536), `AwaitStatementWaits` (352) - **2 frames, 1,888 B** |

- [refuted] **H1's first clause, "at least seven frame allocations"**: a
  point `SELECT` makes **6**. The seventh, `SelectRun::Execute`, is called
  by `SelectRun::RunInline` into a local that never leaves it
  (`command_dispatcher.cpp:9931`), and this compiler elides its allocation;
  in `range201`, which is handed to `CompleteSelect`, the same coroutine's
  200-byte frame is there. The language does not promise the elision.
- [verified] **H1's second clause, "at least three other heap
  allocations"**: 59 for a point `SELECT`, 41 to 53 for a one-row write (every write
  cell, both core counts; 43 to 55 with its two frames).
- **Frames that cannot park on the path that made them**: all six of a point
  `SELECT`. `AwaitStatementWaits` (H31) is one frame in every statement of
  every shape; `RunPointStep` (H46) is one in a point `SELECT` and three in
  the three-relation point join.
- **Frame sizes over M1's five shapes** (at the listed sites, where the
  sizes are known: 14.16 frames per five statements, one core, 1,000 rows;
  every site's total is 14.20, and no share below moves by more than 0.3
  of a point on it): 1,536 B 35.3 %, 352 B 35.3 %, 1,304 B, 416 B,
  376 B and 184 B 7.1 % each; two more sizes, the checkpoint task's (312 B
  and 280 B), 1.1 % together.
  [refuted] **H3**: 57.6 % of frame allocations are at or under 1 KiB, where
  H3 asked 90 %. The count of classes is as H3 expected - six sizes carry
  98.9 % - but two of them, `DispatchAsync` (1,536 B) and `ExecuteChain`
  (1,304 B), are above 1 KiB and are 42.4 % of the allocations and 68 % of a
  point `SELECT`'s frame bytes. **On the set a cache would serve, the
  frames left after C1 (a) and (b)** (8.16 per five statements, by
  subtracting `AwaitStatementWaits` and `RunPointStep` from the counts
  above, not by a run), **26.4 % are at or under 1 KiB.** A cache's largest
  class is 1,536 B or more, not 1 KiB (GD-R6).
- **The thread that frees a frame** (GD-R4): in all 34 statement cells,
  **0 frames were freed by a thread other than the one that made them**, at
  one core and at four. What crossed threads at four cores was not a frame:
  the lock table's holder vectors and `instance_visibility.cpp`'s entries
  (structures the cores share) and, ten a cell, a moved connection's session
  objects. **By reading, not observed**: a task still queued when a peer
  core is torn down is destroyed from core 0's thread
  (`core_runtime.cpp:30-41`, `Scheduler::DiscardTasks`); the census closes
  its window before shutdown. **This is evidence for GD-S3, not H4's
  verdict**: H4 is a statement about a cache that is not built, and what S0
  gives it is that no statement path counted frees a frame on a thread
  other than its maker's, with one exception known by reading, at shutdown,
  which GD-S3's counter must expect.

### Every coroutine in the binary, with its frame size

44 ramps for 43 definitions (`Checkpointer::TryMapHalf` is a template with
two instantiations). The order's "69 `sched::Coro` functions" was a grep
that also counted declarations; the definitions, their callers, what each
awaits and the thread that makes and frees each are in
`archive/gd/s0/static-census.md`. Four have no `co_await` at all:
`RunPointStep`, `ProbeBuild`, `ServeFromCabin` and the base
`BuildRun::Drain`; every other coroutine reaches a suspension on some path.

| coroutine | frame size (bytes) | its ramp |
|---|---|---|
| `exec::ChainRunner::ProbeBuild` | 352 | inlined into every caller |
| `exec::ChainRunner::Run` | 376 | inlined into every caller |
| `exec::ChainRunner::RunCabinSetStep` | 288 | inlined into every caller |
| `exec::ChainRunner::RunCabinStep` | 512 | inlined into every caller |
| `exec::ChainRunner::RunCoverStep` | not read | inlined into every caller |
| `exec::ChainRunner::RunIndexStep` | 928 | inlined into every caller |
| `exec::ChainRunner::RunOrderedDecline` | 232 | inlined into every caller |
| `exec::ChainRunner::RunOrderedIndexStep` | 680 | inlined into every caller |
| `exec::ChainRunner::RunPointStep` | 184 | inlined into every caller |
| `exec::ChainRunner::RunReverseOrderedIndexStep` | 608 | inlined into every caller |
| `exec::ChainRunner::RunReverseWalkStep` | 496 | inlined into every caller |
| `exec::ChainRunner::RunStep` | 416 | inlined into every caller |
| `exec::ChainRunner::RunWalkStep` | 576 | inlined into every caller |
| `exec::ChainRunner::ServeAllOrWalk` | 488 | out of line |
| `exec::ChainRunner::ServeFromCabin` | 336 | out of line |
| `exec::ChainRunner::WalkAndBuild` | 288 | inlined into every caller |
| `exec::ChainRunner::WalkAndRecord` | 528 | inlined into every caller |
| `exec::ChainRunner::WalkPrefixAndProbe` | 280 | inlined into every caller |
| `exec::ChainRunner::YieldAtSliceBoundary` | 128 | inlined into every caller |
| `exec::ExecuteChain` | 1304 | inlined into every caller |
| `wal::Checkpointer::TryMapHalf` | 296 | inlined into every caller |
| `wal::Checkpointer::TryMapHalf` | 280 | inlined into every caller |
| `server::BuildRun::Drain` | 80 | out of line |
| `server::BuildRun::Execute` | 248 | out of line |
| `server::CommandDispatcher::AwaitPageRead` | 240 | out of line |
| `server::CommandDispatcher::AwaitRelationLock` | 744 | out of line |
| `server::CommandDispatcher::AwaitStatementWaits` | 352 | out of line |
| `server::CommandDispatcher::AwaitWalkPause` | 128 | out of line |
| `server::CommandDispatcher::AwaitWriteBlock` | 1616 | out of line |
| `server::CommandDispatcher::CompleteBuild` | 192 | out of line |
| `server::CommandDispatcher::CompleteSelect` | 192 | out of line |
| `server::CommandDispatcher::DispatchAsync` | 1536 | out of line |
| `server::IndexBuildRun::Drain` | 416 | out of line |
| `server::SelectRun::Execute` | 200 | out of line |
| `server::TcpServer::RunHost` | 200 | out of line |
| `wal::Checkpointer::CollectSliced` | 160 | out of line |
| `wal::Checkpointer::ParkBriefly` | 176 | out of line |
| `wal::Checkpointer::ParkOnBusy` | 200 | out of line |
| `wal::Checkpointer::ParkOnDataSync` | 144 | out of line |
| `wal::Checkpointer::ParkOnDataSyncTicket` | 232 | out of line |
| `wal::Checkpointer::ParkOnLog` | 280 | out of line |
| `wal::Checkpointer::RunTask` | 1392 | out of line |
| `wal::Checkpointer::WriteForPublish` | 248 | out of line |
| `wal::Checkpointer::WriteOffReactor` | 312 | out of line |

"Out of line" says the binary holds an out-of-line ramp for the coroutine,
not that every call uses it: the frames counted for `AwaitStatementWaits`,
`SelectRun::Execute` and `CompleteSelect` were made by copies of the ramp
inlined into their callers (`sites.json` marks them `[ramp inlined]`).
`RunCoverStep`'s size was not read: its ramp is inlined everywhere and its
`.destroy` clone frees through a register.

## 4. What is not a frame

One statement at `cores = 1`, 1,000 rows, by the engine source file nearest
the allocation on its stack (`vector.h` is a vector's growth whose caller
the 12-frame stack names in `tables.md`).

| where `operator new` is called from (the engine's nearest source file on the stack) | `point` | `named_point` | `insert1` | `update1` |
|---|---|---|---|---|
| `kwp_session.cpp` | 12.99 allocations (657 B) | 14.00 allocations (785 B) | 9.97 allocations (678 B) | 9.00 allocations (530 B) |
| `frame_codec.cpp` | 10.00 allocations (236 B) | 8.00 allocations (214 B) | 7.99 allocations (179 B) | 7.99 allocations (143 B) |
| `step_compiler.cpp` | 7.00 allocations (954 B) | 0.00 allocations (0 B) | 0.00 allocations (0 B) | 3.00 allocations (184 B) |
| `row_codec.cpp` | 7.00 allocations (127 B) | 8.00 allocations (159 B) | 1.00 allocations (24 B) | 1.00 allocations (24 B) |
| coroutine frames | 6.00 allocations (4,168 B) | 6.00 allocations (4,168 B) | 2.00 allocations (1,888 B) | 2.00 allocations (1,888 B) |
| `vector.h` | 6.00 allocations (832 B) | 3.00 allocations (136 B) | 9.00 allocations (592 B) | 7.00 allocations (928 B) |
| `step_vm.cpp` | 5.00 allocations (312 B) | 5.00 allocations (312 B) | 0.00 allocations (0 B) | 0.00 allocations (0 B) |
| `command_dispatcher.cpp` | 5.00 allocations (2,610 B) | 5.00 allocations (2,610 B) | 5.99 allocations (452 B) | 8.00 allocations (700 B) |
| `tcp_server.cpp` | 1.00 allocations (160 B) | 1.00 allocations (160 B) | 1.00 allocations (160 B) | 1.00 allocations (160 B) |
| `lock_table.cpp` | 1.00 allocations (40 B) | 1.00 allocations (40 B) | 3.00 allocations (160 B) | 3.00 allocations (160 B) |
| `chain_frame.hpp` | 1.00 allocations (8 B) | 1.00 allocations (8 B) | 0.00 allocations (0 B) | 1.00 allocations (8 B) |
| `parser.cpp` | 1.00 allocations (8 B) | 0.00 allocations (0 B) | 3.00 allocations (120 B) | 0.00 allocations (0 B) |
| `read_borrow.hpp` | 1.00 allocations (8 B) | 1.00 allocations (8 B) | 1.00 allocations (8 B) | 1.00 allocations (8 B) |
| `schema.cpp` | 1.00 allocations (2 B) | 0.00 allocations (0 B) | 2.00 allocations (4 B) | 4.00 allocations (8 B) |
| `step_chain.hpp` | 0.00 allocations (0 B) | 4.00 allocations (898 B) | 0.00 allocations (0 B) | 0.00 allocations (0 B) |
| `ast.hpp` | 0.00 allocations (0 B) | 1.00 allocations (456 B) | 0.00 allocations (0 B) | 0.00 allocations (0 B) |
| `kept_parse.cpp` | 0.00 allocations (0 B) | 5.00 allocations (233 B) | 0.00 allocations (0 B) | 0.00 allocations (0 B) |
| `manager.cpp` | 0.00 allocations (0 B) | 0.00 allocations (0 B) | 1.00 allocations (168 B) | 2.00 allocations (192 B) |
| `catalog.cpp` | 0.00 allocations (0 B) | 0.00 allocations (0 B) | 1.00 allocations (128 B) | 0.00 allocations (0 B) |
| `undo_log.cpp` | 0.00 allocations (0 B) | 0.00 allocations (0 B) | 2.00 allocations (76 B) | 2.00 allocations (124 B) |
| `instance_visibility.cpp` | 0.00 allocations (0 B) | 0.00 allocations (0 B) | 1.00 allocations (32 B) | 1.00 allocations (32 B) |
| `file_log_device.cpp` | 0.00 allocations (0 B) | 0.00 allocations (0 B) | 0.24 allocations (4 B) | 0.28 allocations (4 B) |
| **all listed sites** | **64.99 allocations (10,122 B)** | **63.00 allocations (10,187 B)** | **51.19 allocations (4,673 B)** | **53.26 allocations (5,094 B)** |

- **The frames are 6 of 65 allocations and 41 % of the listed bytes of a
  point `SELECT`**; 2 of 51 and 40 % of a one-row insert.
- **The wire path is the largest group**: `kwp_session.cpp`,
  `frame_codec.cpp` and `row_codec.cpp` are 30 of a point `SELECT`'s 65 and
  19 of an insert's 51 - the portal's map node and strings, one vector a
  frame encoded, one a field described.
- **C3's objects, counted** (GD-Q4): the `CoroTask`, 160 B, one a statement
  (`tcp_server.cpp:840`); `SelectRun`, 2,448 B, one a `SELECT`
  (`command_dispatcher.cpp:13352`) - larger than any frame. The task's
  `DoneFn` and the `SELECT`'s `visit` **do not allocate here**: libc++'s
  `std::function` holds three pointers inline, and H46 (3)'s 24-byte capture
  fits. On libstdc++, whose buffer is two pointers, it would not; that
  build was not made on this host.

## 5. The static census

`archive/gd/s0/static-census.md`, by reading at `b838f688d`: the 43
definitions with file and line, each `co_await` and what it awaits, the
callers, and the thread. What S1 rests on:

- **`AwaitStatementWaits`** (`command_dispatcher.cpp:741-794`) tests
  `page_wait`, `walk_pause`, `write_block`, `lock_wait`, the session's
  parked write (inside `EndStrandedPark`), `select_run` and `build_run`, and
  nothing else. With none set it awaits nothing. Its call at `:1208` is
  unconditional; the three others sit inside their own loops.
- **`RunPointStep`** (`step_vm.cpp:672-681`) has three `co_return`s and no
  `co_await`; `RunStep` is its one caller.
- **Three task roots**: `DispatchAsync`, `TcpServer::RunHost`,
  `Checkpointer::RunTask`. A finished task is destroyed by the reactor that
  polled it (`scheduler.cpp:290-325`); a connection moves between cores
  before its statement's frame is made (`tcp_server.cpp:760-764`, `:903`).

## 6. The allocator's share: a floor, on this host

`tools/gd_census.py cpu` on the plain `kds_server`, `cores = 1`, 1,000 rows,
5 rounds of 20,000 statements: server on-CPU time per statement, every
thread (`archive/gd/s0/cpu.json`). `share` replays one statement's
allocation sizes against the host allocator alone
(`archive/gd/s0/allocreplay.cpp`, compiled `c++ -O2 -std=c++20
--target=aarch64-unknown-linux-android33`: allocate all, free in reverse,
200,000 rounds, median of 5). The CPU reading is the first run's, on a
`kds_server` no fix touched; the replay was run again on the second census
run's sizes, with nothing else running.

| shape | rows | allocations replayed | of them frames | replay, a statement | frames alone | server CPU a statement (median, [min, max]) | allocator floor, share | frames' floor, share |
|---|---|---|---|---|---|---|---|---|
| `point` | 1,000 rows | 65 allocations | 6 frames | 12,514 ns | 1,276 ns | 348.12 us [344.19, 352.49] | 3.6 % | 0.4 % |
| `named_point` | 1,000 rows | 63 allocations | 6 frames | 11,879 ns | 1,311 ns | 321.88 us [312.08, 328.83] | 3.7 % | 0.4 % |
| `insert1` | 1,000 rows | 51 allocations | 2 frames | 9,537 ns | 429 ns | 416.80 us [410.50, 419.93] | 2.3 % | 0.1 % |
| `update1` | 1,000 rows | 53 allocations | 2 frames | 9,780 ns | 433 ns | 426.78 us [420.27, 433.92] | 2.3 % | 0.1 % |

- **The denominator is this host's**: 322 to 427 us of server CPU a
  statement, where the order quotes 2.4 to 7.0 us on its own host. Under
  PRoot each of a statement's system calls is traced; the figure is not a
  statement's cost anywhere else and is not compared with one.
- **What the rows say here**: the allocator is at least 2.3 to 3.7 % of a
  statement's server CPU on this host, and **the frames about a tenth of
  that** - 0.1 to 0.4 %, about 215 ns a frame against about 190 ns for an
  average allocation. The replay has no cache misses and no contention, and
  how much of the denominator is PRoot's tracing is not known. Whether
  GD-Q3's 3 % is met is S2's to compute, and on this host it cannot be
  computed in a way a host without PRoot would repeat.

## 7. Against this engine's own previous number

None exists: the tree held no count of a statement's allocations before
this file (the order's §0, "No figure in the tree says what the frames
cost"). The audit's H46 counted seven frames by reading at `fba5529f`; this
census counts six made.

## 8. What it says about the engine

A resident statement is not so much short of removable coroutine frames as
it is full of small vectors and strings: nine tenths of the allocations a
point `SELECT` makes (59 of 65) are not frames - 30 of them the wire
session and the row and frame codecs, 7 in `step_compiler.cpp`, the rest
the parser, the dispatcher,
the step machine and vectors' growth - and none of them is among GD's
candidates. The frames are the largest single blocks (1,536 and 1,304
bytes), and two of the six, `AwaitStatementWaits` and `RunPointStep`, are
made for nothing on the paths counted - S1's cuts (a) and (b) stand as
written and take a point `SELECT` from 6 frames to 4. What C2 would then
recycle is 4 allocations of 63.
