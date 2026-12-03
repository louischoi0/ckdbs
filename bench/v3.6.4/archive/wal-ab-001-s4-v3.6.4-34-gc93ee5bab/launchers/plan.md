# WAL-AB-001-S4: the plan, written before any cell ran

Written 2026-12-03 by CLA in the session that built S3, on
`wal-ab-001-s2-wip`. The order's S4: "the pool on: scenario 5, `group`, 32
terminals, `cores` 1, 2, 4, 8, interleaved A/B with A/A, the device probed
before each group, the last run with ASH; `strict` and `relaxed` at 4
cores; the pool's counters. H4, H5, H7 answered."

## Arms

- **A**: the order's opening commit, `1c4edbfe8`, `kds_server` as S2's H3
  built it (`cmake -DCMAKE_BUILD_TYPE=Release`, `-O3 -DNDEBUG`).
- **B**: `c93ee5bab` (`v3.6.4-34-gc93ee5bab`), the same recipe with
  `-DKDS_WAL_SEGMENT_POOL=ON` (`build-pool/`, built before this plan).
  At one core B's mount does not pool (C4).
- eqbench: GF's copy, one file for both arms. Hashes:
  `binaries-sha256.txt`.

## The cell

GE's, unmodified (`bench/v3.6.2/archive/ge/cell.sh`): eqbench scenario 5,
`--seed 1`, 8 warehouses, 32 terminals, 50 alone operations a kind, 10 s
warm-up, a 30 s mix; the server on CPUs `0..cores-1`, the harness and every
reader on 16-23; `buffer_pool_frames = 262144`, `ash_interval_ms = 100` in
every cell, so every cell is its own last run and keeps its waits; a 1 Hz
sample of the span views and `sys.meta` (`gesample.py`, which keeps every
`wal_` field and so the pool's counts) and of the block device
(`devsample.py`). Beside it, new here: a 1 Hz count of `*.body` files in
the cell's `wal_dir`, its maximum kept (`<tag>.poolfiles`), for H7.

## Groups, in this order; the lone syncer's probe before each

| group | cores | durability | cells, in order |
|---|---|---|---|
| c1 | 1 | group | `c1-a1` A, `c1-b` B, `c1-a2` A |
| c2 | 2 | group | `c2-a1` A, `c2-b` B, `c2-a2` A |
| c4 | 4 | group | `c4-a1` A, `c4-b` B, `c4-a2` A |
| c8 | 8 | group | `c8-a1` A, `c8-b` B, `c8-a2` A |
| c4s | 4 | strict | `c4s-a` A, `c4s-b` B |
| c4r | 4 | relaxed | `c4r-a` A, `c4r-b` B |

16 cells at about 62 s, six probes of about 7 s.

## The budget, and what it already cuts

25 minutes a stage, building included (`CLAUDE.md`); no build is inside
it - both binaries existed. The pass is allowed 1,380 s; a cell that would
end past it is cut and named in `progress`, with every cell after it.
**Cut before the first cell, to fit**: every cell is run once (no second
round, so a B cell has no B/B spread and the A/A pair is one pair a core
count); `strict` and `relaxed` have no A/A pair; no `perf` cell.
A probe that reads a slow device waits 75 s once at most.

## How each hypothesis is read, fixed before the cells

- **H4** (4 and 8 cores, `group`): in B's window, log syncs in the
  histogram's bucket 18 and up (262 ms and over) - **held if 0** in
  `c4-b` and `c8-b` **and** the pool had handed out a body before the
  window's first sample or `wal_pool_built` did not move inside it; and
  `w3_sync_wait + w4_sync` of B outside the interval the two A cells
  span. **Refuted** by a sync of that class in a window where every body
  was a taken one, or by the spans inside the A/A interval. A window in
  which bodies were still being built is **not read either way** for the
  first clause, and is said so.
- **H5**: over B's window at 2, 4 and 8 cores, `wal_pool_built`'s delta
  against `wal_pool_taken`'s. **Held if built is under one in ten of the
  two together**; refuted otherwise. The counts at the window's start are
  given beside it: a 10 s warm-up may not have retired a segment.
- **H7**: `c1-b` - `wal_pool_pooled`, `_taken`, `_refused`, `_overflow`
  and `_held` all 0 in every sample and no `*.body` file seen; and
  `c1-b`'s rate and commit spans inside the interval `c1-a1` and `c1-a2`
  span, or outside it by less than that interval's own width. Refuted by
  a pool file, a moved count, or a cell outside that.
- **R8, `kMaxPooledBodies`**: `wal_pool_overflow` and the maximum of
  `wal_pool_held` by cell, reported; no value is proposed from one round.
- **R11**: every rate is given with the A/A interval beside it and no
  claim is made inside it.

One round a cell decides little: an interval of two cells is a floor on
the spread, not the spread. The results file says so where it reads a
hypothesis.
