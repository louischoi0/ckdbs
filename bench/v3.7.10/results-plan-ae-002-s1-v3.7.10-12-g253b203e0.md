# PLAN-AE-002-S1 - what the workload sees of a column gather behind it

**No effect of a gather was found where it was repeated (H1), nor of the feature
unused (H2), and an idle instance gathers once and then writes nothing (H6).** One
latency cell reads 0.5 to 1.4 % past the order's bar and was not repeated. **The
reason H1 holds under load is that no gather runs there**: over every saturated cell and
C02, gathers asked for without end took 33 steps in all. They step where sessions
pause: 330 to 880 steps in 5 s, 21 to 56 µs each on average. So **an instance that is
never quiet gets no column statistic**, which is what the order's §0.1 ranks last.

Stage S1 of
`instructions/v3.7.0/workorder-plan-ae-002-column-statistics-behind-the-workload.md`;
`H1`, `H2`, `H6` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-30, three runs begun at 13:09:42, 13:24:26 and 13:31:06 UTC |
| Branch, commit | `wf-plan-ae-002` at `253b203e0` (`v3.7.10-12-g253b203e0`), engine source clean; the driver was changed after it (cell selection, an A/A, the times of slow reads), and is committed with this file |
| Binaries | Release: `base`, the engine at `f50654003`, sha256 `66e68d07c9b4...`; the stage's, `32249508c422...` |
| Method | **`DEV-TMPFS`** (CLA's proposal, adopted under auto gate, order §4a): the log on `/dev/shm`, the data file on the host's NVMe (xfs). **It cannot read contention for a log device**; a gather writes and syncs nothing |
| Host | ukjin workstation; server pinned to CPUs 0 to `cores - 1`; `points` clients on 4 to 23, `oltpc` on 4 to 7 |
| Lock | `mlock measure`, every run; no wait. Load 4.98 before run 1, falling, no build or suite running at any cell |
| Configuration | `durability = group`, `statistics_update` by arm; C02 the archive's keys but for the log's place, templates `mixed`, 16 terminals, 1 warehouse |
| Data | one btree of 400,000 rows with an index, past a pool of 2,048 frames (1 core) and 4,096 (4 cores); C02 inside its pool |
| Baseline | the engine before the stage, as arm `base`. No earlier file reads a gather beside a workload but CY-Q31's of a relation gather, another shape. `db-perf-archive` holds no gather case. PostgreSQL was not run |
| Raw | `archive/plan-ae-002-s1/`: `run1.json` to `run3.json`, their `.out`, the rules of runs 2 and 3 |

## Arms

`base`; `manual` with no gather; `auto`, the default; `endless`, which is `manual` with 64
gathers of every column queued before each cell. Interleaved, order rotated by
round. `light` is 4 sessions that pause 10 ms, nine reads to an update; `paced` the
same with no update; the rest 8 sessions a core with no pause.

## Run 1: every cell, 3 rounds

Means of the rounds; latencies in µs, from the client. `oltpc` reports no p0 or p25;
Delivery is a deferred queue and is left to the raw file. C02's CPU is spread over its
ramp-up too.

| cell | arm | tps | p0 | p25 | p50 | p95 | p99 | CPU µs/op | steps |
|---|---|---|---|---|---|---|---|---|---|
| `past-1c` light, read | base | 362 | 97 | 624 | 811 | 1,081 | 2,563 | 221.1 | - |
| `past-1c` light, read | manual | 364 | 77 | 609 | 782 | 1,063 | 1,129 | 225.6 | 0 |
| `past-1c` light, read | auto | 364 | 86 | 599 | 771 | 1,060 | 1,128 | 225.5 | 432 |
| `past-1c` light, read | endless | 365 | 65 | 570 | 732 | 1,041 | 1,120 | 225.8 | 1,052 |
| `past-1c` light, update | base | 362 | 295 | 1,017 | 1,332 | 1,905 | 3,949 | 221.1 | - |
| `past-1c` light, update | manual | 364 | 401 | 954 | 1,257 | 1,977 | 4,867 | 225.6 | 0 |
| `past-1c` light, update | auto | 364 | 402 | 947 | 1,211 | 1,937 | 2,965 | 225.5 | 432 |
| `past-1c` light, update | endless | 365 | 333 | 933 | 1,233 | 2,017 | 3,015 | 225.8 | 1,052 |
| `past-1c` paced, read | base | 377 | 56 | 375 | 445 | 622 | 746 | 157.9 | - |
| `past-1c` paced, read | manual | 376 | 58 | 402 | 471 | 641 | 840 | 156.3 | 0 |
| `past-1c` paced, read | auto | 374 | 43 | 413 | 501 | 719 | 890 | 151.8 | 1,147 |
| `past-1c` paced, read | endless | 375 | 45 | 383 | 468 | 637 | 820 | 161.3 | 1,491 |
| `past-1c` read | base | 119,655 | 12 | 50 | 55 | 110 | 135 | 7.2 | - |
| `past-1c` read | manual | 120,252 | 13 | 49 | 55 | 110 | 135 | 7.2 | 0 |
| `past-1c` read | auto | 120,826 | 12 | 49 | 54 | 109 | 132 | 7.1 | 0 |
| `past-1c` read | endless | 119,920 | 12 | 49 | 54 | 109 | 126 | 7.2 | 1 |
| `past-1c` update | base | 50,934 | 23 | 101 | 109 | 145 | 481 | 16.5 | - |
| `past-1c` update | manual | 47,624 | 17 | 100 | 109 | 174 | 379 | 16.2 | 0 |
| `past-1c` update | auto | 48,852 | 23 | 100 | 109 | 168 | 403 | 16.3 | 0 |
| `past-1c` update | endless | 45,736 | 16 | 100 | 109 | 200 | 519 | 16.4 | 0 |
| `past-1c` insert | base | 105,547 | 15 | 60 | 64 | 92 | 210 | 8.0 | - |
| `past-1c` insert | manual | 105,741 | 16 | 60 | 63 | 93 | 206 | 8.0 | 0 |
| `past-1c` insert | auto | 106,673 | 15 | 60 | 63 | 93 | 190 | 7.9 | 0 |
| `past-1c` insert | endless | 107,815 | 16 | 60 | 64 | 94 | 208 | 8.0 | 0 |
| `past-4c` light, read | base | 364 | 79 | 649 | 802 | 1,107 | 1,352 | 435.7 | - |
| `past-4c` light, read | manual | 363 | 95 | 703 | 844 | 1,173 | 1,391 | 500.6 | 0 |
| `past-4c` light, read | auto | 363 | 83 | 671 | 816 | 1,132 | 1,317 | 482.4 | 288 |
| `past-4c` light, read | endless | 364 | 92 | 652 | 810 | 1,147 | 1,343 | 475.1 | 1,143 |
| `past-4c` light, update | base | 364 | 345 | 888 | 1,126 | 1,796 | 2,957 | 435.7 | - |
| `past-4c` light, update | manual | 363 | 240 | 867 | 1,045 | 1,707 | 4,398 | 500.6 | 0 |
| `past-4c` light, update | auto | 363 | 334 | 875 | 1,083 | 1,802 | 4,089 | 482.4 | 288 |
| `past-4c` light, update | endless | 364 | 278 | 870 | 1,073 | 1,830 | 4,087 | 475.1 | 1,143 |
| `past-4c` paced, read | base | 374 | 66 | 452 | 528 | 658 | 904 | 357.9 | - |
| `past-4c` paced, read | manual | 374 | 68 | 442 | 522 | 651 | 966 | 357.6 | 0 |
| `past-4c` paced, read | auto | 375 | 53 | 421 | 501 | 640 | 928 | 328.0 | 1,302 |
| `past-4c` paced, read | endless | 374 | 68 | 434 | 513 | 652 | 883 | 357.2 | 2,366 |
| `past-4c` read | base | 385,643 | 13 | 58 | 75 | 161 | 287 | 9.2 | - |
| `past-4c` read | manual | 388,201 | 14 | 52 | 75 | 166 | 264 | 9.1 | 0 |
| `past-4c` read | auto | 389,405 | 14 | 51 | 72 | 149 | 249 | 9.1 | 0 |
| `past-4c` read | endless | 387,550 | 14 | 58 | 73 | 159 | 263 | 9.2 | 32 |
| `past-4c` update | base | 86,649 | 27 | 162 | 220 | 585 | 1,198 | 22.4 | - |
| `past-4c` update | manual | 92,904 | 23 | 162 | 224 | 622 | 1,217 | 22.6 | 0 |
| `past-4c` update | auto | 93,081 | 30 | 164 | 223 | 581 | 1,206 | 22.6 | 0 |
| `past-4c` update | endless | 85,886 | 30 | 162 | 221 | 598 | 1,221 | 22.4 | 0 |
| `past-4c` insert | base | 144,385 | 22 | 118 | 155 | 436 | 865 | 13.6 | - |
| `past-4c` insert | manual | 146,492 | 24 | 118 | 145 | 562 | 866 | 13.7 | 0 |
| `past-4c` insert | auto | 148,470 | 22 | 118 | 144 | 429 | 865 | 13.5 | 0 |
| `past-4c` insert | endless | 149,194 | 25 | 117 | 140 | 459 | 865 | 13.5 | 0 |
| `c02` new_order | base | 13,454 | - | - | 1,043 | 2,879 | 4,117 | 226.6 | - |
| `c02` new_order | manual | 13,688 | - | - | 1,028 | 2,822 | 4,054 | 224.4 | 0 |
| `c02` new_order | auto | 13,744 | - | - | 1,033 | 2,826 | 4,007 | 225.2 | 0 |
| `c02` new_order | endless | 13,688 | - | - | 1,028 | 2,806 | 4,006 | 224.5 | 0 |
| `c02` order_status | base | 13,454 | - | - | 404 | 867 | 1,308 | 226.6 | - |
| `c02` order_status | manual | 13,688 | - | - | 405 | 854 | 1,266 | 224.4 | 0 |
| `c02` order_status | auto | 13,744 | - | - | 407 | 855 | 1,232 | 225.2 | 0 |
| `c02` order_status | endless | 13,688 | - | - | 406 | 852 | 1,228 | 224.5 | 0 |
| `c02` payment | base | 13,454 | - | - | 965 | 3,226 | 4,677 | 226.6 | - |
| `c02` payment | manual | 13,688 | - | - | 950 | 3,203 | 4,558 | 224.4 | 0 |
| `c02` payment | auto | 13,744 | - | - | 955 | 3,162 | 4,469 | 225.2 | 0 |
| `c02` payment | endless | 13,688 | - | - | 961 | 3,170 | 4,561 | 224.5 | 0 |
| `c02` stock_level | base | 13,454 | - | - | 425 | 823 | 1,080 | 226.6 | - |
| `c02` stock_level | manual | 13,688 | - | - | 425 | 821 | 1,072 | 224.4 | 0 |
| `c02` stock_level | auto | 13,744 | - | - | 424 | 821 | 1,107 | 225.2 | 0 |
| `c02` stock_level | endless | 13,688 | - | - | 420 | 822 | 1,084 | 224.5 | 0 |

`past-4c` update is bimodal in every arm (45,000 to 110,000 a second) and refuses 3
to 29 statements a cell in every arm, the pool being small for 32 writers.

**Read against the order's rule** - an arm's mean outside the other's lowest and
highest round - 45 comparisons a pair (`run1-outside.out`):

| pair | worse outside | better outside |
|---|---|---|
| `auto` against `manual` | 4 | 12 |
| `endless` against `manual` | 3 | 5 |
| `manual` against `base` | 4 | 11 |

With three rounds a mean falls outside by chance, and it falls on the better side
more often. The worse ones:

| cell | read | what became of it |
|---|---|---|
| `past-1c` paced, `auto`, p50 and tps | 501 against 446 to 488; 374.3 against 374.8 to 376.3 | repeated, run 2 |
| `past-1c` paced, `manual` against `base`, p99 | 840 against 692 to 778 | repeated, runs 2 and 3 |
| `past-1c` update, `manual` against `base`, tps; `endless`, p99 | 47,624 against 48,728 to 53,703; 519 against 345 to 423 | repeated, run 2 |
| **`past-4c` light, update p50**, `auto` and `endless` | 1,083 and 1,074 against 1,027 to 1,068 | **not repeated**; `base`, with no gather, read 1,126 |
| **`past-4c` light**, `manual` against `base`, read p50, update p99 | 844 against 764 to 831; 4,398 against 2,353 to 3,628 | **not repeated** |
| `past-1c` insert, `endless`, p50 | 63.6 against 63.2 to 63.5 | not repeated; 0 steps were taken |
| C02 Stock-Level p99, `auto` | 1,107 against 1,057 to 1,093 | not repeated; no gather was even asked for |

## Run 2: the doubtful cells at one core, 8 rounds

Its rule was written first (`run2-rule.md`): refuted where the mean is outside the
range, or the arm is worse in 7 of 8 rounds.

| cell | pair | tps | p50 | p99 |
|---|---|---|---|---|
| paced | `auto` / `manual` | +0.4 %, worse in 2 | -3.1 %, 4 | -39.5 %, 3 |
| paced | `endless` / `manual` | +0.7 %, 0 | -10.3 %, 0 | -34.1 %, 3 |
| paced | `manual` / `base` | -0.1 %, 4 | -1.4 %, 2 | **+65.2 %, 5: outside** |
| update | `auto` / `manual` | -6.4 %, 6 | 0.0 %, 3 | +9.8 %, 6 |
| update | `endless` / `manual` | +5.2 %, 3 | -0.1 %, 3 | -12.0 %, 2 |
| update | `manual` / `base` | -5.6 %, 5 | 0.0 %, 4 | +46.7 %, 5 |

H1 is not refuted. **H2 was, by that rule, at one cell**: `manual`'s p99 read 1,949
against `base`'s 1,142 to 1,234, carried by three rounds (3,820, 3,382, 2,553), the
other five reading 1,133 to 1,197. `auto`, which runs the same code and more, had none.

## Run 3: that cell against an A/A, 14 rounds

Its rule was also written first (`run3-rule.md`). Two `base` arms and `manual`.

| | rounds | p99 median | p99 over 1,400 µs | p50 median |
|---|---|---|---|---|
| `base` | 28 | 1,177 | 1 (1,842) | 900 |
| `manual` | 14 | 1,161 | 1 (2,007) | 897 |

One-sided Fisher p 0.56: H2 is not refuted there. The slow reads of both arms come
as stalls of 3 to 6 ms that hold all four sessions at the same moment. Estimate: the
data file's drive (basis: the shape, and `io.page_read` as the first wait;
confidence: medium; no device trace was taken).

