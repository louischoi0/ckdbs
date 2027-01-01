# IO-AE-001-S6 - what `WARM` as an option costs C01 and C02

[measured] **No cost is shown where nobody sends a `WARM`: H7 holds.** 0 of 18 figures red, in each of two gates; the second read `37a629e7c`, the commit before the landed one (§6).

[measured] **Wrong asks were not bounded, and now are: H4 was refuted on the first engine and is not refuted on the landed one, at C02, the one scenario read there.** With a bound on reads in flight alone, a session
asking for 64 unused keys every 2 ms cost **21.7 % of C01's throughput and 14.0 % of C02's**. The setting became a rate, then the rate's ceiling was halved. At 1,000 keys a second, over eleven cells of it in three readings, no red figure
repeated, and the last reading had none of nine red (throughput +0.07 %). **A small cost remains**: New-Order's p50 was 0.2 to 1.3 % worse in each reading, inside the spread and so not red, but +1.04 % with p 0.007 over the three together: it is real, and it is what a session misusing the option at its widest setting costs (§3).

Order: `instructions/v3.7.0/workorder-io-ae-001-a-key-warmed-ahead.md`, S6; the operator's condition is `raft-marks-2027-01-01.md` §1. No gain was to be shown and none was read.

## Stamp

| | |
|---|---|
| Worktree | `wf-io-ae-001` |
| Opening engine, `A` and `A2` | `fd624122f`, `Release`, sha256 `d48f578519fadb30...` |
| Engines read, `B`, `P`, `F` | gate 1 `50cdcb98d` (`v3.7.11-159`); gate 2 `37a629e7c` (`v3.7.11-160`); gate 3, all three readings, **`ecd736149`** (`v3.7.11-161-gecd736149`, the landed engine, sha256 `a33dc1c5618156d0...`) |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on the host's NVMe, xfs. CLA's proposal, adopted under auto gate. No drive probe was taken, so it says nothing of a rested drive |
| Host | the ukjin workstation; server on CPUs 0 to 3, driver on 4 to 7, asker on 8. Load average 1.7 to 5.2 at the cells' starts, each in its row. Each row's `builds`, a count of processes whose command line names a compiler, `cmake --build` or `ctest`, is 0 in gates 1 and 3 and **1 from 06:36 (KST) on in gate 2**, 25 of its 34 cells, every arm among them. What the process was is not recorded; a review was queueing its own build on the same lock then, and a command line that waits is counted too `[hypothesis]`; the load average did not rise with it (4.4 to 4.9, against 4.8 to 5.2 before) |
| Shape | the archive's C01 (10 warehouses) and C02 (1), 16 terminals, templates `mixed`, `cores = 4`, pool 262,144 frames, `disk_queue = ring`; **2 s of ramp-up and 10 s measured**, far short of the archive's own, so no figure here is set beside the archive's |
| Arms | `A`, `A2` the opening engine twice; `B` the option off; `P` 8 wrong keys 255 times a second; `F` 64 wrong keys every 2 ms. `P` and `F` with the setting at its widest |
| Window | 2027-01-02 06:15 to 06:50 and 07:15 to 07:19 (KST), every cell under `mlock measure` |
| Budget | **over**: about 39 minutes of the stage's 25, release builds included, and by estimate about 86 of the milestone's 80. Gates 2 and 3 are the cause, each owed by a red one before it |
| Rule | `archive/io-ae-001-s6/rule.md`, written before the first cell and added to before each later gate |
| Raw | `archive/io-ae-001-s6/gate-*.json`, every cell with its `sys.meta` `warm` section and the asker's latencies; `table.py` renders the tables below |
| Suite | the order's §7, S6 |

**Red** is a median outside the base's spread on the losing side with a one-sided permutation p under 0.05. A red figure is read once more, and is a regression if red again. With 6 base loads and 3 of an arm the smallest p there is 1 in 84, 0.012.
Delivery is a deferred queue and is left out. Only p50 and p99 are kept by the driver; p0 and p25 are not.

## 1. Gate 1: a bound on reads in flight (`50cdcb98d`)

C01:

