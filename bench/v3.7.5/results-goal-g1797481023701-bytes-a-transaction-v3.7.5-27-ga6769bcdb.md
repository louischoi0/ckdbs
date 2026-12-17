# Goal run G1797481023701 - what a C01 transaction logs, and the undo page's image left out - C01, C02, PostgreSQL

## Stamp

| | |
|---|---|
| Commit measured | Binary **B**: `a6769bcdb` (`v3.7.5-27-ga6769bcdb`), worktree `goal-1796863935153-r9` - the recycled undo page logs no image. Binary **A**: `30c1845b4` (`v3.7.5-26-g30c1845b4`), `dev` when the run opened. Binary **census**: A with `census/census-spike.patch`, never committed |
| Build | `build-release`, `cmake -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket`, target `kds_server`. A `sha256:c4a09c81b04023d8...`, B `sha256:b1a9b6ad080d6d41...`, census `sha256:b11f02f99df00de6...`. B was built before its commit and describes itself `v3.7.5-26-g30c1845b4-dirty`; the server rebuilt at `a6769bcdb` has the same section sizes and the same instructions, addresses and immediates aside. A was built from a copy of the source in another directory |
| Method | **`DEV-ASIS` with an idle**: the host's NVMe, 30 s idle after the base's restore, the harness's 2 s probe recorded and not gated on; every cell 120 s + 600 s, arms crossed. The method, the idle and the number of cells are CLA's choice under the auto gate. The day's first cell is the census cell and is discarded as a rate |
| Harness | goal run G1797383496312's copy of `db-perf-archive`'s; `cores = 8`, `buffer_pool_frames = 131072` (1 GiB), `checkpoint_interval_ms = 15000`, `checkpoint_spread_percent = 90`, `disk_queue = ring`, `wal_sync_gap_us = 800`, templates `only-dlw` |
| PostgreSQL | 17.12, `DBC01-PGS-17.12-AD`: `shared_buffers` 1 GB, `max_wal_size` 1 GB, `synchronous_commit = on`, `full_page_writes` and `wal_compression` at their defaults, `track_wal_io_timing = on`, the same eight CPUs and 8 GiB limit |
| Scenarios | C01: 10 warehouses, 16 terminals. C02: 1 warehouse, 16 terminals |
| Lock | every cell under `mlock measure`; every build, the suite, the sweep and the kill check under `mlock build`. Waits: 840, 185 and 729 s in the first hour, 0 s from the first A/B cell on (`lockwait.txt`) |
| Date | 2026-12-17, 13:27 to 17:26 (KST). A cell's start below is the host's zone (UTC-5): `20261217-000740` is 14:07 (KST) |
| Waits | `sys.wait_stats` and `sys.commit_wait_spans` deltas over the window, us a transaction. **ASH sampling of the last cell: not executed** |
| Suite | at `a6769bcdb`, the hook's range (`-LE bs-nightly`), Debug: 0 failed of 6,274, 2 skipped, 2 disabled |

Raw output and scripts: `bench/v3.7.5/archive/goal-g1797481023701-bytes-a-transaction-v3.7.5-27-ga6769bcdb/`.

## What was read

**The undo page's image is gone and the log is 7 % shorter at C01 and 11 %
at C02. C01's rate does not move by more than the base's own cells differ,
and C02 does not regress. PostgreSQL, read the same day, is 52 % above the
engine at C01 and logs over twice its bytes.**

- **C01** (A B B A, then B A A B): A 89,599 / 88,599 / 87,506 / 90,956,
  B 93,355 / 93,418 / 89,546 / 88,249 NOPM. Means 89,165 against 91,142,
  **+2.2 %, inside A's spread of 3,449: no gain**. Log 10,114 -> 9,390 B a
  transaction (-7.2 %, every B cell below every A cell). The flush wait
  falls 170 us of 4,190, inside A's spread of 392. **The bytes fell and
  neither the rate nor the commit's wait moved.** The first two pairs alone
  read +4.8 % with both B cells above both A cells; the next two did not.
- **C02** (A B B A): A 110,400 / 113,044, B 119,490 / 122,291. Means +8.2 %,
  past A's spread of 2,644; 5.7 % between the nearest two. Log 6,507 -> 5,786 B
  (-11.1 %). **No regression. The gain is indicated and not established**: it
  is two pairs, as many as C01 had when it read +4.8 %.
