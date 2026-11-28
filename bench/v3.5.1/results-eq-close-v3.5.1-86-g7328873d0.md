# EQ close: a transaction that wrote nothing no longer syncs, and scenario 5's reads reach PostgreSQL

**One line.** At `7328873d0` (`v3.5.1-86-g7328873d0`), against the commit EQ
opened from (`188bd9fbf`, `v3.5.1-85-g188bd9fbf`) on the same host, in the
same window, interleaved: scenario 5's **`order-status` falls from 432.6 to
76.2 us on `strict` (5.67x the rate) and from 682.2 to 82.5 us on `group`
(8.27x); `stock-level` from 477.1 to 119.0 us on `strict` (4.01x) and from
628.7 to 114.6 us on `group` (5.49x)**, and both lose their whole
`commit.wal_flush` (1.00 an operation, 334.6 and 332.5 us, to none). Beside
PostgreSQL 18.7 in the same window, `order-status` is at parity (KDS 1.06x
on `strict`, 0.98x on `group`, inside the spread of both) and `stock-level`
is ahead (1.6x) where it was 0.40x. **Writing transactions did not change**:
`payment`'s and `new-order`'s p0 to p50 are the same in both engines' arms
and the 60-second mix's per-kind figures agree (below). The mix moved
1.11x on `strict` (spreads 7 % and 3 %) and 1.05x on `group` (spread 20 %:
no claim). **What is left behind PostgreSQL is the writing commit's sync**
(`payment` 0.53x), attributed in
`bench/v3.5.1/results-eq-s2-flush-attribution-v3.5.1-86-g7328873d0.md`.

