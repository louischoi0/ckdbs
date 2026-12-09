# Goal run G1796830201026: overhead A/B of five quiet-wrong cures, `v3.7.0-3-g0d181e12e` against `v3.7.0-12-g51ab2e3ec`

## Stamp

| | |
|---|---|
| **Written** | 2026-12-09 16:45 UTC, by CLA |
| **A (base)** | `0d181e12e`, `v3.7.0-3-g0d181e12e` (`dev` as the run's branch was cut) |
| **B (tip)** | `51ab2e3ec`, `v3.7.0-12-g51ab2e3ec`: BUG-001's cell, the KG-158 revert, the KG-534 debug audit, KG-458's wait, KG-051's seqlock, KG-378's departure admission. `5dd9888dc` above it changes documents only |
| **Method** | `DEV-TMPFS`: the log on `/dev/shm`, the data file on the host's NVMe (XFS). No device is in the commit path, so this reads the engine's own cost and nothing about a drive |
| **Build** | `build-release` (`-DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF -DKDS_WAL_SEGMENT_POOL=ON`), each arm from `git archive` of its commit |
| **Driver** | the perf archive's `oltpc` (`db-perf-archive` at `6c089f8`), `--templates mixed`, 16 terminals, 30 s ramp-up, 90 s measured; case parameters of `KDS-0029.json` (`cores = 8`, `durability = group`, `buffer_pool_frames = 131072`, `checkpoint_publish = needed`) |
| **Cases** | C01 (W = 10, baseline mix), C02 (W = 1, high contention). C03 and C04 were not run |
| **Pinning** | server CPUs 0-7, driver 8-11, collector 12 |
| **Order** | interleaved: rep 1 AB, rep 2 BA, rep 3 AB, rep 4 BA; reps 3 and 4 are C01 only |
| **Lock** | every cell ran under `mlock measure`; neither batch waited for the lock (first cell 16:13:03 UTC, the second batch 16:32:25 UTC) |
| **Host** | load average 3.1 to 5.8 at the cells' starts, three other projects' `kds_server`s running throughout, no compiler |
| **Raw** | `~/bench-runs/g1796830201026/` (`runs/<case>-<arm>-r<n>/`, `summary.json`, `progress.txt`, `watchdog.txt`), outside the tree |
| **Budget** | 30 minutes of cells in two batches (20 and 10), over the 25-minute stage budget by the second batch, which was added to read C01's rep 2 |

## Result

**No measured loss.** C02 reads +0.7 % in mean NOPM. C01 reads -1.1 % in
mean and -0.6 % in median over four reps, with the per-rep delta at +0.3,
-8.3, -0.6 and +4.3 % and the base arm's own four reps spanning 14 %
(119,733 to 136,484). Neither delta separates from the spread.

| case | arm | NOPM per rep | mean | median | B/A (mean) | server CPU/tx, us, per rep |
|---|---|---|---|---|---|---|
| C01 | A | 126,713, 126,748, 136,484, 119,733 | 127,420 | 126,731 | | 1148, 1343, 1167, 1360 |
| C01 | B | 127,137, 116,231, 135,722, 124,899 | 125,997 | 126,018 | **-1.1 %** | 1132, 1462, 1062, 1398 |
| C02 | A | 220,672, 198,901 | 209,786 | 209,786 | | 508, 584 |
| C02 | B | 224,119, 198,301 | 211,210 | 211,210 | **+0.7 %** | 500, 576 |

Every consistency check passed in all 12 cells. Failed transactions: 1, in
A's C01 rep 3 (with 14 deadlock aborts there); 0 in every B cell.

## Latency by transaction type (ms, mean over the arm's reps)

The driver reports p50, p90, p95, p99, p99.9 and max; it does not report p0
or p25, so those rows are absent.

| case | type | arm | p50 | p90 | p99 | p99.9 | max |
|---|---|---|---|---|---|---|---|
| C01 | new_order | A | 3.850 | 10.652 | 36.547 | 131.31 | 13,385.3 |
| C01 | new_order | B | 3.818 | 10.658 | 38.203 | 134.27 | 15,462.2 |
| C01 | payment | A | 0.511 | 2.333 | 10.478 | 40.62 | 9,955.6 |
| C01 | payment | B | 0.518 | 2.280 | 10.413 | 42.40 | 11,822.8 |
| C01 | order_status | A | 0.909 | 4.748 | 25.305 | 85.07 | 13,406.8 |
| C01 | order_status | B | 0.853 | 4.475 | 24.715 | 77.23 | 392.4 |
| C01 | stock_level | A | 2.539 | 4.688 | 9.326 | 38.39 | 626.1 |
| C01 | stock_level | B | 2.468 | 4.592 | 9.697 | 45.95 | 311.4 |
| C01 | delivery (deferred queue) | A | 17,125.9 | 26,404.1 | 28,250.2 | 28,770.4 | 41,068.2 |
| C01 | delivery (deferred queue) | B | 16,601.8 | 26,573.3 | 28,049.5 | 28,401.1 | 36,366.9 |
| C02 | new_order | A | 1.188 | 2.704 | 5.302 | 8.79 | 176.1 |
| C02 | new_order | B | 1.178 | 2.683 | 5.305 | 9.20 | 218.6 |
| C02 | payment | A | 3.093 | 5.640 | 9.101 | 19.73 | 40.9 |
| C02 | payment | B | 3.070 | 5.620 | 9.096 | 19.45 | 222.8 |
| C02 | order_status | A | 0.165 | 0.632 | 1.812 | 6.51 | 32.1 |
| C02 | order_status | B | 0.164 | 0.637 | 1.836 | 5.54 | 36.1 |
| C02 | stock_level | A | 0.666 | 1.469 | 2.633 | 4.25 | 12.6 |
| C02 | stock_level | B | 0.655 | 1.437 | 2.588 | 4.12 | 24.2 |
| C02 | delivery (deferred queue) | A | 9.520 | 32.678 | 66.839 | 104.69 | 140.9 |
| C02 | delivery (deferred queue) | B | 8.715 | 29.651 | 72.401 | 119.96 | 171.1 |

C01's delivery is the driver's deferred queue: its seconds are queueing in
the driver, not a statement's latency, in both arms alike.

## Waits (ASH, 100 ms samples, rep 2 of each case)

| case | arm | cpu.on_cpu | commit.wal_flush | app.lock_wait | io.page_read | sysio.checkpoint |
|---|---|---|---|---|---|---|
| C01 | A | 57.2 % | 28.2 % | 8.4 % | 4.0 % | 2.2 % |
| C01 | B | 55.0 % | 29.8 % | 9.6 % | 4.0 % | 1.7 % |
| C02 | A | 13.0 % | 15.1 % | 71.8 % | 0.1 % | 0.1 % |
| C02 | B | 13.6 % | 14.8 % | 71.3 % | 0.1 % | 0.3 % |

Rep 4's C01 ASH was collected too and is in the raw directory, not read
here. The shares match across the arms: no cure moved time into a wait.
KG-458's park is booked as `commit.wal_flush`; this mix meets no duplicate
key, and the share did not move beyond a rep's difference.

## The clustered tree's refusal counters at eight cores (KG-056, KG-057)

Read from `sys.meta` after each of the first eight cells' windows (and
both arms of C01's rep 4):

| counter | every C01 cell | C02 A r1, B r1, B r2 | C02 A r2 |
|---|---|---|---|
| `contention_refused_btree_descend` | 0 | 0 | 0 |
| `contention_refused_btree_descend_stale_root` | 0 | 0 | 0 |
| `contention_refused_btree_lookup` | 0 | 0 | 1 |
| `contention_structural_reruns` | 0 | 0 | 1 |

The bounded re-descent refusal KG-057 names is not reached by this mix at
`cores = 8`: 0 of about 5.3 million committed transactions over the cells
read. One write lookup was refused in one cell and re-run inside the
engine (KG-056's shape), reaching no client. The scenario that saw KG-057
(eight sessions appending to fresh relations, `scenario0`/`scenario2`) was
not run, so its cause stays unestablished.

## Against this engine's previous number for the same shape

Goal run G1796779690596's pass 2 (`docs/goal-runs/G1796779690596.md`, the
same rig, method and driver, 2 reps): C01 120.4k and 121.5k mean NOPM at
`v3.6.28-4-g2582d73b4` and its tip; C02 198.9k and 199.4k. This run's base
reads 127.4k and 209.8k. The +5.8 % and +5.5 % sit inside C01's spread and
at the edge of C02's (its two reps here differ by 11 %), and the dataset
was loaded anew with a different binary, so no gain is claimed from it.
PostgreSQL's cases were not run and no figure is set beside them.

## What this says about the engine

None of the five cures sits on a path this mix takes often, and the A/B
shows it: the FK reverse check brackets only a walk that met an undecided
mover, the assertion admission is asked only for a departure of a negative
summed value, the durability wait only for a refusal off a held key, and
the audit compiles to nothing in Release. The measurement therefore bounds
the cures' cost on the scenario workload at "inside a 14 % rep spread" and
says nothing of their own paths, which are stated by reading in the
Submission: a duplicate-heavy cell for KG-458 and an FK-delete cell under
undo reuse for KG-051 were not built.

## What was cut

- C03 and C04, and `DEV-GATED`/`DEV-FIXED` runs: a device in the commit
  path would price KG-458's wait on a duplicate-heavy cell, which this mix
  does not have.
- C02's third and fourth reps.
- A cell on each cure's own path.
