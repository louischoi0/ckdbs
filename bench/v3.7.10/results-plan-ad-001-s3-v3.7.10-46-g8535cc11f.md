# PLAN-AD-001-S3 - an OR read by each branch's index, beside its walk and beside the engine without it

**`v = 5000 OR id = 7` on 200,000 rows takes 0.027 ms; it took 9.5 ms.** A union of narrow branches costs 0.6 to 0.9 of the sum of its branches (H2
holds). In the pool it beats its walk until the two branches name about **1 row in 5 to 1 in 6.5** of the relation.

**The cap on a read's collection stays 4,096.** The larger relations would bear 32,768; 8,192 was built and refused, since a statement that passes
it reads 1.204 times its walk on 20,000 rows. At 4,096 the worst decline is 1.12: H3 holds at the three sizes measured, and by estimate not under some 10,000 rows.

**Where the union loses, and the engine did not before:** with the file out of the page cache a union costs **up to 2.2 times its walk**
(35 against 16 ms at 2,000 scattered keys of 200,000 rows; 147 against 73 ms at 4,000 of 1,000,000), and a session of point reads beside it on the core completes **an eighth of
the reads** it does beside the walks (6,047 against 48,470), at a p99 of 4.7 ms against 1.1 ms. Under `LIMIT 1` on common values it costs 0.15 to 0.32 ms more than a walk that stops at once.

**H4 is refuted by its letter, at one shape of seven**: an `UPDATE` by its key compiles 0.06 µs slower (+4.0 %); the six `SELECT`s read 2 to 5 % faster.
No cause of either was found in the source. **No loss is read on C01 or C02.**

Stage S3 of `instructions/v3.7.0/workorder-plan-ad-001-an-or-served-by-several-indexes.md`; `H1` to `H5` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-30, 21:43:09 to 22:01:42 UTC |
| Branch, commit | `wf-plan-ad-001` at `8535cc11f` (`v3.7.10-46-g8535cc11f`); its engine source is `9b078ff72`'s |
| Binaries | Release, run from copies. `base`, the opening commit `fd629d68f` (`v3.7.10-40-gfd629d68f`), sha256 `3736d5d9f924...`, run twice as `base` and `base2`; `new`, `7e0fe862098a...`; `free`, `new`'s source with the cap at 1 << 20, `4d95dc7a30b6...`; `eight`, with it at 8,192, `87d2ba45ff57...` |
| Method | **`DEV-TMPFS`** (CLA's proposal, adopted under auto gate, as PLAN-AC-001-S4): the log on `/dev/shm`, the data file on the host's NVMe (`/dev/mapper/fedora-root`, xfs). It cannot read a log device's cost. **The rows marked `device` read the drive in a state nobody held**: orders of magnitude. The probe and `compile.json`'s nine shapes keep the log on the NVMe too, and all but the probe's `UPDATE` write nothing while timed |
| Host | ukjin workstation. Sweep: server on CPU 1, client on 5. Compile: a server a P core, 1 to 3, rotated. Scenarios: server on CPUs 0 to 3, clients on 4 to 7. Load average 1.4 to 4.1, no build or suite at any cell |
| Lock | `mlock measure`, every run; given at once each time |
| Configuration | sweep: `cores = 1`, `statistics_update = manual`. Scenarios: `cores = 4`, `durability = group`, templates `mixed`, `disk_queue = ring`, 2 s of ramp-up, 10 s measured, PLAN-AE-002-S5's loaded volumes |
| Baseline | the opening commit. `db-perf-archive` (`0c0af0b`) holds C01 and C02 as 600 s runs of released versions, the latest `v3.7.6`: nothing here is set beside them. PostgreSQL was not run |
| Raw | `archive/plan-ad-001-s3/`: the JSON, both probes' output, `rule.md` (written before the runs it governs, its one amendment before the binary it speaks of) and the instruction counts. Drivers: `tools/plan_ad_001_s3.py` (after the run, on review: comments, an unused import and one flag's name), and `tools/plan_ac_001_s4.py` unchanged |

## The order's table again

S0's probe, unchanged, once on each binary: 200,000 rows, the client's median of 7. **No interleaving: orders of magnitude.** The opening run's branches
wobble (0.03 to 0.38 ms for one statement); only its walks are read.