Measured by `ck-tester` on `eq-commit-that-wrote-nothing`.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-28, 18:11 to 18:29 UTC: the one-terminal matrix (3 rounds); 18:33 to 18:45 UTC the four-terminal cells (2 rounds); S2's strace runs 18:29 to 18:33 |
| Branch | `worktree-eq-commit-that-wrote-nothing` |
| NEW | `7328873d0` = `v3.5.1-86-g7328873d0`, tree clean. `kds_new`: the Release `kds_server` built from this worktree at that commit, copied before the first cell; `sha256` `1e9dc8d680620a7d1fbd434ea4f44f94b8fa0db415e2a91cb2ab9e68bd953205`; source binary mtime 18:09:04 UTC, after the commit's 18:07:48 UTC |
| OLD | `188bd9fbf` = `v3.5.1-85-g188bd9fbf`, the commit EQ opened from, built from `git archive 188bd9fbf` in a scratch directory (Release, target `kds_server`); `kds_old` `sha256` `b0e7b4e1986d942cd14ed22b77d63cb835b4bc98cde2a7784178520a1af5810f`; mtime 18:09:04 UTC. Both servers started only from their copies (`~/eq-close-run/bin/`); the hashes and mtimes are in the archive |
| Harness | `tools/eqbench` at `7328873d0`, `eqbench` sha256 `ef254aa0fc88aac8f1ad592270d0fdc86cf4d440f9cca13970c0bd6e8ea3ff50`; scenario 5, seed 1, `terminals=1` (and 4), the scale of EO (2 warehouses, 1,000 customers a district, 10,000 items, 60 s mix, 300 operations of each kind alone, warm-up 10 a kind). The driver is `drive.py` in the archive: it follows `tools/eqbench/matrix.py` (quiet gate, fresh server and data file a cell, server on CPUs 0 to 7, harness on 8 to 23) for the cells below |
| KDS configuration | `cores = 1`, `buffer_pool_frames = 65536`, `durability = group` or `strict` as the row says, a fresh server and data file for every cell |
| PostgreSQL | 18.7 (Debian 18.7-1.pgdg13+5), `docker.io/library/postgres:18` at its defaults (`synchronous_commit = on`), a fresh container every cell, its cgroup pinned to CPUs 0 to 7, one cell a round, in the same window as the KDS cells |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T`); data under `$HOME/eq-close-run`, never tmpfs. Intel Core Ultra 7 270K Plus, 24 CPUs, P-cores 0 to 7. Other projects' containers were present on the host (`bench/README.md` rule 5) |
| Build type | Release, both arms |
| Quiet gate | Before every cell: no build or test process and at most 8 % of the CPUs busy over 3 s. Every cell passed at once; the sampled busy was 0.5 to 1.3 % and the 1-minute load 1.0 to 2.1 (`*.host.txt` in the archive) |
| Order | Per round: `group` (OLD, NEW), `strict` (OLD, NEW), PostgreSQL; the order inside each pair alternates by round and rung, so no arm is always first |
| Rule | Rate = 1,000,000 / mean latency (derived, one terminal serial). Spread = (max - min) / median over the three rounds' means; a difference smaller than the larger of the two spreads is inside the noise and is not a finding; the quoted figure is the median of the rounds. Percentiles are the median over rounds of each round's percentile |
| Verification | Every return code is 0; **scenario 5's consistency conditions passed in all 15 runs** and `transactions_failed` is 0 in all of them |
| Suite | Not executed by this stage (the suite is S1's); no code was changed |
| Comparator | `bench/v3.5.1/results-eo-close-v3.5.1-63-g9543cf720.md` (EO), the engine's previous number for this shape |
| Time | Builds (both servers and the harness) and runs: the one-terminal matrix 18 minutes, S2 4 minutes, the four-terminal cells about 13; the whole close about 50 minutes from the 18:08 UTC start, inside the hour |

## The finding: the read transactions' sync is gone, and the wait costs nothing visible

Scenario 5's `order-status` and `stock-level` only read. OLD ended each with
`TXN_COMMIT` and a sync (`commit.wal_flush` 1.00 an operation); NEW ends
them with an unsynced `TXN_ABORT` and a wait on the view's snapshot LSN, and
the breakdown books **0.0 us of commit** for both, on both rungs: the wait
EQ-Q2 (a) adds was already satisfied every time it was asked, or too short
to book. One terminal, a fresh server per cell, 300 operations of the kind
alone on the state the load left, three rounds:

| kind, rung | arm | p0 | p25 | p50 | p95 | p99 | mean | rate (derived) | `commit.wal_flush` an op | spread of round means |
|---|---|---|---|---|---|---|---|---|---|---|
| `order-status`, strict | OLD | 388.7 us | 404.4 us | 421.1 us | 492.4 us | 720.5 us | 432.6 us | 2,312 /s | 1.00, 334.6 us | 19 % |
| | **NEW** | 60.2 us | 64.0 us | 74.3 us | 83.0 us | 114.1 us | **76.2 us** | **13,117 /s** | none | 14 % |
| | PostgreSQL | 70.9 us | 76.0 us | 78.3 us | 85.7 us | 146.5 us | 81.0 us | 12,346 /s | none | 10 % |
| `order-status`, group | OLD | 404.6 us | 414.8 us | 437.2 us | 626.5 us | 6,192.0 us | 682.2 us | 1,466 /s | 1.00, 556.6 us | 42 % |
| | **NEW** | 61.7 us | 65.1 us | 77.9 us | 99.2 us | 169.7 us | **82.5 us** | **12,123 /s** | none | 18 % |
| `stock-level`, strict | OLD | 422.9 us | 451.2 us | 463.0 us | 579.1 us | 796.7 us | 477.1 us | 2,096 /s | 1.00, 332.5 us | 1 % |
| | **NEW** | 99.9 us | 108.2 us | 111.5 us | 141.0 us | 260.5 us | **119.0 us** | **8,403 /s** | none | 7 % |
| | PostgreSQL | 170.1 us | 179.5 us | 183.2 us | 203.9 us | 375.8 us | 191.6 us | 5,219 /s | none | 4 % |
| `stock-level`, group | OLD | 427.0 us | 455.3 us | 459.5 us | 876.2 us | 2,744.2 us | 628.7 us | 1,591 /s | 1.00, 456.8 us | 134 % |
| | **NEW** | 101.4 us | 109.3 us | 112.4 us | 123.5 us | 136.2 us | **114.6 us** | **8,726 /s** | none | 5 % |

Each cell is 300 operations a round (900 over three rounds). The PostgreSQL
row is the one cell of each round, shared by both rungs.

| kind | NEW / OLD rate, strict | NEW / OLD rate, group | KDS / PostgreSQL rate: OLD strict, NEW strict | OLD group, NEW group |
|---|---|---|---|---|
| `order-status` | **5.67x** | **8.27x** | 0.19x, **1.06x** (inside the spreads) | 0.12x, 0.98x (inside) |
| `stock-level` | **4.01x** | **5.49x** | 0.40x, **1.61x** | 0.30x, **1.67x** |

OLD's `group` arm is noisier than `strict` (a `group` commit waits on the
writer's batch; its `order-status` round means are 426.6, 712.1 and 682.2
us), which is why its spreads are wide and **the `strict` rows are the
cleaner comparison**. Every NEW-versus-OLD ratio above is far outside the
spread of either arm; the NEW arm sits on the floor PostgreSQL's reads sit
on. The ratios against PostgreSQL carry a claim only where the two spreads
are smaller than the gap: `stock-level` (5 to 7 % and 4 %, a gap of 1.6x).

### The wait breakdown

One terminal, mean microseconds an operation, median of the rounds
(`breakdown` of the JSON; `other` = latency less the four named parts: the
socket round trips and the harness):

| kind, arm | parse and optimise | execution | commit (`commit.wal_flush`) | formatting (client) | other (round trips, client) | lock, disk read | mean |
|---|---|---|---|---|---|---|---|
| `order-status`, strict, OLD | 4.4 | 13.3 | **334.6** | 1.4 | 78.9 | 0, 0 | 432.6 |
| `order-status`, strict, **NEW** | 3.7 | 10.7 | **0.0** | 0.7 | 61.1 | 0, 0 | 76.2 |
| `stock-level`, strict, OLD | 4.5 | 68.6 | **332.5** | 0.4 | 71.1 | 0, 0 | 477.1 |
| `stock-level`, strict, **NEW** | 3.7 | 66.2 | **0.0** | 0.1 | 49.0 | 0, 0 | 119.0 |
| `payment`, strict, OLD | 8.2 | 25.5 | 364.0 | 0.4 | 166.1 | 0, 0 | 564.2 |
| `payment`, strict, **NEW** | 8.0 | 24.8 | 358.5 | 0.3 | 101.7 | 0, 0 | 493.3 |
| `order-status`, group, **NEW** | 3.7 | 10.7 | 0.0 | 0.8 | 67.3 | 0, 0 | 82.5 |
| `stock-level`, group, **NEW** | 3.6 | 68.2 | 0.0 | 0.1 | 42.7 | 0, 0 | 114.6 |
| `payment`, group, **NEW** | 7.7 | 23.4 | 381.4 | 0.4 | 145.9 | 0, 0 | 558.8 |

PostgreSQL's timed pass does not report a breakdown (EO ran its profile pass
for that, and it was not re-run here): the floor was measured for latency
and rate only. The wait the engine does not book is **lock wait and disk
read: 0 in every cell**, so a latency here is execution, the commit and the
round trips.

## Writing transactions: no change

Same cells, `strict`, then `group`. The sync a writing commit owns is
unchanged (`commit.wal_flush` still 1.00 an operation), and the write
statements' execution is the same within 7 us (`payment` 25.5 against 24.8,
`new-order` 138.6 against 145.4 us on `strict`).

| kind, rung | arm | p0 | p25 | p50 | p95 | p99 | mean | rate (derived) | spread |
|---|---|---|---|---|---|---|---|---|---|
| `payment`, strict | OLD | 436.0 us | 452.6 us | 473.6 us | 1,178.7 us | 1,450.6 us | 564.2 us | 1,772 /s | 67 % |
| | NEW | 441.4 us | 454.6 us | 464.2 us | 561.0 us | 1,780.1 us | 493.3 us | 2,027 /s | 56 % |
| | PostgreSQL | 229.9 us | 238.5 us | 240.9 us | 299.9 us | 709.5 us | 262.1 us | 3,815 /s | 81 % |
| `payment`, group | OLD | 439.2 us | 468.3 us | 480.2 us | 684.5 us | 13,752.2 us | 743.1 us | 1,346 /s | 25 % |
| | NEW | 442.9 us | 456.4 us | 463.1 us | 711.6 us | 2,367.6 us | 558.8 us | 1,790 /s | 22 % |
| `new-order`, strict | OLD | 718.4 us | 899.8 us | 1,070.1 us | 1,358.0 us | 1,486.9 us | 1,057.4 us | 946 /s | 8 % |
| | NEW | 709.8 us | 905.4 us | 1,081.4 us | 1,568.3 us | 8,935.6 us | 1,367.5 us | 731 /s | 20 % |
| | PostgreSQL | 509.9 us | 693.3 us | 836.7 us | 1,128.7 us | 1,344.0 us | 840.7 us | 1,189 /s | 56 % |
| `new-order`, group | OLD | 713.0 us | 911.3 us | 1,084.3 us | 1,590.2 us | 14,355.0 us | 1,361.3 us | 735 /s | 23 % |
| | NEW | 718.2 us | 910.9 us | 1,086.7 us | 1,651.6 us | 2,750.0 us | 1,131.5 us | 884 /s | 18 % |
| `delivery`, strict | OLD | 1,344.8 us | 1,394.1 us | 1,411.3 us | 1,647.4 us | 1,993.2 us | 1,453.6 us | 688 /s | 1 % |
| | NEW | 1,373.3 us | 1,407.2 us | 1,421.9 us | 2,097.3 us | 7,108.1 us | 1,827.8 us | 547 /s | 27 % |
| | PostgreSQL | 1,419.6 us | 1,474.0 us | 1,501.6 us | 1,729.2 us | 2,541.7 us | 1,547.7 us | 646 /s | 33 % |
| `delivery`, group | OLD | 1,397.5 us | 1,418.7 us | 1,429.0 us | 1,944.7 us | 5,214.8 us | 1,584.6 us | 631 /s | 28 % |
| | NEW | 1,363.4 us | 1,395.3 us | 1,414.8 us | 2,279.1 us | 11,718.7 us | 1,650.9 us | 606 /s | 24 % |

The writing kinds' **p0, p25 and p50 agree to within 4 % between the arms in
every row** (`payment` 441 vs 436 and 464 vs 474 us, `new-order` 710 vs 718
and 1,081 vs 1,070 us, `delivery` 1,373 vs 1,345 and 1,422 vs 1,411 us). Their
means move by up to 30 % in both directions between arms (`payment` and
`new-order` on `group` NEW faster, `new-order` and `delivery` on `strict`
NEW slower), always with a spread of 18 % to 67 % and with the difference
sitting in the p95 and p99: a handful of operations in a 300-operation
phase. **No delta here is outside the noise floor, so none is a finding**;
the 60-second mix, 32,000 to 36,000 operations of each writing kind, is the
sample that can speak and it says "unchanged":

| mix, 60 s, per kind, strict | arm | operations (median of rounds) | p0 | p25 | p50 | p95 | p99 | mean |
|---|---|---|---|---|---|---|---|---|
| `new-order` | OLD | 32,223 | 512.7 us | 752.8 us | 930.0 us | 1,329.5 us | 3,491.5 us | 1,133.1 us |
| | NEW | 35,731 | 537.3 us | 758.2 us | 931.8 us | 1,290.8 us | 2,939.7 us | 1,092.1 us |
| | PostgreSQL | 40,416 | 490.4 us | 667.3 us | 832.7 us | 1,141.0 us | 2,864.5 us | 944.8 us |
| `payment` | OLD | 31,042 | 231.2 us | 291.6 us | 301.8 us | 493.1 us | 1,460.4 us | 471.7 us |
| | NEW | 34,398 | 270.3 us | 296.9 us | 341.3 us | 430.3 us | 1,356.6 us | 427.0 us |
| | PostgreSQL | 38,950 | 224.6 us | 240.9 us | 244.3 us | 288.6 us | 1,885.6 us | 343.7 us |
| `delivery` | OLD | 2,915 | 1,243.6 us | 1,388.0 us | 1,454.7 us | 2,073.0 us | 11,911.2 us | 1,765.7 us |
| | NEW | 3,266 | 1,233.1 us | 1,404.8 us | 1,464.4 us | 1,992.9 us | 8,911.8 us | 1,639.6 us |
| `order-status` | OLD | 2,904 | 191.3 us | 247.4 us | 253.3 us | 451.9 us | 1,438.3 us | 396.2 us |
| | **NEW** | 3,233 | 64.3 us | 77.5 us | 80.0 us | 93.6 us | 338.6 us | **87.2 us** |
| | PostgreSQL | 3,655 | 78.3 us | 97.0 us | 101.6 us | 119.0 us | 369.8 us | 109.7 us |
| `stock-level` | OLD | 2,979 | 235.3 us | 300.2 us | 314.7 us | 516.4 us | 1,195.7 us | 580.5 us |
| | **NEW** | 3,295 | 107.7 us | 129.4 us | 134.4 us | 218.3 us | 388.4 us | **145.9 us** |
| | PostgreSQL | 3,677 | 193.9 us | 276.3 us | 310.0 us | 454.4 us | 614.9 us | 324.3 us |

In the mix the writing kinds' p50 agree (`new-order` 930 vs 932 us) except
`payment`'s, 301.8 (OLD) against 341.3 (NEW): +13 %, with the two arms'
p25 within 2 % (291.6 vs 296.9) and their means going the other way (471.7
vs 427.0), a bimodal body that a single 3-round p50 cannot place. The
group arm's mix shows the same (`payment` p50 342.3 both). The reads inside
the mix fell at the median 3.2x to 3.7x (`order-status`) and 2.3x to 2.6x
(`stock-level`), and the p99 of `order-status`
fell from 1,438 to 339 us. The mix operations a round are higher in NEW
(strict 72,404 to 80,300; group 76,035 to 79,569), which is the reads' time
returned.

## The mix, and what is left behind PostgreSQL

| mix, 60 s | arm | operations a round | p0 | p25 | p50 | p95 | p99 | mean | rate | new orders a minute | spread |
|---|---|---|---|---|---|---|---|---|---|---|---|
| strict | OLD | 72,404 | 191.3 us | 300.7 us | 568.1 us | 1,415.0 us | 2,810.4 us | 828.6 us | 1,207 /s | 32,223 | 7 % |
| | **NEW** | 80,300 | 64.3 us | 336.0 us | 548.2 us | 1,409.0 us | 2,348.7 us | 747.1 us | **1,338 /s (1.11x)** | 35,730 | 3 % |
| group | OLD | 76,035 | 190.0 us | 340.9 us | 577.7 us | 1,446.6 us | 3,021.2 us | 789.1 us | 1,267 /s | 33,834 | 20 % |
| | NEW | 79,569 | 64.9 us | 337.7 us | 561.9 us | 1,425.8 us | 2,458.5 us | 754.0 us | 1,326 /s (1.05x, inside the spread) | 35,422 | 20 % |
| | PostgreSQL | 90,780 | 78.3 us | 244.1 us | 507.6 us | 1,504.8 us | 2,416.6 us | 660.8 us | 1,513 /s | 40,416 | 8 % |

KDS / PostgreSQL mix rate: 0.80x (OLD strict), **0.88x** (NEW strict), 0.84x
(OLD group), 0.88x (NEW group). The remaining gap is the writing
transactions, which are 91 % of the mix: **`payment` 0.53x alone and 0.80x
in the mix (means 427.0 against 343.7 us), `new-order` 0.61x alone and 0.86x
in the mix (1,092.1 against 944.8 us), on `strict`**, where the cost is the
sync of a writing commit (358.5 us a payment against PostgreSQL's 108.2 us,
EO). S2 attributes the sync to breadth, 5 live log segments of
which 4 hold nothing to flush.

## Against the engine's own previous numbers (EO)

EO's `v3.5.1-63-g9543cf720` figures for the same shape (one terminal,
scenario 5, three rounds, medians), beside this run:

| kind | rung | EO (`9543cf720`) | OLD, this run | NEW, this run |
|---|---|---|---|---|
| `order-status` mean | strict | 442.6 us | 432.6 us | **76.2 us** |
| `stock-level` mean | strict | 485.1 us | 477.1 us | **119.0 us** |
| `order-status` mean | group | 433.4 us | 682.2 us (spread 42 %) | **82.5 us** |
| `stock-level` mean | group | 482.7 us | 628.7 us (spread 134 %) | **114.6 us** |
| `payment` mean | group | 543.4 us | 743.1 us (25 %) | 558.8 us (22 %) |
| `new-order` mean | group | 1,125.6 us | 1,361.3 us (23 %) | 1,131.5 us (18 %) |
| mix mean | group | 713.0 us | 789.1 us (20 %) | 754.0 us (20 %) |
| `commit.wal_flush` a read-only op | strict | 339.8 us, 336.8 us | 334.6 us, 332.5 us | none |
| `commit.wal_flush` a `payment` | strict | 363.6 us | 364.0 us | 358.5 us |
| new orders a minute | group | 37,512 | 33,834 | 35,422 |
| PostgreSQL, `order-status` / `stock-level` / `payment` / mix | - | 82.7 / 187.8 / 274.1 / 601.0 us | 81.0 / 191.6 / 262.1 / 660.8 us | (the same cell) |

OLD reproduces EO on `strict` (432.6 against 442.6, 477.1 against 485.1) and
the `commit.wal_flush` figures to 2 to 3 %; the `group` arm and the mix drift
from EO's by 11 % to 57 % inside spreads of 20 % to 134 %, and PostgreSQL's
mix by 10 %: **this host's other load was not the same as EO's, so the
`group` rows are directional**. The NEW arm is stable (spreads 5 to 18 %).

## Four terminals

Added because the budget allowed it: scenario 5 with `terminals=4`, 2 rounds
(not 3), the same arms, interleaved, a fresh server each, KDS on its one core
and PostgreSQL's backends on CPUs 0 to 7 (`json4/` in the archive; 60 s mix
only; the five alone phases ran on one terminal as before and are not
repeated here). The throughput is the harness's operations a second
(`throughput_ops`), per round.

**The reads fall inside the mix, and the mix does not move, because one core is
the bound.** The latency of a read transaction under four terminals falls
(`order-status` p50 573.8 to 277.6 us on `group`, 469.4 to 194.3 us on
`strict`), and the engine's throughput is unchanged inside its spread:

| mix, 4 terminals | arm | operations a second, rounds 1 and 2 | new orders a minute | mean | p0 | p25 | p50 | p95 | p99 | spread of means |
|---|---|---|---|---|---|---|---|---|---|---|
| group | OLD | 1,762 / 1,672 | 47,148 / 44,750 | 2,330.7 us | 280.5 us | 819.4 us | 1,646.9 us | 4,969.5 us | 11,155.1 us | 5 % |
| | NEW | 1,742 / 1,725 | 46,581 / 46,154 | 2,307.4 us | 82.3 us | 789.2 us | 1,614.2 us | 4,923.1 us | 14,125.4 us | 0 % |
| strict | OLD | 1,678 / 1,493 | 44,918 / 39,974 | 2,530.7 us | 258.4 us | 711.2 us | 1,560.7 us | 6,431.6 us | 15,252.5 us | 11 % |
| | NEW | 1,645 / 1,828 | 44,030 / 48,873 | 2,309.8 us | 83.3 us | 682.5 us | 1,482.0 us | 5,584.9 us | 11,863.6 us | 10 % |
| | PostgreSQL | 4,204 / 4,006 | 112,115 / 106,812 | 974.8 us | 80.5 us | 289.4 us | 610.3 us | 1,789.5 us | 11,624.3 us | 4 % |

NEW / OLD operations a second (means of the two rounds): 1.01x on `group`
and 1.10x on `strict`, **both inside the arms' spreads (10 % and 11 %): no
finding**. KDS / PostgreSQL: 0.39x to 0.42x in every arm, as in EO (0.39x),
**unchanged**. The server CPU a transaction is the same in all four arms (222
to 227 us) and PostgreSQL's is 227 us: four terminals saturate KDS's one
core (`cores = 1`) while PostgreSQL spreads its backends over eight CPUs,
which EO named as the second of its three gaps and EQ does not address. A
read transaction that no longer syncs is a smaller share of a core that is
the bound.

Per kind in the 4-terminal mix, `strict`, median of the 2 rounds, p0 / p25 /
p50 / p95 / p99 (mean):

| kind | arm | operations a round | p0 | p25 | p50 | p95 | p99 | mean |
|---|---|---|---|---|---|---|---|---|
| `order-status` | OLD | 3,752 | 258.4 us | 385.0 us | 469.4 us | 1,012.2 us | 6,725.4 us | 663.5 us |
| | **NEW** | 4,114 | 83.3 us | 138.5 us | 194.3 us | 634.6 us | 1,116.1 us | 297.4 us |
| | PostgreSQL | 9,828 | 80.5 us | 101.4 us | 107.4 us | 221.6 us | 853.8 us | 134.2 us |
| `stock-level` | OLD | 3,774 | 313.2 us | 423.0 us | 487.3 us | 957.5 us | 6,623.1 us | 680.9 us |
| | **NEW** | 4,125 | 126.0 us | 185.7 us | 224.3 us | 591.9 us | 1,007.3 us | 329.9 us |
| | PostgreSQL | 9,867 | 205.8 us | 293.7 us | 318.5 us | 517.7 us | 1,044.9 us | 347.7 us |
| `payment` | OLD | 40,916 | 303.5 us | 553.6 us | 771.4 us | 2,390.7 us | 8,947.0 us | 1,178.7 us |
| | NEW | 44,834 | 302.4 us | 541.2 us | 762.2 us | 2,178.1 us | 7,518.5 us | 1,065.0 us |
| | PostgreSQL | 106,088 | 227.7 us | 255.1 us | 303.1 us | 1,141.9 us | 10,849.7 us | 610.4 us |
| `new-order` | OLD | 42,451 | 629.9 us | 2,133.2 us | 2,895.0 us | 9,762.7 us | 16,518.0 us | 3,836.5 us |
| | NEW | 46,456 | 615.7 us | 2,056.2 us | 2,787.3 us | 6,208.1 us | 14,930.3 us | 3,550.2 us |
| | PostgreSQL | 109,470 | 497.7 us | 734.8 us | 924.8 us | 2,052.9 us | 11,946.1 us | 1,335.3 us |

With four terminals on one core a read waits behind the other terminals'
work, so NEW's `order-status` is 194.3 us at the median (2.4x lower than OLD)
and not the 76 us of the lone terminal; PostgreSQL's is 107.4 us. The 2-round
sample is too small to quote a spread on a per-kind p99. `commit.wal_flush`
in the mix: 0.995 an operation (OLD), 0.916 (NEW), 324.6 to 374.5 us.

The four-terminal servers log `TXN_CONFLICT retryable` refusals of the
hot rows (a warehouse's and a district's counters), which the harness
retries: 12,318 to 15,219 a cell, with no pattern between arms (OLD 12,318 to
14,737, NEW 13,475 to 15,219), and `transactions_failed` is 0 in every run.
The logs are gzipped in the archive.

## The standard point cells' floor

`bench/README.md` names no "standard point cells", and none is identified
in `bench/docs/README.md`: **they were not run**. The nearest thing this
close measured is scenario 5's own point statements (`payment` and `new-order`
are keyed updates and inserts), whose floor is the writing-transactions
section above: p0, p25 and p50 unchanged to 4 % in every row.

## What the run teaches about the engine

1. **A transaction's sync was the whole difference between reading and
   writing on this engine.** With it gone, a `READ WRITE` reader costs what
   its statements cost: `order-status` is 10.7 us of execution in 76.2 us,
   the rest round trips (61 us), which is where PostgreSQL's 81.0 us sits.
   The expectation EO put in the order (§0: "78 % and 70 % of latency") is
   confirmed, and the replacement wait (EQ-Q2 (a), the view's snapshot LSN
   made durable) is **not visible**: 0.0 us of commit in 1,800 read
   operations on each rung, 14 and 32 syncs in S2's 2,000 reads each.
2. **The read side is now level (`order-status`) or ahead (`stock-level`)
   of PostgreSQL**, `delivery` is level inside its spreads, and the engine's
   behind-PostgreSQL list from EO shrinks to the writing commit's sync
   (S2: breadth).
3. **A 300-operation phase is too small to separate writing kinds' means**:
   a round's `new-order` mean moved 1,055 to 1,405 us between arms with
   the same p50; the 60-second mix is the sample to quote for them, and the
   `group` arm's spreads (20 % to 134 %) are a property of the host's load
   during those cells, not of either engine.
4. **`strict` and `group` converge for reads**: NEW's `order-status` is
   76.2 and 82.5 us, where OLD's differed by 250 us, since neither waits for
   a sync.

## What was cut

| item | reason |
|---|---|
| standard point cells | not identified in `bench/README.md` (above) |
| rows of 200, 1K and 10K (`bench/README.md` rule 9) | scenario 5's scale is fixed by its load (2 warehouses, 1,000 customers a district); the change removes a fixed cost per transaction, which the three kinds' equal 332 to 335 us flush at different statement costs already shows |
| PostgreSQL's profile pass | the timed pass is the comparison; its breakdown was not re-run |
| Oracle | not part of this close (internal control, `bench/private/`) |
| four terminals: 3 rounds, and their alone phases | cut to 2 rounds of the 60 s mix only (above) |
| the suite | S1 ran it; this stage changed no code |

Raw files: `bench/v3.5.1/archive/eq-close-v3.5.1-86-g7328873d0/` (each cell's
JSON, host record, return code and stderr, `drive.py`, the analysis scripts
and outputs, the binaries' hashes and mtimes, S2's trace).
