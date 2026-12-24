# WAL-AI-001-S3: the anchor's redo start bounded by what recovery needs, against the oldest core's checkpoint (C01, C02)

[measured] **C01 +17.4 % (132,830 against 113,139 NOPM, three crossed pairs)
and C02 +33.0 % (180,747 against 135,865, two crossed pairs); every p99 is
lower.** On `goal-1796863935153-r14`, B is `eca104f2e` (`v3.7.5-39-geca104f2e`), A its base
`4cf42311c` (`v3.7.5-36-g4cf42311c`).

- **C01**: the pairs read +13.7, +22.8 and +16.1 %. The gain, 19,691 NOPM,
  is past the base's rep spread, 17,069, by 15 %: both arms fell through
  the window, and B's lowest rep (122,994) is level with A's highest
  (123,035). So the sign is read in every pair and the size is loose.
- **C02**: the gain, 44,882 NOPM, is 24 times the base's spread (1,877).
- **Tails**: no p99 or p99.9 of B is above the base's highest rep, in either
  case. **The multi-second single calls at C01 are the harness's own
  snapshot at the window's edge, in both arms, not the commit path**: its
  read of `sys.relation_stats` walks every relation's leaves in
  one poll and holds its core (`known-gaps.md` KG-541). Its length and the
  cell's worst transaction, ms: A1 7,245 and 7,252; A2 6,376 and 6,248; B1
  3,613 and 3,486; B2 12,555 and 12,578; B3 8,609 and 8,613; A3 6,933 and
  1,113 (the driver's window did not count the calls it held). The commits that
  share that core wait behind it, booked to `commit.wal_flush`. So a cell's
  max reads the length of that walk, and is no comparison of the arms.
- **H4 holds in part**: the files kept fall from 76 to 86 to 22 to 24 at C01 and
  from 58 to 60 to 21 at C02. The stalled seconds fall from 119 to 140 to 96
  to 114 of 601 at C01, and from 95 to 103 to 2 to 3 at C02. The files were
  not what most of C01's stalls come from. H5 holds.
  H6 (the word's cost): server CPU a transaction reads 485 to 487 us in B
  and 492 to 496 in A at C01, no added cost; no single-core write rate was
  measured.
- **PostgreSQL 17.12, the same day, one cell: 141,364 NOPM**
  (`PGS-17.12-AD`, 1 GiB of shared buffers, the same eight cores, governor,
  drive and driver). B's mean is 0.94 of it and A's 0.80; the goal, 1.4 times, is
  197,910 and is **not reached**. The cell ran at 04:47 to 05:00 UTC, after the
  crossed window (its first start failed on a rig error), and once, so the
  ratios carry no spread. B's p99 is below PostgreSQL's for new_order,
  payment and delivery, its p99.9 above it in all but the order status's.

## Stamp

| | |
|---|---|
| Date and time | 2026-12-24 02:31 to 04:45 UTC (11:31 to 13:45 (KST)) |
| Method | **`DEV-ASIS`** by its letter: a probe a rep (24,506 to 26,212 syncs in 2 s over the ten cells), 60 s rest between cells, no gate. Only the crossed delta inside this window is a finding, as the goal's text sets |
| Order | A B B A A B at C01, B A A B at C02, then PostgreSQL's C01 (P1b); one rep a cell, 120 s ramp-up + 600 s |
| Binaries | A sha256 `f69a94f2...`, B `c59cf64b...`, `build-release`, `KDS_WAL_SEGMENT_POOL` on |
| Host | Intel Core Ultra 7 270K Plus, Linux 7.3.9-300.fc45; **CPU governor `powersave`**, which this run could not set; earlier runs' cells were under `performance` |
| Scenario | the archive's C01 (10 warehouses, 16 terminals) and C02 (1 warehouse), config `KDS-v3.7.0-JI` with its governor field set to the host's, seeds 0 to 2 at C01 and 0 to 1 at C02 |
| Host quiet | every cell under `mlock measure`; 1 s waited in all |
| Checks | failed 0 and deadlocks 0 in every cell; the serialization aborts are C02's, 21 to 42 a cell |
| Time budget | 134 minutes for ten cells, over the 25 of a stage: the cells' number and length are the goal's |
| Not collected | ASH; the waits are `sys.wait_stats` over the window. p0 and p25: the driver reports neither |
| Raw | `bench/v3.7.5/archive/wal-ai-001-s3-v3.7.5-39-geca104f2e/`; the whole of it in `~/bench-runs/g1798075849017/dpa-runs/` |

## Cells

| cell | arm | NOPM | stalled s (mean flush 4 ms or more) | log files kept, p50 / p90 | flushes/s | ms a flush | `commit.wal_flush` s | its longest ms |
|---|---|---|---|---|---|---|---|---|
| A1-C1 | A | 123,035 | 127 | 86 / 92 | 467 | 1.02 | 7,617 | 7,279 |
| B1-C1 | B | 139,929 | 96 | 24 / 31 | 520 | 0.87 | 7,428 | 1,282 |
| B2-C1 | B | 135,566 | 114 | 24 / 29 | 508 | 0.92 | 7,487 | 12,563 |
| A2-C1 | A | 110,415 | 140 | 77 / 86 | 412 | 1.26 | 7,877 | 6,593 |
| A3-C1 | A | 105,966 | 119 | 76 / 83 | 397 | 1.34 | 8,001 | 7,423 |
| B3-C1 | B | 122,994 | 99 | 22 / 29 | 458 | 1.06 | 7,724 | 8,610 |
| B4-C2 | B | 182,590 | 3 | 21 / 25 | 831 | 0.49 | 5,468 | 1,451 |
| A4-C2 | A | 136,803 | 95 | 60 / 66 | 627 | 0.91 | 6,493 | 1,373 |
| A5-C2 | A | 134,926 | 103 | 58 / 66 | 612 | 0.94 | 6,579 | 3,909 |
| B5-C2 | B | 178,904 | 2 | 21 / 26 | 806 | 0.53 | 5,603 | 551 |

PostgreSQL's cell: 141,364 NOPM, seed 0, failed 0; its probe read 26,055.

The body pool, 7 to 11 files more, is not in the count.

## Latency, ms

| cell | transaction | p50 | p99 | p99.9 | max |
|---|---|---|---|---|---|
| A1-C1 | new_order | 1.95 | 43.7 | 178.6 | 7252 |
| A1-C1 | payment | 0.99 | 26.7 | 127.3 | 2777 |
| A1-C1 | delivery | 2.18 | 44.9 | 166.4 | 7132 |
| A1-C1 | order_status | 0.98 | 27.9 | 131.0 | 626 |
| A1-C1 | stock_level | 0.98 | 24.0 | 108.3 | 1226 |
| B1-C1 | new_order | 1.93 | 36.6 | 133.6 | 3486 |
| B1-C1 | payment | 0.98 | 22.4 | 103.4 | 3485 |
| B1-C1 | delivery | 2.00 | 38.4 | 137.6 | 1283 |
| B1-C1 | order_status | 0.98 | 22.7 | 106.1 | 1062 |
| B1-C1 | stock_level | 0.98 | 21.7 | 87.2 | 543 |
| B2-C1 | new_order | 1.93 | 38.5 | 143.0 | 12578 |
| B2-C1 | payment | 0.98 | 23.7 | 107.4 | 12563 |
| B2-C1 | delivery | 2.00 | 40.9 | 159.8 | 12573 |
| B2-C1 | order_status | 0.97 | 24.1 | 120.1 | 804 |
| B2-C1 | stock_level | 0.97 | 22.2 | 97.5 | 1135 |
| A2-C1 | new_order | 1.98 | 52.5 | 181.2 | 6248 |
| A2-C1 | payment | 0.99 | 33.2 | 138.6 | 6234 |
| A2-C1 | delivery | 2.30 | 54.4 | 194.6 | 1367 |
| A2-C1 | order_status | 0.99 | 34.8 | 135.9 | 1207 |
| A2-C1 | stock_level | 0.98 | 27.2 | 117.5 | 1041 |
| A3-C1 | new_order | 1.99 | 54.8 | 196.0 | 1113 |
| A3-C1 | payment | 0.99 | 35.5 | 148.1 | 1113 |
| A3-C1 | delivery | 2.37 | 59.0 | 208.5 | 1113 |
| A3-C1 | order_status | 0.99 | 39.6 | 148.6 | 1065 |
| A3-C1 | stock_level | 0.98 | 28.6 | 126.0 | 640 |
| B3-C1 | new_order | 1.95 | 38.7 | 189.7 | 8613 |
| B3-C1 | payment | 0.98 | 23.1 | 139.7 | 8604 |
| B3-C1 | delivery | 2.03 | 40.1 | 200.8 | 8612 |
| B3-C1 | order_status | 0.98 | 23.0 | 147.3 | 8612 |
| B3-C1 | stock_level | 0.98 | 21.6 | 120.5 | 538 |
| B4-C2 | new_order | 1.80 | 15.3 | 21.9 | 252 |
| B4-C2 | payment | 1.78 | 15.9 | 22.3 | 252 |
| B4-C2 | delivery | 1.90 | 15.4 | 22.4 | 194 |
| B4-C2 | order_status | 0.95 | 12.7 | 17.4 | 186 |
| B4-C2 | stock_level | 0.95 | 12.7 | 17.3 | 203 |
| A4-C2 | new_order | 1.87 | 31.6 | 53.2 | 550 |
| A4-C2 | payment | 1.80 | 28.9 | 49.5 | 550 |
| A4-C2 | delivery | 1.93 | 28.9 | 60.7 | 543 |
| A4-C2 | order_status | 0.96 | 16.8 | 36.9 | 509 |
| A4-C2 | stock_level | 0.96 | 16.1 | 35.0 | 389 |
| A5-C2 | new_order | 1.88 | 35.0 | 50.6 | 1067 |
| A5-C2 | payment | 1.80 | 29.0 | 48.4 | 1068 |
| A5-C2 | delivery | 1.93 | 31.1 | 49.5 | 1056 |
| A5-C2 | order_status | 0.96 | 16.9 | 37.8 | 1055 |
| A5-C2 | stock_level | 0.96 | 16.4 | 34.9 | 375 |
| B5-C2 | new_order | 1.80 | 15.5 | 26.6 | 456 |
| B5-C2 | payment | 1.77 | 16.1 | 26.8 | 455 |
| B5-C2 | delivery | 1.91 | 15.5 | 25.6 | 358 |
| B5-C2 | order_status | 0.95 | 12.6 | 17.9 | 357 |
| B5-C2 | stock_level | 0.95 | 12.2 | 18.1 | 357 |
| P1b-C1 | new_order | 1.81 | 43.8 | 85.1 | 1418 |
| P1b-C1 | payment | 0.64 | 34.7 | 87.4 | 1568 |
| P1b-C1 | delivery | 6.46 | 68.7 | 125.2 | 1083 |
| P1b-C1 | order_status | 0.22 | 1.5 | 164.3 | 400 |
| P1b-C1 | stock_level | 0.59 | 1.7 | 3.7 | 11 |
