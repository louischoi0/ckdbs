# Goal run G1796951689472 - a checkpoint run's steps over nine tenths of the spread, C01 and C02

## Stamp

| | |
|---|---|
| Commit measured | Binary **B**: `e49dd66b2` (`v3.7.2-6-ge49dd66b2`), worktree `goal-1796863935153-r5` - the steps' span is `spread_ns - spread_ns / 10`. Binary **A**: `edb431570` (`v3.7.2-5-gedb431570`), the commit before it - the half, with the run line's `publish_pages` field. The two differ by the one span and its texts |
| Build | `build-release`, `cmake -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket`, target `kds_server`, GNU 16.2.1; A `sha256:f5749e25baa32dc3...`, B `sha256:fe4fcd03a702690e...` |
| Method | The host's NVMe as it is after **90 s of idle following the base's restore** (the harness's `--idle 90`), the harness's own 2 s probe recorded per cell and not gated on: of the operator's named methods this is `DEV-ASIS` with an idle, **adopted under the auto gate** (no operator answered the run). **60 s ramp-up + 180 s measured, one rep a cell**, two pairs a scenario in the order A B / B A (C01) and B A / A B (C02). A figure here is compared only with figures of this method; by `DEV-ASIS`'s own rule nothing is read across cells except what both orders agree on, and what is a ratio inside one cell |
| Harness | goal run G1796950862829's copy of `db-perf-archive`'s harness (archive checkout at `1edfe08` when this run read it; the copy's own commit is unrecorded, the harness logs "uncommitted"), with `patch_run.py`'s three changes (runs beside the copy, `base_of`, `base_any_binary`); config `KDS-v3.7.0-JA` (the archive's `KDS-v3.7.0-AA` settings: `cores = 8`, `buffer_pool_frames = 131072`, `checkpoint_interval_ms = 15000`, `checkpoint_spread_percent = 90`, `checkpoint_backlog = datasync`, `checkpoint_backlog_pages = 128`, `checkpoint_publish = needed`), the binary per cell by `--binary`; driver `oltpc`, `templates = only-dlw`, 16 terminals; server on CPUs 0-7, driver 8-11, collector 12 |
| Scenarios | C01: 10 warehouses, 16 terminals. C02: 1 warehouse, 16 terminals |
| Lock | every cell under `mlock measure`, every build and the suite under `mlock build`; no wait for the lock (0 to 1 s, `lockwait.txt`) |
| Date | 2026-12-11, 10:37 to 11:24 (KST) for the eight cells |
| Waits | the engine's `sys.wait_stats` deltas over the measured window, as the harness's collector reads them at the window's two ends. **ASH sampling of the last cell: not executed** |

The config is run 3's `KDS-v3.7.0-JA`
(`bench/v3.7.0/archive/goal-g1796882317000-frame-latch-stripes-v3.7.0-9-g0ec3b1a3d/KDS-v3.7.0-JA.json`)
with this run's paths; each cell's `settings.json` is the `kds.conf` it ran. Raw output and the scripts:
`bench/v3.7.2/archive/goal-g1796951689472-steps-share-v3.7.2-6-ge49dd66b2/`
(`raw/<cell>/checkpoint-runs.log` holds each cell's `[checkpoint] run:`
lines; `tables.md` the tables below; `runs_2.jsonl` what they were made
from). A cell's column head is `<scenario> <arm> <start>`, the start being
the run directory's name in the host's zone (UTC-5): `203747` is 10:37
(KST).

## What was read

**At C01 the commits booked while a checkpoint run writes pages rise 2.3
times and the window gains; at C02 the two arms book the same share of
their outside rate, and no regression is shown.**

- **C01, two pairs.** 54,965 and 51,200 NOPM with the steps over nine
  tenths against 50,428 and 44,657 with the half: **+9.0 % and +14.7 %
  pair by pair, +11.7 % on the means (53,083 against 47,543)**, the gain
  holding in both orders (pair 1's B cell started on a device the probe
  read slow, 11,838 syncs in 2 s against A's 27,317; pair 2's A cell on
  15,560 against B's 23,129). Both B cells are above both A cells. What
  does not move with the device moves by more: commits inside a run
  **1,717 and 1,689 a second against 751 and 707**; a commit's sync inside
  a run 9.05 and 9.15 ms against 21.75 and 22.61; a log sync beside a
  data sync 8.62 and 8.82 ms against 14.9 and 17.45; the window's commits
  over the rate outside a run 0.673 and 0.674 against 0.596 and 0.555.
- **C01's tails fall or hold.** NewOrder p99 90.7 and 106.2 ms against
  113.0 and 158.6; Payment p99 56.0 and 60.6 against 65.2 and 84.2;
  Delivery p99 97.3 and 117.4 against 132.7 and 183.4. p99.9 is inside
  the two arms' spans except Delivery's 1,392 ms in the second B cell
  (623 in the first; the A cells 623 and 1,103) and OrderStatus's 542 and
  534 ms against 284 and 506.
- **C02, two pairs.** 83,409 and 113,463 NOPM against 89,581 and 82,975:
  -6.9 % in the pair whose B cell started on the slower device (6,680
  syncs against 9,447) and +36.7 % in the pair whose B cell started on a
  rested one (22,740 against 12,066). **The two B cells are 36 % apart on
  one binary, so no gain is claimed at C02.** Inside a cell the arms read
  the same: the window's commits over the rate outside a run are 0.778
  and 0.785 against 0.776 and 0.781 - a run is 1.8 times as long (82 and
  81 % of the window against 46 %) and books commits at 0.74 of the
  outside rate where the half booked 0.48 and 0.55. p99: the slow-device B cell reads Payment 36.1 ms against 35.2 and
  35.1 (+0.9 ms) and every other type at or below the base; the rested B
  cell reads every type 7 to 14 ms below (NewOrder 36.4 and 25.4 ms
  against 39.8 and 38.6); p99.9 is
  inside the base's span but for Delivery's 430 ms in the slow-device B
  cell (the A cells 342 and 382).
- **The publish needs no half.** `publish_pages` reads at most 38 pages a
  run at C01 and 6 at C02, of 38,800 to 50,400 and 21,400 to 25,400
  snapshot pages (H3 of WAL-AF-004 holds by three orders of magnitude);
  the tenth left to it is 1,350 ms at this spread.
- **No run outlasts its period (H4).** 0 lost ticks and 0 runs over 15 s
  in all eight cells; a B run's wall time is 12.2 to 12.4 s at its median
  and 13.7 s at most (one run of 43 passed the spread's 13.5 s). The
  publish's data sync parks 1 to 14 ms at its median and 32 ms at most
  under B, where the half read up to 2,028 ms at C01 and 581 ms at C02.
- **What it costs.** `publish_left` - the dirty pages a publish leaves to
  the next run - is 34,000 at C01 against 9,200 to 10,100 and 19,300 to
  20,600 at C02 against 10,600 to 11,600: a run that ends later leaves
  more pages changed since its begin record. The anchor is published at
  about 12.2 s into the period where it was at about 7 s, so that much
  more log is kept and replayed; the spread's end, the latest the anchor
  could already be, is where it was.
- **Insight.** At C01 a run under the half was not holding its line: it
  parked for pace 13 to 23 % of its length and on the log 49 to 66 %, the
  page writes lengthening the log's syncs and the longer syncs holding the
  next step. Over nine tenths it parks for pace 59 to 63 % and on the log
  30 to 33 %: it holds its line and the log's sync beside it is 8.7 ms
  where it was 15 to 17. C01 still books 1,700 commits a second inside a
  run against 2,700 to 2,900 outside, for 80 % of the window; that gap is
  what is left of this lever.

**Against the engine's own previous number**: the A cell of each pair.
Beside them, not in the comparison: goal run G1796950862829's one base
cell of the same sources from another build tree read 73,629 NOPM at C01
ten minutes before this run began (rested probe, commits inside a run
1,383 a second against 4,101 outside), and this run's first base cell,
which the harness discarded for foreign CPU (the runner's push hook ran
the suite outside the lock), read 54,461 (915 against 3,237). The base's
C01 cells therefore span 44,657 to 73,629 on one source, and the gain
above is stated as pairs, not finer. PostgreSQL's published cases
(`DBC01-PGS-17.12-AA` 79,159, 82,015, 69,683 NOPM at archive `1edfe08`)
are a 600 s method and are not set beside these.

## Not read

- The archive's method (120 s + 600 s, three reps): not run, over the
  run's time.
- A tail other than a tenth, and the order's four fifths: not run.
- The default spread (50) and any other period: not run.
- C03, C04, `cores = 2`: not run. Server CPU a transaction is in the
  table (421 to 435 us at C02, 526 to 532 at C01, both arms).
- Recovery time after a kill: not run; the change moves no record and no
  order of writes.

## Suite

Debug build of `e49dd66b2`, `ctest -j4 -LE bs-nightly` (the push gate's
range): **6,200 passed, 2 skipped (`CatalogPageCeilingTest`, two cells),
1 failed of 6,203** -
`DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
the cell recorded as failing at the base in
`docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`.
The documents changed after the run are not build inputs.

## Tables

| cell | arm | start (UTC-5) | probe syncs/2 s | TPS | NOPM | CPU us/tx | wal_flush us/tx | lock us/tx | dev write ms | aborts | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| DBC01 | A | 20261210-203747 | 27317 | 1864 | 50428 | 530 | 8029.2 | 14.8 | 26.16 | 0 | 0 | True |
| DBC01 | B | 20261210-204335 | 11838 | 2029 | 54965 | 526 | 7445.1 | 11.9 | 20.23 | 0 | 0 | True |
| DBC02 | B | 20261210-204926 | 6680 | 3091 | 83409 | 435 | 4422.9 | 383.5 | 13.07 | 4 | 0 | True |
| DBC02 | A | 20261210-205513 | 9447 | 3320 | 89581 | 423 | 4074.6 | 372.0 | 12.39 | 0 | 0 | True |
| DBC01 | B | 20261210-210059 | 23129 | 1891 | 51200 | 526 | 8133.3 | 12.5 | 23.53 | 0 | 0 | True |
| DBC01 | A | 20261210-210645 | 15560 | 1650 | 44657 | 532 | 9313.1 | 12.7 | 29.76 | 0 | 0 | True |
| DBC02 | A | 20261210-211233 | 12066 | 3075 | 82975 | 428 | 4465.0 | 375.6 | 10.83 | 4 | 0 | True |
| DBC02 | B | 20261210-211821 | 22740 | 4206 | 113463 | 421 | 2978.1 | 400.5 | 8.66 | 6 | 0 | True |

| cell | arm | start | type | p50 ms | p90 ms | p99 ms | p99.9 ms |
|---|---|---|---|---|---|---|---|
| DBC01 | A | 203747 | new_order | 2.98 | 17.77 | 113.0 | 581 |
| DBC01 | A | 203747 | payment | 1.05 | 14.51 | 65.2 | 317 |
| DBC01 | A | 203747 | order_status | 1.04 | 14.61 | 67.1 | 284 |
| DBC01 | A | 203747 | delivery | 4.67 | 18.79 | 132.7 | 623 |
| DBC01 | A | 203747 | stock_level | 1.03 | 14.41 | 63.0 | 306 |
| DBC01 | B | 204335 | new_order | 2.75 | 18.56 | 90.7 | 548 |
| DBC01 | B | 204335 | payment | 1.03 | 14.50 | 56.0 | 405 |
| DBC01 | B | 204335 | order_status | 1.02 | 14.48 | 56.5 | 542 |
| DBC01 | B | 204335 | delivery | 3.48 | 22.07 | 97.3 | 623 |
| DBC01 | B | 204335 | stock_level | 1.02 | 14.37 | 55.2 | 248 |
| DBC02 | B | 204926 | new_order | 1.98 | 15.23 | 36.4 | 205 |
| DBC02 | B | 204926 | payment | 1.95 | 15.16 | 36.1 | 246 |
| DBC02 | B | 204926 | order_status | 1.00 | 10.80 | 24.4 | 117 |
| DBC02 | B | 204926 | delivery | 2.02 | 15.42 | 38.5 | 430 |
| DBC02 | B | 204926 | stock_level | 0.99 | 4.17 | 24.1 | 83 |
| DBC02 | A | 205513 | new_order | 1.98 | 15.07 | 39.8 | 189 |
| DBC02 | A | 205513 | payment | 1.94 | 14.73 | 35.2 | 306 |
| DBC02 | A | 205513 | order_status | 1.00 | 5.27 | 24.9 | 96 |
| DBC02 | A | 205513 | delivery | 2.01 | 15.30 | 41.3 | 342 |
| DBC02 | A | 205513 | stock_level | 0.99 | 3.68 | 24.2 | 108 |
| DBC01 | B | 210059 | new_order | 2.79 | 18.17 | 106.2 | 608 |
| DBC01 | B | 210059 | payment | 1.03 | 14.53 | 60.6 | 442 |
| DBC01 | B | 210059 | order_status | 1.03 | 14.58 | 68.6 | 534 |
| DBC01 | B | 210059 | delivery | 3.72 | 19.58 | 117.4 | 1392 |
| DBC01 | B | 210059 | stock_level | 1.02 | 14.41 | 54.6 | 450 |
| DBC01 | A | 210645 | new_order | 2.74 | 18.03 | 158.6 | 636 |
| DBC01 | A | 210645 | payment | 1.03 | 14.60 | 84.2 | 530 |
| DBC01 | A | 210645 | order_status | 1.02 | 14.49 | 80.1 | 506 |
| DBC01 | A | 210645 | delivery | 3.55 | 18.62 | 183.4 | 1103 |
| DBC01 | A | 210645 | stock_level | 1.02 | 14.50 | 84.2 | 506 |
| DBC02 | A | 211233 | new_order | 1.98 | 15.30 | 38.6 | 254 |
| DBC02 | A | 211233 | payment | 1.94 | 15.20 | 35.1 | 232 |
| DBC02 | A | 211233 | order_status | 1.00 | 11.88 | 24.6 | 120 |
| DBC02 | A | 211233 | delivery | 2.01 | 15.44 | 38.5 | 382 |
| DBC02 | A | 211233 | stock_level | 0.99 | 9.27 | 24.5 | 95 |
| DBC02 | B | 211821 | new_order | 1.96 | 12.80 | 25.4 | 192 |
| DBC02 | B | 211821 | payment | 1.93 | 11.68 | 24.3 | 179 |
| DBC02 | B | 211821 | order_status | 0.99 | 2.71 | 17.8 | 49 |
| DBC02 | B | 211821 | delivery | 1.99 | 14.69 | 26.7 | 281 |
| DBC02 | B | 211821 | stock_level | 0.99 | 2.22 | 17.4 | 39 |

| | DBC01 A 203747 | DBC01 B 204335 | DBC02 B 204926 | DBC02 A 205513 | DBC01 B 210059 | DBC01 A 210645 | DBC02 A 211233 | DBC02 B 211821 |
|---|---|---|---|---|---|---|---|---|
| runs in window | 11 | 11 | 11 | 11 | 10 | 10 | 11 | 11 |
| runs started | 11 | 11 | 11 | 11 | 10 | 11 | 11 | 11 |
| lost ticks (H4) | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| runs over 13.5 s | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 |
| runs over 15 s | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| run wall ms min/p50/p90/max | 6819 / 7307 / 9188 / 9260 | 12162 / 12352 / 12880 / 13678 | 12152 / 12170 / 13406 / 13495 | 6756 / 6777 / 7612 / 7900 | 12170 / 12208 / 12432 / 13396 | 6785 / 7310 / 9904 / 11121 | 6759 / 6824 / 7263 / 7505 | 12132 / 12160 / 12338 / 12432 |
| snapshot pages p50 | 47718 | 50430 | 21407 | 25145 | 45246 | 38836 | 25383 | 24440 |
| publish_pages p50/max | 2 / 19 | 1 / 38 | 0 / 3 | 1 / 5 | 4 / 14 | 1 / 27 | 0 / 5 | 1 / 6 |
| publish_left p50 | 10088 | 34185 | 19331 | 10640 | 34010 | 9235 | 11586 | 20615 |
| pace park % of run | 23.4 | 62.7 | 89.2 | 73.6 | 58.8 | 13.5 | 75.2 | 83.8 |
| log park % of run | 49.0 | 30.0 | 4.8 | 21.0 | 33.3 | 65.7 | 18.2 | 12.4 |
| gate parks p50 | 99 | 102 | 62 | 79 | 93 | 107 | 79 | 63 |
| ms a log park | 40.23 | 34.81 | 24.36 | 19.21 | 37.94 | 51.73 | 16.19 | 20.47 |
| data park ms p50/max | 23 / 2028 | 14 / 32 | 14 / 17 | 2 / 335 | 10 / 20 | 15 / 1479 | 2 / 581 | 1 / 14 |
| log sync beside data ms | 14.9 | 8.62 | 4.76 | 5.4 | 8.82 | 17.45 | 5.19 | 2.89 |
| log syncs beside data a run | 467 | 1038 | 1189 | 975 | 1077 | 429 | 1005 | 1594 |
| commit sync ms in run | 21.75 | 9.05 | 4.7 | 7.24 | 9.15 | 22.61 | 6.85 | 3.25 |
| window inside a run % | 54.8 | 82.8 | 81.9 | 45.8 | 78.6 | 57.8 | 46.2 | 80.6 |
| commits/s in run | 751 | 1717 | 2918 | 2034 | 1689 | 707 | 2148 | 3899 |
| commits/s outside | 2975 | 2881 | 3926 | 4228 | 2682 | 2832 | 3892 | 5298 |
| commits/s window | 1772 | 1938 | 3054 | 3279 | 1809 | 1572 | 3041 | 4157 |

| wait, us a transaction | DBC01 A 203747 | DBC01 B 204335 | DBC02 B 204926 | DBC02 A 205513 | DBC01 B 210059 | DBC01 A 210645 | DBC02 A 211233 | DBC02 B 211821 |
|---|---|---|---|---|---|---|---|---|
| app.lock_wait | 14.8 | 11.9 | 383.5 | 372.0 | 12.5 | 12.7 | 375.6 | 400.5 |
| commit.wal_flush | 8029.2 | 7445.1 | 4422.9 | 4074.6 | 8133.3 | 9313.1 | 4465.0 | 2978.1 |
| cpu.on_cpu | 424.8 | 403.7 | 334.4 | 326.2 | 404.9 | 417.3 | 327.4 | 332.0 |
| io.page_read | 139.3 | 61.3 | - | - | 51.3 | 70.2 | - | - |
| io.var_heap_read | 19.8 | 9.4 | - | - | 10.2 | 13.5 | - | - |
| sched.run_queue | 70.0 | 58.1 | 29.5 | 28.4 | 51.9 | 63.5 | 28.2 | 26.5 |
| sysio.checkpoint | 72.2 | 33.4 | 6.4 | 7.4 | 25.5 | 52.8 | 8.1 | - |
| sysio.wal_write | 144.6 | 108.4 | 36.8 | 29.9 | 161.6 | 228.7 | 30.3 | 21.7 |
| w3 sync wait, us a commit | 2880.1 | 2754.4 | 1960.2 | 1841.3 | 3012.2 | 3468.0 | 1981.2 | 1424.8 |
| w4 sync, us a commit | 4946.0 | 4703.9 | 2474.8 | 2242.2 | 5054.4 | 5870.3 | 2489.2 | 1555.1 |
| log KB a commit | 11.94 | 11.07 | 6.35 | 6.56 | 11.13 | 11.91 | 6.62 | 6.13 |
| log MB | 4008 | 4043 | 3530 | 3917 | 3787 | 3536 | 3667 | 4642 |
| page image MB | 247 | 278 | 104 | 126 | 260 | 240 | 122 | 119 |
| device MiB/s written | 58.1 | 60.1 | 41.1 | 46.3 | 58.2 | 52.9 | 44.2 | 54.4 |

### Beside the pairs: the discarded base cell (foreign CPU 0.54 cores) and goal run G1796950862829's base cell

| cell | arm | start (UTC-5) | probe syncs/2 s | TPS | NOPM | CPU us/tx | wal_flush us/tx | lock us/tx | dev write ms | aborts | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| DBC01 | Adisc | 20261210-201927 | 26977 | 2013 | 54461 | 524 | 7481.5 | 12.9 | 21.59 | 0 | 0 | True |
| DBC01 | A1run4 | 20261210-200712 | 26304 | 2719 | 73629 | 507 | 5325.8 | 15.4 | 17.84 | 1 | 0 | True |

| cell | arm | start | type | p50 ms | p90 ms | p99 ms | p99.9 ms |
|---|---|---|---|---|---|---|---|
| DBC01 | Adisc | 201927 | new_order | 2.85 | 17.20 | 113.0 | 601 |
| DBC01 | Adisc | 201927 | payment | 1.05 | 14.26 | 63.8 | 325 |
| DBC01 | Adisc | 201927 | order_status | 1.04 | 14.28 | 73.4 | 414 |
| DBC01 | Adisc | 201927 | delivery | 4.01 | 17.95 | 127.5 | 1077 |
| DBC01 | Adisc | 201927 | stock_level | 1.03 | 14.10 | 56.1 | 268 |
| DBC01 | A1run4 | 200712 | new_order | 2.08 | 15.64 | 76.7 | 542 |
| DBC01 | A1run4 | 200712 | payment | 1.02 | 13.61 | 41.6 | 328 |
| DBC01 | A1run4 | 200712 | order_status | 1.02 | 13.14 | 39.2 | 309 |
| DBC01 | A1run4 | 200712 | delivery | 2.93 | 16.66 | 78.9 | 554 |
| DBC01 | A1run4 | 200712 | stock_level | 1.01 | 11.91 | 36.4 | 236 |

| | DBC01 Adisc 201927 | DBC01 A1run4 200712 |
|---|---|---|
| runs in window | 11 | 11 |
| runs started | 12 | 12 |
| lost ticks (H4) | 0 | 0 |
| runs over 13.5 s | 1 | 0 |
| runs over 15 s | 0 | 0 |
| run wall ms min/p50/p90/max | 6774 / 7987 / 10128 / 14955 | 6774 / 6847 / 10750 / 13225 |
| snapshot pages p50 | 52251 | 57835 |
| publish_pages p50/max | 1 / 24 | 5 / 13 |
| publish_left p50 | 13348 | 21739 |
| pace park % of run | 21.2 | 41.6 |
| log park % of run | 63.9 | 41.3 |
| gate parks p50 | 109 | 103 |
| ms a log park | 45.75 | 41.1 |
| data park ms p50/max | 22 / 4399 | 12 / 54 |
| log sync beside data ms | 12.05 | 8.47 |
| log syncs beside data a run | 622 | 833 |
| commit sync ms in run | 17.68 | 11.11 |
| window inside a run % | 57.7 | 54.4 |
| commits/s in run | 915 | 1383 |
| commits/s outside | 3237 | 4101 |
| commits/s window | 1910 | 2608 |

| wait, us a transaction | DBC01 Adisc 201927 | DBC01 A1run4 200712 |
|---|---|---|
| app.lock_wait | 12.9 | 15.4 |
| commit.wal_flush | 7481.5 | 5325.8 |
| cpu.on_cpu | 416.8 | 411.5 |
| io.page_read | 85.4 | 58.2 |
| io.var_heap_read | 14.0 | 9.6 |
| sched.run_queue | 59.4 | 54.0 |
| sysio.checkpoint | 54.4 | 32.9 |
| sysio.wal_write | 152.5 | 100.4 |
| w3 sync wait, us a commit | 2737.2 | 2017.0 |
| w4 sync, us a commit | 4745.2 | 3223.1 |
| log KB a commit | 11.57 | 10.72 |
| log MB | 4192 | 5248 |
| page image MB | 271 | 379 |
| device MiB/s written | 59.8 | 75.6 |