| figure | base (spread) | B | P | F |
|---|---|---|---|---|
| tps | 13,006 (12,681 to 13,198) | 12,724 -2.17 %, p 0.145 | 12,732 -2.11 %, p 0.061 | **10,188 -21.67 %, p 0.012, red** |
| new_order p50 µs | 1,472 (1,457 to 1,491) | 1,490 +1.22 %, p 0.186 | **1,508 +2.45 %, p 0.024, red** | **1,765 +19.90 %, p 0.012, red** |
| new_order p99 µs | 8,438 (7,983 to 9,411) | 10,080 +19.46 %, p 0.136 | 8,822 +4.55 %, p 0.323 | **13,177 +56.16 %, p 0.012, red** |
| payment p50 µs | 638 (634 to 649) | 641 +0.47 %, p 0.547 | 638 +0.00 %, p 0.250 | **698 +9.40 %, p 0.012, red** |
| payment p99 µs | 2,284 (2,112 to 2,485) | 2,332 +2.08 %, p 0.298 | 2,333 +2.12 %, p 0.424 | **3,458 +51.37 %, p 0.012, red** |
| order_status p50 µs | 808 (803 to 814) | 814 +0.68 %, p 0.221 | 811 +0.31 %, p 0.107 | **969 +19.85 %, p 0.012, red** |
| order_status p99 µs | 3,506 (3,051 to 3,957) | 3,564 +1.67 %, p 0.259 | 3,445 -1.73 %, p 0.558 | **6,338 +80.80 %, p 0.012, red** |
| stock_level p50 µs | 720 (708 to 725) | 732 +1.74 %, p 0.509 | 731 +1.60 %, p 0.057 | **805 +11.88 %, p 0.012, red** |
| stock_level p99 µs | 2,122 (2,058 to 2,182) | 2,328 +9.73 %, p 0.145 | **2,190 +3.23 %, p 0.037, red** | **3,341 +57.48 %, p 0.012, red** |
| server CPU µs a transaction (no bar) | 222 (218 to 222) | 223 +0.80 %, p 0.012 | 226 +2.11 %, p 0.012 | 269 +21.38 %, p 0.012 |

C02:

| figure | base (spread) | B | P | F |
|---|---|---|---|---|
| tps | 13,109 (12,935 to 13,258) | 13,068 -0.31 %, p 0.466 | 13,052 -0.43 %, p 0.214 | **11,268 -14.04 %, p 0.012, red** |
| new_order p50 µs | 1,062 (1,058 to 1,065) | 1,058 -0.38 %, p 0.329 | **1,068 +0.56 %, p 0.012, red** | **1,230 +15.82 %, p 0.012, red** |
| new_order p99 µs | 4,239 (4,175 to 4,308) | 4,155 -1.98 %, p 0.991 | 4,155 -1.98 %, p 0.941 | **5,092 +20.12 %, p 0.012, red** |
| payment p50 µs | 1,013 (992 to 1,047) | 1,024 +1.09 %, p 0.174 | 1,047 +3.36 %, p 0.033 | **1,182 +16.68 %, p 0.012, red** |
| payment p99 µs | 4,923 (4,753 to 5,107) | 4,831 -1.87 %, p 0.505 | 5,008 +1.73 %, p 0.300 | **6,188 +25.70 %, p 0.012, red** |
| order_status p50 µs | 413 (405 to 421) | 411 -0.48 %, p 0.776 | 411 -0.48 %, p 0.623 | **466 +12.83 %, p 0.012, red** |
| order_status p99 µs | 1,338 (1,263 to 1,375) | 1,295 -3.18 %, p 0.825 | 1,245 -6.92 %, p 1.000 | **1,570 +17.38 %, p 0.012, red** |
| stock_level p50 µs | 427 (423 to 433) | 434 +1.64 %, p 0.377 | 427 +0.00 %, p 0.461 | **493 +15.46 %, p 0.012, red** |
| stock_level p99 µs | 1,150 (1,083 to 1,170) | 1,121 -2.48 %, p 0.628 | 1,084 -5.70 %, p 0.951 | **1,461 +27.10 %, p 0.012, red** |
| server CPU µs a transaction (no bar) | 232 (230 to 233) | 233 +0.75 %, p 0.238 | 235 +1.61 %, p 0.012 | 276 +19.01 %, p 0.012 |

**Why the bound did not bound.** `F` brought in 340,000 to 384,000 pages a cell, all it asked for, about 28,000 to 32,000 a second. At most 64 were in flight, but a read is done in microseconds, so 64 in flight is no limit to how many a second.
A page costs about 16 to 17 µs of server CPU by the arms' difference, and a frame of the pool.

## 2. Gate 2: a rate of at most 2,000 keys a second (`37a629e7c`)

C01:

