# ER close: a heap's join block is priced and captured, and scenario 2's `customer-statement` falls from 846 to 209 us

**One line.** At `d9d7e6cf6` (`v3.5.1-91-gd9d7e6cf6`), against the commit ER
opened from (`96b22d48f`, `v3.5.1-90-g96b22d48f`) on the same host, in the
same window, interleaved: scenario 2's **`customer-statement`** (the
`s2_cargos` x `s2_freights` grouped join, `s2_freights` a heap) **falls from
846.1 us to 209.3 us mean (p50 835.2 to 187.7 us; 1,182 to 4,778 /s, 4.04x)
at the default scale and from 855.5 to 203.1 us at four bookers with a
1,000-operation sample (4.2x)**, in every one of the 5 rounds of the default cell (OLD 814.5 to 893.0, NEW 189.9 to 226.5), and its server CPU an operation from 814 to 180 us. **PostgreSQL 18.7 in the same window is
166.3 us (146.9 us p50): KDS is now 1.26x PostgreSQL's mean and 1.28x its
p50, where it was 5.1x.** The three controls in the same cell (`booking`,
`manifest-scan`, `voyage-rollup`) do not move: every delta is inside the noise floor and the server-CPU ratios are 0.99 to 1.03. **Over 13 other cells (scenarios 0, 1, 3, 4, 5; 218 phases of at least 50 operations) nothing is resolvably
slower**: the median server-CPU ratio is 0.96 to 1.02 in every cell, so the
10 ms core-0 timer costs nothing this harness resolves; the joins over a
heap that the change now captures are **faster** (scenario 1's
`join-conn-*` 22 to 43 %, `compare-all` at 60,480 bars 36 %). What is left
behind PostgreSQL on `customer-statement` is the walk's per-row cost, which
ER does not cut.