## H6

One relation of 400,000 rows, no client, 1 core. Under `auto`: one gather by the
engine, 200 leaves, 587 steps, 44.9 ms in all, the longest 298 µs, 210 pages read off the
reactor. In the 40 s after: **0 gathers, 0 steps, 0 looks, 0 bytes written, 0 read**;
CPU 940 ms against `manual`'s 1,000.

**The order's idle hour was not waited out.** 40 s passes no 10-minute gap; a cell of
the suite moves a clock past it instead (`tests/column_statistics_test.cpp`).

## Waits (last run)

ASH at 100 ms and `sys.wait_stats` deltas, run 1's last round; totals over sessions.

| cell | `manual` | `auto` | `endless` |
|---|---|---|---|
| `past-1c` light | page read 394 ms, run queue 147, commit flush 48 | 365, 128, 35; scan ring read 2 | 354, 122, 36; 4 |
| `past-1c` paced | run queue 53, page read 11 | 108, 6; 1 | 73, 66; 0 |
| `past-1c` read | run queue 7,722, page read 762 | 7,649, 798 | 7,690, 797 |
| `past-1c` update | run queue 5,335, commit flush 5,293, eviction retry 448 | 5,385, 4,987, 365 | 5,236, 5,130, 368 |
| `past-1c` insert | run queue 6,157, commit flush 5,956 | 6,340, 6,043 | 6,322, 5,986 |
| `past-4c` update | commit flush 57,138, run queue 11,070 | 57,256, 10,762 | 55,921, 11,055 |
| `past-4c` insert | commit flush 64,040, run queue 7,433 | 64,341, 7,268 | 63,457, 7,677 |
| C02 | lock wait 111,755, commit flush 31,314 | 111,591, 31,236 | 111,828, 31,458 |

A gather's own reads (`io.scan_ring_read`) reach 4 ms in 5 s.

## What was cut, and the budget

- **Cut**: the data inside the pool at `points` (C02 alone is inside), 1 core inside
  the pool, the idle hour, a repeat of `past-4c` light, the log on a real device.
- **S5 repeats `past-4c` light first**, with 8 rounds or more.
- **The stage is over its 25 minutes.** Measuring took 22 (13, 4.5 and 3.6), the three full suites about 20,
  and builds, focused tests and a smoke, 10 minutes of it hung, some 20 more. Estimate of the whole: 60 (confidence: medium).
