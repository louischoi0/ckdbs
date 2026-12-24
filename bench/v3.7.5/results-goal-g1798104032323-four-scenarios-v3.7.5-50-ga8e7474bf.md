# Goal run G1798104032323: the checkpoint anchor at its begin record, and the four scenarios against PostgreSQL (C01, C02, C03, C04)

[measured] **C01 +32.0 % over dev (134,722 against 102,044 NOPM, two crossed
pairs), every p99 and p99.9 lower.** On `goal-1798104020786-r1`, C is
`a8e7474bf` (`v3.7.5-50-ga8e7474bf`), A its base `fcfd9af48`
(`v3.7.5-48-gfcfd9af48`), P PostgreSQL 17.12 (`PGS-17.12-AD`).

| Scenario | A, dev | C, this run | P, PostgreSQL | C over A | C over P | Target |
|---|---|---|---|---|---|---|
| C01 | 99,264 / 104,825 | 126,438 / 143,006 | 106,620 | **+32.0 %** | 1.26 | 1.4 |
| C02 | 160,688 | 168,334 | 72,239 | +4.8 % | **2.33** | 2.0 |
| C03 | 60,515 | 90,076 | 84,058 | +48.8 %, not adjacent | 1.07 | 1.4 |
| C04 | 37,921 (short) | 37,528 (short) | 34,915 | -1.0 %, no spread | 1.07, not crossed | 1.4 |

- **C01**: the pairs read +27.4 and +36.4 %. The mean gain, 32,678 NOPM, is
  5.9 times the base's rep spread (5,561). The changed arm's own spread is
  16,568, so the size is loose. The ratio to PostgreSQL rests on one
  PostgreSQL cell.
- **C02**: one cell an arm, so there is no spread to hold the +4.8 % against:
  read as no loss, not as a gain. The operator's correction of 2026-12-24
  sets this scenario's target at 2x, which the one reading passes.
- **C03**: dev's and PostgreSQL's cells ran at 09:24 to 09:57 UTC, the changed
  cell at 13:02 to 13:15, on one kernel but not side by side. **Part of the
  gain is the harness's**: dev's cell carries a read of `sys.relation_stats`
  that held one core about 110 s (KG-541, fixed in `7bba341e7`), a load no
  application sends. Its share was not separated, and the dev rerun that would
  have paired the change was lost to the host's restart.
- **C04**: one pair of **shortened cells, 120 + 300 s, outside the goal's
  method**: full-length ones were discarded three times by the harness's guard after the host's
  restart (another `kds_server` on the host wrote past its 256 MiB limit at about 613 s; the
  limit was not changed, and the short cells read 159 and 168 MiB). The changed arm is
  1.0 % under dev, and payment's p99.9 reads 15.69 ms against 14.45, its p99 level. With
  one cell an arm a loss of that size is neither shown nor excluded. The ratio to
  PostgreSQL is across cell lengths and kernels: PostgreSQL's full cell ran at 10:08 UTC
  on 7.3.9, beside dev's full cell of 38,056 (1.09).
- **Furthest from 1.4: C03 and C04, both at 1.07.** At C04 one terminal
  waits out one device flush a commit, and PostgreSQL pays the same flush. At C03
  the flushes stall for 76 of 597 seconds and pages are read back from the drive (400 s
  of waits).

## Where the stalled seconds fall (C01)

A second counts as stalled when its mean device flush is 4 ms or more, over
597 whole seconds of each window (`attrib.py`).

| cell | arm | stalled s | inside a checkpoint run's page writes | between runs | within 1 s of a run's end | log files kept |
|---|---|---|---|---|---|---|
| A1-C1 | A | 117 | 117 of 558 s | 0 of 39 s | 10 | 27 |
| A2-C1 | A | 88 | 88 of 556 s | 0 of 41 s | 7 | 27 |
| C1-C1 | C | 63 | 63 of 558 s | 0 of 39 s | 3 | 23 |
| C2-C1 | C | 19 | 19 of 557 s | 0 of 40 s | 0 | 24 |
| P1-C1 | P | 25 | 25 of 597 s | no second between runs | 7 | n/a |

- H1-C1, K1-C3, K1-C4: a probe build and dev's cells outside the crossed C01 set; CS-C4 and AS-C4: the short C04 pair, this build and dev.
- **Every stalled second at C01 lies inside a checkpoint run**, in both engines. The
  runs cover 93 % of the window, so 0 of 159 seconds between runs is the
  informative number, at 39 to 41 seconds a cell. Few fall near a run's end,
  where its sync is, so the page writes and not that sync go with the stalls.