| `WHERE` | before | now | its branches, now |
|---|---|---|---|
| `v = 5000 OR id = 7` | 9.547 ms | 0.027 ms | 0.020 + 0.018 ms |
| `v = 5000 OR w = 5000` | 9.148 ms | 0.024 ms | 0.020 + 0.019 ms |
| `v IN (5000, 5001, 5002) OR id = 7` | 12.521 ms | 0.027 ms | 0.024 + 0.019 ms |
| `v BETWEEN 5000 AND 5010 OR id BETWEEN 7 AND 17` | 12.659 ms | 0.038 ms | 0.026 + 0.023 ms |
| `(v = 5000 AND k = 0) OR id = 7` | 10.158 ms | 0.024 ms | 0.020 + 0.018 ms |
| the first, over a join | 7.526 ms | 0.034 ms | 0.028 + 0.027 ms |
| the first, `UPDATE` | 13.184 ms | 0.204 ms | 0.146 + 0.151 ms |
| the first, `FOR UPDATE` | 11.592 ms | 0.026 ms | 0.024 + 0.023 ms |
| `v = 199999 OR w = 199999 LIMIT 1` | 4.913 ms | 0.026 ms | 0.024 + 0.024 ms |
| `v = 199999 OR id = 7 ORDER BY id DESC LIMIT 1` | 0.089 ms | 0.026 ms | 0.025 + 0.024 ms |
| two ranges of 2,000, 3,715 rows | 11.145 ms | 2.383 ms | 1.159 + 1.057 ms |
| two ranges of 20,000, 37,143 rows (past the cap) | 12.337 ms | 12.180 ms | 7.508 + 8.052 ms |
| `v = 5000 OR k = 5`, `k` unindexed (a walk) | 8.083 ms | 7.063 ms | 0.020 + 2.688 ms |
| `v > 0 OR id = 7`, every row (a walk) | 59.850 ms | 51.402 ms | 62.337 (a walk) + 0.164 ms |
| `v BETWEEN 1 AND 20000 OR id = 7 LIMIT 1` | 0.273 ms | 0.295 ms | 0.785 + 0.024 ms |

Rows returned are the same in every line. The last line's `before` ran from 0.031 to 0.328 ms: its walk is one page.

## The crossover, and the cap (Q3)

`w BETWEEN .. OR x BETWEEN ..`, each branch half the keys, both columns scattered over the relation; the union on `free`, which declines on no size, beside
the same statement pinned to `SCAN`; medians of 9 (`device`: the third of 4), interleaved, union / walk. `pool` is a pool of 4 to 8 MiB with
the file in the page cache; `device` drops the file from the page cache before each statement and leaves the pool as the last statement had it. **The keys are evenly spread, not random**,
so a window touches 5 to 11 % more leaves than random keys would at the losing `device` cells: a tilt against the union.

