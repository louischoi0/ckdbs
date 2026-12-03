# GD-S1: the cuts - a resident point `SELECT` over KWP makes 4 coroutine frames where it made 6 (3,648 B where 4,168), a one-row write 1 where 2, a three-relation point join 4 where 8; a walked `SELECT` keeps its 8

[measured] Measured 2026-12-02, on `wf-gd` for
`instructions/v3.2.0/workorder-gd-coroutine-frame-cost.md` GD-S1, at
`165faba7f` (`v3.6.2-48-g165faba7f`), with one cell group at `6df38c0f0`
(cut (a) alone). Counts are exact and are of this host's toolchain; no
time is read in this file. The previous number for every cell is GD-S0's
(`results-gd-s0-census-v3.6.2-23-gb838f688d.md`, at `b838f688d`), same
host, same driver, same counting executable source.

## Stamp

- **Host, toolchain, host patch, servers, driver**: as GD-S0's stamp, read
  there - Android under PRoot, aarch64, Bionic, libc++, clang 21.1.8,
  `Release` with `-gline-tables-only`; `~/bench-runs/fm/android-host.patch`
  applied for every build and in no commit; `cores` 1 and 4,
  `buffer_pool_frames = 65536`, `durability = relaxed` and `group` for the
  one cell that asks it; `tools/gd_census.py run` then `report`, K = 1,000
  statements a session, warm-up 200, two sessions a core at four cores.
- **What changed between the two commits counted and GD-S0's**: `wf-gd`
  merged `origin/dev` at `d13862686` (`70b53a39c`: two build inputs, the
  span log's header and its test), then the stage's four commits -
  `6df38c0f0` (`RunPointStep` a plain function), `95b13920f`
  (`StatementWaitsPending` before every `AwaitStatementWaits`),
  `bd556e3c2` (`ProbeBuild`, `ServeFromCabin` plain functions) and
  `165faba7f` (comments only).
- **Binaries**: copies under `~/bench-runs/gd/s1/`, run from there.
  `kds_alloc_census` at `165faba7f` sha256 `a7ff2ba1d7198c05...`; at
  `6df38c0f0` `8ff607384b7563e5...`.
- **Load**: the head's run was taken while the Debug tree compiled beside
  it (four compiler jobs on four CPUs). A count does not depend on load;
  the run's length does (975 s against GD-S0's 642 s), and so does how
  often a log writer's coroutine falls inside a write cell's window (the
  hundredths in §A).
- **The host's lock**: both census runs were made without the runner's
  `mlock`, whose instruction reached the session after them; nothing was
  waited for. Whether another session built or measured beside them is not
  known. A count is exact under any load; no figure here is a time.
- **Waits (last run)**: not collected. No cell is a timed scenario cell.
- **Time**: cut (a)'s run and report at one core 98 s; the head's run 975 s
  and its report 45 s: **18.6 minutes of cells**, inside the stage's 25.
  Building, apart: `Release` three times, 362 s (the merge's header
  rebuilt most units), 265 s and 245 s; the Debug tree and the suite are in
  the order's Stage log.
- **Cut from the design**: cut (a) alone was counted at one core only (17
  cells, not 34); cut (b) and the two further functions were not counted
  apart from each other - the sites are disjoint and §B attributes each
  frame to its coroutine. **No shape of GD-Q2 reaches `ProbeBuild` or
  `ServeFromCabin`** (no built join, no Cabin), so their two frames are
  shown gone from the binary (§D), not from a statement's count.

## What it says

- **H2 holds as GD-S0 restated it**: (a) and (b) together take two frames
  from every point `SELECT` (6 to 4; 4,168 B to 3,648 B) and one from every
  statement whose outcome carries nothing to wait for (a one-row write 2 to
  1). A point join loses one `RunPointStep` frame a relation and the
  `AwaitStatementWaits` frame: 8 to 4. In all 34 cells.
- **A walked `SELECT` loses nothing**: the 201-row range hands its walk on
  (`select_run`), so the predicate holds and `AwaitStatementWaits` is
  entered as before - 8 frames, at both commits.
