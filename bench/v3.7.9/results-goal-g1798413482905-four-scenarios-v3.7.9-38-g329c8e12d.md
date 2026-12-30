# Goal run G1798413482905: dev, the CPU cut stage and the goal branch at C01 to C04, the tables as heaps, and PostgreSQL

## Conclusion

Arms: **D** = dev (`v3.7.9`, `e28aad680`), **S** = the CPU cut stage alone
(`v3.7.9-8-gf4dedb35e`), **G** = this branch's engine
(`v3.7.9-38-g329c8e12d`), **H** = G's binary with every TPC-C table a heap,
**P** = PostgreSQL 17.12. The rule is the operator's (2026-12-28): the rise of
NewOrder p99 and p99.9 in % is divided by ten, and a change is a regression
only where one of the two is then larger than its gain at p50 in %.

**No target is met, on btree tables or on heaps.** NOPM over PostgreSQL (one P
cell a scenario):

| | target | D (dev) | S (CPU cut stage) | G (this branch) | H (heaps, this branch) |
|---|---|---|---|---|---|
| C01 | 2 | 1.59 | 1.72 | 1.60 | 1.31 |
| C02 | 4 | 3.25 | 3.27 | 3.46 | 2.63 |
| C03 | 2 | 1.76 | 1.63 | 1.78 | 1.18 |
| C04 | 2 | 1.58, crossed 1.34 | 1.63 | 1.41, crossed 1.42 | 1.37 |

- **S against D**: no regression by the rule in any scenario. NOPM +8.2, +0.8,
  -7.3 and +3.4 % at C01 to C04. The -7.3 % at C03 lies inside the arms' spread
  (S 84,802 to 101,071, D 86,888 to 107,740), so a loss there is neither shown
  nor excluded.
- **G against D**: no regression at C01, C02 and C03 (NOPM +1.1, +6.6, +0.7 %).
  **C04 reads both ways**, see "Verdicts".
- Heaps went from not usable (158 to 4,820 NOPM in loose cells) to 1.2 to 2.6
  times PostgreSQL.
- The checkpoint write cut is not landed: it gains 17 % at C04 and read below
  dev at C01.

## Verdicts

NOPM is the arithmetic mean over an arm's cells. NewOrder's p50, p99 and p99.9
(ms) and every change in % are of geometric means. "Scaled" is the p99 and p99.9 change over ten, against the p50 gain.

| scenario | arm (cells) | NOPM mean | p50 | p99 | p99.9 | NOPM vs D | p50 | p99 | p99.9 | scaled p99 / p99.9 against p50 gain | verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|
| C01 | D (4) | 165,644 | 1.667 | 22.73 | 89.58 |  |  |  |  |  |  |
| C01 | S (4) | 178,537 | 1.248 | 22.73 | 81.11 | +8.2 % | -25.2 % | -0.0 % | -9.5 % | -0.00 / -0.95 against 25.16 | no regression |
| C01 | G (3) | 166,624 | 1.303 | 24.78 | 92.10 | +1.1 % | -21.8 % | +9.0 % | +2.8 % | 0.90 / 0.28 against 21.81 | no regression |
| C02 | D (4) | 204,901 | 1.274 | 14.78 | 23.25 |  |  |  |  |  |  |
| C02 | S (4) | 206,640 | 1.037 | 15.30 | 26.92 | +0.8 % | -18.6 % | +3.6 % | +15.8 % | 0.36 / 1.58 against 18.63 | no regression |
| C02 | G (3) | 218,479 | 1.024 | 14.63 | 23.04 | +6.6 % | -19.6 % | -1.0 % | -0.9 % | -0.10 / -0.09 against 19.64 | no regression |
| C03 | D (4) | 97,965 | 1.930 | 57.56 | 187.37 |  |  |  |  |  |  |
| C03 | S (4) | 90,788 | 1.882 | 63.68 | 183.77 | -7.3 % | -2.5 % | +10.6 % | -1.9 % | 1.06 / -0.19 against 2.47 | no regression |
| C03 | G (3) | 98,937 | 1.836 | 58.36 | 185.02 | +0.7 % | -4.9 % | +1.4 % | -1.3 % | 0.14 / -0.13 against 4.88 | no regression |
| C04 | D (4) | 50,516 | 0.581 | 5.78 | 14.60 |  |  |  |  |  |  |
| C04 | S (4) | 52,171 | 0.535 | 7.23 | 14.55 | +3.4 % | -8.0 % | +25.1 % | -0.3 % | 2.51 / -0.03 against 8.00 | no regression |
| C04 | G (3) | 45,157 | 0.553 | 11.27 | 15.33 | -10.5 % | -4.8 % | +94.9 % | +5.0 % | 9.49 / 0.50 against 4.80 | REGRESSION |
| C04 crossed | D (2) | 42,769 | 0.606 | 11.33 | 14.38 |  |  |  |  |  |  |
| C04 crossed | G (2) | 45,357 | 0.552 | 11.26 | 15.95 | +6.1 % | -8.8 % | -0.6 % | +11.0 % | -0.06 / 1.10 against 8.83 | no regression |

