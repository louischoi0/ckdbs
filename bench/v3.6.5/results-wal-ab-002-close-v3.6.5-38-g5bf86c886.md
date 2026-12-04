# WAL-AB-002's close: the overhead A/B, the opening commit against the closing build inputs, under `DEV-TMPFS`

[measured] **The default build costs what it cost at the opening.**
Server CPU an operation reads **346 to 353 µs at the close and 348 to
351 µs at the opening**. The rate reads **8,726 to 9,117 tps against
8,921 to 9,028**. Each arm has three cells at 4 cores. The two ranges
overlap on both measures, so no move is read (R6). The pool's option is
off in both arms. What the milestone changed in that build is the file
device's take order and read path, which a pool-off build does not run,
and `SHOW META`'s pool block printed on every core.

## Stamp

| row | value |
|---|---|
| **Method** | **`DEV-TMPFS`**: the log on `/dev/shm` (tmpfs), made new for each cell and removed after it; the data file on disk under the run's directory (`~/bench-runs/wal-ab-002/s4/run`, XFS on `nvme0n1`). It reads server CPU an operation with no device in the log's path. **Nothing here is comparable with S3's `DEV-GATED` figures or with any `DEV-FIXED` one** (R6). The method is CLA's choice for the close's overhead measurement, adopted under auto gate (runner run 1796340631473): `DEV-FIXED` cannot run in the runner's session, and `DEV-GATED`'s 90 s rest per cell does not fit the time left in the milestone's budget |
| Opening | `4dae55e9e` (`v3.6.5-31-g4dae55e9e`, where `wf-wal-ab-002` was cut; S0 and S1 changed no build input). Built from `git archive` into `~/bench-runs/wal-ab-002/s4/src-o`, Release, with frame pointers, `KDS_WAL_SEGMENT_POOL` OFF, and no tests or sim (S3's recipe) |
| Closing | the build inputs of `7c5b194c4` (S2). S3 and S4 change `bench/`, `docs/` and `instructions/` only. The binary is S3's `bin-a` (pool OFF, the default), the same recipe |
| Described as | `v3.6.5-38-g5bf86c886`, the work branch's head when the cells ran; its build inputs are `7c5b194c4`'s |
| eqbench | WAL-AB-001-S4's copy (sha256 `cda601dd...`), the same in both arms |
| Cell | GE's `cell.sh`, unmodified: scenario 5, `group`, 32 terminals, 8 warehouses, a 30 s window, 4 cores (the server on CPUs 0-3, the harness on 16-23), `ash_interval_ms = 100`. Order: O C O C, then C O, so the order is turned for the third pair |
| Lock | `mlock measure`, taken at once both times, with no wait (the archive's `mlock.log` is empty; `progress` reads the two passes' starts as 23:31:13 and 23:35:23 UTC). Cells ran 23:31:52 to 23:37:01 UTC |
| Cut | 1, 2 and 8 cores; `strict` and `relaxed`. Each was cut to fit the milestone's 80-minute budget, of which S2 and S3 alone spent 59 minutes (the order's §9: 37 and 22) |
| Archive | `bench/v3.6.5/archive/wal-ab-002-close-v3.6.5-38-g5bf86c886/` (the cells, `progress`, `gesumm.md`, `binaries-sha256.txt`, the launcher) |

## Latency and rate (eqbench, the mix)

| cell | arm | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an op | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|
| o1 | opening | 8,994 tps | 0.09 ms | 1.43 ms | 3.04 ms | 8.26 ms | 11.64 ms | 33.88 ms | 351 µs | 0 | 5 of 5 |
| c1 | closing | 9,006 tps | 0.09 ms | 1.41 ms | 3.00 ms | 8.31 ms | 11.83 ms | 41.80 ms | 348 µs | 0 | 5 of 5 |
| o2 | opening | 9,028 tps | 0.09 ms | 1.41 ms | 3.01 ms | 8.30 ms | 11.74 ms | 36.70 ms | 348 µs | 0 | 5 of 5 |
| c2 | closing | 8,726 tps | 0.07 ms | 1.32 ms | 2.72 ms | 9.93 ms | 13.73 ms | 31.71 ms | 353 µs | 0 | 5 of 5 |
| c3 | closing | 9,117 tps | 0.09 ms | 1.40 ms | 2.96 ms | 8.29 ms | 11.66 ms | 34.52 ms | 346 µs | 0 | 5 of 5 |
| o3 | opening | 8,921 tps | 0.08 ms | 1.33 ms | 2.77 ms | 9.42 ms | 13.11 ms | 37.45 ms | 350 µs | 0 | 5 of 5 |

- **Server CPU an operation**: opening [348, 351], closing [346, 353].
  The ranges overlap, and the closing span (2.0 %) is wider than the
  opening's (0.9 %).
- **Rate**: opening [8,921, 9,028], closing [8,726, 9,117]. The ranges
  overlap, and the closing span is 4.5 %. c2 is the lowest cell. Its p50
  is 2.72 ms against 3.00 to 3.04 in o1, c1, o2 and c3, and its p95 is
  9.93 ms against 8.26 to 8.31 in those four. o3, an opening cell, shows
  the same shape (p50 2.77 ms, p95 9.42 ms). That shape appears in both
  arms, so it is not attributed to an arm.

## Waits (last run of each arm: c3 closing, o3 opening; every cell ran with `ash_interval_ms = 100`)

| cell | `w3_sync_wait` a commit | `w4_sync` a commit | `w1`+`w2`+`w5` a commit | `commit.wal_flush` an op | `sched.run_queue` an op | `app.lock_wait` an op | log sync, mean | log syncs ≥ 8.2 ms | rolls |
|---|---|---|---|---|---|---|---|---|---|
| o1 | 23 µs | 1 µs | 69 µs | 85 µs | 947 µs | 703 µs | 1 µs | 0 | 22 |
| c1 | 22 µs | 1 µs | 69 µs | 84 µs | 944 µs | 716 µs | 1 µs | 0 | 22 |
| o2 | 23 µs | 1 µs | 69 µs | 85 µs | 940 µs | 713 µs | 1 µs | 0 | 22 |
| c2 | 20 µs | 1 µs | 66 µs | 79 µs | 964 µs | 788 µs | 1 µs | 0 | 22 |
| c3 | 23 µs | 1 µs | 68 µs | 84 µs | 931 µs | 702 µs | 1 µs | 0 | 23 |
| o3 | 22 µs | 1 µs | 67 µs | 82 µs | 952 µs | 735 µs | 1 µs | 0 | 22 |

In every cell the wait is on the run queue and on locks, not on the log.
The log sync is 1 µs on tmpfs, and no log sync is 8.2 ms or longer. The
cells' `window.json` files (ASH by core, state, event and class) are in
the archive. This table is from `gesumm.md`'s wait events and spans.

## What this does not read

- The pool's option on: B' is not the default, and its cost was read in
  S3 under `DEV-GATED` (346 µs against A's 345 to 350, one cell).
- Any device cost, by the method's definition.
- One core (H8), and 2 and 8 cores.