- **Tails**: no p99 or p99.9 mean of B rises past A's spread, at C01 or C02.
  C01's new-order p99.9 falls 229 -> 208 ms, past the spread of 17.
- **The goal is not reached**: 1.4 times PostgreSQL's mean is 193,545 NOPM
  and B's C01 mean is 91,142, 34 % below PostgreSQL itself.

## The census

One C01 cell of binary census, its 600 s window: 2,075,658 transactions,
9,965 B of log each (`census/census-window.txt`).

| Record | Count a transaction | B a transaction | Share |
|---|---|---|---|
| Page images, packed (kind 35) | 1.205 | 5,051 B | 50.7 % |
| `DELTA_UPDATE_ROW` (45) | 10.893 | 2,221 B | 22.3 % |
| Splits, packed (37) | 0.106 | 843 B | 8.5 % |
| Undo appends, packed (41) | 10.785 | 690 B | 6.9 % |
| Kind 40, a packed row record | 5.238 | 440 B | 4.4 % |
| Kind 16 | 4.632 | 313 B | 3.1 % |
| Page images, verbatim (10) | 0.018 | 148 B | 1.5 % |
| All others, 14 kinds | - | 259 B | 2.6 % |

`PAD` is not counted by kind. Padding, segment headers and the difference
between the two ways of summing are at most about 0.9 % together.

**"Images are the largest" is confirmed**: 52 % with the verbatim ones.
The packed images by owner and by what made the frame owe one:

| Pages | After a checkpoint's copy | After a fault-in | After a writeback for room | Share of image bytes |
|---|---|---|---|---|
| `oc_stock` | 1,352 B | 602 B | 51 B | 39.7 % |
| `oc_customer` | 997 B | 790 B | 63 B | 36.6 % |
| Undo | 299 B | 359 B | 30 B | 13.6 % |
| Index leaves (owner 2) | 262 B | - | - | 5.2 % |
| `oc_order_line` | - | 204 B | - | 4.0 % |

- **Every undo image was wiped.** A recycled undo page is formatted by a
  `PAGE_INIT` logged directly behind its image, so redo lays 688 B a
  transaction and clears it. This is the piece the run took.
- **97.8 % of the image bytes** are of a page that already has a whole-page
  record inside the replay range. It is the upper bound on what leaving
  those images out could save, and is IO-AC-001 Q1's, the operator's.

## The change

`a6769bcdb`: the recycle fetches the page with `PageStore::GetForReformat`,
which logs no image; the `PAGE_INIT`'s stamp (`StampReformat`) pays the
debt. A whole-page record is still logged after every copy of the page and
before its next change, so what heals a torn page is unchanged in kind. No
record, page or superblock format changes; no setting, timer or background
activity is added.

## Every cell

NOPM; flush wait and spans in us a transaction; percentiles in ms as
new-order / payment / order-status / delivery / stock-level. `BW` is binary
B under `checkpoint_backlog = writeback`; `BN` is binary B on a base volume
copied whole in place of a reflink.