**C04 is read twice for G, and both readings stand.**

- The first (`GG` against `DD`) is a regression by the rule: NOPM -10.5 %, p99
  +94.9 %. The arms were not crossed: 5 to 9 hours apart, the drive stalled
  25 % of the time under G and 14 to 19 % under D.
- The second (`DX1 GX1 / GX2 DX2`, crossed, 2 cells an arm) was **added after
  the first had been read**, to tell the engine from the drive. Both arms met
  the same drive (24 to 25 % stalled), and G reads +6.1 % NOPM with p99 -0.6 %.
- PostgreSQL's C04 cell ran beside G, not beside D's or S's first cells. Their
  ratios at C04 are therefore not same-window ones; D's crossed cells give 1.34.
- The crossed window was planned with 4 cells an arm and has 2. Its second half
  was taken off the queue before any of it ran, because it could not end in
  time.
- One older window bears on it: L (dev, the CPU cut and the kept `CALL` chain,
  all of them in G) against D at C04, crossed, 4 cells an arm, read NOPM
  +20.2 %, p99 -5.8 %, p99.9 -18.7 % (table of the write cut, below).

**S's p99 at C04** (+25.1 %) is a mean over a two-peaked figure: D's cells read
3.9, 4.4, 5.9 and 11.0 ms, S's 4.8, 6.0, 8.8 and 10.9. It sits at the edge of
the drive's stalls of 10 to 13 ms.

## The tables as heaps

One cell a scenario, 120 + 300 s, `KDS-v3.7.0-HD`, on G's binary.

| scenario | H NOPM | P NOPM | H/P | H NewOrder p50 / p99 / p99.9 | P NewOrder | H Delivery | P Delivery |
|---|---|---|---|---|---|---|---|
| C01 | 135,653 | 103,937 | 1.31 | 1.82 / 43.6 / 114.7 | 1.96 / 47.6 / 107.8 | 2.80 / 44.4 / 119.2 | 12.02 / 77.1 / 127.9 |
| C02 | 166,329 | 63,137 | 2.63 | 1.72 / 16.1 / 26.2 | 1.26 / 15.2 / 27.1 | 16.24 / 1343.2 / 1491.0 | 2.84 / 22.8 / 58.5 |
| C03 | 65,815 | 55,691 | 1.18 | 2.24 / 81.2 / 267.4 | 4.73 / 66.7 / 145.9 | 3.03 / 86.5 / 288.1 | 15.34 / 88.3 / 173.3 |
| C04 | 43,681 | 31,916 | 1.37 | 0.59 / 11.3 / 14.8 | 1.00 / 11.8 / 14.9 | 1.70 / 13.9 / 18.6 | 3.34 / 17.9 / 27.5 |

Loose cells (10 + 40 s, not readings) from the run's start to the end of the
planner and index work, NOPM: C04 309 to 39,948; C01 669 to 94,388; C02 4,820 to
124,044; C03 158 to 25,506. The base of the first ones was loaded by the older
build.

**C02's Delivery on heaps is slow at the tail**: p50 16.2, p99 1,343 ms, where
the btree configuration reads 1.2 and 14.9. The driver's four delivery workers
fall behind, so the figure holds queue time. A probe (one loose cell of 30 +
330 s, 148,412 NOPM, two 10 s profiles 275 s apart) reads the locking window
walk (`OfferWindowAscending`) at 4.0 %, then 21.4 % of the server's CPU. A purge
leaves one dead entry in each Keystone index leaf and frees no leaf, so the
walk crosses every leaf the queue has consumed (`known-gaps.md` KG-546). It is
not fixed.