| figure | base (spread) | B | P | F |
|---|---|---|---|---|
| tps | 13,235 (12,990 to 13,361) | 13,424 +1.43 %, p 0.976 | 13,056 -1.36 %, p 0.179 | 13,040 -1.48 %, p 0.072 |
| new_order p50 µs | 1,458 (1,438 to 1,509) | 1,448 -0.69 %, p 0.656 | 1,477 +1.30 %, p 0.214 | 1,489 +2.13 %, p 0.171 |
| new_order p99 µs | 8,082 (7,410 to 9,335) | 7,606 -5.90 %, p 0.856 | 8,299 +2.68 %, p 0.422 | 8,489 +5.03 %, p 0.343 |
| payment p50 µs | 630 (617 to 649) | 638 +1.35 %, p 0.299 | 632 +0.40 %, p 0.506 | 629 -0.08 %, p 0.549 |
| payment p99 µs | 2,188 (2,078 to 2,282) | 2,091 -4.43 %, p 0.965 | 2,223 +1.60 %, p 0.193 | 2,280 +4.20 %, p 0.131 |
| order_status p50 µs | 801 (796 to 812) | 802 +0.12 %, p 0.553 | 810 +1.12 %, p 0.119 | 808 +0.87 %, p 0.156 |
| order_status p99 µs | 3,131 (2,717 to 3,317) | 3,125 -0.19 %, p 0.617 | 3,245 +3.64 %, p 0.263 | 3,267 +4.34 %, p 0.295 |
| stock_level p50 µs | 714 (697 to 727) | 718 +0.49 %, p 0.468 | 722 +1.05 %, p 0.191 | 721 +0.91 %, p 0.188 |
| stock_level p99 µs | 2,043 (1,934 to 2,184) | 1,954 -4.36 %, p 0.940 | 2,154 +5.43 %, p 0.309 | 2,121 +3.82 %, p 0.209 |
| server CPU µs a transaction (no bar) | 221 (219 to 224) | 218 -1.38 %, p 1.000 | 223 +0.85 %, p 0.158 | 223 +0.72 %, p 0.316 |

C02:

| figure | base (spread) | B | P | F |
|---|---|---|---|---|
| tps | 13,257 (12,954 to 13,355) | 13,283 +0.20 %, p 0.869 | 13,290 +0.25 %, p 0.678 | 13,244 -0.10 %, p 0.726 |
| new_order p50 µs | 1,064 (1,058 to 1,068) | 1,064 +0.00 %, p 0.496 | **1,080 +1.50 %, p 0.012, red** | 1,065 +0.09 %, p 0.143 |
| new_order p99 µs | 4,150 (4,129 to 4,255) | 4,108 -1.00 %, p 0.867 | 4,213 +1.53 %, p 0.081 | 4,136 -0.33 %, p 0.726 |
| payment p50 µs | 1,008 (1,002 to 1,025) | 990 -1.74 %, p 0.920 | 989 -1.84 %, p 0.965 | 1,012 +0.45 %, p 0.399 |
| payment p99 µs | 4,795 (4,698 to 5,056) | 4,778 -0.35 %, p 0.711 | 4,800 +0.10 %, p 0.686 | 4,777 -0.38 %, p 0.668 |
| order_status p50 µs | 416 (408 to 426) | 409 -1.56 %, p 0.804 | 424 +2.05 %, p 0.121 | 419 +0.84 %, p 0.301 |
| order_status p99 µs | 1,258 (1,216 to 1,379) | 1,292 +2.66 %, p 0.367 | 1,274 +1.23 %, p 0.581 | 1,225 -2.66 %, p 0.890 |
| stock_level p50 µs | 427 (418 to 441) | 429 +0.47 %, p 0.434 | 438 +2.58 %, p 0.139 | 429 +0.47 %, p 0.471 |
| stock_level p99 µs | 1,118 (1,066 to 1,138) | 1,076 -3.76 %, p 0.753 | 1,111 -0.63 %, p 0.427 | 1,136 +1.61 %, p 0.362 |
| server CPU µs a transaction (no bar) | 231 (231 to 234) | 231 +0.11 %, p 0.835 | 233 +0.71 %, p 0.104 | 234 +1.06 %, p 0.182 |

`P` is red at C02 in New-Order's p50, as it was in gate 1. By the rule that is a regression, though it is 16 µs. The ceiling went to 1,000.

## 3. Gate 3: a rate of at most 1,000 (`ecd736149`), C02 alone