| keys named | 20,000 rows | 200,000 rows | 200,000 rows of 240 bytes | 1,000,000 rows |
|---|---|---|---|---|
| 1,000 | 0.37 / 1.11 ms | 0.66 / 8.91 ms | 0.88 / 10.49 ms | 0.87 / 44.8 ms |
| 2,000 | 0.71 / 1.16 ms | 1.05 / 9.02 ms | 1.37 / 10.46 ms | 1.54 / 42.0 ms |
| 4,000 | **1.35 / 1.32 ms** | 1.71 / 9.10 ms | 2.31 / 10.82 ms | 2.65 / 45.3 ms |
| 8,000 | 2.19 / 1.40 ms | 3.59 / 12.28 ms (disturbed: the walk's p99 is 16.5 ms) | 4.26 / 11.10 ms | 4.66 / 44.9 ms |
| 16,000 | not run | 5.72 / 9.77 ms | 7.46 / 11.42 ms | 8.20 / 44.4 ms |
| 32,000 | not run | 10.37 / 10.67 ms | **12.56 / 12.20 ms** | 14.8 / 45.7 ms |
| 64,000 | not run | **19.12 / 11.88 ms** | 21.86 / 13.44 ms | 25.3 / 47.6 ms |
| 128,000 | not run | not run | not run | 45.9 / 51.9 ms |
| `pool`, 4,000 | not run | 4.15 / 11.92 ms | 7.28 / 21.49 ms | 8.02 / 58.7 ms |
| `pool`, 32,000 | not run | **13.43 / 13.21 ms** | 22.47 / 22.96 ms | 25.8 / 59.6 ms |
| `device`, 250 | not run | 10.6 / 22.6 ms | 12.1 / 25.5 ms | 13.6 / 73.4 ms |
| `device`, 500 | not run | **21.2 / 16.5 ms** | 24.2 / 25.7 ms | 25.5 / 74.5 ms |
| `device`, 1,000 | not run | 34.4 / 16.3 ms | **49.3 / 26.2 ms** | 49.6 / 73.3 ms |
| `device`, 2,000 | not run | 35.3 / 16.4 ms | 42.8 / 25.7 ms | **91.5 / 68.9 ms** |
| `device`, 4,000 | not run | 15.8 / 16.7 ms | 28.0 / 25.3 ms | 147.4 / 72.8 ms |
| `device`, 8,000 | not run | 18.2 / 16.7 ms | 29.1 / 25.6 ms | 88.5 / 73.1 ms |
| `device`, 16,000 | not run | 22.7 / 17.5 ms | 32.1 / 26.2 ms | 69.6 / 73.9 ms |

Bold: the first row of each column's block where the union loses.

- **In memory the union loses past 1 row in 5.1 (20,000 rows), 6.0 (200,000) and 6.5 (the wide rows)**, interpolated between the cells; on 1,000,000 rows it still wins at 1 in 7.8, the
  widest run. An entry costs it 0.27 to 0.66 µs at 4,000 keys and above. DU read 1 in 9 to 11 for writes.
- **A constant fits one size.** At 4,096 the relation of 20,000 rows loses 2 % at worst where the union is taken and 12 % where it declines, and a statement naming 8,000 of 1,000,000 rows walks 45 ms where the union takes 4.7.
- **Off the page cache the price is a page and not an entry**: a miss of the union is one read of about 40 to 50 µs, waited for in place, where a walk reads ahead.
  That readahead is the kernel's: the engine has none. The loss is not steady in the keys: it falls after 1,000 to 4,000 and, on 200,000 rows, grows again by 16,000. Readahead over ascending pages
  that lie close together would do the first (hypothesis, unread).
- **It is bounded by the cap, and the walk is not**: at some 2 to 3 million cold rows a walk passes the most a union under the cap can cost (estimate; basis: 4,094 misses, 150 to 200 ms, against
  73 ms a million rows; confidence: medium).
- By the rule the constant was 8,192. The amendment asked H3 of it: **1.204 at "every row, index" on 20,000 rows, over 1.2**, so 4,096 stands. The margin is thin
  (0.004), and the figure is one run's.

## H3: a collection past the cap

Medians of 27, no `LIMIT`; the statement / its walk.

| form | 20,000 rows | 200,000 rows | 1,000,000 rows |
|---|---|---|---|
| 4,400 keys | 1.496 / 1.332 ms (**1.12**) | 9.53 / 9.13 ms (1.04) | 47.9 / 43.7 ms (1.10) |
| a quarter of the rows | 1.461 / 1.304 ms (1.12) | 11.50 / 11.18 ms (1.03) | 55.9 / 54.7 ms (1.02) |
| every row by an index | 1.745 / 1.611 ms (1.08) | 14.87 / 14.72 ms (1.01) | 73.9 / 73.9 ms (1.00) |
| every row by a key range | 1.524 / 1.450 ms (1.05) | 13.37 / 13.25 ms (1.01) | 66.7 / 66.7 ms (1.00) |
| the last branch passes it | 1.730 / 1.580 ms (1.09) | 13.38 / 13.29 ms (1.01) | 65.6 / 65.4 ms (1.00) |
| the worst, at 8,192 | **1.204** | 1.03 | 1.01 |

**It holds at these three sizes.** What is collected and dropped is 0.07 to 0.16 ms on the smallest; the 1,000,000 rows' 1.10 is 4 ms, more than a collection can cost, and reads as noise. A relation under
some 10,000 rows would pass 1.2 by the same arithmetic (estimate; basis: 0.16 ms against a walk of 0.07 µs a row; confidence: medium), a loss of 0.16 ms.

## H2, and a `LIMIT` (Q5)

200,000 rows, medians of 270 with random literals.

| form | union | its branches | union / sum |
|---|---|---|---|
| `v = OR id =` | 24.4 µs | 14.4 + 17.7 µs | 0.76 |
| `w = OR x =` | 23.2 µs | 14.2 + 18.7 µs | 0.71 |
| a list of three `OR id =` | 28.5 µs | 17.5 + 13.8 µs | 0.91 |
| 11 of `v` `OR` 11 of `id` | 24.5 µs | 18.1 + 16.9 µs | 0.70 |
| `(v = AND n = 0) OR id =` | 17.5 µs | 15.0 + 13.5 µs | 0.61 |

**H2 holds**: its bar was 3. The sum counts two round trips, so the server's own share of the ratio is higher.

| `LIMIT 1` | union, p50 / p99 | walk, p50 / p99 |
|---|---|---|
| common values, 4,000 entries collected | 379 / 918 µs | 62 / 415 µs |
| common values, past the cap | 170 / 432 µs | 19 / 159 µs |
| rare, the row at the relation's end | 143 / 308 µs | 7,947 / 8,160 µs |
| rare, no row | 66 / 346 µs | 7,154 / 7,324 µs |

Q5's adopted answer loses at most what the cap bounds, 0.32 ms here, and wins 7 to 8 ms: it stands.

## Writes, and the session beside

`UPDATE` by two scattered ranges on 200,000 rows, medians of 9 (the driver kept neither the plan nor the rows written; that a write takes the union is S2's cells' to show): 2 keys 0.26 against 12.4 ms by the walk; 500, 0.93 against 14.8 ms; 4,000, 5.00 against 20.6 ms;
16,000, 23.0 against 32.7 ms; 50,000, 109.7 against 106.8 ms. A write's cap of 65,536 is `max_locks_per_txn`'s and is not moved.

A session of point reads on the one core while another runs unions of 3,900 keys, or their walks, over 1,000,000 rows, 6 s an arm:

| neighbour's latency | p0 | p25 | p50 | p95 | p99 | max | reads done |
|---|---|---|---|---|---|---|---|
| alone | 12.3 µs | 12.8 µs | 12.8 µs | 13.4 µs | 14.0 µs | 3.1 ms | 443,125 |
| in the pool, beside unions | 12.7 µs | 15.0 µs | 39.6 µs | 1.32 ms | 1.44 ms | 5.0 ms | 13,143 |
| in the pool, beside walks | 12.9 µs | 661 µs | 711 µs | 0.83 ms | 0.87 ms | 1.8 ms | 8,840 |
| `device`, beside unions | 12.7 µs | 13.1 µs | 13.3 µs | 4.45 ms | 4.67 ms | **19.5 ms** | 6,047 |
| `device`, beside walks | 11.7 µs | 13.3 µs | 14.0 µs | 1.00 ms | 1.08 ms | 1.4 ms | 48,470 |

**The percentiles count reads and not time**, the neighbour asking again as soon as it is answered: cold unions leave it an eighth of the reads that cold walks do. In the pool they leave it more
reads and a better median than walks do, and a longer tail (p99 1.44 against 0.87 ms).

**A cold union holds its core**: its miss is waited for in place, where a walk's is handed to the disk queue and its statement parked. It is every index step's behaviour, on a
statement that walked before. Written as `known-gaps.md` KG-550.

## H4: a statement with no OR across columns

12 rounds of 4,000 statements a shape and arm, each parsed and compiled. The spread is the 24 base rounds'.

| shape | compile `base` / `base2` (spread) | compile `new` | difference | server CPU a statement, base pair / `new` |
|---|---|---|---|---|
| point | 1.67 / 1.66 µs (1.64 to 1.69) | 1.63 µs | -2.1 % | 6.56 / 6.46 µs |
| range of the key | 2.36 / 2.35 µs (2.32 to 2.38) | 2.24 µs | -5.0 % | 9.45 / 9.24 µs |
| index and two more | 2.98 / 2.97 µs (2.93 to 3.02) | 2.85 µs | -4.3 % | 8.66 / 8.49 µs |
| eight conjuncts | 5.01 / 4.99 µs (4.95 to 5.06) | 4.85 µs | -3.1 % | 10.95 / 10.73 µs |
| join of two | 3.52 / 3.49 µs (3.46 to 3.55) | 3.41 µs | -2.7 % | 9.63 / 9.52 µs |
| `EXISTS` | 3.97 / 3.97 µs (3.93 to 4.02) | 3.89 µs | -2.1 % | 10.28 / 10.14 µs |
| **`UPDATE` by the key** | 1.42 / 1.41 µs (1.40 to 1.42) | **1.47 µs** | **+4.0 %** (p under 0.0001) | 7.70 / 7.79 µs |
| *outside H4:* value list | 2.66 / 2.64 µs (2.62 to 2.69) | 2.61 µs | -1.4 % | 9.02 / 8.96 µs |
| *outside:* `OR` beside a key | 3.13 / 3.11 µs (3.08 to 3.16) | 3.06 µs | -1.9 % | 8.35 / 8.24 µs |
| *outside:* `OR` with a common conjunct | 4.65 / 4.55 µs (4.51 to 5.33) | 4.45 µs | -3.3 % | 10.21 / 10.03 µs |

- **Refuted at the `UPDATE`, by the rule as written.** The union is the last arm of a write and is not asked where the key is named, so no line of this order runs in that
  compile (read in the source). The six `SELECT`s fell as far with no line removed from them, and their instruction counts moved by 0.5 % at most
  (`instructions.out`; the `UPDATE`'s own spread by 7 % from run to run and says nothing). **It is consistent with the binary's layout**; several layouts were not measured, so that is a hypothesis.
- The last three hold an `OR` or a list and run 1.9 to 2.6 % more instructions; none reads slower.

Client latency, base pair's mean / `new`:

| shape | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|
| point | 12.18 / 12.09 µs | 12.55 / 12.46 µs | 12.67 / 12.59 µs | 13.39 / 13.31 µs | 14.06 / 14.02 µs |
| range | 14.61 / 14.49 µs | 15.43 / 15.20 µs | 15.57 / 15.37 µs | 16.60 / 16.39 µs | 17.55 / 17.14 µs |
| index | 14.05 / 13.85 µs | 14.48 / 14.30 µs | 14.62 / 14.43 µs | 15.42 / 15.53 µs | 16.17 / 16.16 µs |
| eight | 16.55 / 16.33 µs | 16.99 / 16.76 µs | 17.11 / 16.88 µs | 17.83 / 17.64 µs | 18.45 / 18.66 µs |
| join | 15.22 / 15.07 µs | 15.68 / 15.54 µs | 15.81 / 15.68 µs | 16.67 / 16.57 µs | 17.38 / 17.50 µs |
| `EXISTS` | 15.83 / 15.73 µs | 16.31 / 16.19 µs | 16.43 / 16.32 µs | 17.25 / 17.13 µs | 18.07 / 18.02 µs |
| `UPDATE` | 12.96 / 13.06 µs | 13.42 / 13.56 µs | 13.57 / 13.68 µs | 14.40 / 14.50 µs | 15.59 / 15.51 µs |

## C01 and C02

6 rounds, the arms rotated, 10 s a cell, the sampled sixth among them. `p` is the one-sided permutation of the rounds for `new` being worse. **No loss by the rule.**

| scenario | measure | `base` | `base2` | `new` | difference | p |
|---|---|---|---|---|---|---|
| C01 | throughput | 13,225 tps | 13,189 tps | 13,237 tps | +0.2 % | 0.54 |
| C01 | New-Order p50 / p99 | 1,434 / 8,225 µs | 1,419 / 8,629 µs | 1,431 / 8,400 µs | +0.3 / -0.3 % | 0.35 / 0.51 |
| C01 | Payment p50 / p99 | 643 / 2,580 µs | 625 / 2,702 µs | 631 / 2,539 µs | -0.4 / -3.8 % | 0.65 / 0.62 |
| C01 | Order-Status p50 / p99 | 797 / 4,187 µs | 794 / 6,320 µs | 796 / 3,769 µs | +0.1 / -28.3 % | 0.47 / 0.70 |
| C01 | Stock-Level p50 / p99 | 716 / 2,209 µs | 698 / 2,135 µs | 706 / 2,187 µs | -0.2 / +0.7 % | 0.59 / 0.44 |
| C01 | server CPU | 214.6 µs/op | 213.8 µs/op | 214.8 µs/op | +0.3 % | 0.23 |
| C02 | throughput | 13,487 tps | 13,421 tps | 13,467 tps | +0.1 % | 0.56 |
| C02 | New-Order p50 / p99 | 1,043 / 4,152 µs | 1,040 / 4,169 µs | 1,036 / 4,138 µs | -0.6 / -0.5 % | 0.84 / 0.64 |
| C02 | Payment p50 / p99 | 967 / 4,708 µs | 969 / 4,763 µs | 972 / 4,676 µs | +0.4 / -1.3 % | 0.35 / 0.78 |
| C02 | Order-Status p50 / p99 | 408 / 1,286 µs | 410 / 1,312 µs | 403 / 1,297 µs | -1.4 / -0.1 % | 0.95 / 0.52 |
| C02 | Stock-Level p50 / p99 | 430 / 1,100 µs | 425 / 1,110 µs | 421 / 1,095 µs | -1.4 / -0.9 % | 0.98 / 0.69 |
| C02 | server CPU | 224.2 µs/op | 223.4 µs/op | 224.3 µs/op | +0.2 % | 0.37 |

- **Without the sampled round C01 leans 0.85 % worse** (13,335 against 13,222 tps, p 0.11) and C02 0.23 % (p 0.36). PLAN-AC-001-S4 read a lean of 0.6 % on both the same way, against
  its own opening commit. Neither is a loss by its rule; a true loss of 1 % would not surely show, and the two together were not measured.
- Neither scenario writes an `OR` across columns (PLAN-AD-001-S0 §7), so this reads the cost and not the gain. Delivery is a deferred queue's reply and is left out. No transaction failed.

## Waits (last run of each cell)

Round 6, ASH at 100 ms (1,879 to 1,914 samples a C01 cell, 2,141 to 2,154 a C02 cell), `sys.wait_stats` deltas in seconds over all sessions, a window of 12 s.
**The round is outside C01's spread**: its two base cells are the slowest of theirs (12,794 and 12,335 tps).

| cell | `base` | `base2` | `new` |
|---|---|---|---|
| C01 | commit flush 43.4 s, run queue 34.9 s, CPU 29.7 s, page read 22.6 s, lock wait 10.7 s | 42.0 s, 36.8 s, 28.5 s, 21.1 s, 11.4 s | 43.0 s, 39.6 s, 30.6 s, 18.7 s, 10.9 s |
| C02 | lock wait 114.8 s, commit flush 29.9 s, CPU 29.0 s, run queue 15.8 s, page read 1.4 s | 114.9 s, 29.6 s, 29.0 s, 16.0 s, 1.4 s | 113.7 s, 30.1 s, 28.8 s, 16.3 s, 1.6 s |

`idle.background` is left out (C01: 0.4, 4.0 and 20.9 s; C02: 34.9, 45.1 and 39.0 s), a background task's wait and no session's. Both are bound by the log's flush, the run queue and, in C02, the one warehouse's row locks; `new` waits as `base` does. Not collected: the waits by core, `sys.lock_waits`, the histogram; and
the sweep's, whose cells hold one session, or two whose waits the neighbour's latency shows.

## What was cut, and the budget

- **Cut**: C03 and C04, which the order does not ask for; a `HEAP` relation's crossover; more than two branches (the 8 of Q8 stays provisional); a held device; several code layouts; a union in a saturated mix.
- Some 18 minutes with the builds, of the stage's 25.

## What follows from it

**Recommendation**: bound the collection by the relation's size where the run can read it, and hand a union's cold misses to the disk queue. **Basis**: the crossover is a share of the
rows, so 4,096 gives up a factor of 10 at 1,000,000 rows and is only just right at 20,000; and a cold miss is waited for in place, one at a time. **Trade-off**: the first needs a size that is
no statistic (IX9, Q3 (b)); the second makes the resolve of every index step a coroutine that can park, and frees the core alone: the statement's own time needs its misses issued together. Neither is ordered.