## The checkpoint write cut, not landed

W is dev plus the CPU cut and the write cut, L the same without the write cut,
F this branch plus the write cut.

| window | arm (cells) | NOPM mean | p50 | p99 | p99.9 |
|---|---|---|---|---|---|
| C04, D L W W L D / L W D D W L | D (4) | 29,303 | 0.675 | 15.02 | 23.16 |
| | L (4) | 35,210 | 0.588 | 14.15 | 18.82 |
| | W (4) | 41,052 | 0.563 | 12.54 | 15.45 |
| C01, between D and S cells | D (4) | 165,644 | 1.667 | 22.73 | 89.58 |
| | F (2) | 150,518 | 1.413 | 34.91 | 132.22 |

- At C04 it wins: +16.7 % NOPM over L, with every tail lower.
- At C01 it read lower: both F cells read below both D cells read before them,
  and below the S cells read by then. The tail rule does not call it (scaled
  5.4 and 4.8 against 15.3); the throughput condition did, on the cells read
  by then. The fourth D cell, run later, read lower still (142,747), so F lies
  inside D's final spread and **a loss at C01 is not proven**. It stopped there by the rule fixed
  before F existed, with two cells and no C02 or C03 reading.
- It writes fewer bytes a transaction (C01 10.3 against 13.8 to 15.2 KiB) and
  gains nothing there, so bytes written are not shown to bound C01.

## The log writer's sync gap, a probe

`wal_sync_gap_us` at C01, S, loose cells of 30 + 90 s, 4 a value, paired.