Measured by `ck-tester` on `worktree-er-grouped-join-over-a-walked-heap`.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-28, 20:06 to 20:56 UTC (builds were done before: both binaries were copied at 20:06 UTC); main matrix 20:07 to 20:38, the s0 and s5 re-run rounds 20:38 to 20:53, the scenario 2 scale sweep 20:53 to 20:56 |
| Branch | `worktree-er-grouped-join-over-a-walked-heap` |
| NEW | `d9d7e6cf6` = `v3.5.1-91-gd9d7e6cf6`. `kds_new` = the Release `kds_server` of this worktree's `build-release`, copied before the first cell; `sha256` `e131460f9f8e1078863a4a5311ab6a941e7cb3f31648480865b048e1d83deabe`; source binary mtime 20:02:45 UTC (the scratchpad copy; `build-release/kds_server` itself 20:02:32 UTC), **3 minutes before the commit's 20:05:46 UTC timestamp**. No file under `src/`, `include/`, `tests/` or `CMakeLists.txt` is newer than `build-release/kds_server`, so the binary is the engine at HEAD; the tree showed one unstaged `CLAUDE.md` line (a document, not a build input) that appeared during the session |
| OLD | `96b22d48f` = `v3.5.1-90-g96b22d48f`, the commit ER opened from. `kds_old` `sha256` `37ad225ab2b45f06a65e61ffddbee5376f1bf61ea94c117d8a92678491e10c01`; source binary mtime 19:45:10 UTC. Both servers started only from their copies under `~/er-close-run/bin/` |
| Harness | `tools/eqbench` at `d9d7e6cf6`, `eqbench` `sha256` `b9df9f9aa6980be444636bab35231b2e0299773cf38f54598b86230865d700be`, seed 1, one client binary for all three arms. Driver: `drive*.py` in the archive, which follows `tools/eqbench/matrix.py` (quiet gate, fresh server and data file a cell, server on CPUs 0 to 7, harness on 8 to 23). Driver flags: `bench/README.md`, "Three engines on one client"; `tools/eqbench/README.md` |
| KDS configuration | `cores = 1`, `durability = group`, `buffer_pool_frames = 65536`, `join_order` the default (`fixed`), a fresh server and data file for every cell |
| PostgreSQL | 18.7 (Debian 18.7-1.pgdg13+5), `docker.io/library/postgres:18` at its defaults, **a fresh container every cell**, its cgroup pinned to CPUs 0 to 7. Measured for scenario 2 only (the shape the change targets); the floor was not measured for scenarios 0, 1, 3, 4, 5 in this run. No Oracle |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T`); data under `$HOME/er-close-run/work`, never tmpfs. Intel Core Ultra 7 270K Plus, 24 CPUs, P-cores 0 to 7. Other projects' containers (`sql-tuning-*`) were present on the host and untouched (`bench/README.md` rule 5) |
| Build type | Release, both arms |
| Quiet gate | Before every cell: no build or test process and at most 8 % of the CPUs busy over 3 s. Every cell passed at once; sampled busy 0.6 to 1.4 %, 1-minute load 0.35 to 1.75 (`*.host.txt` in the archive) |
| Order | Per cell and round: OLD then NEW in odd rounds, NEW then OLD in even rounds, PostgreSQL after the pair |
| Rule | Rate = 1,000,000 / mean latency (derived; serial single connection). The figure quoted for a cell is the **median over rounds** of each round's statistic (percentiles included). **Spread = (max - min) / median over the rounds' means; a delta smaller than the larger of the two arms' spreads is inside the noise and is not a finding.** A second, sharper control is the server-CPU ratio, which a fsync stall does not move |
| Verification | All 212 runs: return code 0, every scenario consistency check passed (scenario 2's `bookings-without-failure`, I1 to I4; the other scenarios' own checks), 0 failed runs |
| Suite | Not executed by this stage; no code was changed |
| Rounds | Scenario 2 default and `manifest_passes=100`: 5 rounds; its scale sweep: 3; scenarios 1, 3, 4: 5; scenarios 0 and 5: 6 (see "Disclosures") |
| Time | 50 minutes from the first command to the last cell (inside the hour; the stage's scenario 2 part is minutes of cells). No build; no quiet-gate hold. The scenario 2 cells are 2 s each; the 60 s mixes of scenarios 0 and 5 are most of the hour |

## The finding: `customer-statement` is the captured order's cost now

The statement is a grouped join of `s2_cargos` (btree) with `s2_freights`
(heap) under a customer, over 4,000 cargos and 3,000 freights. On OLD the
block is never captured (a heap has no sampled prior until the steward's
step, seconds into the run) and is run in its written order, one descent a
freight; on NEW `ER-S1` seeds the heap's prior from its Keystone index
within 10 ms of the first compile and `fixed` captures the searched order
`(s2_cargos, s2_freights)` (`ANALYZE` reads `order=captured`, S1's log).
Table: the phase's four rows per cell; `ops` is an operation count per
round, the percentiles are the median over rounds.

**s2-one-booker**

| phase | arm | ops | p0 | p25 | p50 | p95 | p99 | mean | rate /s (derived) | srv CPU us/op | spread of round means |
|---|---|---|---|---|---|---|---|---|---|---|---|
| customer-statement | OLD | 50 | 817.8 | 824.0 | 835.2 | 945.7 | 1007.5 | 846.1 | 1,182 | 814.1 | 9% |
| customer-statement | NEW | 50 | 182.5 | 185.3 | 187.7 | 337.1 | 348.3 | 209.3 | 4,778 | 179.6 | 17% |
| customer-statement | PostgreSQL | 50 | 141.2 | 144.9 | 146.9 | 256.9 | 391.6 | 166.3 | 6,012 | 138.1 | 32% |
| booking | OLD | 3116 | 74.1 | 318.9 | 331.9 | 378.6 | 583.0 | 334.0 | 2,994 | 117.7 | 43% |
| booking | NEW | 3116 | 75.1 | 318.7 | 332.2 | 370.0 | 651.9 | 333.8 | 2,996 | 116.5 | 62% |
| booking | PostgreSQL | 3116 | 87.9 | 326.1 | 338.2 | 372.4 | 496.2 | 338.5 | 2,954 | 95.1 | 69% |
| manifest-scan | OLD | 100 | 14.4 | 16.3 | 17.2 | 37.2 | 38.4 | 20.6 | 48,485 | 10.2 | 65% |
| manifest-scan | NEW | 100 | 14.8 | 16.8 | 17.5 | 23.5 | 137.1 | 22.7 | 44,000 | 10.3 | 37% |
| manifest-scan | PostgreSQL | 100 | 15.7 | 19.8 | 21.0 | 27.5 | 40.3 | 23.3 | 42,832 | 10.0 | 55% |
| voyage-rollup | OLD | 100 | 14.3 | 15.2 | 15.7 | 34.2 | 34.9 | 19.9 | 50,320 | 9.2 | 49% |
| voyage-rollup | NEW | 100 | 13.8 | 15.4 | 15.8 | 35.5 | 156.3 | 22.9 | 43,707 | 9.3 | 23% |
| voyage-rollup | PostgreSQL | 100 | 16.4 | 17.8 | 18.3 | 20.2 | 22.5 | 18.6 | 53,716 | 9.6 | 66% |

**s2-four-bookers**

| phase | arm | ops | p0 | p25 | p50 | p95 | p99 | mean | rate /s (derived) | srv CPU us/op | spread of round means |
|---|---|---|---|---|---|---|---|---|---|---|---|
| customer-statement | OLD | 50 | 817.6 | 828.2 | 834.8 | 939.1 | 999.1 | 851.2 | 1,175 | 811.3 | 87% |
| customer-statement | NEW | 50 | 186.1 | 188.8 | 196.5 | 312.1 | 356.9 | 221.6 | 4,512 | 181.1 | 19% |
| customer-statement | PostgreSQL | 50 | 143.5 | 145.9 | 147.4 | 167.3 | 251.8 | 155.8 | 6,419 | 138.4 | 14% |
| booking | OLD | 3162 | 85.6 | 773.6 | 909.9 | 1310.0 | 1724.2 | 907.4 | 1,102 | 99.9 | 83% |
| booking | NEW | 3162 | 90.7 | 775.7 | 905.6 | 1290.3 | 1673.5 | 904.7 | 1,105 | 99.3 | 25% |
| booking | PostgreSQL | 3159 | 86.6 | 343.3 | 361.6 | 493.9 | 815.6 | 395.8 | 2,526 | 101.7 | 197% |
| manifest-scan | OLD | 100 | 15.6 | 17.5 | 18.5 | 51.1 | 99.7 | 25.5 | 39,284 | 10.3 | 35% |
| manifest-scan | NEW | 100 | 15.3 | 16.9 | 17.9 | 23.7 | 153.7 | 24.1 | 41,529 | 10.4 | 44% |
| manifest-scan | PostgreSQL | 100 | 16.9 | 20.1 | 22.0 | 26.3 | 32.3 | 22.8 | 43,773 | 10.1 | 16% |
| voyage-rollup | OLD | 100 | 14.7 | 15.7 | 16.3 | 25.0 | 33.9 | 26.1 | 38,337 | 9.4 | 81% |
| voyage-rollup | NEW | 100 | 13.9 | 15.4 | 15.9 | 18.4 | 150.0 | 20.4 | 48,942 | 9.3 | 50% |
| voyage-rollup | PostgreSQL | 100 | 16.4 | 17.7 | 18.5 | 20.7 | 41.9 | 21.0 | 47,722 | 10.0 | 16% |

**s2m-one-booker**

| phase | arm | ops | p0 | p25 | p50 | p95 | p99 | mean | rate /s (derived) | srv CPU us/op | spread of round means |
|---|---|---|---|---|---|---|---|---|---|---|---|
| customer-statement | OLD | 1000 | 189.5 | 813.2 | 826.6 | 847.5 | 957.8 | 695.6 | 1,438 | 668.3 | 51% |
| customer-statement | NEW | 1000 | 180.5 | 193.3 | 197.2 | 206.6 | 352.6 | 201.1 | 4,973 | 177.9 | 3% |
| customer-statement | PostgreSQL | 1000 | 142.4 | 151.1 | 154.9 | 165.5 | 335.4 | 159.4 | 6,272 | 138.9 | 5% |
| booking | OLD | 3116 | 73.2 | 315.5 | 328.5 | 369.2 | 538.6 | 327.1 | 3,057 | 116.0 | 56% |
| booking | NEW | 3116 | 74.3 | 316.1 | 328.8 | 360.5 | 502.1 | 327.2 | 3,056 | 115.8 | 3% |
| booking | PostgreSQL | 3116 | 87.7 | 327.3 | 339.4 | 384.4 | 661.1 | 341.9 | 2,925 | 96.9 | 92% |
| manifest-scan | OLD | 2000 | 13.3 | 16.0 | 16.7 | 19.0 | 21.1 | 17.4 | 57,482 | 9.6 | 19% |
| manifest-scan | NEW | 2000 | 13.4 | 16.4 | 17.1 | 19.6 | 29.9 | 18.2 | 55,031 | 9.9 | 10% |
| manifest-scan | PostgreSQL | 2000 | 14.2 | 19.1 | 20.5 | 23.9 | 44.4 | 21.8 | 45,768 | 9.2 | 8% |
| voyage-rollup | OLD | 2000 | 13.0 | 14.9 | 15.4 | 17.0 | 23.7 | 16.2 | 61,778 | 9.0 | 7% |
| voyage-rollup | NEW | 2000 | 13.0 | 14.8 | 15.5 | 17.1 | 32.6 | 16.0 | 62,480 | 9.1 | 5% |
| voyage-rollup | PostgreSQL | 2000 | 15.3 | 17.6 | 18.1 | 19.3 | 30.7 | 18.8 | 53,110 | 9.6 | 11% |

**s2m-four-bookers**

| phase | arm | ops | p0 | p25 | p50 | p95 | p99 | mean | rate /s (derived) | srv CPU us/op | spread of round means |
|---|---|---|---|---|---|---|---|---|---|---|---|
| customer-statement | OLD | 1000 | 824.2 | 841.7 | 846.6 | 890.3 | 1041.5 | 855.5 | 1,169 | 830.3 | 5% |
| customer-statement | NEW | 1000 | 180.5 | 189.8 | 195.3 | 248.3 | 383.8 | 203.1 | 4,923 | 179.7 | 4% |
| customer-statement | PostgreSQL | 1000 | 142.3 | 151.8 | 154.8 | 164.6 | 276.7 | 157.9 | 6,333 | 138.6 | 3% |
| booking | OLD | 3178 | 98.3 | 770.5 | 903.1 | 1303.1 | 1718.7 | 903.4 | 1,107 | 99.4 | 2% |
| booking | NEW | 3182 | 86.0 | 769.1 | 904.1 | 1317.1 | 1802.7 | 904.2 | 1,106 | 98.9 | 15% |
| booking | PostgreSQL | 3159 | 85.5 | 342.6 | 359.7 | 482.5 | 835.2 | 385.5 | 2,594 | 101.7 | 209% |
| manifest-scan | OLD | 2000 | 13.9 | 16.4 | 17.2 | 20.7 | 23.4 | 18.3 | 54,695 | 10.3 | 6% |
| manifest-scan | NEW | 2000 | 13.7 | 16.3 | 17.1 | 19.8 | 24.3 | 18.4 | 54,297 | 10.5 | 7% |
| manifest-scan | PostgreSQL | 2000 | 16.0 | 19.3 | 20.6 | 24.5 | 34.2 | 21.7 | 46,122 | 9.3 | 7% |
| voyage-rollup | OLD | 2000 | 13.1 | 14.9 | 15.4 | 17.0 | 23.4 | 15.9 | 63,001 | 9.0 | 6% |
| voyage-rollup | NEW | 2000 | 13.3 | 15.3 | 15.7 | 17.2 | 19.5 | 16.1 | 62,267 | 9.1 | 5% |
| voyage-rollup | PostgreSQL | 2000 | 15.9 | 17.9 | 18.3 | 19.5 | 37.5 | 18.7 | 53,593 | 9.8 | 11% |

**`customer-statement` summarised** (mean, us; rate derived; delta of NEW
against OLD and against PostgreSQL):

| cell | OLD mean (rate) | NEW mean (rate) | NEW/OLD | OLD p50 | NEW p50 | PostgreSQL mean (rate) | NEW/PG mean | NEW/PG p50 | noise floor OLD / NEW / PG | verdict NEW vs OLD |
|---|---|---|---|---|---|---|---|---|---|---|
| default (4,000 cargos, 50 ops a round) | 846.1 (1,182 /s) | 209.3 (4,778 /s) | 0.247 | 835.2 | 187.7 | 166.3 (6,012 /s) | 1.26 | 1.28 | 9 / 17 / 32 % | resolvable, 4.04x |
| four bookers (50 ops) | 851.2 (1,175 /s) | 221.6 (4,512 /s) | 0.260 | 834.8 | 196.5 | 155.8 (6,419 /s) | 1.42 | 1.33 | 87 / 19 / 14 % | OLD's floor is one round that ran the fast plan (mean 194.3 us); the other four OLD rounds' means (814 to 936 us) and p50s (805 to 957 us) are all above every NEW round (p50 190.6 to 202.5 us): resolvable by rank, 4.2x on the median p50 |
| one booker, 1,000 ops a round | 695.6 (1,438 /s) | 201.1 (4,973 /s) | 0.289 | 826.6 | 197.2 | 159.4 (6,272 /s) | 1.26 | 1.27 | 51 / 3 / 5 % | resolvable, 3.5x by the mean and 4.2x by the p50 |
| four bookers, 1,000 ops a round | 855.5 (1,169 /s) | 203.1 (4,923 /s) | 0.237 | 846.6 | 195.3 | 157.9 (6,333 /s) | 1.29 | 1.26 | 5 / 4 / 3 % | resolvable, 4.2x |

**The window the change closes is visible in OLD.** OLD's p0 is 189.5 us in
the 1,000-operation run (the captured shape's own cost) while its p25 is
813.2 us: in some rounds the steward's sample plausibly published during the phase and OLD ran the fast plan for its tail (unverified: no `ANALYZE` was taken mid-run) (round 1's mean is 353.9 us against
686 to 712 in the other four). That is why OLD's mean there is 695.6 us
where the 50-operation run reads 846.1 us, and why OLD's four-booker round 3
read 194.3 us. NEW has no such bimodality: its p0 to p50 are within 3 % (182.5 to 187.7 us). **OLD's number is a function of when
the steward happens to run; NEW's is not.**

**Scale (rule 9).** Cargos are the term that scales (`--set cargos=`,
freights 200 / 3,000 / 3,000; 1,000 operations a round, 3 rounds):

| cargos | arm | ops | p0 | p25 | p50 | p95 | p99 | mean | rate /s (derived) | srv CPU us/op | spread |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 200 | OLD | 1000 | 60.8 | 63.2 | 64.2 | 67.3 | 80.4 | 65.0 | 15,393 | 56.0 | 4 % |
| 200 | **NEW** | 1000 | 15.7 | 17.1 | 25.5 | 29.7 | 47.2 | **23.9** | **41,865** | 16.4 | 14 % |
| 200 | PostgreSQL | 1000 | 17.5 | 19.2 | 22.8 | 27.4 | 50.4 | 23.3 | 42,934 | 13.3 | 18 % |
| 4,000 | OLD | 1000 | 189.5 | 813.2 | 826.6 | 847.5 | 957.8 | 695.6 | 1,438 | 668.3 | 51 % |
| 4,000 | **NEW** | 1000 | 180.5 | 193.3 | 197.2 | 206.6 | 352.6 | **201.1** | **4,973** | 177.9 | 3 % |
| 4,000 | PostgreSQL | 1000 | 142.4 | 151.1 | 154.9 | 165.5 | 335.4 | 159.4 | 6,272 | 138.9 | 5 % |
| 20,000 | OLD | 1000 | 382.6 | 399.9 | 830.9 | 921.0 | 1005.2 | 643.8 | 1,553 | 614.4 | 7 % |
| 20,000 | **NEW** | 1000 | 373.3 | 392.0 | 397.9 | 415.6 | 576.0 | **402.2** | **2,487** | 373.9 | 3 % |
| 20,000 | PostgreSQL | 1000 | 424.9 | 451.4 | 461.1 | 688.6 | 855.8 | 484.3 | 2,065 | 433.3 | 1 % |

NEW/OLD is 0.37, 0.29 and 0.62 and every one is resolvable (floors 14 %,
51 %, 7 %; at 4,000 the floor is OLD's round 1, and four OLD rounds at 686
to 712 us sit above all three NEW rounds at 196.6 to 202.4 us). **At 200 cargos NEW is at parity with PostgreSQL (1.03x,
inside both floors), at 4,000 it is 1.26x slower, at 20,000 it is 0.83x:
faster, resolvable at floors 3 % and 1 %.** NEW's p0 is 15.7, 180.5 and 373.3 us (24x for 100x the cargos and 15x the freights), and PostgreSQL's 17.5, 142.4 and 424.9 us cross it between 4,000 and 20,000 cargos. At 4,000 cargos KDS's server CPU is 178 us against PostgreSQL's 139 us: the residue is the walk over the 3,000 freights, which ER-S0 named and the work order's §4 leaves outside ER.

**Waits (rule 3).** `customer-statement` is a read-only autocommit
`SELECT`: the engine books 0.0 us of commit, lock, network and disk read
for it on every arm. NEW's 201.1 us mean is 169.8 us execution + 3.4 us
parse and optimise = 177.9 us of server CPU, plus 23.2 us outside the
server's CPU (the socket round trip and the client's 12.4 us CPU, 0.2 us of
it decode). OLD's 695.6 us is 659.3 us execution + 3.8 us parse and
optimise: **the whole saving is execution (659.3 to 169.8 us)**; compile is
3.4 us a statement against 3.8 us, unchanged. For `booking` (the transaction
that does not change): 327 us = 116 us commit (the `group` sync wait, 36 %)
+ 51 us execution + 8 us parse and optimise + a client CPU of 40 us and the
rest round trips, identical on both arms.

## Controls: the three other phases of the cell do not move

`booking` (3,116 operations a round, the full eight-statement transaction),
`manifest-scan` and `voyage-rollup` read relations the change does not touch
differently: `s2_freights` through its `operation_id` index, never a block
that a prior decides. In all 4 cells (5 rounds each) and at the other two cargo scales (3 rounds: `booking` +1.0 % and +1.3 %, `manifest-scan` +0.4 % and +3.7 % at floors 22 and 5 %, `voyage-rollup` +5.9 % and -2.1 % at floors 8 and 5 %) no delta is resolvable:

| phase | cell | OLD mean | NEW mean | NEW/OLD | floor | OLD srv CPU | NEW srv CPU | verdict |
|---|---|---|---|---|---|---|---|---|
| booking | one booker | 334.0 | 333.8 | 1.00 | 62 % | 117.7 | 116.5 | inside noise |
| booking | four bookers | 907.4 | 904.7 | 1.00 | 83 % | 99.9 | 99.3 | inside noise |
| booking | one booker, 1,000-op manifest | 327.1 | 327.2 | 1.00 | 56 % | 116.0 | 115.8 | inside noise |
| booking | four bookers, 1,000-op manifest | 903.4 | 904.2 | 1.00 | 15 % | 99.4 | 98.9 | inside noise |
| manifest-scan | one booker (100 ops) | 20.6 | 22.7 | 1.10 | 65 % | 10.2 | 10.3 | inside noise |
| manifest-scan | four bookers (100 ops) | 25.5 | 24.1 | 0.95 | 44 % | 10.3 | 10.4 | inside noise |
| manifest-scan | one booker (2,000 ops) | 17.4 | 18.2 | 1.05 | 19 % | 9.6 | 9.9 | inside noise (+4.5 %, p50 +2.4 %) |
| manifest-scan | four bookers (2,000 ops) | 18.3 | 18.4 | 1.01 | 7 % | 10.3 | 10.5 | inside noise |
| voyage-rollup | one booker (100 ops) | 19.9 | 22.9 | 1.15 | 49 % | 9.2 | 9.3 | inside noise |
| voyage-rollup | four bookers (100 ops) | 26.1 | 20.4 | 0.78 | 81 % | 9.4 | 9.3 | inside noise |
| voyage-rollup | one booker (2,000 ops) | 16.2 | 16.0 | 0.99 | 7 % | 9.0 | 9.1 | inside noise |
| voyage-rollup | four bookers (2,000 ops) | 15.9 | 16.1 | 1.01 | 6 % | 9.0 | 9.1 | inside noise |

The 100-operation rows have floors of 19 to 81 % (a round is 100 operations
of 15 to 25 us and a single stall moves its mean); the 2,000-operation
rows are the tight controls, and they bound `manifest-scan` and
`voyage-rollup` to within +4.5 % / -1 % at floors of 19 / 7 %, server CPU
an operation to +3 % / +1 %. The full percentile table of all four phases
is above. **KDS `booking` at four bookers (905 us, 1,105 /s) is 2.3x
slower than PostgreSQL (396 us, 2,526 /s); the same on OLD, so it is not
this change.** PostgreSQL's `booking` rounds show 1.1 to 1.2 ms outlier
rounds (spread 197 to 209 %) that are PostgreSQL's own, in its fresh
container.

## Overhead of the whole change (OLD vs NEW), 13 cells

The change adds a 10 ms core-0 `system` timer that is an atomic exchange
and a return when idle (`PlanStats::SeedWanted`) and makes a join block over
a heap capturable under `join_order = fixed`. Cells were picked where a
statement joins a heap relation or is a hot single statement; each
scenario's relation-kind table (`tools/eqbench/src/scenarios/`) was read
first:

| scenario cells | why it is here (relation kinds) |
|---|---|
| s3 `loans` 200 / 1,000 / 10,000, indexed and unindexed (6 cells) | `s3_loans` is a heap and the inner side of `join-loan-user`, `join-no-literal`, `exists-correlated`; the three sizes are the row-count sweep |
| s1 `bars` 252 / 1,008 / 10,080 / 60,480 (4 cells) | `s1_daily_stats` and `s1_model_results` are heaps joined by `compare-all`, the cross-section join (`qps-cross-join`, `join-conn-*`) |
| s4 `day1`, `arm=off` | hot single-statement reads and a close; the btree and heap mix |
| s0 `one-trader` | `s0_trades` and `s0_user_periodic_profit` heaps appended in the hot transaction; no join |
| s5 `one-terminal` | hot single statements and the five transactions; the stock-keeping relations are mostly btrees |

**Result: no phase is resolvably slower except one, which is a device
stall and not the engine (below), and the server-CPU ratio is 1.00 within
2 % in every cell.** Per cell, over every phase of at least 50 operations,
NEW/OLD (`mean-resolvable` is the count of phases whose delta of means
exceeds the larger spread, faster / slower; `p50-resolvable` the same on the
p50s and their own spreads):

| cell | rounds | phases | median p50 ratio | min..max p50 ratio | median server-CPU ratio | min..max CPU ratio | mean-resolvable (faster / slower) | p50-resolvable (faster / slower) |
|---|---|---|---|---|---|---|---|---|
| s3-l200-idx | 5 | 13 | 0.989 | 0.87..1.04 | 0.992 | 0.88..1.03 | 0/0 | 0/0 |
| s3-l200-unidx | 5 | 13 | 1.004 | 0.89..1.19 | 1.007 | 0.97..1.14 | 0/0 | 0/0 |
| s3-l1000-idx | 5 | 13 | 1.003 | 0.84..1.05 | 0.999 | 0.94..1.04 | 0/0 | 0/0 |
| s3-l1000-unidx | 5 | 13 | 0.997 | 0.90..1.22 | 0.994 | 0.96..1.14 | 0/0 | 0/0 |
| s3-l10000-idx | 5 | 13 | 0.994 | 0.89..1.02 | 1.001 | 0.94..1.07 | 0/0 | 1/0 |
| s3-l10000-unidx | 5 | 13 | 0.998 | 0.93..1.04 | 1.002 | 0.99..1.02 | 0/0 | 1/0 |
| s1-bars252 | 5 | 29 | 0.983 | 0.46..1.07 | 0.991 | 0.60..1.10 | 3/0 | 5/0 |
| s1-bars1008 | 5 | 29 | 1.001 | 0.60..1.12 | 0.996 | 0.68..1.10 | 4/0 | 6/0 |
| s1-bars10080 | 5 | 31 | 0.988 | 0.90..1.06 | 0.998 | 0.87..1.07 | 2/0 | 6/0 |
| s1-bars60480 | 5 | 31 | 0.990 | 0.88..1.27 | 0.994 | 0.55..1.09 | 0/0 | 0/0 |
| s4-day1 | 5 | 6 | 1.014 | 0.93..1.06 | 1.018 | 0.97..1.08 | 0/0 | 0/0 |
| s0-one-trader | 6 | 8 | 0.990 | 0.96..1.00 | 0.962 | 0.85..1.02 | 0/0 | 0/0 |
| s5-one-terminal | 6 | 6 | 0.983 | 0.94..1.01 | 0.992 | 0.96..1.08 | 0/0 | 0/0 |

Reading it. The **median of the phase ratios in a cell is within 2 % of 1.000** on the p50 and on server CPU for every cell, in both directions
(0.96 to 1.02); the **idle timer's cost, 100 wake-ups a second of an atomic
exchange on core 0, is below what any of these 13 cells resolves**.
`s4-day1`'s 1.014 and 1.018 are the largest median ratio above 1 and its
every phase is inside its noise floor (5 to 353 %) with `board` and
`tape10k`, the two phases with a floor under 10 %, at +3.6 % and +5.3 %: a
direction worth one more run at more rounds, not a finding. The wide
`min..max` ranges (0.46 to 1.27 in the table) are the single-operation phases
(`compare-all` is one operation a round, a 50 to 100 % floor).

The cells that moved, all faster, and the one that looks slower:

| cell / phase | OLD mean | NEW mean | NEW/OLD | NEW/OLD p50 | floor | srv CPU us/op, OLD to NEW | verdict |
|---|---|---|---|---|---|---|---|
| s1-bars252 `join-conn-1` | 34.6 | 23.9 | 0.69 | 0.71 | 23 % | 22.2 to 14.0 | resolvable, faster |
| s1-bars252 `join-conn-8` | 154.2 | 87.8 | 0.57 | 0.46 | 14 % | 21.0 to 12.5 | resolvable, faster |
| s1-bars252 `qps-cross-join-warm` | 35.7 | 22.5 | 0.63 | 0.71 | 60 % | 22.1 to 13.7 | mean inside noise; p50 resolvable (floors 3 / 8 %) |
| s1-bars1008 `join-conn-1`, `-2`, `-4`, `-8` | 41.3 / 65.0 / 115.2 / 224.4 | 32.2 / 45.5 / 80.2 / 152.6 | 0.78 / 0.70 / 0.70 / 0.68 | 0.75 / 0.70 / 0.69 / 0.60 | 18 / 19 / 10 / 4 % | 32.1 to 22.5 (conn-1) | resolvable, faster |
| s1-bars10080 `join-conn-4`, `-8` | 513.0 / 1016.4 | 469.7 / 941.3 | 0.92 / 0.93 | 0.93 / 0.92 | 5 / 4 % | 128 to 118 | resolvable, faster (the join's rows dominate) |
| s1-bars60480 `compare-all` | 1,460.5 | 934.5 | 0.64 | - (1 op a round) | 27 % | 1,032 to 524 | resolvable, faster (rounds 1,236 to 1,636 vs 880 to 1,059) |
| s3 10,000 loans `join-no-literal` | 46.6 (p50) | 41.9 | - | 0.90 (idx), 0.93 (unidx) | 9 % / 7 % | - | p50 resolvable, faster; mean inside noise |
| s0 `load-accounts` | 159.9 | 153.3 | 0.96 | 1.00 | 165 % | 11.6 to 11.9 | inside noise (see Disclosures: it read +122 % at 3 rounds) |

**Why the scenario 1 joins move.** The `cross-join` shape (`qps-cross-join-*`, `join-conn-*`) is `s1_daily_stats` (a heap) joined to `s1_daily_bars` and `s1_symbols` (btrees) under `WHERE session_no = ?`, and `compare-all` is `s1_model_results` (a heap) joined to `s1_models`; on OLD such a block is searched at every compile, and server CPU for it falls from
22.2 to 14.0 us (252 bars), 32.1 to 22.5 us (1,008) and 129 to 118 us
(10,080): a fixed per-statement saving of 8 to 10 us that matches the
search's cost being skipped, shrinking relative to a walk that grows with
the rows. This is consistent with the capture the change describes
(`parser-v2.md` I12) and is not verified by an `ANALYZE` of these
statements in this run. No cell showed the opposite: no captured order
turned out slower than the searched one at any of the four sizes.

**Scenario 5, the hot mix.** The `mix` of all five transactions, 60 s time
bound, 6 rounds each: OLD 768.7 us (1,301 /s), NEW 722.2 us (1,385 /s),
NEW/OLD 0.94, inside the 20 % floor. The kinds (300 operations each):

| kind | arm | ops | p0 | p25 | p50 | p95 | p99 | mean | rate /s (derived) | srv CPU us/op | spread |
|---|---|---|---|---|---|---|---|---|---|---|---|
| new-order | OLD | 300 | 414.9 | 908.4 | 1088.8 | 1500.4 | 2534.6 | 1106.9 | 903 | 415.2 | 98 % |
| new-order | NEW | 300 | 420.3 | 902.4 | 1076.7 | 1545.5 | 7560.6 | 1238.6 | 807 | 400.2 | 28 % |
| payment | OLD | 300 | 441.8 | 463.2 | 471.3 | 551.4 | 1210.2 | 507.0 | 1,972 | 72.0 | 65 % |
| payment | NEW | 300 | 441.1 | 461.6 | 477.3 | 626.2 | 6463.8 | 619.4 | 1,615 | 77.9 | 51 % |
| delivery | OLD | 300 | 1344.3 | 1383.4 | 1397.1 | 1880.9 | 2698.9 | 1469.7 | 680 | 579.3 | 30 % |
| delivery | NEW | 300 | 1356.8 | 1389.7 | 1412.2 | 2108.3 | 7873.6 | 1644.9 | 608 | 583.8 | 36 % |
| order-status | OLD | 300 | 59.2 | 63.1 | 71.8 | 78.3 | 160.4 | 72.4 | 13,818 | 32.1 | 15 % |
| order-status | NEW | 300 | 60.4 | 63.3 | 67.7 | 78.6 | 106.9 | 70.6 | 14,161 | 31.6 | 8 % |
| stock-level | OLD | 300 | 100.9 | 109.1 | 111.9 | 124.3 | 215.4 | 115.3 | 8,673 | 86.0 | 5 % |
| stock-level | NEW | 300 | 98.3 | 106.6 | 109.3 | 118.9 | 177.8 | 112.2 | 8,917 | 83.4 | 8 % |

**This is the one place that looks like a regression and is not resolved
as one.** The three **writing** kinds' means are higher on NEW by +11.9 %
(`new-order`), +22.2 % (`payment`), +11.9 % (`delivery`), all inside their
floors (98, 65, 36 %), while their p0 to p50 agree within 1.3 % (p50
1088.8 to 1076.7, 471.3 to 477.3, 1397.1 to 1412.2 us) and server CPU an operation -4 % / +8 % / +1 % (`payment`: 69 to 90 us in five NEW rounds against 69 to 81 us in OLD's six, one NEW round 154.6 us, a stall round). The difference is the tail: NEW's p99
is 6.5 to 7.9 ms against OLD's 1.2 to 2.7 ms. The per-round table of
p95 / p99 / max (us) shows why it is not the engine:

| kind | OLD, rounds 1 to 6 | NEW, rounds 1 to 6 |
|---|---|---|
| new-order | 1396 / 2479 / 3760; 1406 / 1810 / 2295; 1594 / 1831 / 4591; 1795 / **17436** / 18186; 1361 / 2590 / 3543; 5416 / **24623** / **87263** | 1854 / **17583** / 17810; 1544 / **11925** / 12201; 1963 / 3196 / 8365; 1380 / 2405 / 3038; 1547 / **14398** / 14615; 1381 / 1717 / 2447 |
| payment | 544 / 1689 / 2873; 559 / 596 / 1077; 527 / 732 / 849; 652 / **17206** / 17291; 508 / 561 / 1372; 651 / **10999** / 11685 | 685 / **16909** / 17060; 567 / **11292** / 11706; 549 / 852 / 1206; 533 / 1635 / 2507; 834 / **13661** / 14010; 1139 / 1514 / 1826 |

OLD has 11 to 87 ms maxima in rounds 4 and 6, NEW 12 to 18 ms in rounds 1, 2 and 5: a 10 to 18 ms WAL flush stall (87 ms once) hits a `group`-durability run in about half of
the rounds on this host regardless of the arm. The medians say the writing
kinds are equal to 1 %. **Verdict: not a regression resolved by this run;
the writing-kind means are noise from device stalls, and 6 rounds cannot
tell a +1 % from a +10 % there.** What would: an A/B of the mean over 20 or
more rounds, or `strict` with a stall-free device.

## Disclosures: what was added after seeing data, and what was cut

- **Re-run rounds.** Scenarios 0 and 5 were run for 3 rounds first. In
  scenario 0's first three rounds NEW's `load-accounts` read **+122.4 %**
  (345.9, 405.1, 152.8 us against OLD's 150.1, 164.2, 155.5; floor 73 %),
  because two NEW load phases hit WAL flush stalls (round 1: one 1.0 s
  flush wait inside 6.4 s of `commit.wal_flush`; round 2: p99 13.4 ms with
  server CPU doubled to 32 us). The p50 was equal (137.7 vs 136.8 us) and OLD's load phases show inflated means from the same cause in rounds 4 to 6 (`load-accounts` 266.3 and 215.2 us, `load-assets` 327 to 344 us).
  Rounds 4 to 6 were run for scenario 0 and, after the same shape appeared
  in scenario 5's writing kinds, for scenario 5, and **all six rounds are
  pooled**; the 6-round figures above are the ones reported. The re-run was
  added because of what the first rounds showed, so its choice is not
  blind; both arms received the same extra rounds. The stall's source (host or device) was not traced.
- **A second scenario 2 sample.** The default `manifest_passes=5` gives
  `customer-statement` 50 operations a round, so a `manifest_passes=100`
  variant (1,000 operations a round) was run beside it, and a cargos scale
  sweep. Both are reported; neither was dropped.
- **Cut to fit the hour.** Scenario 2's `strict` rung and its Oracle control;
  scenario 0 `four-traders`; scenario 1's `strict` rung; scenario 4's
  `declared` Cabin arm; scenario 5 `four-terminals` and `strict`;
  PostgreSQL for scenarios 0, 1, 3, 4, 5; `analyze` of any statement (so no
  claim above names a plan except what ER-S1's log records for
  `customer-statement`); scenario 3 and 1 at 5 rounds, where 6 or more would
  tighten the floors.
- **Time-bound cells are not equal-work.** Scenario 0's `txn` and
  scenario 5's `mix` run a 60 s window: the operation counts differ
  between arms (`txn` 72,133 vs 84,086, `mix` 78,046 vs 83,245 a round), so
  the rate is the figure and the sample size is not matched
  (`bench/README.md`: equal work where a count is available; every other
  cell here is a fixed count).
- **Noise floors are wide.** A 5-round spread is 20 to 60 % for most
  per-statement phases here, 1 to 8 % only for the 1,000-operation and
  longer phases. The server-CPU ratio is the sharper instrument and the
  one the overhead claim rests on.

## What the run teaches

1. **ER-S1's remedy is the planner's blind window, closed.** The target
   statement's server CPU falls 814 to 180 us; the engine's own `ANALYZE`
   figure (0.21 to 0.27 ms searched) in ER-S0 and the 178 us here agree.
   OLD's bimodality (p0 189.5 us beside p25 813.2 us) is the steward's
   timing; after ER the order does not depend on when the steward runs.
2. **Nothing else moved on a write path.** `booking`, a transaction of
   eight statements and a `group` sync, is 334.0 vs 333.8 us; ER-R3's claim
   (the early step moves no cost onto a write) has its first data point:
   the booking is 36 % commit wait and 16 % execution, and neither moved.
3. **The remaining gap to PostgreSQL on this statement is execution, not
   planning.** NEW's compile cost (3.4 us) is equal to OLD's (3.8 us);
   server CPU is 178 us against PostgreSQL's 139 us, a row-walk cost over
   3,000 freights. At 20,000 cargos NEW is faster than PostgreSQL (0.83x),
   at 200 at parity. This is the open item ER's §4 leaves outside the
   milestone.
4. **Captured heap joins are not slower anywhere measured.** The expected
   risk of ER-R2 (a captured order priced once could be worse than
   searching every time) has no instance in 198 phases (scenario 1 at 4 sizes, scenario 3 at 6 cells); scenario 1's cross-section joins are
   faster by a fixed 8 to 10 us of server CPU. This contradicts no stated
   expectation.
5. **A `group`-durability host stall is the dominant noise** in every
   write-bearing phase here (10 to 87 ms WAL flush waits in about half the
   rounds of either arm); a time-bound mix or a 300-operation kind cannot
   resolve +10 %. That bears on how EQ's and ER's write-side "no change"
   claims are read: they hold at the p0 to p50, not at the mean.

## Reproducing

Drivers: `bench/v3.5.1/archive/er-close-v3.5.1-91-gd9d7e6cf6/drive*.py`;
analysis `an.py`, `sum.py`, `gen.py`, `bd.py`, `tail.py` beside them; raw
JSON and server logs under `json/`. A cell is
`eqbench --engine kds|pg --scenario s2 --seed 1 [--set bookers=4] [--set manifest_passes=100] [--set cargos=N]`
against a fresh server (`tools/eqbench/servers.sh kds-up <binary-copy> <dir> <port> group 0-7`,
`pg-up <port>`), the harness pinned to CPUs 8 to 23 (`bench/README.md`,
`tools/eqbench/README.md`). The mapping of flags to row counts is
the scenario file's option list (`tools/eqbench/src/scenarios/s2_freight.rs`):
`cargos` the cargo rows (freights are 200 below 3,000 cargos, 3,000 above),
`loans` for scenario 3, `bars` for scenario 1.

## Appendix: per-phase deltas, OLD to NEW

Means in us, p50 in us, NEW/OLD ratios, the larger spread as the noise
floor. Hot and join phases only; every phase of every cell is in the
archive's `json/` and re-derived by `an.py`.

**Scenario 3 (loans 200 / 1,000 / 10,000, indexed and unindexed)**

| cell / phase | OLD mean (us) | NEW mean (us) | NEW/OLD | OLD p50 | NEW p50 | NEW/OLD p50 | noise floor (larger spread) | verdict |
|---|---|---|---|---|---|---|---|---|
| s3-l200-idx / join-loan-user | 24.0 | 24.7 | 1.029 | 21.2 | 21.4 | 1.010 | 39% | inside noise |
| s3-l200-idx / join-no-literal | 52.4 | 56.8 | 1.083 | 52.2 | 53.6 | 1.026 | 37% | inside noise |
| s3-l200-idx / exists-correlated | 38.3 | 39.5 | 1.032 | 36.0 | 37.5 | 1.042 | 22% | inside noise |
| s3-l200-idx / pk-user | 27.8 | 24.5 | 0.880 | 26.1 | 22.6 | 0.866 | 68% | inside noise |
| s3-l200-idx / loans-by-user | 22.1 | 22.7 | 1.025 | 18.3 | 18.8 | 1.031 | 53% | inside noise |
| s3-l200-idx / count-by-user | 16.8 | 17.1 | 1.016 | 14.7 | 15.4 | 1.043 | 31% | inside noise |
| s3-l200-idx / overdue | 22.6 | 22.0 | 0.973 | 19.0 | 18.7 | 0.983 | 31% | inside noise |
| s3-l200-unidx / join-loan-user | 21.4 | 23.0 | 1.075 | 19.0 | 21.3 | 1.123 | 37% | inside noise |
| s3-l200-unidx / join-no-literal | 46.4 | 46.3 | 0.998 | 45.6 | 40.7 | 0.891 | 29% | inside noise |
| s3-l200-unidx / exists-correlated | 31.0 | 31.9 | 1.028 | 30.0 | 30.2 | 1.004 | 36% | inside noise |
| s3-l200-unidx / pk-user | 23.8 | 23.8 | 0.999 | 22.8 | 22.5 | 0.987 | 50% | inside noise |
| s3-l200-unidx / loans-by-user | 24.1 | 20.6 | 0.854 | 21.2 | 19.2 | 0.908 | 20% | inside noise |
| s3-l200-unidx / count-by-user | 20.0 | 19.5 | 0.976 | 16.5 | 15.8 | 0.960 | 34% | inside noise |
| s3-l200-unidx / overdue | 21.6 | 20.0 | 0.926 | 17.1 | 19.8 | 1.161 | 39% | inside noise |
| s3-l1000-idx / join-loan-user | 24.9 | 21.1 | 0.848 | 20.2 | 21.0 | 1.039 | 29% | inside noise |
| s3-l1000-idx / join-no-literal | 53.9 | 46.9 | 0.870 | 47.0 | 39.5 | 0.842 | 32% | inside noise |
| s3-l1000-idx / exists-correlated | 38.9 | 40.7 | 1.046 | 37.4 | 36.6 | 0.979 | 15% | inside noise |
| s3-l1000-idx / pk-user | 27.3 | 28.3 | 1.037 | 27.7 | 27.8 | 1.003 | 24% | inside noise |
| s3-l1000-idx / loans-by-user | 22.3 | 23.0 | 1.034 | 18.1 | 18.7 | 1.033 | 36% | inside noise |
| s3-l1000-idx / count-by-user | 20.2 | 16.6 | 0.820 | 15.7 | 15.4 | 0.982 | 41% | inside noise |
| s3-l1000-idx / overdue | 30.3 | 28.8 | 0.949 | 26.4 | 26.7 | 1.011 | 42% | inside noise |
| s3-l1000-unidx / join-loan-user | 35.3 | 33.1 | 0.938 | 31.1 | 30.8 | 0.990 | 27% | inside noise |
| s3-l1000-unidx / join-no-literal | 64.7 | 58.9 | 0.911 | 61.0 | 55.1 | 0.903 | 29% | inside noise |
| s3-l1000-unidx / exists-correlated | 73.8 | 74.5 | 1.009 | 67.2 | 65.6 | 0.976 | 16% | inside noise |
| s3-l1000-unidx / pk-user | 22.7 | 29.0 | 1.278 | 21.8 | 26.5 | 1.216 | 66% | inside noise |
| s3-l1000-unidx / loans-by-user | 32.4 | 31.5 | 0.971 | 30.1 | 29.9 | 0.992 | 48% | inside noise |
| s3-l1000-unidx / count-by-user | 30.8 | 30.7 | 0.995 | 28.8 | 29.2 | 1.015 | 36% | inside noise |
| s3-l1000-unidx / overdue | 39.1 | 39.4 | 1.009 | 36.4 | 36.8 | 1.009 | 23% | inside noise |
| s3-l10000-idx / join-loan-user | 24.0 | 21.2 | 0.884 | 18.8 | 18.7 | 0.995 | 31% | inside noise |
| s3-l10000-idx / join-no-literal | 49.7 | 46.8 | 0.940 | 46.6 | 41.9 | 0.899 | 18% | inside noise |
| s3-l10000-idx / exists-correlated | 42.3 | 42.9 | 1.014 | 37.9 | 37.5 | 0.989 | 18% | inside noise |
| s3-l10000-idx / pk-user | 31.4 | 29.2 | 0.929 | 30.4 | 30.2 | 0.994 | 25% | inside noise |
| s3-l10000-idx / loans-by-user | 23.2 | 19.8 | 0.856 | 20.3 | 18.1 | 0.893 | 38% | inside noise |
| s3-l10000-idx / count-by-user | 18.6 | 16.8 | 0.904 | 17.0 | 15.5 | 0.912 | 23% | inside noise |
| s3-l10000-idx / overdue | 103.5 | 104.5 | 1.010 | 100.6 | 101.6 | 1.010 | 26% | inside noise |
| s3-l10000-unidx / join-loan-user | 141.2 | 134.8 | 0.955 | 133.7 | 133.2 | 0.996 | 10% | inside noise |
| s3-l10000-unidx / join-no-literal | 209.0 | 203.8 | 0.975 | 205.7 | 191.8 | 0.933 | 14% | inside noise |
| s3-l10000-unidx / exists-correlated | 269.2 | 267.5 | 0.994 | 259.2 | 259.0 | 0.999 | 8% | inside noise |
| s3-l10000-unidx / pk-user | 23.5 | 22.4 | 0.954 | 22.7 | 21.7 | 0.959 | 56% | inside noise |
| s3-l10000-unidx / loans-by-user | 129.3 | 138.5 | 1.071 | 128.7 | 133.6 | 1.038 | 12% | inside noise |
| s3-l10000-unidx / count-by-user | 137.3 | 139.8 | 1.018 | 135.8 | 136.9 | 1.007 | 14% | inside noise |
| s3-l10000-unidx / overdue | 224.7 | 226.2 | 1.007 | 221.7 | 221.2 | 0.998 | 17% | inside noise |

**Scenario 1 (bars 252 / 1,008 / 10,080 / 60,480)**

| cell / phase | OLD mean (us) | NEW mean (us) | NEW/OLD | OLD p50 | NEW p50 | NEW/OLD p50 | noise floor (larger spread) | verdict |
|---|---|---|---|---|---|---|---|---|
| s1-bars252 / backtest-read | 36.6 | 54.4 | 1.486 | 33.3 | 32.6 | 0.977 | 266% | inside noise |
| s1-bars252 / compare-all | 239.5 | 255.6 | 1.067 | 239.5 | 255.6 | 1.067 | 69% | inside noise |
| s1-bars252 / read-join-point | 18.7 | 17.0 | 0.910 | 15.1 | 15.0 | 0.990 | 38% | inside noise |
| s1-bars252 / read-join-exists | 78.3 | 49.6 | 0.633 | 38.0 | 14.5 | 0.381 | 109% | inside noise |
| s1-bars252 / qps-cross-join-warm | 35.7 | 22.5 | 0.631 | 28.8 | 20.3 | 0.706 | 60% | inside noise |
| s1-bars252 / qps-point-join-warm | 17.7 | 15.2 | 0.857 | 14.8 | 14.9 | 1.010 | 46% | inside noise |
| s1-bars252 / join-conn-1 | 34.6 | 23.9 | 0.690 | 28.7 | 20.3 | 0.706 | 23% | RESOLVABLE faster |
| s1-bars252 / join-conn-8 | 154.2 | 87.8 | 0.569 | 151.4 | 69.8 | 0.461 | 14% | RESOLVABLE faster |
| s1-bars252 / read-bar-lookup | 20.2 | 18.1 | 0.894 | 20.0 | 16.9 | 0.844 | 47% | inside noise |
| s1-bars252 / agg-global | 103.3 | 24.5 | 0.237 | 138.9 | 23.0 | 0.166 | 342% | inside noise |
| s1-bars252 / write-batch-1 | 149.9 | 147.3 | 0.983 | 138.9 | 139.6 | 1.005 | 191% | inside noise |
| s1-bars1008 / backtest-read | 77.1 | 77.5 | 1.005 | 43.4 | 41.2 | 0.949 | 131% | inside noise |
| s1-bars1008 / compare-all | 199.2 | 175.6 | 0.882 | 199.2 | 175.6 | 0.882 | 109% | inside noise |
| s1-bars1008 / read-join-point | 17.9 | 17.0 | 0.952 | 14.7 | 14.9 | 1.011 | 35% | inside noise |
| s1-bars1008 / read-join-exists | 79.1 | 47.6 | 0.601 | 46.4 | 44.7 | 0.963 | 244% | inside noise |
| s1-bars1008 / qps-cross-join-warm | 42.9 | 34.0 | 0.794 | 38.9 | 29.2 | 0.749 | 32% | inside noise |
| s1-bars1008 / qps-point-join-warm | 20.1 | 16.4 | 0.817 | 14.6 | 15.2 | 1.037 | 40% | inside noise |
| s1-bars1008 / join-conn-1 | 41.3 | 32.2 | 0.779 | 39.0 | 29.2 | 0.749 | 18% | RESOLVABLE faster |
| s1-bars1008 / join-conn-8 | 224.4 | 152.6 | 0.680 | 221.1 | 132.3 | 0.598 | 4% | RESOLVABLE faster |
| s1-bars1008 / read-bar-lookup | 20.2 | 19.4 | 0.962 | 19.4 | 17.5 | 0.902 | 70% | inside noise |
| s1-bars1008 / agg-global | 88.3 | 70.9 | 0.803 | 45.0 | 44.3 | 0.984 | 145% | inside noise |
| s1-bars1008 / write-batch-1 | 156.8 | 154.6 | 0.986 | 142.1 | 139.8 | 0.983 | 173% | inside noise |
| s1-bars10080 / backtest-read | 158.8 | 146.3 | 0.921 | 140.8 | 128.2 | 0.911 | 19% | inside noise |
| s1-bars10080 / compare-all | 520.8 | 533.4 | 1.024 | 520.8 | 533.4 | 1.024 | 80% | inside noise |
| s1-bars10080 / read-join-point | 24.9 | 24.7 | 0.995 | 22.8 | 22.2 | 0.975 | 20% | inside noise |
| s1-bars10080 / read-join-exists | 461.7 | 436.4 | 0.945 | 468.0 | 455.2 | 0.973 | 45% | inside noise |
| s1-bars10080 / qps-cross-join-warm | 154.2 | 140.9 | 0.914 | 146.4 | 131.7 | 0.900 | 20% | inside noise |
| s1-bars10080 / qps-point-join-warm | 27.6 | 30.7 | 1.111 | 25.0 | 24.7 | 0.989 | 39% | inside noise |
| s1-bars10080 / join-conn-1 | 146.3 | 137.5 | 0.940 | 137.8 | 131.0 | 0.950 | 11% | inside noise |
| s1-bars10080 / join-conn-8 | 1016.4 | 941.3 | 0.926 | 1032.9 | 949.9 | 0.920 | 4% | RESOLVABLE faster |
| s1-bars10080 / read-bar-lookup | 18.0 | 18.3 | 1.015 | 16.1 | 16.4 | 1.017 | 33% | inside noise |
| s1-bars10080 / agg-global | 365.0 | 319.8 | 0.876 | 377.6 | 317.9 | 0.842 | 43% | inside noise |
| s1-bars10080 / write-batch-1 | 151.8 | 193.5 | 1.275 | 141.0 | 144.7 | 1.026 | 146% | inside noise |
| s1-bars60480 / backtest-read | 718.5 | 698.2 | 0.972 | 703.0 | 686.4 | 0.976 | 6% | inside noise |
| s1-bars60480 / compare-all | 1460.5 | 934.5 | 0.640 | 1460.5 | 934.5 | 0.640 | 27% | RESOLVABLE faster |
| s1-bars60480 / read-join-point | 32.7 | 33.1 | 1.014 | 32.9 | 32.6 | 0.993 | 36% | inside noise |
| s1-bars60480 / read-join-exists | 2178.8 | 2170.7 | 0.996 | 2186.1 | 2190.5 | 1.002 | 15% | inside noise |
| s1-bars60480 / qps-cross-join-warm | 732.4 | 719.1 | 0.982 | 699.0 | 679.8 | 0.973 | 11% | inside noise |
| s1-bars60480 / qps-point-join-warm | 26.4 | 30.7 | 1.165 | 23.6 | 30.1 | 1.275 | 36% | inside noise |
| s1-bars60480 / join-conn-1 | 701.4 | 692.1 | 0.987 | 694.9 | 686.8 | 0.988 | 45% | inside noise |
| s1-bars60480 / join-conn-8 | 5266.1 | 5172.6 | 0.982 | 5279.7 | 5191.7 | 0.983 | 9% | inside noise |
| s1-bars60480 / read-bar-lookup | 17.1 | 14.9 | 0.874 | 14.8 | 13.0 | 0.880 | 26% | inside noise |
| s1-bars60480 / agg-global | 2003.4 | 1978.9 | 0.988 | 1972.8 | 2017.9 | 1.023 | 16% | inside noise |
| s1-bars60480 / write-batch-1 | 340.2 | 218.2 | 0.641 | 213.2 | 200.1 | 0.939 | 69% | inside noise |

**Scenario 4 `day1`**

| cell / phase | OLD mean (us) | NEW mean (us) | NEW/OLD | OLD p50 | NEW p50 | NEW/OLD p50 | noise floor (larger spread) | verdict |
|---|---|---|---|---|---|---|---|---|
| s4-day1 / open | 136.6 | 138.3 | 1.013 | 128.8 | 128.7 | 0.999 | 353% | inside noise |
| s4-day1 / board | 127.7 | 132.3 | 1.036 | 125.0 | 129.7 | 1.038 | 5% | inside noise |
| s4-day1 / tape200 | 21.9 | 21.3 | 0.970 | 20.0 | 19.4 | 0.967 | 33% | inside noise |
| s4-day1 / tape1k | 28.4 | 28.8 | 1.012 | 24.8 | 26.4 | 1.065 | 47% | inside noise |
| s4-day1 / tape10k | 124.1 | 130.7 | 1.053 | 122.0 | 125.5 | 1.028 | 7% | inside noise |
| s4-day1 / pk | 21.6 | 19.5 | 0.901 | 19.5 | 18.2 | 0.928 | 50% | inside noise |
| s4-day1 / close | 399.8 | 430.2 | 1.076 | 312.0 | 283.5 | 0.909 | 36% | inside noise |

**Scenarios 0 and 5**

| cell / phase | OLD mean (us) | NEW mean (us) | NEW/OLD | OLD p50 | NEW p50 | NEW/OLD p50 | noise floor (larger spread) | verdict |
|---|---|---|---|---|---|---|---|---|
| s0-one-trader / load-accounts | 159.9 | 153.3 | 0.959 | 137.8 | 137.8 | 0.999 | 165% | inside noise |
| s0-one-trader / txn | 832.6 | 712.9 | 0.856 | 595.8 | 572.1 | 0.960 | 50% | inside noise |
| s0-one-trader / trade-insert | 213.0 | 178.9 | 0.840 | 148.4 | 142.0 | 0.957 | 50% | inside noise |
| s0-one-trader / account-update | 202.8 | 179.1 | 0.883 | 146.1 | 140.3 | 0.961 | 50% | inside noise |
| s0-one-trader / profit-scan | 719.6 | 666.8 | 0.927 | 484.9 | 484.4 | 0.999 | 265% | inside noise |
| s0-one-trader / profit-insert | 321.7 | 304.1 | 0.945 | 209.8 | 206.0 | 0.982 | 357% | inside noise |
| cell / phase | OLD mean (us) | NEW mean (us) | NEW/OLD | OLD p50 | NEW p50 | NEW/OLD p50 | noise floor (larger spread) | verdict |
|---|---|---|---|---|---|---|---|---|
| s5-one-terminal / new-order | 1106.9 | 1238.6 | 1.119 | 1088.8 | 1076.7 | 0.989 | 98% | inside noise |
| s5-one-terminal / payment | 507.0 | 619.4 | 1.222 | 471.3 | 477.3 | 1.013 | 65% | inside noise |
| s5-one-terminal / order-status | 72.4 | 70.6 | 0.976 | 71.8 | 67.7 | 0.943 | 15% | inside noise |
| s5-one-terminal / delivery | 1469.7 | 1644.9 | 1.119 | 1397.1 | 1412.2 | 1.011 | 36% | inside noise |
| s5-one-terminal / stock-level | 115.3 | 112.2 | 0.973 | 111.9 | 109.3 | 0.977 | 8% | inside noise |
| s5-one-terminal / mix | 768.7 | 722.2 | 0.939 | 563.4 | 536.3 | 0.952 | 20% | inside noise |