| figure | base (spread) | P | F |
|---|---|---|---|
| tps | 13,277 (13,030 to 13,413) | 13,264 -0.10 %, p 0.501 | 13,284 +0.05 %, p 0.646 |
| new_order p50 µs | 1,061 (1,054 to 1,078) | 1,063 +0.19 %, p 0.585 | 1,063 +0.19 %, p 0.280 |
| new_order p99 µs | 4,118 (4,023 to 4,216) | 4,090 -0.67 %, p 0.723 | 4,134 +0.40 %, p 0.312 |
| payment p50 µs | 1,014 (1,004 to 1,024) | 1,014 +0.05 %, p 0.211 | 1,003 -1.04 %, p 0.881 |
| payment p99 µs | 4,792 (4,635 to 5,078) | 4,793 +0.02 %, p 0.576 | 4,843 +1.06 %, p 0.479 |
| order_status p50 µs | 412 (402 to 416) | 409 -0.73 %, p 0.670 | 416 +0.97 %, p 0.153 |
| order_status p99 µs | 1,264 (1,211 to 1,466) | 1,262 -0.20 %, p 0.647 | 1,228 -2.89 %, p 0.833 |
| stock_level p50 µs | 430 (419 to 433) | 430 -0.12 %, p 0.402 | **441 +2.44 %, p 0.012, red** |
| stock_level p99 µs | 1,112 (1,071 to 1,187) | 1,134 +2.02 %, p 0.391 | 1,094 -1.57 %, p 0.765 |
| server CPU µs a transaction (no bar) | 231 (230 to 234) | 232 +0.49 %, p 0.352 | 231 +0.10 %, p 0.476 |

`F`'s Stock-Level p50, red for the first time, was read once more:

| figure | base (spread) | F |
|---|---|---|
| tps | 13,318 (13,261 to 13,381) | **13,219 -0.74 %, p 0.045, red** |
| new_order p50 µs | 1,055 (1,045 to 1,082) | 1,069 +1.33 %, p 0.154 |
| new_order p99 µs | 4,094 (3,998 to 4,157) | 4,172 +1.91 %, p 0.145 |
| payment p50 µs | 1,014 (999 to 1,046) | 1,018 +0.34 %, p 0.542 |
| payment p99 µs | 4,778 (4,676 to 4,859) | 4,817 +0.83 %, p 0.095 |
| order_status p50 µs | 411 (406 to 422) | 416 +1.22 %, p 0.255 |
| order_status p99 µs | 1,220 (1,145 to 1,229) | 1,216 -0.29 %, p 0.554 |
| stock_level p50 µs | 427 (425 to 441) | 425 -0.47 %, p 0.928 |
| stock_level p99 µs | 1,086 (1,043 to 1,104) | **1,113 +2.53 %, p 0.012, red** |
| server CPU µs a transaction (no bar) | 231 (231 to 233) | 232 +0.22 %, p 0.302 |

**It did not repeat, so the gate closes by the rule written before that reading.** Two other figures were red in it, throughput (-0.74 %) and Stock-Level's p99 (+2.53 %). Neither was in the first, where they read +0.05 and -1.57 %.
The second reading's rule let the one figure decide, which was narrower than the rule before it, and the review of this file found that closing unsound. So the two were read again, over five rounds, the rule for it written first:

| figure | base (spread) | F |
|---|---|---|
| tps | 13,240 (13,130 to 13,393) | 13,249 +0.07 %, p 0.486 |
| new_order p50 µs | 1,059 (1,042 to 1,069) | 1,069 +0.94 %, p 0.013 |
| new_order p99 µs | 4,132 (4,068 to 4,244) | 4,194 +1.51 %, p 0.045 |
| payment p50 µs | 1,020 (1,003 to 1,036) | 1,002 -1.76 %, p 1.000 |
| payment p99 µs | 4,852 (4,620 to 5,042) | 4,780 -1.48 %, p 0.781 |
| order_status p50 µs | 412 (399 to 420) | 414 +0.49 %, p 0.177 |
| order_status p99 µs | 1,230 (1,178 to 1,282) | 1,259 +2.36 %, p 0.018 |
| stock_level p50 µs | 426 (422 to 437) | 428 +0.47 %, p 0.195 |
| stock_level p99 µs | 1,092 (1,044 to 1,150) | 1,099 +0.64 %, p 0.301 |
| server CPU µs a transaction (no bar) | 231 (229 to 234) | 232 +0.40 %, p 0.129 |