- **On a read, every allocation removed is a frame**: a point `SELECT`'s
  total falls by 2.00 and a point join's by 4.00 at one core (§A), its
  other allocations unchanged. **On a write the total falls by 0.5 to 1.0
  where one frame went**: its other allocations read up to 0.45 a statement
  higher than at GD-S0 (`update1`, one core: 51.26 then, 51.64 now). Not
  attributed: the dispatcher's lines moved, so a site's name does not
  match across the two runs, and the log writer's coroutines fell inside
  these windows more often under the build's load (`ParkOnLog`, §B). No
  per-statement site was added by this stage's diff, by reading.
- **`DispatchAsync`'s frame grew by 16 bytes**, 1,536 B to 1,552 B: the
  branch around the call changed what the compiler keeps across it. **The
  order's §5a mark that C2's largest class holds 1,536 B is stale by that
  much**; GD-S2 reads the size again before anything is sized by it.
- **GD-R4 at the head**: 0 frames freed by a thread other than their
  maker's, in 34 cells (the frees on another thread that §A's source table
  counts at four cores are of other allocations, as at GD-S0).
- **What a point `SELECT` still makes**: `DispatchAsync` 1,552 B,
  `ExecuteChain` 1,304 B, `RunStep` 416 B, `Run` 376 B - four frames, and
  59 allocations that are not frames, outside GD (the order's §5a).
- **No time, no CPU**: what the two frames cost a statement is GD-S2's
  reading (M1), not this file's.

## A. Frames a statement, by cell and commit

| cores | rows | shape | S0 frames | S0 frame bytes | cut (a) frames | head frames | head frame bytes | S0 all allocations | head all allocations | head frees of frames on another thread |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1,000 | `insert1` | 2.00 | 1,888 B | 2.00 | 1.02 | 1,558 B | 51.19 | 50.44 | 0 |
| 1 | 1,000 | `ixinsert` | 2.07 | 1,908 B | 2.07 | 1.07 | 1,572 B | 54.41 | 53.59 | 0 |
| 1 | 1,000 | `join_point` | 8.00 | 4,536 B | 5.00 | 4.00 | 3,648 B | 127.96 | 123.96 | 0 |
| 1 | 1,000 | `named` | 2.09 | 1,914 B | 2.06 | 1.05 | 1,566 B | 44.06 | 43.12 | 0 |
| 1 | 1,000 | `named_point` | 6.00 | 4,168 B | 5.00 | 4.00 | 3,648 B | 63.00 | 61.00 | 0 |
| 1 | 1,000 | `point` | 6.00 | 4,168 B | 5.00 | 4.00 | 3,648 B | 64.99 | 62.99 | 0 |
| 1 | 1,000 | `range201` | 8.00 | 4,952 B | 8.00 | 8.00 | 4,968 B | 282.00 | 282.02 | 0 |
| 1 | 1,000 | `update1` | 2.00 | 1,888 B | 2.00 | 1.12 | 1,587 B | 53.26 | 52.76 | 0 |
| 1 | 1,000 | `update1_group` | 2.00 | 1,888 B | 2.00 | 1.00 | 1,552 B | 53.99 | 52.99 | 0 |
| 1 | 10,000 | `insert1` | 2.07 | 1,909 B | 2.00 | 1.07 | 1,573 B | 51.39 | 50.57 | 0 |
| 1 | 10,000 | `ixinsert` | 2.08 | 1,911 B | 2.10 | 1.08 | 1,577 B | 54.49 | 53.66 | 0 |
| 1 | 10,000 | `join_point` | 8.00 | 4,536 B | 5.00 | 4.00 | 3,648 B | 127.99 | 123.99 | 0 |
| 1 | 10,000 | `named` | 2.00 | 1,888 B | 2.07 | 1.11 | 1,586 B | 43.68 | 43.25 | 0 |
| 1 | 10,000 | `named_point` | 6.00 | 4,168 B | 5.00 | 4.00 | 3,648 B | 62.99 | 61.02 | 0 |
| 1 | 10,000 | `point` | 6.00 | 4,168 B | 5.00 | 4.00 | 3,648 B | 64.99 | 62.99 | 0 |
| 1 | 10,000 | `range201` | 8.00 | 4,952 B | 8.00 | 8.00 | 4,968 B | 281.96 | 281.98 | 0 |
| 1 | 10,000 | `update1` | 2.07 | 1,909 B | 2.00 | 1.13 | 1,590 B | 53.43 | 52.85 | 0 |
| 4 | 1,000 | `insert1` | 2.00 | 1,888 B | not run | 1.00 | 1,552 B | 50.22 | 49.31 | 0 |
| 4 | 1,000 | `ixinsert` | 2.00 | 1,888 B | not run | 1.06 | 1,570 B | 53.17 | 52.56 | 0 |
| 4 | 1,000 | `join_point` | 8.00 | 4,536 B | not run | 4.00 | 3,648 B | 125.72 | 122.38 | 0 |
| 4 | 1,000 | `named` | 2.00 | 1,888 B | not run | 1.00 | 1,552 B | 42.94 | 42.03 | 0 |
| 4 | 1,000 | `named_point` | 6.00 | 4,168 B | not run | 4.00 | 3,648 B | 62.63 | 60.65 | 0 |
| 4 | 1,000 | `point` | 6.00 | 4,168 B | not run | 4.00 | 3,648 B | 64.55 | 62.53 | 0 |
| 4 | 1,000 | `range201` | 8.00 | 4,952 B | not run | 8.00 | 4,968 B | 281.08 | 281.19 | 0 |
| 4 | 1,000 | `update1` | 2.00 | 1,888 B | not run | 1.06 | 1,569 B | 51.69 | 50.96 | 0 |
| 4 | 1,000 | `update1_group` | 2.00 | 1,888 B | not run | 1.00 | 1,552 B | 52.53 | 51.58 | 0 |
| 4 | 10,000 | `insert1` | 2.04 | 1,900 B | not run | 1.06 | 1,569 B | 50.29 | 49.47 | 0 |
| 4 | 10,000 | `ixinsert` | 2.00 | 1,888 B | not run | 1.06 | 1,569 B | 53.12 | 52.44 | 0 |
| 4 | 10,000 | `join_point` | 8.00 | 4,536 B | not run | 4.00 | 3,648 B | 126.16 | 122.46 | 0 |
| 4 | 10,000 | `named` | 2.02 | 1,894 B | not run | 1.05 | 1,567 B | 42.49 | 41.50 | 0 |
| 4 | 10,000 | `named_point` | 6.00 | 4,168 B | not run | 4.00 | 3,648 B | 62.62 | 60.63 | 0 |
| 4 | 10,000 | `point` | 6.00 | 4,168 B | not run | 4.00 | 3,648 B | 64.56 | 62.58 | 0 |
| 4 | 10,000 | `range201` | 8.00 | 4,952 B | not run | 8.00 | 4,968 B | 281.03 | 281.21 | 0 |
| 4 | 10,000 | `update1` | 2.02 | 1,894 B | not run | 1.05 | 1,566 B | 51.80 | 51.10 | 0 |

## B. Frames by site, a statement, `cores = 1`, 1,000 rows

| shape | coroutine | frame size S0 | frame size head | S0 / statement | cut (a) / statement | head / statement |
|---|---|---|---|---|---|---|
| `insert1` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `insert1` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `insert1` | `WriteOffReactor` | - | 312 B | 0 | 0 | 0.020 |
| `ixinsert` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `ixinsert` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `ixinsert` | `WriteOffReactor` | 312 B | 312 B | 0.035 | 0.035 | 0.035 |
| `ixinsert` | `ParkOnLog` | 280 B | 280 B | 0.034 | 0.034 | 0.034 |
| `join_point` | `RunPointStep` | 184 B | - | 3.000 | 0 | 0 |
| `join_point` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `join_point` | `ExecuteChain` | 1,304 B | 1,304 B | 1.000 | 1.000 | 1.000 |
| `join_point` | `RunStep` | 416 B | 416 B | 1.000 | 1.000 | 1.000 |
| `join_point` | `Run` | 376 B | 376 B | 1.000 | 1.000 | 1.000 |
| `join_point` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `named` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `named` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `named` | `WriteOffReactor` | 312 B | 312 B | 0.044 | 0.031 | 0.025 |
| `named` | `ParkOnLog` | 280 B | 280 B | 0.043 | 0.030 | 0.024 |
| `named_point` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `named_point` | `ExecuteChain` | 1,304 B | 1,304 B | 1.000 | 1.000 | 1.000 |
| `named_point` | `RunStep` | 416 B | 416 B | 1.000 | 1.000 | 1.000 |
| `named_point` | `Run` | 376 B | 376 B | 1.000 | 1.000 | 1.000 |
| `named_point` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `named_point` | `RunPointStep` | 184 B | - | 1.000 | 0 | 0 |
| `point` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `point` | `ExecuteChain` | 1,304 B | 1,304 B | 1.000 | 1.000 | 1.000 |
| `point` | `RunStep` | 416 B | 416 B | 1.000 | 1.000 | 1.000 |
| `point` | `Run` | 376 B | 376 B | 1.000 | 1.000 | 1.000 |
| `point` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `point` | `RunPointStep` | 184 B | - | 1.000 | 0 | 0 |
| `range201` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `range201` | `ExecuteChain` | 1,304 B | 1,304 B | 1.000 | 1.000 | 1.000 |
| `range201` | `RunWalkStep` | 576 B | 576 B | 1.000 | 1.000 | 1.000 |
| `range201` | `RunStep` | 416 B | 416 B | 1.000 | 1.000 | 1.000 |
| `range201` | `Run` | 376 B | 376 B | 1.000 | 1.000 | 1.000 |
| `range201` | `AwaitStatementWaits` | 352 B | 352 B | 1.000 | 1.000 | 1.000 |
| `range201` | `Execute` | 200 B | 200 B | 1.000 | 1.000 | 1.000 |
| `range201` | `CompleteSelect` | 192 B | 192 B | 1.000 | 1.000 | 1.000 |
| `update1` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `update1` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `update1` | `WriteOffReactor` | - | 312 B | 0 | 0 | 0.060 |
| `update1` | `ParkOnLog` | - | 280 B | 0 | 0 | 0.058 |
| `update1_group` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `update1_group` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |

## C. Frame allocations by coroutine over the 34 statement cells


S0: 652,116 frame allocations

| coroutine | frame size | allocations | share |
|---|---|---|---|
| `DispatchAsync` | 1,536 B | 145,552 | 22.3 % |
| `AwaitStatementWaits` | 352 B | 145,552 | 22.3 % |
| `RunPointStep` | 184 B | 90,000 | 13.8 % |
| `ExecuteChain` | 1,304 B | 72,000 | 11.0 % |
| `RunStep` | 416 B | 72,000 | 11.0 % |
| `Run` | 376 B | 72,000 | 11.0 % |
| `RunWalkStep` | 576 B | 18,000 | 2.8 % |
| `Execute` | 200 B | 18,000 | 2.8 % |
| `CompleteSelect` | 192 B | 18,000 | 2.8 % |
| `WriteOffReactor` | 312 B | 678 | 0.1 % |
| `ParkOnLog` | 280 B | 334 | 0.1 % |

head: 436,836 frame allocations

| coroutine | frame size | allocations | share |
|---|---|---|---|
| `DispatchAsync` | 1,552 B | 145,552 | 33.3 % |
| `ExecuteChain` | 1,304 B | 72,000 | 16.5 % |
| `RunStep` | 416 B | 72,000 | 16.5 % |
| `Run` | 376 B | 72,000 | 16.5 % |
| `RunWalkStep` | 576 B | 18,000 | 4.1 % |
| `AwaitStatementWaits` | 352 B | 18,000 | 4.1 % |
| `Execute` | 200 B | 18,000 | 4.1 % |
| `CompleteSelect` | 192 B | 18,000 | 4.1 % |
| `WriteOffReactor` | 312 B | 1,692 | 0.4 % |
| `ParkOnLog` | 280 B | 1,592 | 0.4 % |

## D. The coroutines in the binary

`tools/gd_census.py frames`: 41 ramps at `165faba7f` against 44 at
`b838f688d`. The three gone are `ChainRunner::RunPointStep` (184 B),
`ChainRunner::ProbeBuild` (352 B) and `ChainRunner::ServeFromCabin`
(336 B) - GD-S0's four with no `co_await`, less the base `BuildRun::Drain`,
which is virtual, whose override `IndexBuildRun::Drain` suspends, and which
keeps its frame. `archive/gd/s1/frames.json`.

## Archive

`bench/v3.6.2/archive/gd/s1/`: `sites.json`, `tables.md`, `frames.json`,
`run.log` (the head); `cut-a/` (the same at `6df38c0f0`, one core);
`compare.py` and `compare.md` (§A to §C, computed from the three
`sites.json` files - GD-S0's is `archive/gd/s0/sites.json`).