| Cell | Start | s | Probe | NOPM | Flush wait | `w3` | `w4` | `w4` beside data | p50 | p99 | p99.9 | Aborts | Failed | Checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| census-C1 | 20261216-232747 | 120+600 | 27,030 | 93,279 | 4042.0 | 1635.7 | 2413.5 | 1733.7 | 2.0 / 1.0 / 1.0 / 2.6 / 1.0 | 68.0 / 39.2 / 42.0 / 74.5 / 35.6 | 212.6 / 132.2 / 131.6 / 215.6 / 127.5 | 0 | 0 | ok |
| P1-C1-PG | 20261216-235249 | 120+600 | 27,159 | 141,978 | - | - | - | - | 1.8 / 0.6 / 0.2 / 6.9 / 0.6 | 43.8 / 34.5 / 1.0 / 68.3 / 1.2 | 86.6 / 87.8 / 154.5 / 110.8 / 1.7 | 0 | 0 | ok |
| A1-C1-A | 20261217-000740 | 120+600 | 21,096 | 89,599 | 3963.3 | 1583.0 | 2283.3 | 1562.0 | 2.1 / 1.0 / 1.0 / 2.7 / 1.0 | 66.7 / 39.9 / 40.4 / 66.5 / 36.0 | 224.1 / 157.7 / 150.7 / 227.6 / 150.3 | 0 | 0 | ok |
| A2-C1-B | 20261217-002031 | 120+600 | 27,278 | 93,355 | 3734.1 | 1513.5 | 2112.4 | 1487.6 | 2.1 / 1.0 / 1.0 / 2.6 / 1.0 | 66.3 / 38.6 / 42.2 / 66.8 / 36.8 | 206.5 / 141.3 / 163.4 / 211.6 / 148.4 | 0 | 0 | ok |
| P2-C1-PG | 20261217-003321 | 120+600 | 27,269 | 134,515 | - | - | - | - | 1.8 / 0.6 / 0.2 / 6.8 / 0.6 | 44.4 / 37.4 / 1.0 / 69.9 / 1.2 | 85.3 / 89.2 / 151.0 / 126.9 / 1.7 | 0 | 0 | ok |
| A3-C1-B | 20261217-004615 | 120+600 | 27,365 | 93,418 | 3816.8 | 1566.0 | 2178.7 | 1551.8 | 2.1 / 1.0 / 1.0 / 2.6 / 1.0 | 67.9 / 40.9 / 42.2 / 70.1 / 36.7 | 188.1 / 137.1 / 141.7 / 194.4 / 119.3 | 0 | 0 | ok |
| A4-C1-A | 20261217-005917 | 120+600 | 16,008 | 88,599 | 4280.3 | 1713.6 | 2557.3 | 1783.5 | 2.1 / 1.0 / 1.0 / 2.8 / 1.0 | 67.6 / 38.0 / 42.9 / 68.4 / 36.4 | 233.6 / 150.9 / 155.3 / 216.4 / 151.2 | 0 | 0 | ok |
| B1-C2-A | 20261217-011210 | 120+600 | 14,593 | 110,400 | 2776.8 | 1327.7 | 1357.9 | 814.2 | 1.9 / 1.9 / 1.0 / 2.0 / 1.0 | 35.6 / 34.8 / 22.0 / 35.2 / 21.1 | 70.8 / 60.9 / 44.5 / 60.4 / 40.4 | 22 | 0 | ok |
| B2-C2-B | 20261217-012514 | 120+600 | 15,301 | 119,490 | 2725.4 | 1350.8 | 1369.1 | 908.7 | 1.9 / 1.8 / 1.0 / 2.0 / 1.0 | 35.3 / 35.3 / 22.0 / 35.8 / 21.3 | 55.0 / 49.4 / 39.5 / 57.0 / 36.0 | 20 | 0 | ok |
| B3-C2-B | 20261217-013816 | 120+600 | 8,517 | 122,291 | 2630.3 | 1309.4 | 1316.7 | 860.7 | 1.9 / 1.8 / 1.0 / 2.0 / 1.0 | 33.3 / 32.7 / 21.2 / 35.4 / 20.9 | 62.3 / 55.0 / 38.7 / 66.2 / 37.8 | 24 | 0 | ok |
| B4-C2-A | 20261217-015123 | 120+600 | 16,725 | 113,044 | 2940.0 | 1449.0 | 1490.0 | 964.3 | 1.9 / 1.8 / 1.0 / 2.0 / 1.0 | 35.2 / 34.9 / 22.0 / 36.0 / 21.7 | 54.9 / 48.9 / 38.7 / 55.3 / 37.7 | 21 | 0 | ok |
| A5-C1-B | 20261217-020800 | 120+600 | 27,222 | 89,546 | 4230.2 | 1695.2 | 2496.4 | 1782.3 | 2.0 / 1.0 / 1.0 / 2.7 / 1.0 | 69.6 / 40.9 / 42.5 / 77.2 / 37.5 | 223.1 / 141.9 / 147.9 / 223.1 / 118.4 | 0 | 0 | ok |
| W1-C1-BW | 20261217-022055 | 120+600 | 21,276 | 91,183 | 4144.4 | 1662.2 | 2439.0 | 8.0 | 2.0 / 1.0 / 1.0 / 2.7 / 1.0 | 65.1 / 36.5 / 39.1 / 66.0 / 35.4 | 205.9 / 124.1 / 126.8 / 189.6 / 111.5 | 0 | 0 | ok |
| A6-C1-A | 20261217-023348 | 120+600 | 18,515 | 87,506 | 4355.7 | 1738.8 | 2590.4 | 1838.5 | 2.1 / 1.0 / 1.0 / 2.8 / 1.0 | 68.7 / 39.9 / 43.2 / 75.1 / 39.0 | 221.5 / 139.0 / 149.9 / 212.2 / 122.5 | 0 | 0 | ok |
| A7-C1-A | 20261217-024642 | 120+600 | 18,750 | 90,956 | 4160.9 | 1662.3 | 2483.3 | 1745.0 | 2.0 / 1.0 / 1.0 / 2.7 / 1.0 | 69.0 / 39.5 / 43.0 / 75.3 / 35.2 | 238.0 / 154.3 / 161.9 / 250.5 / 145.1 | 0 | 0 | ok |
| R1-C1-BN | 20261217-025935 | 120+600 | 3,137 | 84,561 | 4521.0 | 1823.9 | 2677.3 | 1936.3 | 2.1 / 1.0 / 1.0 / 2.7 / 1.0 | 74.9 / 42.1 / 44.8 / 78.1 / 40.3 | 232.8 / 149.1 / 152.2 / 254.1 / 124.5 | 0 | 0 | ok |
| A8-C1-B | 20261217-031240 | 120+600 | 12,178 | 88,249 | 4297.4 | 1723.0 | 2572.8 | 1816.8 | 2.0 / 1.0 / 1.0 / 2.7 / 1.0 | 74.2 / 42.0 / 43.2 / 80.2 / 39.1 | 212.2 / 139.5 / 148.0 / 229.5 / 126.7 | 0 | 0 | ok |

