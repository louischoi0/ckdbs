# PLAN-AF-001-S5 - the close: how many rows an exact search answers in time, what it costs C02, and what the milestone costs everything else

**An exact search stays under 10 ms at p99 to 11,000, 6,000 and 7,000 rows in memory at 384, 768 and 1,536 dimensions, and to 360, 290 and 310 rows off the device.** Beside 200 searches a second of 1,000 rows, C02 runs 11,423 tps where the opening build, whose query layer answers them, runs 10,322, and 13,309 with none.
**A statement with no distance pays nothing that is read here, after one fix**: a read sent as text had lost 1.1 %, and reads -0.3 % (p 0.20) since. CLA's recommendation is that no order for an approximate index be written now (below); the decision is the operator's.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-plan-af-001-the-nearest-rows-by-distance.md`, S5 |
| `A`, and `A2` the same file | `d71c6cf4c` (`v3.7.11-144-gd71c6cf4c`), the commit the milestone was cut from; `server-d71c6cf4c` `017b8b4b64015861...` |
| `B` of `count`, `stream`, `place`, `keys-1` | `8ca3b10ab` (`v3.7.11-153-g8ca3b10ab`), S4's; `c0a84225e570fc05...` |
| `B` of `placed-2`, `oltpc-2`, `oltpc-c03`, `placed-oltpc`, `placed-c02` | **the closing engine, `c65df56c4`** (`v3.7.11-156-gc65df56c4`): S4's and two `reserve`s; `server-fix1` `861ab65ac007c9b4...` |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over the NVMe (`/dev/mapper/fedora-root`). CLA's proposal, adopted under auto gate (runner run 1798829283313), not the operator's. No sync cost is read |
| Host | the ukjin workstation; the server on CPU 0 (one core) or 0-3; the searcher on CPU 8, `oltpc` on 4-7. No build or suite beside a cell |
| Window | 2027-01-02 04:00 to 05:27 (KST), and `placed-c02` from 05:37 to 05:43, after the suite it waited for; every run under `mlock measure` |
| Drivers | `tools/plan_af_001_s5.py`, new; `tools/relinked_keys.py`, new; `tools/vheap_aa_001_close.py`, `tools/key_ab_001_close.py` and `tools/type_ac_001_s4.py`, unchanged |
| Raw | `archive/plan-af-001-s5/`: `rule.md`, written before the runs, each addition dated by what had been read; each run's JSON (gzip) and report |

`db-perf-archive` at `0c0af0b` was read first: it holds no build after `v3.7.6` and no search by distance.

## The counts

The largest count of the grid whose p99 is under the bar in both rounds, as every smaller one's is; in brackets the grid's next count:

| dimensions | memory, 1 ms | 5 ms | 10 ms | device, 1 ms | 5 ms | 10 ms |
|---|---|---|---|---|---|---|
| 384 | 900 (1,000) | 5,000 (5,500) | 11,000 (12,000) | 20 (30) | 160 (190) | 360 (400) |
| 768 | 700 (800) | 4,000 (4,500) | 6,000 (9,000) | 10 (20) | 100 (130) | 290 (330) |
| 1,536 | 400 (500) | 3,000 (3,500) | 7,000 (8,000) | 10 (20) | 100 (130) | 310 (350) |

One session, one core, nobody beside it, the vector bound in binary and the 10 nearest asked for. At 768 dimensions 9,000 rows read 8.80 and 10.2 ms by round, 9.72 over both, so its true edge lies between 6,000 and 9,000.

768 dimensions, both rounds' samples together:

| rows | throughput | p0 / p25 / p50 / p95 / p99 | server CPU | waits a statement, last round |
|---|---|---|---|---|
| 700, memory | 1,088 tps | 676 / 876 / 892 / 928 / 947 µs | 848 µs | CPU 100 % |
| 4,000 | 225 | 3.97 / 4.25 / 4.34 / 4.65 / 4.85 ms | 4.06 ms | CPU 100 % |
| 10,000 | 107 | 8.71 / 8.92 / 9.17 / 9.86 / 10.2 ms | 8.99 ms | CPU 100 % |
| 10, device | 1,927 | 372 / 455 / 485 / 598 / 738 µs | 174 µs | `io.page_read` 0.16 ms, `io.var_heap_read` 0.15, CPU 0.12 |
| 100 | 334 | 2.33 / 2.75 / 2.89 / 3.39 / 4.37 ms | 1.00 ms | `io.var_heap_read` 1.63 ms, CPU 0.77, `io.page_read` 0.33 |
| 290 | 130 | 6.37 / 7.24 / 7.60 / 8.55 / 9.09 ms | 2.62 ms | the same shape |
| 1,000 | 42.9 | 20.8 / 22.7 / 23.1 / 25.1 / 26.4 ms | 8.55 ms | 13.0, 6.9 and 3.5 ms |

- **A further row in memory costs 0.70, 0.81 and 1.06 µs** at 384, 768 and 1,536 dimensions (the p50s from 5,000 to 11,000 rows, 4,000 to 10,000 and 3,000 to 10,000), and one off the device some 22 µs, two reads.
- S3 and S4 join: 1,000 rows of one tenant read 0.93, 1.18 and 1.54 ms here, and 0.93, 1.17 and 1.50 there.
- Counts to 500 are of tenants of 10 rows that neighbour one another, the rest of tenants of 100. In memory the first are the cheaper, 0.93 µs a row against 1.32 at 768 dimensions, so **1,536's 400 under 1 ms is somewhat high for scattered rows**.
- **1,000 cold rows of 1,536 dimensions read 23.3 ms, where S4 read 49.7**, by the same statement on a copy of the same volume, 3,000 of its rows moved to other tenants first. So S4's "1,536 gains half of what the others do" did not come back; what made either reading is not known.

## C02 beside a stream of searches

One session asks for the 10 nearest of 1,000 rows in memory, 768 dimensions; three rounds, medians with the spread:

| | `B`, none | `B`, 200 a second | `A`, 200 a second | `B`, no pause |
|---|---|---|---|---|
| tps | 13,309 (13,197 to 13,367) | **11,423** (11,333 to 11,428) | 10,322 (10,023 to 10,411) | 7,511 (6,100 to 10,203) |
| new_order p50 / p99, µs | 1,048 / 4,129 | 1,143 / 5,070 | 1,198 / 5,609 | 1,423 / 12,309 |
| payment | 1,012 / 4,693 | 1,067 / 6,169 | 978 / 8,492 | 1,022 / 55,015 |
| order_status | 408 / 1,277 | 441 / 2,450 | 469 / 3,528 | 610 / 5,436 |
| stock_level | 425 / 1,106 | 456 / 2,323 | 494 / 3,577 | 622 / 3,747 |
| the search, p50 / p95 / p99 | - | 2.32 / 2.74 / 18.6 ms | 3.63 / 6.00 / 68.2 | 1.66 / 1.96 / 2.35, 600 a second |
| row lock, µs a transaction (last round) | 720 | 849 | 983 | 874 |
| ASH: lock / CPU / flush | 51 / 26 / 22 % | 54 / 27 / 18 | 58 / 24 / 18 | 53 / 28 / 19 |

- **200 searches a second take 14 % of C02's throughput, and took 22 %.** Each is over a millisecond of one of four cores, and the one warehouse's row waits on whoever holds it there: the lock's share grows, not the CPU's.
- **With no pause, two of three rounds lose 44 and 54 % of C02 and Payment's p99 is 55 and 68 ms.** The third loses 23 %, its p99 6.1 ms. Which core the searcher shares with whom is drawn at the connect, a likely cause and unverified. A search in a tight loop is not a neighbour for a hot row.
- **By the rule's letter Payment's p50 was red** (1,067 over `A`'s 993). The hypothesis, that it reads the queue for one row and not the search - it is over `A`'s spread with no search at all - **was held by a second run at ten warehouses**, written down before it:

| ten warehouses | `B`, none | `B`, 200 a second | `A`, 200 a second |
|---|---|---|---|
| tps | 12,987 | 11,129 (10,923 to 11,324) | 9,315 (9,038 to 10,102) |
| payment p50 / p99, µs | 646 / 2,306 | 664 / 3,268 | 739 / 4,546 |
| new_order | 1,478 / 8,624 | 1,584 / 11,184 | 1,847 / 14,403 |
| order_status | 801 / 3,481 | 840 / 4,800 | 956 / 8,003 |
| stock_level | 725 / 2,151 | 761 / 3,298 | 817 / 3,963 |

  None of the nine is on the losing side. **In this run the searches themselves stalled on both builds**, p95 0.87 and 0.93 s where the p50 is 2.6 and 3.8 ms; the cause was not looked for.

## What a statement with no distance pays

**First read, `keys-1`: red.** One core, 16 sessions, one file each: 18 of 30 figures outside `A`'s spread, throughput -1.2 to -4.5 % in the text read, the range, the update and the two-column read. What an operation runs (`perf stat`) said that most of it is not work: the `int64` key's update has 0.07 % more instructions and 2.9 % more cycles, and the build before TYPE-AC-001 has 2.6 % fewer than `A` and 3.2 % more cycles.

**So the gate was read over ten link orders of each commit**, `tools/relinked_keys.py`. Throughput, medians, and the difference of the means with its one-sided p:

| one core | `A` | `B` before the fix (`placed-1`) | `A` | `B`, closing (`placed-2`) |
|---|---|---|---|---|
| int64 key, read | 208,182 | 209,000, +0.58 % | 208,533 | 208,822, -0.13 %, p 0.37 |
| read as text | 153,874 | 152,156, **-1.14 %, p 0.0016** | 154,476 | 153,866, -0.26 %, p 0.20 |
| range of 100 | 64,953 | 64,620, -0.71 %, p 0.013 | 64,958 | 64,716, -0.31 %, p 0.16 |
| update | 168,728 | 169,097, -0.09 % | 168,908 | 169,209, +0.33 % |
| insert | 178,693 | 178,961, +0.19 % | 179,094 | 179,484, +0.60 % |
| two-column key, read | 171,020 | 174,682, +0.92 % | 173,022 | 175,763, +1.00 % |
| read as text | 138,414 | 136,662, -1.13 %, p 0.016 | 138,441 | 138,036, -0.22 %, p 0.31 |
| range of 100 | 59,365 | 58,634, -1.03 %, p 0.33 | 61,611 | 58,891, -1.76 %, p 0.19 |
| update | 157,102 | 157,479, +0.24 % | 157,151 | 157,641, +0.37 % |
| insert | 173,198 | 173,243, +0.10 % | 173,139 | 173,128, -0.06 % |

- **One cost was real and is gone**: a select list's item had grown by an alias and a distance, and was moved each time the list grew. Two `reserve`s took a text read from 64,759 instructions to 63,865, `A`'s being 63,785. Its cycles in that one file stay 3 % over `A`'s (23,046 against 22,348, from 23,167), which the ten orders do not repeat.
- **The closing build is red nowhere and no loss passes the second test.** The two-column range is the widest cell, 55,483 to 62,853 over the orders of either commit, so its -1.76 % is not resolved.
- A range still runs some 12 instructions a row more, 0.4 %; stated, not fixed.

**C01 to C04**, `oltpc-2`, one file each:

| | tps `A`, `A2` | `B` | `A`'s spread | outside, losing side |
|---|---|---|---|---|
| C01 | 13,275, 13,455 | 12,981 (-3.2 %) | 12,929 to 13,975 | none of 9 |
| C02 | 13,472, 13,236 | 13,063 (-1.8 %) | 12,936 to 13,521 | Payment p50, 1,016 over 1,010 µs |
| C03, cut, three rounds | 5,980, 4,779 | 5,744 (-2.8 %) | 3,590 to 6,034 | none of 9, and nothing resolved |
| C04 | 3,469, 3,525 | 3,445 (-1.7 %) | 3,332 to 3,646 | Payment p50, 75 over 74 µs |

Both red figures were read again, C02 and C04 alone, over ten link orders of each commit (`placed-oltpc`), the gate:

| | tps `A` | `B` | means | Payment p50, `A` | `B` | server CPU an operation |
|---|---|---|---|---|---|---|
| C02 | 13,093 (12,927 to 13,152) | 13,038 | -0.53 %, p 0.26 | 1,021 (1,005 to 1,033) | 1,017 | 232.2 and 232.1 µs |
| C04 | 3,397 (3,214 to 3,879) | 3,392 | -0.99 %, p 0.36 | 76 (75 to 78) | 77 | 191.9 and 191.9 µs |

Neither is red there. **One other figure of the 18 is: C02's order_status p99**, 1,351 µs over `A`'s highest 1,341, means +3.1 %, p 0.043. `oltpc-2` read it 3.7 % high too, at 1,327, inside `A`'s 1,182 to 1,390. The rule speaks of a red *cell*, and C02 was one in both runs, on two figures, so it was **read a third time over ten new link orders** (`placed-c02`), the condition written first:

| C02, ten new orders | `A` | `B` | means |
|---|---|---|---|
| tps | 13,004 (12,822 to 13,050) | 13,048 | +0.70 % |
| order_status p99, µs | 1,353 (1,253 to 1,431) | 1,336 | -0.44 %, p 0.60 |
| Payment p50, µs | 1,023 (995 to 1,033) | 1,012 | -0.70 % |

None of its nine figures is red, and over the two runs' twenty orders together order_status p99 is +1.3 % at p 0.15, where the condition asked for 0.01 or more. **The closing build passes.**

`oltpc-2`'s one file reads 1.7 to 3.2 % low in every scenario. On C02 and C04 that is its placement, as far as the equal CPU over ten orders says; C01, the lowest, and C03 were not read over orders.

Waits, `A` / `B`, share of samples in the last round: C01 CPU 56 / 59, flush 34 / 31, lock 6.5 / 6.9; C02 lock 53 / 53, CPU 24 / 25, flush 22 / 22; C04 flush 53 / 54, CPU 40 / 35. Server CPU an operation: 218 and 221 µs, 228 and 232, 186 and 189.

## `IN ROW`, read again

The manual advised it for a search on a factor S4 has since moved. 100 scattered rows, 16 sessions, in the row over out of it, throughput, two rounds:

| | 128 dimensions | 384 |
|---|---|---|
| in memory | 1.17 (1.17 to 1.17) | 1.12 (1.10 to 1.14) |
| off the device | **2.20** (1.96 to 2.43) | **1.94** (1.72 to 2.16) |

Off the device it was 5.8 to 7.5. The manual and `types.md` say so now.

## What an approximate index would be judged by

**Recommendation: write no order for one now.** The decision is the operator's.

- **Basis.** The scope is a condition over rows that belong to OLTP (TYPE-AC-001-M1), and there is no first consumer (Q7). A condition that leaves up to 6,000 to 11,000 rows in memory is answered exactly in 10 ms at p99, and up to 700 in 1 ms at 768 dimensions. An approximate index earns its place past that: 100,000 rows are 63 ms (S3), and a million of 768 dimensions, by S3's 0.63 µs a row and the 0.81 above, some 0.6 to 0.8 s (estimate; confidence medium, its 3 to 4 GB of vectors in memory).
- **What it would cost**: an answer that depends on the plan, which the engine's rule forbids elsewhere; a structure each `INSERT` and vector `UPDATE` pays for; and the filtered search, the one this scope asks for, is the case such indexes serve worst when the condition is narrow. None of the three was measured here.
- **Trade-off.** Until one exists, a search over a whole large collection is not served, and the README says so.
- **What would reopen it**: a consumer whose condition leaves more than about 10,000 rows in memory, or 300 off the device, with a 10 ms bar, or a search over everything.
- **Cheaper first, for the scope as it is**: the vector bound in binary and parsed as text (31 to 122 µs a statement, KG-558), and the turn a yielded walk takes before a read that arrived (KG-559).

## What is not read

A log on a drive; more than one search at once; a stream of cold searches beside C02; counts at more than one core; the drive's state, not gated; C03 at its own size.

**Budget**: some 90 minutes of runs, smokes included, where the close has 80 with the suite and the builds in it: **past it**. The plan was 50; `stream-2` took 8, and finding, fixing and reading again what was red some 32. C03 had three rounds for that reason.
