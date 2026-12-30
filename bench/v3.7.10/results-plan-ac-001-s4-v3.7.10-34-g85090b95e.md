# PLAN-AC-001-S4 - a WHERE normalised before its arm, beside the engine without it

**A `WHERE` as a client writes it now costs within 15 % of its hand-written equal: walks of 3 to 18 ms became 0.02 to 0.15 ms on
200,000 rows, and an empty `SELECT` reads no page.** No loss is read on C01 or C02 by the rule written before the run, and **both lean 0.6 % worse**
over the five rounds no sampler ran in (p 0.22 and 0.17). A true loss of 1 % would not surely show.

**H6 is refuted: a `SELECT` with none of these forms pays for the search.** It takes 0.14 to 0.25 µs more server CPU, about 2 %, of which
0.05 to 0.17 µs is its compile (2.6 to 4.4 % of that). A lone session's p50 on loopback rises 1.3 to 1.8 %. An `UPDATE` by its key pays nothing measured.

Stage S4 of `instructions/v3.7.0/workorder-plan-ac-001-a-where-normalised.md`; `H1` to `H6` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-30, 19:43:11 to 19:59:50 UTC |
| Branch, commit | `wf-plan-ac-001` at `85090b95e` (`v3.7.10-34-g85090b95e`); its engine source is `9ee783832`'s |
| Binaries | Release, run from copies: `base`, the opening commit `726dd41d9` (`v3.7.10-26-g726dd41d9`), sha256 `024cf5303af1...`; `new`, `3736d5d9f924...`. `base2` is `base` again, the noise floor |
| Method | **`DEV-TMPFS`** for C01 and C02 (CLA's proposal, adopted under auto gate, as PLAN-AE-002-S5): the log on `/dev/shm`, the data file on the host's NVMe (`/dev/mapper/fedora-root`, xfs). **It cannot read a log device's cost.** The probe and the compile runs keep both on the NVMe (`DEV-ASIS`), but `compile-update`, all on tmpfs; the `SELECT` cells write nothing while timed |
| Host | ukjin workstation; scenarios: server on CPUs 0 to 3, clients on 4 to 7; compile: a server a P core, 1 to 3, rotated by round, the client on 5. Load average 1.1 to 3.8, no build or suite at any cell |
| Lock | `mlock measure`, every run; given at once each time |
| Configuration | compile: `cores = 1`, 20,000 rows, in the pool. Scenarios: `cores = 4`, `durability = group`, templates `mixed`, `disk_queue = ring`, 2 s of ramp-up, 10 s measured, PLAN-AE-002-S5's loaded volumes with their statistics |
| Baseline | the opening commit. `db-perf-archive` (`0c0af0b`) was read first: its C01 and C02 are 600 s runs of released versions, the latest `v3.7.6`, so nothing here is set beside them. PostgreSQL was not run |
| Raw | `archive/plan-ac-001-s4/`: the JSON, both probes' output, `rule.md` (written before the runs it governs) and the instruction counts. The driver is `tools/plan_ac_001_s4.py` |

## The order's table again

S0's probe, unchanged, on both binaries: `t` of 200,000 rows, an index on `v`, none on `k`; the client's median of 7. **One run each, no
interleaving: orders of magnitude.** The opening run's fast cells wobble (0.03 to 0.48 ms for one plan), so only the walks are read against it.

| part | statement | before | now | its hand-written equal, now |
|---|---|---|---|---|
| A | `NOT (v < 5000 OR v > 5010)` | 8.648 ms | 0.026 ms | 0.025 ms |
| A | `NOT (id != 5000)` | 5.979 ms | 0.019 ms | 0.018 ms |
| A | `NOT (v NOT IN (5000, 5001))` | 6.802 ms | 0.022 ms | 0.021 ms |
| A | `UPDATE`, `NOT (v != 5000)` | 14.843 ms | 0.143 ms | 0.137 ms |
| A | `UPDATE`, `NOT (id < 5000 OR id > 5010)` | 18.036 ms | 0.148 ms | 0.148 ms |
| B | `(v = 5000 AND k = 0) OR (v = 5000 AND k = 1)` | 9.980 ms | 0.022 ms | 0.020 ms |
| B | the same over a join | 9.922 ms | 0.030 ms | 0.026 ms |
| B | the same, an `UPDATE` | 17.943 ms | 0.145 ms | 0.140 ms |
| C | `k = NULL` | 5.359 ms | 0.017 ms | nothing to read |
| C | `v = NULL` | 5.352 ms | 0.017 ms | nothing to read |
| C | `id IS NULL` | 5.684 ms | 0.016 ms | nothing to read |
| C | `id >= 9 AND id <= 1` | 4.476 ms | 0.017 ms | nothing to read |
| C | `v >= 9 AND v <= 1` | 0.154 ms | 0.017 ms | nothing to read |
| C | `k = 1 AND k = 2` | 2.918 ms | 0.017 ms | nothing to read |
| C | `v = 1 AND v = 2` | 0.255 ms | 0.017 ms | nothing to read |
| C | `id = 1 AND id = 2` | 0.029 ms | 0.017 ms | nothing to read |
| C | `t.k = 1 AND t.k = 2` over a join | 3.007 ms | 0.021 ms | nothing to read |
| C | `UPDATE`, `k = NULL` | 10.447 ms | 0.136 ms | nothing to read |
| C | `UPDATE`, `k = 1 AND k = 2` | 10.731 ms | 0.136 ms | nothing to read |
| C | `UPDATE`, `id >= 9 AND id <= 1` | 0.853 ms | 0.136 ms | nothing to read |

Rows returned are the same in every line. The rule asked for each line's plan or no page: the three part A `SELECT`s print their equals'
plans, the two of part B take their arms with the whole `OR` kept, and the nine empty `SELECT`s open nothing. **The six `UPDATE`s are read by latency alone**, the probe having no
`ANALYZE` of a write; S2's cells hold their pages at 0. Part B's written form stays 4 to 15 % above its equal: the `OR` is still asked of each row, as R3 has it.

## H6: a statement none of this touches

12 rounds of 4,000 statements a shape and arm, each sent as text, so each is parsed and compiled. `compile` is `compile_us` a call,
which holds the parse and the names; the server CPU is the whole process's; `spread` is the 24 base rounds'. The base pair is pooled for the difference.

| shape | compile `base` / `base2` (spread) | compile `new` | difference | server CPU a statement, base pair / `new` |
|---|---|---|---|---|
| point | 1.61 / 1.63 µs (1.59 to 1.67) | **1.67 µs** | **+3.0 %** | 6.46 / 6.60 µs (+0.14) |
| range of the key | 2.24 / 2.24 µs (2.20 to 2.27) | **2.34 µs** | **+4.4 %** | 9.57 / 9.75 µs (+0.18) |
| index and two more | 2.85 / 2.84 µs (2.80 to 2.91) | **2.92 µs** | **+2.8 %** | 8.48 / 8.64 µs (+0.17) |
| eight conjuncts | 4.79 / 4.73 µs (4.67 to 4.87) | **4.93 µs** | **+3.6 %** | 10.64 / 10.89 µs (+0.25) |
| join of two | 3.44 / 3.40 µs (3.31 to 3.59) | 3.51 µs | +2.6 % (p 0.006) | 9.48 / 9.67 µs (+0.19) |
| `EXISTS` | 3.85 / 3.81 µs (3.76 to 3.91) | **3.94 µs** | **+3.0 %** | 10.09 / 10.30 µs (+0.21) |
| `UPDATE` by the key (`compile-update`) | 1.44 / 1.45 µs (1.42 to 1.47) | 1.42 µs | -1.6 % | 7.72 / 7.74 µs (+0.01) |
| *outside H6:* value list | 2.57 / 2.60 µs (2.51 to 2.68) | **2.70 µs** | **+4.4 %** | 8.91 / 9.10 µs (+0.19) |
| *outside:* `OR`, nothing common | 2.97 / 2.97 µs (2.94 to 3.02) | **3.14 µs** | **+5.6 %** | 8.16 / 8.37 µs (+0.22) |
| *outside:* `OR` with a common conjunct | 4.17 / 4.19 µs (4.12 to 4.25) | **4.63 µs** | **+10.6 %** | 9.79 / 10.28 µs (+0.50) |

Bold: above the highest base round, the order's bar.

- **0.08 to 0.10 µs of it is outside the compile**, near constant over the six `SELECT`s, and is unattributed.
- A statement runs 380 (point) to 2,450 (eight conjuncts) more instructions, 0.6 to 1.8 % of the whole (`instructions.out`; its cycles are not
  read, each binary having kept one CPU). What part of the time is the binary's layout is not measured: PLAN-AB-001 read eight layouts for that.
- `point` is marginal: its mean passes the highest base round by 0.002 µs, and 4 of its 12 rounds do.
- **What it buys, by estimate**: one 5 ms walk saved pays for some 20,000 to 37,000 `SELECT`s that needed nothing
  (basis: the process CPU above; confidence: medium). A kept chain and a template's `CALL` skip the compile; only C01 and C02 read them here.
- `update` in the first run was unreadable, its log on the drive (2.8 to 7.8 µs inside the base arms), and was run again alone with every file on tmpfs.

Client latency of the shapes in H6, base pair's mean / `new`:

| shape | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|
| point | 12.07 / 12.30 µs | 12.49 / 12.68 µs | 12.61 / 12.78 µs | 13.30 / 13.48 µs | 14.12 / 14.32 µs |
| range | 14.76 / 14.97 µs | 15.58 / 15.76 µs | 15.72 / 15.93 µs | 16.72 / 16.99 µs | 17.79 / 18.27 µs |
| index | 13.92 / 14.14 µs | 14.34 / 14.53 µs | 14.47 / 14.67 µs | 15.26 / 15.47 µs | 15.93 / 16.45 µs |
| eight | 16.28 / 16.60 µs | 16.72 / 17.02 µs | 16.85 / 17.14 µs | 17.62 / 18.93 µs | 18.47 / 25.27 µs |
| join | 15.09 / 15.32 µs | 15.55 / 15.77 µs | 15.70 / 15.90 µs | 16.71 / 16.74 µs | 17.63 / 17.43 µs |
| exists | 15.70 / 15.97 µs | 16.16 / 16.41 µs | 16.28 / 16.54 µs | 17.14 / 17.39 µs | 18.12 / 18.23 µs |
| update | 12.98 / 13.02 µs | 13.47 / 13.47 µs | 13.60 / 13.63 µs | 14.45 / 14.45 µs | 15.51 / 15.47 µs |

`eight`'s p99 mean is one round's: a round of 99.5 µs among eleven the spread holds (p 0.15).

## C01 and C02

All 6 rounds, the arms rotated, 10 s a cell; the sampled sixth is in them, as the rule had not left it out. **Without it: C01 13,336 against 13,251 tps, -0.6 % (p 0.22);
C02 13,544 against 13,465, -0.6 % (p 0.17)**; no latency reaches the rule there either. `p` is the one-sided permutation of the rounds for `new` being worse; a loss is p under 0.05 for the
throughput and under 0.01 for a latency, as written before the run. **None is read.**

| scenario | measure | `base` | `base2` | `new` | difference | p |
|---|---|---|---|---|---|---|
| C01 | throughput | 13,200 tps | 13,205 tps | 13,306 tps | +0.8 % | 0.71 |
| C01 | New-Order p50 / p99 | 1,443 / 8,195 µs | 1,433 / 8,244 µs | 1,444 / 7,910 µs | +0.4 / -3.8 % | 0.19 / 0.84 |
| C01 | Payment p50 / p99 | 634 / 2,468 µs | 635 / 2,598 µs | 636 / 2,474 µs | +0.2 / -2.3 % | 0.38 / 0.73 |
| C01 | Order-Status p50 / p99 | 798 / 3,608 µs | 800 / 3,926 µs | 802 / 3,334 µs | +0.4 / -11.5 % | 0.11 / 0.94 |
| C01 | Stock-Level p50 / p99 | 710 / 2,131 µs | 711 / 2,163 µs | 711 / 2,122 µs | +0.0 / -1.2 % | 0.47 / 0.61 |
| C01 | server CPU | 214.5 µs/op | 213.4 µs/op | 215.4 µs/op | +0.7 % | 0.03 |
| C02 | throughput | 13,554 tps | 13,503 tps | 13,427 tps | -0.7 % | 0.10 |
| C02 | New-Order p50 / p99 | 1,035 / 4,085 µs | 1,037 / 4,148 µs | 1,038 / 4,188 µs | +0.2 / +1.7 % | 0.36 / 0.09 |
| C02 | Payment p50 / p99 | 968 / 4,623 µs | 959 / 4,698 µs | 969 / 4,708 µs | +0.6 / +1.0 % | 0.19 / 0.27 |
| C02 | Order-Status p50 / p99 | 407 / 1,252 µs | 408 / 1,276 µs | 403 / 1,293 µs | -1.0 / +2.3 % | 0.90 / 0.18 |
| C02 | Stock-Level p50 / p99 | 426 / 1,101 µs | 427 / 1,126 µs | 425 / 1,118 µs | -0.4 / +0.4 % | 0.67 / 0.43 |
| C02 | server CPU | 223.9 µs/op | 223.9 µs/op | 224.2 µs/op | +0.1 % | 0.37 |

- Neither scenario writes a form this order rewrites (a line search of the driver's Rust source, which
  would miss a statement split over lines), so this reads the cost and not the gain.
- Delivery is a deferred queue's reply and is left out by the rule. In C01 it reads 95 ms against 232 at p50 (p 0.10), its base rounds running from 7 to 595 ms.
- No transaction failed in any cell.

## Waits (last run of each cell)

Round 6, ASH at 100 ms (1,887 to 1,925 samples a C01 cell, 2,121 to 2,154 a C02 cell), `sys.wait_stats` deltas in seconds over all sessions, a window of 12 s.
**The round is not inside C01's spread**: its two base cells are the slowest of theirs (12,670 and 12,400 tps), and they alone make the six rounds read +0.8 %.

| cell | `base` | `base2` | `new` |
|---|---|---|---|
| C01 | commit flush 42.7 s, run queue 39.2 s, CPU 29.6 s, page read 15.6 s, lock wait 10.4 s | 39.8 s, 41.4 s, 28.8 s, 19.9 s, 12.2 s | 45.2 s, 38.2 s, 31.0 s, 16.0 s, 9.9 s |
| C02 | lock wait 113.4 s, commit flush 30.3 s, CPU 28.8 s, run queue 16.5 s, page read 1.3 s | 113.9 s, 30.6 s, 28.7 s, 16.2 s, 1.2 s | 115.0 s, 29.3 s, 28.3 s, 16.7 s, 1.7 s |

`new` differs from `base` by no more than `base2` does, but for C02's lock wait, 1.6 s of 113. Not collected: the waits by core, `sys.lock_waits`, the
histogram. The probe and the compile cells have one session and no wait to collect.

## What was cut, and the budget

- **Cut**: C03 and C04, which the order does not ask for; a log on a real device; the archive's durations; several code layouts; a saturated cell of plain
  `SELECT`s, where a compile's 3 % would read as throughput (by estimate under 2 %, the client's p50 being the bound).
- Some 17 minutes with the build, of the stage's 25.