| gap | NOPM geo | NewOrder p50 / p99 / p99.9 | Payment p50 | flushes/s | stalls/s |
|---|---|---|---|---|---|
| 800 us (the configuration's) | 133,696 | 1.57 / 34.7 / 112.9 | 0.97 | 425 | 32 |
| 0 | 139,433 | 1.41 / 32.3 / 91.2 | 0.46 | 1,490 | 43 |

NOPM +4.2 %, standard error 3.2 %: not told apart from zero. Payment's median
halves. A first, smaller round (gap1, gap6 to gap12) read the values in no
order. Every verdict cell keeps 800.

## How the decisions were made

- The arms, windows and cell counts were fixed in `RULE.md` before their cells
  ran, and rewritten four times before any cell of the rewritten windows had
  been read. Exceptions: the crossed C04 window, above, and F stopped at C01
  by its own rule after two cells.
- The tail rule is the operator's amendment of 01:08 UTC, made after the first
  four cells of the first C04 window had been read.
- G has 3 cells a scenario, P and H one each, for time. One P cell carries no
  spread: **a ratio to PostgreSQL is one cell's**.
- G against S is no verdict pair. In NOPM, G reads 6.6 % below S at C01 and
  5.7 and 9.0 % above it at C02 and C03. At C01 G ran in the slower part of the window; the
  cause is not proven.
- Void, each run again: `DD1`, `SS1`, `SS2`, `SS3` and `DD3` of C04. One device
  probe timed out, and four were stopped by the guard for 323 to 487 MiB written
  by other sessions. None gave a figure.

## Stamp

| | |
|---|---|
| Date | 2026-12-28 00:10 to 21:15 UTC |
| Method | **`DEV-ASIS`**: a device probe a cell, 90 s rest before each, void under 3,000 syncs in 2 s. A delta is a finding only inside one window |
| Cells | D, S, G, F, L, W: 120 + 600 s. P, H: 120 + 300 s. One binary a cell, seed 0 |
| Host | Intel Core Ultra 7 270K Plus, Linux 7.3.10-300.fc45, one NVMe. Other sessions' servers and the desktop were running |
| Lock | every cell under `mlock measure`, 16,461 s waited; builds and tests under `mlock build`, 15,465 s |
| Rig | a copy of `db-perf-archive`'s harness; `KDS-v3.7.0-JI` (C01, C02, C04), `KDS-v3.7.0-JN` (C03), `KDS-v3.7.0-HD` (H), `PGS-17.12-AD`. The driver's mode is `only-dlw` |
| Not collected | ASH; p0 and p25; the waits are the harness's `sys.wait_stats` in each cell's `collect.json` |
| Raw | `~/bench-runs/g1798413482905/` (`cells.txt` names each cell's directory, `arms.py` makes the verdicts, `table.py` the rows) |

| arm | source | sha256 |
|---|---|---|
| D | `e28aad680`, `v3.7.9` | `a00ab041...` |
| S | `f4dedb35e`, `v3.7.9-8` | `0acd750e...` |
| G, H | `329c8e12d`, `v3.7.9-38`. Later commits of the branch change documents only | `12faa648...` |
| L | `3c2ac2c67` and the change of `1d1fcd7d1` | `e91b4643...` |
| W | L and the write cut (`919079cce`, `24783b57f`) | `5e23ad01...` |
| F | the tree of `465804af8` before its last review fixes, and the write cut | `9206d894...` |

## Every cell

Latencies in ms. A stall is a device flush of 6 ms or more; "stalled" is the
share of the window spent in one.

| cell | NOPM | NewOrder p50 | p99 | p99.9 | Payment p50 | CPU us/tx | KiB/tx | flushes/s | stalls/s | stalled % |
|---|---|---|---|---|---|---|---|---|---|---|
| D1-C4 | 26,679 | 0.68 | 15.5 | 27.7 | 0.25 | 383 | 17.7 | 923 | 29.3 | 43.9 |
| L1-C4 | 35,165 | 0.59 | 14.1 | 17.7 | 0.22 | 307 | 15.8 | 1117 | 25.9 | 38.1 |
| W1-C4 | 41,480 | 0.56 | 11.5 | 14.0 | 0.21 | 280 | 11.0 | 1397 | 25.6 | 29.6 |
| D2-C4 | 33,284 | 0.65 | 14.2 | 17.9 | 0.24 | 341 | 16.5 | 1134 | 24.5 | 35.5 |
| L2-C4 | 32,105 | 0.60 | 14.4 | 23.8 | 0.23 | 318 | 16.3 | 1288 | 23.0 | 30.0 |
| W2-C4 | 39,872 | 0.57 | 13.8 | 17.0 | 0.22 | 287 | 11.2 | 1348 | 22.9 | 31.0 |
| D3-C4 | 24,562 | 0.71 | 16.1 | 30.1 | 0.26 | 403 | 17.8 | 850 | 30.6 | 45.9 |
| L3-C4 | 36,228 | 0.58 | 14.1 | 17.3 | 0.22 | 300 | 16.0 | 1232 | 25.1 | 36.1 |
| W3-C4 | 43,167 | 0.55 | 11.4 | 14.1 | 0.21 | 276 | 10.9 | 1455 | 24.1 | 27.9 |
| D4-C4 | 32,689 | 0.66 | 14.3 | 19.2 | 0.24 | 351 | 16.3 | 1126 | 25.0 | 36.5 |
| L4-C4 | 37,340 | 0.58 | 14.0 | 17.2 | 0.22 | 296 | 15.6 | 1270 | 24.4 | 35.0 |
| W4-C4 | 39,691 | 0.57 | 13.8 | 17.0 | 0.22 | 285 | 11.1 | 1340 | 23.1 | 31.8 |
| DD1-C4 | 47,887 | 0.59 | 11.0 | 16.0 | 0.23 | 305 | 14.9 | 1624 | 15.6 | 19.3 |
| DD2-C4 | 53,771 | 0.57 | 3.9 | 13.6 | 0.22 | 292 | 14.6 | 1817 | 11.4 | 13.8 |
| DD3-C4 | 49,678 | 0.58 | 5.9 | 14.2 | 0.23 | 300 | 15.1 | 1688 | 14.2 | 17.3 |
| DD4-C4 | 50,727 | 0.58 | 4.4 | 14.7 | 0.23 | 297 | 15.5 | 1723 | 12.5 | 15.4 |
| SS1-C4 | 52,228 | 0.53 | 6.0 | 14.8 | 0.21 | 267 | 14.7 | 1764 | 15.8 | 19.3 |
| SS2-C4 | 52,138 | 0.53 | 8.8 | 14.3 | 0.21 | 269 | 14.8 | 1757 | 16.0 | 19.4 |
| SS3-C4 | 50,848 | 0.54 | 10.9 | 15.2 | 0.21 | 271 | 15.3 | 1727 | 15.9 | 19.4 |
| SS4-C4 | 53,468 | 0.53 | 4.8 | 14.0 | 0.21 | 264 | 14.7 | 1810 | 14.7 | 17.8 |
| GG1-C4 | 44,987 | 0.55 | 11.3 | 14.4 | 0.21 | 277 | 15.4 | 1523 | 21.2 | 25.4 |
| GG2-C4 | 45,209 | 0.55 | 11.3 | 16.1 | 0.21 | 277 | 14.9 | 1529 | 21.3 | 25.7 |
| GG3-C4 | 45,274 | 0.56 | 11.3 | 15.5 | 0.21 | 280 | 14.9 | 1532 | 20.9 | 25.0 |
| DX1-C4 | 42,602 | 0.60 | 11.4 | 14.5 | 0.23 | 311 | 15.6 | 1445 | 20.5 | 24.6 |
| DX2-C4 | 42,937 | 0.61 | 11.3 | 14.2 | 0.23 | 312 | 15.4 | 1447 | 19.9 | 23.8 |
| GX1-C4 | 45,284 | 0.55 | 11.3 | 16.0 | 0.21 | 278 | 14.9 | 1536 | 21.1 | 25.3 |
| GX2-C4 | 45,431 | 0.55 | 11.3 | 16.0 | 0.21 | 276 | 15.0 | 1541 | 21.1 | 25.4 |
| PP1-C4 | 31,916 | 1.00 | 11.8 | 14.9 | 0.30 | 318 | 22.7 | 1091 | 15.7 | 17.9 |
| HH1-C4 | 43,681 | 0.59 | 11.3 | 14.8 | 0.21 | 323 | 16.1 | 1482 | 20.2 | 24.4 |
| DD1-C1 | 176,918 | 1.61 | 20.2 | 83.6 | 0.97 | 351 | 13.9 | 555 | 27.3 | 35.4 |
| DD2-C1 | 157,250 | 1.76 | 24.9 | 93.9 | 0.98 | 498 | 15.2 | 536 | 27.6 | 37.0 |
| DD3-C1 | 185,660 | 1.58 | 18.6 | 75.9 | 0.97 | 348 | 13.8 | 578 | 26.1 | 33.6 |
| DD4-C1 | 142,747 | 1.72 | 28.4 | 108.1 | 0.98 | 362 | 14.9 | 456 | 32.6 | 45.8 |
| SS1-C1 | 182,737 | 1.30 | 22.0 | 73.8 | 0.97 | 317 | 13.8 | 549 | 27.9 | 35.2 |
| SS2-C1 | 175,609 | 1.33 | 22.5 | 82.2 | 0.97 | 318 | 14.2 | 527 | 28.8 | 37.2 |
| SS3-C1 | 191,458 | 1.07 | 18.9 | 76.6 | 0.97 | 311 | 13.7 | 567 | 26.4 | 33.9 |
| SS4-C1 | 164,343 | 1.31 | 28.6 | 93.1 | 0.97 | 319 | 14.7 | 490 | 29.5 | 39.5 |
| GG1-C1 | 158,897 | 1.39 | 27.0 | 107.7 | 0.97 | 316 | 14.0 | 473 | 30.4 | 42.3 |
| GG2-C1 | 171,128 | 1.24 | 24.0 | 88.6 | 0.97 | 314 | 13.7 | 507 | 29.3 | 38.2 |
| GG3-C1 | 169,847 | 1.28 | 23.5 | 81.8 | 0.97 | 314 | 13.7 | 511 | 30.9 | 40.2 |
| FF1-C1 | 152,717 | 1.44 | 35.1 | 119.4 | 0.97 | 339 | 10.3 | 449 | 28.9 | 41.1 |
| FF2-C1 | 148,320 | 1.39 | 34.7 | 146.4 | 0.97 | 318 | 10.3 | 427 | 30.4 | 42.2 |
| PP1-C1 | 103,937 | 1.96 | 47.6 | 107.8 | 0.73 | 443 | 43.7 | 1201 | 33.7 | 39.8 |
| HH1-C1 | 135,653 | 1.82 | 43.6 | 114.7 | 0.98 | 425 | 17.5 | 460 | 29.5 | 38.0 |
| DD1-C2 | 204,601 | 1.26 | 14.8 | 25.3 | 1.04 | 312 | 8.1 | 748 | 24.3 | 30.4 |
| DD2-C2 | 210,053 | 1.25 | 14.4 | 19.8 | 1.03 | 311 | 7.9 | 765 | 24.1 | 29.7 |
| DD3-C2 | 203,083 | 1.30 | 14.8 | 22.9 | 1.04 | 313 | 7.9 | 739 | 25.0 | 31.1 |
| DD4-C2 | 201,866 | 1.29 | 15.1 | 25.5 | 1.04 | 312 | 8.0 | 736 | 25.5 | 32.4 |
| SS1-C2 | 208,680 | 1.03 | 15.0 | 26.0 | 1.00 | 286 | 8.0 | 709 | 26.5 | 33.4 |
| SS2-C2 | 204,051 | 1.04 | 15.8 | 29.3 | 1.00 | 285 | 8.1 | 701 | 26.3 | 34.8 |
| SS3-C2 | 214,285 | 1.03 | 14.6 | 23.6 | 1.00 | 285 | 7.9 | 731 | 26.6 | 33.1 |
| SS4-C2 | 199,545 | 1.04 | 15.9 | 29.2 | 1.00 | 286 | 8.0 | 689 | 24.9 | 31.4 |
| GG1-C2 | 214,505 | 1.03 | 14.9 | 23.6 | 1.00 | 282 | 7.6 | 726 | 25.9 | 32.8 |
| GG2-C2 | 221,608 | 1.02 | 14.3 | 22.4 | 0.99 | 280 | 7.5 | 747 | 25.5 | 31.4 |
| GG3-C2 | 219,323 | 1.02 | 14.7 | 23.2 | 0.99 | 281 | 7.5 | 744 | 25.6 | 32.0 |
| PP1-C2 | 63,137 | 1.26 | 15.2 | 27.1 | 7.75 | 434 | 19.1 | 1952 | 29.4 | 34.9 |
| HH1-C2 | 166,329 | 1.72 | 16.1 | 26.2 | 1.26 | 466 | 8.8 | 800 | 23.3 | 29.6 |
| DD1-C3 | 86,888 | 1.98 | 66.6 | 173.1 | 1.00 | 437 | 24.6 | 307 | 31.9 | 48.0 |
| DD2-C3 | 100,740 | 1.92 | 55.2 | 188.7 | 1.00 | 431 | 24.0 | 350 | 31.5 | 44.4 |
| DD3-C3 | 107,740 | 1.89 | 49.9 | 215.7 | 0.99 | 416 | 23.4 | 372 | 31.0 | 41.2 |
| DD4-C3 | 96,490 | 1.93 | 59.8 | 174.9 | 1.00 | 428 | 24.3 | 340 | 31.7 | 45.3 |
| SS1-C3 | 85,733 | 1.91 | 67.3 | 175.6 | 1.00 | 395 | 24.8 | 291 | 32.8 | 49.6 |
| SS2-C3 | 91,545 | 1.91 | 64.8 | 162.0 | 1.00 | 388 | 24.5 | 309 | 32.3 | 47.3 |
| SS3-C3 | 101,071 | 1.82 | 55.7 | 195.2 | 0.99 | 382 | 24.2 | 333 | 31.6 | 44.7 |
| SS4-C3 | 84,802 | 1.90 | 67.7 | 205.4 | 1.00 | 397 | 25.3 | 288 | 31.6 | 48.2 |
| GG1-C3 | 85,234 | 1.90 | 67.9 | 175.3 | 1.00 | 397 | 25.0 | 289 | 32.4 | 50.1 |
| GG2-C3 | 109,887 | 1.77 | 53.3 | 193.2 | 0.99 | 375 | 23.0 | 357 | 31.1 | 45.9 |
| GG3-C3 | 101,691 | 1.84 | 55.0 | 187.0 | 1.00 | 378 | 23.6 | 337 | 31.9 | 44.4 |
| PP1-C3 | 55,691 | 4.73 | 66.7 | 145.9 | 1.17 | 503 | 55.2 | 521 | 39.1 | 49.8 |
| HH1-C3 | 65,815 | 2.24 | 81.2 | 267.4 | 1.02 | 512 | 31.6 | 252 | 29.4 | 46.1 |