**Neither repeated and no figure of nine is red: the gate closes.** New-Order's p50 (+0.94 %, p 0.013) lies inside the base's spread, at its edge, and so is not red by the rule; it leaned worse in all three readings (+0.19, +1.33, +0.94 %). Taken
together the three put it at +1.04 %, p 0.007: **a real cost of about 1 %, 11 µs, with the option on, at its widest and misused.** All three readings together, a look taken after the figures were known and so a check and not the gate:

| figure | base (spread) | F |
|---|---|---|
| tps | 13,267 (13,030 to 13,413) | 13,261 -0.05 %, p 0.305 |
| new_order p50 µs | 1,058 (1,042 to 1,082) | 1,069 +1.04 %, p 0.007 |
| new_order p99 µs | 4,123 (3,998 to 4,244) | 4,154 +0.75 %, p 0.028 |
| payment p50 µs | 1,014 (999 to 1,046) | 1,003 -1.13 %, p 0.986 |
| payment p99 µs | 4,803 (4,620 to 5,078) | 4,817 +0.29 %, p 0.433 |
| order_status p50 µs | 411 (399 to 422) | 416 +1.22 %, p 0.058 |
| order_status p99 µs | 1,229 (1,145 to 1,466) | 1,242 +1.06 %, p 0.349 |
| stock_level p50 µs | 427 (419 to 441) | 428 +0.23 %, p 0.079 |
| stock_level p99 µs | 1,093 (1,043 to 1,187) | 1,107 +1.28 %, p 0.199 |
| server CPU µs a transaction (no bar) | 231 (229 to 234) | 232 +0.20 %, p 0.144 |

## 4. What the asks did

| gate, arm | keys asked a cell | pages read a cell |
|---|---|---|
| 1, `F`, C01 / C02 | 341,440 to 345,280 / 383,168 to 384,320 | 339,645 to 344,545 / 382,403 to 383,964 |
| 2, `F`, C01 / C02 | 347,712 to 350,464 / 384,832 to 385,344 | 20,109 to 20,451 / 19,581 to 19,722 |
| 3, three readings, `F`, C02 | 384,128 to 385,088 | 9,948 to 10,414 |
| 2, `P`, C01 / C02 | 22,456 to 22,768 / 24,504 to 24,576 | 22,444 to 22,814 / 24,458 to 24,591 |
| 3, `P`, C02 | 24,528 to 24,568 | 12,520 to 12,543 |

No arm is void. What is past the rate is `warm_dropped_rate`. An ask of 8 keys was answered in 107 to 126 µs at the p50 and one of 64 in 123 to 143 in gate 3's first two readings.

## 5. Waits, gate 2's sampled round (ASH at 10 Hz, one cell each, in no median)

| event, share of samples | C01 `A` | C01 `F` | C02 `A` | C02 `F` |
|---|---|---|---|---|
| on CPU | 58.8 % | 59.0 % | 22.0 % | 26.6 % |
| `commit.wal_flush` | 32.2 % | 31.5 % | 22.0 % | 20.1 % |
| `app.lock_wait` | 6.1 % | 5.1 % | 55.8 % | 52.8 % |
| `io.page_read` | 2.9 % | 4.4 % | 0.2 % | 0.5 % |
| samples | 1,922 | 1,893 | 2,164 | 2,122 |

What grows is `io.page_read`, whose total there goes from 14.1 to 19.6 s at C01 and from 0.95 to 1.82 s at C02; a warm's own parks are in it (`warm_parks`).

## 6. What was not read

- **C01 at the landed ceiling.** It was not red at twice the rate, and the landed ceiling only lets less through. Its medians under `P` and `F` in gate 2 lean worse: throughput -1.4 and -1.5 %.
- **H7 on `ecd736149`.** Gate 2 read it on `37a629e7c`. What changed after is the ceiling, the refusal of a config value past 32 bits, and an unused accessor.
- The waits of `P` and `B`, and any wait on the landed engine; C03 and C04; `disk_queue = thread`; a real commit wait; any gain under the setting, whose ceiling is below the rate most of S1's and S4's cells asked at.
- Gate 1 stopped after 3 timed rounds of the 4 `rule.md` names, and has no sampled round. Gate 0 was three cells, stopped (`rule.md` says two; the file holds `A`, `A2` and `B`): each copied 1.1 GB of retired log. Nobody reads it.

**For the engine.** The cost of a hint is how many a second, and a bound on how many at once says nothing of that where the device is fast. The same holds for any later work that reads ahead of a statement through the pool.