## The arms against the base's spread

A delta is read as a difference only where it passes the base's own
spread (largest less smallest cell).

| | C01 A (n = 4) | C01 B (n = 4) | Delta | A's spread | C02 A (n = 2) | C02 B (n = 2) | Delta | A's spread |
|---|---|---|---|---|---|---|---|---|
| NOPM | 89,165 | 91,142 | +1,977 | 3,449 | 111,722 | 120,891 | +9,169 | 2,644 |
| Log | 10,114 B | 9,390 B | -724 B | 207 B | 6,507 B | 5,786 B | -721 B | 70 B |
| Written to the device | 23,175 B | 21,875 B | -1,300 B | 900 B | 12,450 B | 11,150 B | -1,300 B | 300 B |
| Flush wait | 4,190 us | 4,020 us | -170 us | 392 us | 2,858 us | 2,678 us | -181 us | 163 us |
| New-order p99 | 68.0 ms | 69.5 ms | +1.5 ms | 2.3 ms | 35.4 ms | 34.3 ms | -1.1 ms | 0.4 ms |
| Payment p99 | 39.3 ms | 40.6 ms | +1.3 ms | 1.8 ms | 34.8 ms | 34.0 ms | -0.9 ms | 0.2 ms |
| Order-status p99 | 42.4 ms | 42.5 ms | +0.1 ms | 2.8 ms | 22.0 ms | 21.6 ms | -0.4 ms | 0.0 ms |
| Delivery p99 | 71.3 ms | 73.6 ms | +2.3 ms | 8.9 ms | 35.6 ms | 35.6 ms | 0.0 ms | 0.7 ms |
| Stock-level p99 | 36.7 ms | 37.5 ms | +0.9 ms | 3.8 ms | 21.4 ms | 21.1 ms | -0.3 ms | 0.6 ms |
| New-order p99.9 | 229.3 ms | 207.5 ms | -21.8 ms | 16.5 ms | 62.9 ms | 58.7 ms | -4.2 ms | 15.9 ms |
| Payment p99.9 | 150.5 ms | 139.9 ms | -10.5 ms | 18.8 ms | 54.9 ms | 52.2 ms | -2.7 ms | 12.0 ms |
| Order-status p99.9 | 154.5 ms | 150.2 ms | -4.2 ms | 11.9 ms | 41.6 ms | 39.1 ms | -2.5 ms | 5.8 ms |
| Delivery p99.9 | 226.7 ms | 214.7 ms | -12.0 ms | 38.3 ms | 57.9 ms | 61.6 ms | +3.8 ms | 5.1 ms |
| Stock-level p99.9 | 142.3 ms | 128.2 ms | -14.1 ms | 28.7 ms | 39.0 ms | 36.9 ms | -2.2 ms | 2.7 ms |