- **A flush is slower beside page writes even when it does not stall**: median
  1.02 to 1.03 ms inside a run and 0.61 to 0.62 between them in C; 1.37 to
  1.55 and 0.87 to 0.88 in A. PostgreSQL's reads 0.70 inside.
- **"PostgreSQL's 1 stalled second" did not repeat**: 25 at C01 and 50 at C03
  here. The premise that PostgreSQL does not stall on this drive is refuted.
- **What binds the landing moved from the run's pages to the other cores**: 47
  of 55 landings read `bound=pages` in A and 47 to 48 `bound=cores` in C.
- **Why four log files fewer cut the stalls this far is not shown.** The two
  changes were measured together. The checkpoint change alone, in a probe
  build and an uncrossed cell (H1-C1), read 135,328 NOPM and 44 stalled
  seconds, level with C, which points to it and not to the leaf count.

## Waits, seconds over the window (`sys.wait_stats`)

| cell | `commit.wal_flush` | `app.lock_wait` | `io.page_read` | CPU, us a transaction |
|---|---|---|---|---|
| K1-C3 | 14,309 | 13 | 875 | 709 |
| P1-C3 | not collected | | | 462 |
| P1-C4 | not collected | | | 303 |
| H1-C1 | 14,893 | 89 | 145 | 491 |
| K1-C4 | 617 | 2 | 18 | 400 |
| C1-C1 | 15,507 | 74 | 43 | 481 |
| A1-C1 | 16,423 | 58 | 37 | 501 |
| P1-C1 | not collected | | | 458 |
| A2-C1 | 16,215 | 60 | 70 | 497 |
| C2-C1 | 15,052 | 82 | 24 | 473 |
| C1-C2 | 11,803 | 3,562 | 2 | 411 |
| P1-C2 | not collected | | | 456 |
| A1-C2 | 12,055 | 3,436 | 8 | 415 |
| C1-C3 | 15,729 | 9 | 400 | 557 |
| CS-C4 | 315 | 1 | 4 | 401 |
| AS-C4 | 318 | 1 | 18 | 396 |

`commit.wal_flush` is booked about twice a commit, so its sum passes the
terminals' own time. It is the one large wait in every KDS cell but C02's,
where the row locks are the second. PostgreSQL's order status and stock level wait
for no sync (p50 0.22 and 0.59 ms at C01), where KDS's wait for one (0.98).

## Stamp

| | |
|---|---|
| Date and time | 2026-12-24 09:24 to 14:20 UTC |
| Method | **`DEV-ASIS`**: a device probe a rep, 60 s rest between cells, no gate |
| Order | C01: C A P A C. C02: C P A. C03: A P, then C 3 h later. C04: P, then A 25 min later, on 7.3.9; C A at 120 + 300 s on 7.3.10. 120 s ramp-up + 600 s, one rep a cell |
| Binaries | `build-release`. A sha256 `7c968149...`, C `f34c1ab1...`; C1-C1 ran a build of the same source from before its commit, its functions identical in name and size and its version string `-dirty` |
| Host | Intel Core Ultra 7 270K Plus, Linux 7.3.9-300.fc45, **7.3.10 for the C04 pair**; **governor `powersave`**, not set by this run; `scx_bpfland` |
| Restart | the host restarted at about 13:28 UTC, not by this run; the cause was not read. The changed arm's C04 cell was lost in flight, and a second PostgreSQL C01, a dev C03 and a second C02 were not run |
| Lock waits | `mlock measure` 3,044 s and `mlock build` 5,324 s in all; every cell ran under the lock. One simulator run at about 10:09 UTC was made without it; P1-C4's ramp-up had started at 10:08:45, so that cell may carry it |
| Discarded reps | P1-C3's first attempt (600 MiB of foreign writes) and three full-length C04 attempts after the restart (dev 260 and 258 MiB, this build 263, limit 256) |
| Checks | failed 0 and deadlocks 0 in every cell; serialization aborts 32 to 36 at C02 |
| Time budget | past the 25 minutes of a stage: the cells' number and length are the goal's |
| Not collected | ASH; p0 and p25, which the driver does not report |
| Raw | `bench/v3.7.5/archive/goal-g1798104032323-four-scenarios-v3.7.5-50-ga8e7474bf/`; the whole of it in `~/bench-runs/g1798104032323/` |

Device probe, syncs in 2 s: K1-C3 25,970, P1-C3 25,878, P1-C4 21,687, H1-C1 24,628, K1-C4 18,548, C1-C1 22,964, A1-C1 25,747, P1-C1 25,494, A2-C1 26,275, C2-C1 24,615, C1-C2 24,684, P1-C2 26,853, A1-C2 26,225, C1-C3 26,888, CS-C4 25,935, AS-C4 26,155.

## Latency, ms

| cell | type | commits | mean | p50 | p90 | p95 | p99 | p99.9 | max |
|---|---|---|---|---|---|---|---|---|---|
| `K1-C3` | new_order | 605,154 | 9.60 | 2.82 | 18.54 | 35.92 | 105.36 | 266.90 | 1,535 |
| `K1-C3` | payment | 580,146 | 5.45 | 1.05 | 14.16 | 17.40 | 71.48 | 210.16 | 109,701 |
| `K1-C3` | delivery | 53,767 | 10.83 | 3.16 | 21.30 | 39.01 | 107.44 | 293.27 | 1,498 |
| `K1-C3` | order_status | 54,030 | 5.10 | 1.04 | 14.11 | 17.49 | 68.77 | 205.33 | 1,300 |
| `K1-C3` | stock_level | 54,087 | 4.43 | 1.03 | 13.82 | 16.37 | 56.53 | 170.94 | 571 |
| `P1-C3` | new_order | 840,585 | 7.25 | 2.38 | 15.64 | 25.66 | 51.22 | 100.59 | 1,319 |
| `P1-C3` | payment | 805,090 | 4.23 | 0.74 | 11.95 | 21.68 | 44.51 | 91.45 | 1,527 |
| `P1-C3` | delivery | 74,579 | 14.95 | 11.90 | 31.66 | 44.19 | 76.73 | 135.14 | 1,016 |
| `P1-C3` | order_status | 74,764 | 0.47 | 0.27 | 0.81 | 1.28 | 4.36 | 7.33 | 43 |
| `P1-C3` | stock_level | 75,048 | 0.70 | 0.62 | 0.95 | 1.26 | 2.45 | 4.93 | 12 |
| `P1-C4` | new_order | 349,148 | 1.20 | 0.97 | 1.40 | 1.91 | 11.59 | 16.55 | 204 |
| `P1-C4` | payment | 334,329 | 0.50 | 0.29 | 0.41 | 0.85 | 10.78 | 13.94 | 294 |
| `P1-C4` | delivery | 31,111 | 4.27 | 3.14 | 7.29 | 13.27 | 18.04 | 28.11 | 149 |
| `P1-C4` | order_status | 30,989 | 0.18 | 0.14 | 0.24 | 0.32 | 0.86 | 1.43 | 47 |
| `P1-C4` | stock_level | 31,023 | 0.35 | 0.32 | 0.43 | 0.52 | 0.98 | 1.38 | 3 |
| `H1-C1` | new_order | 1,353,278 | 4.41 | 1.98 | 12.50 | 14.24 | 34.68 | 110.69 | 6,846 |
| `H1-C1` | payment | 1,293,615 | 2.38 | 0.99 | 3.22 | 11.70 | 21.71 | 88.32 | 1,115 |
| `H1-C1` | delivery | 120,134 | 5.03 | 2.32 | 12.82 | 14.54 | 35.65 | 115.00 | 1,037 |
| `H1-C1` | order_status | 120,280 | 2.38 | 0.99 | 3.19 | 11.68 | 22.14 | 88.91 | 1,105 |
| `H1-C1` | stock_level | 120,584 | 2.18 | 0.98 | 2.90 | 11.54 | 20.64 | 77.11 | 1,105 |
| `K1-C4` | new_order | 380,563 | 1.07 | 0.79 | 1.46 | 1.83 | 11.46 | 16.46 | 631 |
| `K1-C4` | payment | 364,607 | 0.50 | 0.25 | 0.46 | 0.98 | 10.79 | 15.28 | 7,585 |
| `K1-C4` | delivery | 34,015 | 2.03 | 1.38 | 2.36 | 4.63 | 13.93 | 18.47 | 148 |
| `K1-C4` | order_status | 33,788 | 0.13 | 0.11 | 0.16 | 0.21 | 0.64 | 1.49 | 13 |
| `K1-C4` | stock_level | 33,802 | 0.19 | 0.17 | 0.22 | 0.25 | 0.53 | 1.06 | 14 |
| `C1-C1` | new_order | 1,264,383 | 4.70 | 1.97 | 12.71 | 15.25 | 39.47 | 131.60 | 1,186 |
| `C1-C1` | payment | 1,208,554 | 2.57 | 0.99 | 3.40 | 11.94 | 22.80 | 103.64 | 1,120 |
| `C1-C1` | delivery | 112,298 | 5.20 | 2.06 | 12.98 | 15.44 | 43.01 | 132.48 | 1,185 |
| `C1-C1` | order_status | 112,123 | 2.49 | 0.98 | 3.35 | 11.88 | 22.57 | 94.72 | 1,102 |
| `C1-C1` | stock_level | 112,914 | 2.34 | 0.98 | 2.98 | 11.71 | 21.75 | 88.00 | 1,101 |
| `A1-C1` | new_order | 992,635 | 5.90 | 2.02 | 14.76 | 16.78 | 60.95 | 196.48 | 6,486 |
| `A1-C1` | payment | 951,282 | 3.36 | 0.99 | 8.39 | 14.06 | 36.01 | 166.20 | 6,486 |
| `A1-C1` | delivery | 87,986 | 6.35 | 2.30 | 15.04 | 17.06 | 63.47 | 190.75 | 1,483 |
| `A1-C1` | order_status | 88,655 | 3.26 | 0.99 | 7.06 | 14.05 | 35.34 | 173.27 | 754 |
| `A1-C1` | stock_level | 88,821 | 2.94 | 0.99 | 4.72 | 13.82 | 31.61 | 139.83 | 805 |
| `P1-C1` | new_order | 1,066,203 | 5.59 | 1.94 | 13.43 | 18.47 | 50.48 | 114.14 | 1,227 |
| `P1-C1` | payment | 1,022,076 | 3.45 | 0.71 | 11.12 | 14.00 | 45.24 | 122.30 | 1,860 |
| `P1-C1` | delivery | 94,551 | 13.50 | 8.10 | 28.96 | 43.80 | 74.71 | 146.30 | 1,228 |
| `P1-C1` | order_status | 95,191 | 0.57 | 0.22 | 0.47 | 0.74 | 1.58 | 120.05 | 288 |
| `P1-C1` | stock_level | 95,518 | 0.65 | 0.59 | 0.83 | 1.08 | 1.98 | 4.32 | 10 |
| `A2-C1` | new_order | 1,048,253 | 5.62 | 2.03 | 15.15 | 17.22 | 52.97 | 199.70 | 1,720 |
| `A2-C1` | payment | 1,000,223 | 3.13 | 0.99 | 4.43 | 14.29 | 30.71 | 157.22 | 1,720 |
| `A2-C1` | delivery | 93,117 | 6.21 | 2.34 | 15.31 | 17.51 | 55.99 | 208.54 | 2,080 |
| `A2-C1` | order_status | 92,701 | 3.05 | 0.99 | 4.20 | 14.27 | 31.51 | 154.60 | 513 |
| `A2-C1` | stock_level | 93,218 | 2.80 | 0.99 | 3.46 | 14.15 | 27.07 | 147.64 | 532 |
| `C2-C1` | new_order | 1,430,063 | 4.15 | 1.96 | 12.35 | 13.93 | 31.75 | 100.66 | 555 |
| `C2-C1` | payment | 1,364,426 | 2.27 | 0.99 | 3.08 | 11.63 | 18.09 | 87.27 | 552 |
| `C2-C1` | delivery | 126,795 | 4.63 | 2.06 | 12.65 | 14.11 | 33.80 | 108.38 | 554 |
| `C2-C1` | order_status | 126,843 | 2.22 | 0.98 | 3.02 | 11.59 | 18.90 | 79.19 | 330 |
| `C2-C1` | stock_level | 127,410 | 2.12 | 0.98 | 2.83 | 11.48 | 17.72 | 72.63 | 552 |
| `C1-C2` | new_order | 1,683,342 | 2.75 | 1.83 | 4.25 | 12.34 | 15.42 | 28.37 | 812 |
| `C1-C2` | payment | 1,610,653 | 2.83 | 1.78 | 4.67 | 12.52 | 15.93 | 28.03 | 812 |
| `C1-C2` | delivery | 149,143 | 3.02 | 1.92 | 4.73 | 12.60 | 15.55 | 29.60 | 567 |
| `C1-C2` | order_status | 149,583 | 1.39 | 0.95 | 1.77 | 3.04 | 13.28 | 18.05 | 812 |
| `C1-C2` | stock_level | 150,155 | 1.36 | 0.95 | 1.66 | 2.94 | 13.06 | 17.98 | 542 |
| `P1-C2` | new_order | 722,392 | 2.12 | 1.21 | 3.04 | 11.54 | 14.94 | 27.38 | 433 |
| `P1-C2` | payment | 692,149 | 11.46 | 6.41 | 25.90 | 34.25 | 60.23 | 121.43 | 1,125 |
| `P1-C2` | delivery | 63,723 | 4.88 | 2.65 | 13.03 | 15.67 | 22.16 | 40.41 | 426 |
| `P1-C2` | order_status | 64,596 | 1.62 | 0.19 | 0.43 | 0.75 | 53.46 | 104.98 | 162 |
| `P1-C2` | stock_level | 64,403 | 0.47 | 0.45 | 0.58 | 0.69 | 1.11 | 1.75 | 4 |
| `A1-C2` | new_order | 1,606,878 | 2.90 | 1.85 | 4.76 | 12.61 | 16.53 | 36.40 | 421 |
| `A1-C2` | payment | 1,536,717 | 2.95 | 1.79 | 5.21 | 12.83 | 16.84 | 35.14 | 425 |
| `A1-C2` | delivery | 142,380 | 3.19 | 1.93 | 5.74 | 12.85 | 16.92 | 37.62 | 389 |
| `A1-C2` | order_status | 142,673 | 1.43 | 0.96 | 1.81 | 3.25 | 13.63 | 22.50 | 133 |
| `A1-C2` | stock_level | 143,236 | 1.38 | 0.95 | 1.73 | 3.08 | 13.26 | 21.65 | 389 |
| `C1-C3` | new_order | 900,762 | 6.50 | 2.44 | 14.33 | 18.75 | 66.84 | 180.87 | 1,768 |
| `C1-C3` | payment | 862,256 | 3.69 | 1.02 | 11.45 | 13.85 | 45.38 | 147.97 | 1,768 |
| `C1-C3` | delivery | 79,682 | 7.28 | 2.80 | 14.78 | 20.02 | 71.67 | 206.24 | 744 |
| `C1-C3` | order_status | 80,335 | 3.64 | 1.01 | 11.36 | 13.86 | 44.98 | 139.14 | 1,768 |
| `C1-C3` | stock_level | 80,515 | 3.21 | 1.01 | 7.13 | 13.07 | 42.53 | 126.93 | 464 |
| `CS-C4` | new_order | 187,641 | 1.11 | 0.80 | 1.49 | 1.86 | 11.52 | 16.94 | 389 |
| `CS-C4` | payment | 178,939 | 0.48 | 0.25 | 0.47 | 0.99 | 10.88 | 15.69 | 39 |
| `CS-C4` | delivery | 16,697 | 2.03 | 1.39 | 2.37 | 4.69 | 13.23 | 18.21 | 50 |
| `CS-C4` | order_status | 16,429 | 0.13 | 0.11 | 0.16 | 0.23 | 0.61 | 1.39 | 17 |
| `CS-C4` | stock_level | 16,520 | 0.20 | 0.18 | 0.22 | 0.26 | 0.56 | 1.02 | 13 |
| `AS-C4` | new_order | 189,604 | 1.09 | 0.80 | 1.48 | 1.83 | 11.52 | 16.91 | 360 |
| `AS-C4` | payment | 180,839 | 0.48 | 0.25 | 0.46 | 0.99 | 10.86 | 14.45 | 394 |
| `AS-C4` | delivery | 16,863 | 2.11 | 1.39 | 2.46 | 5.36 | 13.20 | 18.20 | 344 |
| `AS-C4` | order_status | 16,574 | 0.13 | 0.11 | 0.15 | 0.20 | 0.62 | 1.37 | 21 |
| `AS-C4` | stock_level | 16,687 | 0.19 | 0.18 | 0.22 | 0.26 | 0.54 | 0.97 | 11 |