Bytes and waits are a transaction's. The p50s differ by 0.1 ms or less
(`arms-summary.txt`).

## PostgreSQL beside it

| | `P1` | `P2` |
|---|---|---|
| NOPM | 141,978 | 134,515 |
| WAL, B a transaction (`pg_stat_wal`) | 22,468 B | 22,469 B |
| Page images a transaction | 2.70 | 2.65 |
| WAL syncs | 1,664 a second, 0.57 ms | 1,557 a second, 0.61 ms |
| Written to the device, B a transaction | 48,556 B | 48,085 B |
| Checkpoints in the window, all requested | 128 | 121 |

The mean is **138,246 NOPM**; the goal, 1.4 times it, is **193,545**.

**PostgreSQL logs 2.2 to 2.4 times KDS's bytes and writes twice as many to the
device, and is the faster. Bytes a transaction are not what separates the two
engines on this drive.**

## Where the difference is: the flushes stall while a checkpoint writes pages

`/sys/block/nvme0n1/stat` was sampled every 2 ms beside each cell
(`scripts/devsamp.c`). A stalled second is one whose mean device flush took
4 ms or more.

| Cells | Stalled seconds | Flushes a second, other seconds | Device writes |
|---|---|---|---|
| KDS, C01 | 20 to 32 % | 421 to 463 | 75 to 84 MB/s |
| KDS, C02 | 18 to 22 % | 577 to 609 | 51 to 54 MB/s |
| PostgreSQL, C01 | 1 and 3 % | 1,563 and 1,666 | 234 and 245 MB/s |

**The stalls are the checkpoint run's** (`scripts/align.py`, the engine's run
lines and the sampler on the one monotonic clock, from 250 s on). A run takes
about 12.2 s of its 15. In the C01 cells of A and B, 25 to 48 % of the seconds up to the
run's tenth are stalled, and 1 to 14 % of the thirteenth and fourteenth,
between two runs. C02 reads 8 to 54 % and 0 to 2 %. They become
frequent three to five minutes into a cell, so the windows of 150 and 180 s
read by earlier runs held few of them.

Two causes were tried, one cell each, neither of them a change:

- **The data file's syncs: refuted.** `checkpoint_backlog = writeback`
  (`W1`) takes the log syncs beside a data sync from 1,782 to 8 us a
  transaction; 34 to 43 % of the run's seconds still stall; 91,183 NOPM
  between neighbours of 89,546 and 87,506.
- **Copy-on-write in the harness's copied volume: refuted.** On a whole copy
  (`R1`, 110 extents at its end against about 127,000) 41 to 47 % of
  the run's seconds still stall; 84,561 NOPM. Its copy wrote the whole volume
  just before the cell, which may have cost it rate; the stall
  share is what it was run for. Goal run G1797383496312's single 60 s + 150 s
  cell, which read the whole copy 10 % faster, is not borne out.

`W1`'s p99.9 is below every A and B cell's in payment (124 ms against 137 and
up), order-status, delivery and stock-level. It is one cell and no gain is
claimed.

**KDS also reads about 9 to 10 KB a transaction from the device, where
PostgreSQL reads 18 B or less.** In `A3` that is 20.6 GB, and the 268
recycled segment bodies the log's pool read back whole (WAL-AB-002, Q9) are
18.0 GB of it. These reads fall in the seconds that do not stall, so nothing
here shows them to be the cause.

What is left is the page writes themselves: their size (about 16 KB a write
late in a KDS cell against 23 to 25 KB in PostgreSQL's), order and pace. It
was not separated further.

## The crash checks

- **Suite**: above, with the crash cells in it, and new cells for this
  change: the fetch logs no image and the stamp pays the debt, an unstamped
  fetch leaves the debt, and a torn recycled page heals from its `PAGE_INIT`
  alone.
- **Power loss at a page write** (`scripts/bs/io_sweep.py`, every committed
  seed, both modes, workload and mount): 176 points fired, 0 failures.
- **`kill -9` under load** (`scripts/kill.py`, binary B, four cores, five
  rounds): 287,567 acknowledged inserts, 0 missing after the mounts. A
  process kill, not a power cut.

## Not executed

ASH on the last cell; C03 and C04; PostgreSQL at C02; more than two pairs at
C02; `writeback` or a whole copy at C02; a trace of the block layer (no
privilege).
