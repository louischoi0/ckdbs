# FA-S0 - the census: how long each thing that does not give its reactor back holds it

Measured 2026-11-30, 01:27 to 01:39 UTC, on worktree `fa-what-still-stops-a-core`
at `eec5268ae` (`v3.5.2-6-geec5268ae`), for
`instructions/v3.5.0/workorder-fa-what-still-stops-a-core.md` §4 (FA-S0).
Driver `tools/fa_s0_census.py` (sha256 `ab145737aa0b1e03...`), tables by
`tools/fa_s0_report.py`; raw records, server logs and the two in-process
bench outputs are under `archive/fa-s0-census-v3.5.2-6-geec5268ae/`.

**What this file is**: one cell an entry of the order's §1, each a statement
or a pass run beside a probe session on a server that does nothing else, and
what the reactor's own counters say of how long it was held. **What it is
not**: a throughput measurement, an A/B, or a figure for any relation size but
the one loaded. Every hold below that is a walk is linear in the relation it
walks, and the relation here is 400,000 rows.

## 1. The run

| | |
|---|---|
| Binary | `build-release/kds_server` built at `eec5268ae`, copied to `~/bench-runs/fa/bin/kds_server-eec5268ae`, sha256 `ca58a1c20d17840de9c11a68b9c19272e0d9671899b85554f45d4e21a1dee0c6`; every server started from the copy |
| Host | Intel Core Ultra 7 270K Plus, 24 CPUs (P-cores 0-7, E-cores 8-23), 30 GiB, Linux 7.3.6-300.fc45; **shared**: three other `kds_server` instances, an MSSQL, an Oracle and a PostgreSQL container were running, and their I/O on the one device is not controlled |
| Pinning | reactors on CPU 1 (`cores = 1`) and CPUs 0-3 (`cores = 4`) by `reactor_cpus`; the probe on CPUs 6-7; the driver unpinned |
| Device | `/dev/mapper/fedora-root`, xfs, on a Sandisk Optimus 5100 NVMe. Probe of 500 `O_DIRECT` 8 KiB reads at queue depth 1: p0 1.1 µs, p25 86.8 µs, p50 89.4 µs, p95 210.9 µs, p99 387.2 µs, max 2,365.1 µs (run 1); p50 89.3 µs, p99 191.0 µs, max 292.0 µs (run 2) |
| Volume | one template, loaded once in 6.4 s: `fa_big`, `fa_child`, `fa_cols` of 400,000 rows each (about 11,430 leaves a relation), `fa_hot` 10,000 rows, `fa_parent` 1,000 rows, an index on `fa_big(grp)` of 8 values; 33,664 pages (264 MB). A second template adds 2,000 relations and 1,500 opted Waystone shapes. Every cell mounts its own copy |
| Settings | `durability = relaxed` but in the `strict` and `group` cells; pool = the volume's pages + 73,728 frames, a quarter of the volume in the `cold_*` cells; `log_level = info`; everything else the server's default but what a cell's row names |
| Runs | **2 runs of all 44 cells** (`run1` 01:27:01 to 01:30:52, `run2` 01:30:52 to 01:34:46), **3 more of `purge_cols` and `upd_index`** (`repeat-1..3`, 01:36:29 to 01:37:24), and the two in-process benches (01:38:07 to 01:38:53) |
| Load | `/proc/loadavg` and the competing-process list are in every cell's record (`host_before`, `host_after`); the 1-minute load was 0.3 to 0.9 at each start and no build or suite ran |
| Time | 17 min 13 s of measurement against the stage's 20 min: 7 min 56 s in two passes that were discarded (below), 7 min 45 s in the two runs, 55 s in the repeats, 37 s in the benches |

**How a cell is read.** A reactor's longest-hold fields are lifetime maxima
and nothing resets them, so a cell's measuring server does only this: mount,
one walk that makes resident what the cell touches, 2 s quiet beside the
probe, the action, 1 s more. `sys.meta` is read on every core before the
action and after it. **A figure is the action's only where the maximum
moved**; `<=` marks one that did not, which bounds the action and measures
nothing. Each figure carries the core it was read on. The probe is one
session sending a tuple key `SELECT` of a resident row open-loop at 200
statements a second, its latency taken from the due instant.

**What was cut, and what was discarded.**

- **One relation size, two runs a cell.** No size sweep; `cores` 1 and 4
  only; no `cores = 4` cell for `upd_one`, `ins_values_16k`, `group` or the
  cold cells.
- **Two earlier passes are discarded** (their driver logs are kept as
  `discarded-pass1.log`, `discarded-pass2.log`; their records are not). The
  first ran before the driver's review, whose findings were that a summary
  line mixed figures from different cores, printed a moved maximum as exact
  and hid a probe the placer had moved; no figure was computed wrongly. In the
  second the cold-write cell's server was killed by the memory-cgroup limit
  the driver itself had set (kernel log, 01:19:50 UTC,
  `constraint=CONSTRAINT_MEMCG`; no engine fault, no core dump), and the cold
  cells' method was changed for it.
- **The checkpoint and the frame table are read at 262,144 frames**, not the
  1,048,576 DZ's and DO's closes read: the stage's budget.
- **KG-054's stall is not provoked.** §4 says why.

## 2. The bar

FA-R1: a reactor's longest hold outside a statement's own slice. **Its value
is 10 ms**, what DT and DZ met, the operator having set no other. A cell's
quiet reading - the floor every figure stands on - is 1.3 ms to 3.6 ms: the
mount's own timer work, which is the lifetime maximum a cell starts from.

## 3. Every cell, over every run

`held, longest`: the longest hold that grew on any core, as its range over
the runs. `on a second core`: the longest that grew on another core, where it
passed 5 ms. `of which the longest roll`: the longest WAL segment roll hold
the cell's server counted over the action (`wal_roll_hold_max_us`).
`longest carve`: `contention_carve_longest_us`, where it moved.

| entry | cell | cores | runs | held, longest | on a second core | holds over 10 ms | of which the longest roll | longest carve | probe, max |
|---|---|---|---|---|---|---|---|---|---|
| - | `floor` | 1 | 2 runs | <= 1.30 - 2.11 ms | - | 0 holds | - | - | 0.46 - 0.55 ms |
| - | `floor` | 4 | 2 runs | 1.53 - 1.73 ms | - | 0 holds | - | - | 0.46 - 0.49 ms |
| KG-087 | `ins_values` | 1 | 2 runs | 1.76 - 1.82 ms | - | 0 holds | - | - | 0.38 - 0.53 ms |
| KG-087 | `ins_values` | 4 | 2 runs | 2.24 ms | - | 0 holds | - | - | 0.84 - 0.88 ms |
| KG-087 | `ins_values_16k` | 1 | 2 runs | 113.41 - 113.47 ms | - | 1 hold | - | - | 109.64 - 111.93 ms |
| KG-087 | `ins_select` | 1 | 2 runs | 10.76 - 35.41 ms | - | 1 hold | - | - | 10.76 - 35.26 ms |
| KG-087 | `ins_select` | 4 | 2 runs | 10.53 - 26.22 ms | 10.47 ms | 1 - 2 holds | - | - | 5.86 - 10.67 ms |
| KG-087 | `upd_one` | 1 | 2 runs | 0.79 ms | - | 0 holds | - | - | 0.40 - 0.42 ms |
| KG-087 | `upd_index` | 1 | 5 runs | 52.21 - 492.39 ms | - | 1 - 3 holds | 1.73 - 491.52 ms | - | 52.23 - 492.30 ms |
| KG-087 | `upd_index` | 4 | 5 runs | 52.32 - 779.13 ms | 518.66 - 770.07 ms | 1 - 8 holds | 2.14 - 778.21 ms | - | 3.59 - 784.42 ms |
| KG-087 | `upd_subq` | 1 | 2 runs | 20.23 - 23.53 ms | - | 1 hold | - | - | 16.72 - 23.34 ms |
| KG-087 | `upd_subq` | 4 | 2 runs | 20.95 - 27.10 ms | 21.33 ms | 1 - 2 holds | - | - | 17.16 - 17.73 ms |
| KG-087 | `del_parent` | 1 | 2 runs | 10.81 - 11.48 ms | - | 1 hold | - | - | 6.33 - 10.93 ms |
| KG-087 | `del_parent` | 4 | 2 runs | 11.00 - 12.06 ms | - | 1 hold | - | - | 7.70 - 10.32 ms |
| KG-087 | `for_update` | 1 | 2 runs | 15.99 - 26.57 ms | - | 1 - 2 holds | - | - | 16.19 - 39.44 ms |
| KG-087 | `for_update` | 4 | 2 runs | 18.87 - 22.94 ms | 16.07 ms | 1 - 2 holds | - | - | 14.45 - 21.83 ms |
| KG-087 | `index_walk` | 1 | 2 runs | 24.22 - 24.92 ms | - | 1 hold | - | - | 20.71 - 21.94 ms |
| KG-087 | `index_walk` | 4 | 2 runs | 28.57 - 29.00 ms | - | 1 hold | - | - | 25.99 - 29.14 ms |
| KG-087 | `join_walk` | 1 | 2 runs | 82.18 - 83.99 ms | - | 1 hold | - | - | 78.58 - 84.09 ms |
| KG-087 | `join_walk` | 4 | 2 runs | 83.18 - 83.48 ms | - | 1 hold | - | - | 80.97 - 81.45 ms |
| KG-320 | `set_4096` | 1 | 2 runs | 4.35 - 4.44 ms | - | 0 holds | - | - | 3.44 - 4.56 ms |
| KG-320 | `set_4096` | 4 | 2 runs | 4.48 - 4.55 ms | - | 0 holds | - | - | 0.49 - 0.59 ms |
| KG-320 | `set_join` | 1 | 2 runs | 83.16 - 83.30 ms | - | 1 hold | - | - | 80.23 - 83.17 ms |
| KG-320 | `set_join` | 4 | 2 runs | 83.17 - 83.47 ms | - | 1 hold | - | - | 81.17 - 81.66 ms |
| KG-316 | `upd_list` | 1 | 2 runs | 5.60 - 10.77 ms | - | 0 - 1 holds | - | - | 19.31 - 25.57 ms |
| KG-316 | `upd_list` | 4 | 2 runs | 6.55 - 6.94 ms | - | 0 holds | - | - | 5.44 - 15.64 ms |
| KG-089 KG-092 | `cold_upd` | 1 | 2 runs | 13.33 - 24.23 ms | - | 73 - 125 holds | 0.67 - 0.85 ms | 0.04 ms | 67.61 - 201.30 ms |
| KG-340 | `cold_rev` | 1 | 2 runs | 26.75 - 30.38 ms | - | 1 - 2 holds | - | - | 274.86 - 287.39 ms |
| KG-093 | `cold_fwd` | 1 | 2 runs | 2.48 ms | - | 0 holds | - | - | 0.55 - 2.54 ms |
| KG-161 | `purge_cols` | 1 | 5 runs | 186.43 - 1509.37 ms | - | 1 hold | 11.31 - 700.78 ms | - | 183.48 - 1506.85 ms |
| KG-161 | `purge_cols` | 4 | 5 runs | 235.37 - 1468.72 ms | 570.56 - 593.66 ms | 1 - 4 holds | 1.69 - 597.40 ms | - | 234.59 - 1464.49 ms |
| KG-197 | `waystone_on` | 1 | 2 runs | <= 2.70 - 3.21 ms | - | 0 holds | - | - | 1.39 - 1.96 ms |
| KG-197 | `waystone_on` | 4 | 2 runs | 0.22 ms | - | 0 holds | - | - | 0.86 - 1.04 ms |
| KG-199 | `cat_purge` | 1 | 2 runs | 2.45 ms | - | 0 holds | - | - | 2.54 - 3.16 ms |
| KG-199 | `cat_purge` | 4 | 2 runs | 2.54 - 2.85 ms | - | 0 holds | - | - | 1.76 - 2.76 ms |
| KG-054 | `cabin_seed` (the create, not the entry's walk) | 1 | 2 runs | 7.10 ms | - | 0 holds | - | - | 1.64 - 4.41 ms |
| KG-054 | `cabin_seed` (the create, not the entry's walk) | 4 | 2 runs | 1.27 - 1.65 ms | - | 0 holds | - | - | 1.86 - 1.91 ms |
| KG-382 | `assert_pending` | 1 | 2 runs | 14.32 - 14.35 ms | - | 7 holds | - | - | 12.18 - 13.76 ms |
| KG-382 | `assert_pending` | 4 | 2 runs | 14.51 - 14.56 ms | - | 7 - 8 holds | - | - | 3.52 - 7.00 ms |
| KG-039 | `strict` | 1 | 2 runs | 15.30 - 15.38 ms | - | 89 - 127 holds | - | - | 18.82 - 130.63 ms |
| KG-039 | `strict` | 4 | 2 runs | 1.62 - 13.90 ms | - | 0 - 1 holds | - | 1.28 - 13.87 ms | 0.90 - 1.05 ms |
| KG-039 | `group` | 1 | 2 runs | 13.70 - 64.70 ms | - | 221 - 226 holds | - | 0.04 ms | 13.54 - 61.34 ms |
| KG-124 KG-125 | `carve` | 1 | 2 runs | 327.14 - 359.91 ms | - | 5 holds | 0.51 - 8.93 ms | 326.55 - 359.39 ms | 326.97 - 359.87 ms |
| KG-124 KG-125 | `carve` | 4 | 2 runs | 381.20 - 1025.10 ms | 380.91 - 1014.03 ms | 9 - 17 holds | 0.67 - 19.39 ms | 381.02 - 1024.73 ms | 385.25 - 1018.98 ms |

The cells, each on its own copy of the volume: `ins_values` one `INSERT ...
VALUES` of 1,024 rows, `max_insert_rows`' default; `ins_values_16k` 16,384
rows with the cap raised to admit them; `ins_select` an `INSERT ... SELECT`
whose source is a whole walk of `fa_big` and which places 1,024 rows;
`upd_one` 200 writes by one key; `upd_index` `UPDATE ... WHERE grp = 1`,
50,000 rows through the index; `upd_subq` an `UPDATE` whose `WHERE` holds a
subquery and matches nothing; `del_parent` one parent `DELETE` whose reverse
foreign-key check walks `fa_child` whole; `for_update` a locking read's walk
matching nothing; `index_walk` 50,000 index entries, each row resolved, none
kept; `join_walk` a join whose inner step walks `fa_cols` for each of 8 outer
rows with the build off (`join_build_max_rows = 0`); `set_4096` a `SELECT`
driven by 4,096 tuple keys; `set_join` a set of 8 driving the same inner walk;
`upd_list` an `UPDATE` by 4,096 tuple keys; `cold_*` on a pool a quarter of
the volume with the page cache dropped every 50 ms; `purge_cols` `PURGE
DROPPED COLUMNS` over 400,000 rows; `waystone_on` a `WAYSTONE ON` and `OFF`
over 1,500 opted rows; `cat_purge` 50 `DROP TABLE` among 2,000 relations and
3 s of the tick's sweeps; `assert_pending` 20,000 rows inserted under an
assertion in one open transaction held across checkpoints 500 ms apart;
`strict`, `group` 8 sessions' autocommit writes by one key for 5 s; `carve` 8
sessions' autocommit one-row inserts for 5 s.

### 3.1 The probe's latency inside the action, run 1

At 200 statements a second, from the due instant. **A probe that left the
action's core measured another core from there on** (last column); at
`cores = 4` the placer moved it in 12 of 19 cells. In the cold cells the
probe's own rows are cold too, so its figures there are not a co-located
reading (§4).

| cell | cores | n | p0 | p25 | p50 | p95 | p99 | max | over 10 ms | quiet p50 | quiet p99 | probe's core |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `floor` | 1 | 441 samples | 79 µs | 266 µs | 300 µs | 389 µs | 493 µs | 551 µs | 0 samples | 297 µs | 478 µs | c0 |
| `floor` | 4 | 440 samples | 99 µs | 191 µs | 219 µs | 337 µs | 396 µs | 493 µs | 0 samples | 230 µs | 404 µs | c3 |
| `ins_values` | 1 | 41 samples | 105 µs | 195 µs | 266 µs | 331 µs | 535 µs | 535 µs | 0 samples | 201 µs | 482 µs | c0 |
| `ins_values` | 4 | 41 samples | 167 µs | 289 µs | 316 µs | 382 µs | 844 µs | 844 µs | 0 samples | 323 µs | 541 µs | c3 |
| `ins_values_16k` | 1 | 65 samples | 37 µs | 195 µs | 272 µs | 97.69 ms | 111.93 ms | 111.93 ms | 21 samples | 206 µs | 409 µs | c0 |
| `ins_select` | 1 | 42 samples | 191 µs | 218 µs | 233 µs | 937 µs | 10.76 ms | 10.76 ms | 1 sample | 166 µs | 405 µs | c0 |
| `ins_select` | 4 | 43 samples | 172 µs | 190 µs | 217 µs | 1,238 µs | 10.67 ms | 10.67 ms | 1 sample | 199 µs | 467 µs | c3 -> c1 |
| `upd_one` | 1 | 41 samples | 75 µs | 183 µs | 260 µs | 414 µs | 420 µs | 420 µs | 0 samples | 214 µs | 467 µs | c0 |
| `upd_index` | 1 | 81 samples | 24 µs | 255 µs | 341 µs | 34.56 ms | 54.09 ms | 54.09 ms | 9 samples | 257 µs | 524 µs | c0 |
| `upd_index` | 4 | 84 samples | 66 µs | 264 µs | 319 µs | 544 µs | 6,708 µs | 6,708 µs | 0 samples | 320 µs | 520 µs | c3 -> c1 |
| `upd_subq` | 1 | 44 samples | 106 µs | 224 µs | 254 µs | 7,350 µs | 16.72 ms | 16.72 ms | 2 samples | 233 µs | 480 µs | c0 |
| `upd_subq` | 4 | 44 samples | 95 µs | 198 µs | 270 µs | 7,827 µs | 17.16 ms | 17.16 ms | 2 samples | 205 µs | 504 µs | c3 -> c1 |
| `del_parent` | 1 | 43 samples | 193 µs | 284 µs | 304 µs | 1,352 µs | 10.93 ms | 10.93 ms | 1 sample | 302 µs | 481 µs | c0 |
| `del_parent` | 4 | 42 samples | 104 µs | 180 µs | 220 µs | 531 µs | 7,698 µs | 7,698 µs | 0 samples | 193 µs | 499 µs | c3 -> c1 |
| `for_update` | 1 | 44 samples | 104 µs | 273 µs | 296 µs | 6,779 µs | 16.19 ms | 16.19 ms | 2 samples | 298 µs | 510 µs | c0 |
| `for_update` | 4 | 44 samples | 106 µs | 292 µs | 330 µs | 5,205 µs | 14.45 ms | 14.45 ms | 1 sample | 323 µs | 560 µs | c3 -> c1 |
| `index_walk` | 1 | 45 samples | 104 µs | 272 µs | 300 µs | 12.27 ms | 21.94 ms | 21.94 ms | 3 samples | 294 µs | 493 µs | c0 |
| `index_walk` | 4 | 46 samples | 94 µs | 193 µs | 309 µs | 16.68 ms | 25.99 ms | 25.99 ms | 4 samples | 246 µs | 528 µs | c3 -> c1 |
| `join_walk` | 1 | 59 samples | 22 µs | 196 µs | 276 µs | 74.25 ms | 84.09 ms | 84.09 ms | 15 samples | 194 µs | 435 µs | c0 |
| `join_walk` | 4 | 58 samples | 103 µs | 294 µs | 342 µs | 72.17 ms | 81.45 ms | 81.45 ms | 15 samples | 325 µs | 505 µs | c3 -> c1 |
| `set_4096` | 1 | 43 samples | 78 µs | 155 µs | 240 µs | 350 µs | 4,557 µs | 4,557 µs | 0 samples | 202 µs | 396 µs | c0 |
| `set_4096` | 4 | 42 samples | 93 µs | 292 µs | 318 µs | 396 µs | 586 µs | 586 µs | 0 samples | 326 µs | 563 µs | c3 |
| `set_join` | 1 | 57 samples | 58 µs | 181 µs | 283 µs | 70.52 ms | 80.23 ms | 80.23 ms | 15 samples | 186 µs | 340 µs | c0 |
| `set_join` | 4 | 57 samples | 50 µs | 195 µs | 263 µs | 71.78 ms | 81.66 ms | 81.66 ms | 15 samples | 287 µs | 477 µs | c3 -> c0 |
| `upd_list` | 1 | 77 samples | 68 µs | 207 µs | 314 µs | 24.59 ms | 25.57 ms | 25.57 ms | 16 samples | 202 µs | 485 µs | c0 |
| `upd_list` | 4 | 75 samples | 104 µs | 186 µs | 276 µs | 14.60 ms | 15.64 ms | 15.64 ms | 13 samples | 198 µs | 397 µs | c3 -> c1 |
| `cold_upd` | 1 | 1,041 samples | 45 µs | 297 µs | 572 µs | 40.17 ms | 59.02 ms | 67.61 ms | 147 samples | 222 µs | 19.85 ms | c0 |
| `cold_rev` | 1 | 186 samples | 26 µs | 31.00 ms | 114.76 ms | 269.44 ms | 286.24 ms | 287.39 ms | 144 samples | 227 µs | 9,462 µs | c0 |
| `cold_fwd` | 1 | 49 samples | 78 µs | 183 µs | 239 µs | 443 µs | 2,538 µs | 2,538 µs | 0 samples | 258 µs | 15.43 ms | c0 |
| `purge_cols` | 1 | 81 samples | 23 µs | 186 µs | 4,451 µs | 183.60 ms | 203.18 ms | 203.18 ms | 39 samples | 264 µs | 468 µs | c0 |
| `purge_cols` | 4 | 88 samples | 35 µs | 221 µs | 17.91 ms | 216.60 ms | 235.33 ms | 235.33 ms | 46 samples | 201 µs | 451 µs | c3 |
| `waystone_on` | 1 | 41 samples | 94 µs | 182 µs | 202 µs | 381 µs | 1,962 µs | 1,962 µs | 0 samples | 258 µs | 497 µs | c0 |
| `waystone_on` | 4 | 40 samples | 102 µs | 190 µs | 206 µs | 303 µs | 860 µs | 860 µs | 0 samples | 258 µs | 490 µs | c3 |
| `cat_purge` | 1 | 661 samples | 64 µs | 262 µs | 290 µs | 453 µs | 2,246 µs | 2,536 µs | 0 samples | 290 µs | 1,068 µs | c0 |
| `cat_purge` | 4 | 660 samples | 78 µs | 175 µs | 210 µs | 400 µs | 1,235 µs | 2,756 µs | 0 samples | 254 µs | 436 µs | c3 -> c1 |
| `cabin_seed` | 1 | 3,226 samples | 71 µs | 251 µs | 271 µs | 334 µs | 376 µs | 4,412 µs | 0 samples | 285 µs | 476 µs | c0 |
| `cabin_seed` | 4 | 3,326 samples | 57 µs | 287 µs | 322 µs | 424 µs | 507 µs | 1,913 µs | 0 samples | 325 µs | 578 µs | c3 -> c1 |
| `assert_pending` | 1 | 679 samples | 68 µs | 241 µs | 278 µs | 532 µs | 8,411 µs | 12.18 ms | 4 samples | 268 µs | 494 µs | c0 |
| `assert_pending` | 4 | 679 samples | 59 µs | 178 µs | 254 µs | 380 µs | 561 µs | 3,520 µs | 0 samples | 282 µs | 412 µs | c3 -> c1 |
| `strict` | 1 | 1,040 samples | 50 µs | 1,646 µs | 2,664 µs | 14.85 ms | 16.14 ms | 18.82 ms | 234 samples | 209 µs | 488 µs | c0 |
| `strict` | 4 | 1,040 samples | 40 µs | 74 µs | 245 µs | 406 µs | 459 µs | 895 µs | 0 samples | 326 µs | 536 µs | c3 |
| `group` | 1 | 1,040 samples | 68 µs | 312 µs | 1,138 µs | 10.70 ms | 23.38 ms | 61.34 ms | 82 samples | 196 µs | 537 µs | c0 |
| `carve` | 1 | 1,040 samples | 38 µs | 65 µs | 68 µs | 199.22 ms | 302.80 ms | 326.97 ms | 134 samples | 298 µs | 503 µs | c0 |
| `carve` | 4 | 1,040 samples | 37 µs | 64 µs | 68 µs | 258.58 ms | 359.63 ms | 385.25 ms | 153 samples | 210 µs | 509 µs | c3 |

### 3.2 Waits

| cell | cores | event | waits | mean | lifetime max |
|---|---|---|---|---|---|
| `strict` | 1 | `commit.wal_flush` | 21,629 - 25,604 waits | 184.0 - 216.6 µs | 13.89 - 13.93 ms |
| `strict` | 4 | `commit.wal_flush` | 26,614 - 26,637 waits | 974.4 - 990.2 µs | 24.02 - 32.48 ms |
| `strict` | 4 | `commit.ceiling_wait` | 16,761 - 17,049 waits | 538.5 - 563.2 µs | 15.38 - 31.49 ms |
| `group` | 1 | `commit.wal_flush` | 36,333 - 38,178 waits | 413.0 - 418.9 µs | 13.73 - 64.88 ms |
| `cold_upd` | 1 | `io.page_read` | 21,720 - 21,725 waits | 198.4 - 201.5 µs | 24.47 - 24.82 ms |
| `cold_rev` | 1 | `io.page_read` | 11,449 waits | 60.8 - 62.0 µs | 24.37 - 24.95 ms |
| `cold_fwd` | 1 | `io.page_read` | 11,430 waits | 1.9 - 2.1 µs | 28.44 - 35.85 ms |
| `upd_index` | 1 | `io.page_read` | 229 waits | 30.8 - 44.9 µs | 0.48 - 1.89 ms |

At one core `commit.wal_flush` is the sync itself, on the reactor (`strict`)
or the wait for the drain's (`group`); at four it is a park.

### 3.3 The checkpoint and the frame table, in process

`kds_checkpoint_reactor_hold_bench` and `kds_frame_table_hold_bench`, built at
the same commit, 262,144 frames all dirty, one run each.

| bench | readers | figure | value |
|---|---|---|---|
| checkpoint | 0 (unarmed, the `cores = 1` shape) | longest `system` poll | 1.22 ms |
| checkpoint | 0 | polls over 10 ms | 0 polls |
| checkpoint | 0 | the start's longest (`start_max_ms`) | 1.06 ms |
| checkpoint | 0 | longest foreground gap | 1.27 ms |
| checkpoint | 3 (armed) | longest `system` poll | 1.31 ms |
| checkpoint | 3 | polls over 10 ms | 0 polls |
| checkpoint | 3 | the start's longest | 1.26 ms |
| frame table | 0 | a synchronous dirty-table walk, whole call (H1), 20 walks | p0 2.92 ms, p25 2.96 ms, p50 3.00 ms, p99 3.85 ms, max 4.53 ms |
| frame table | 0 | its longest single hold of the structure latch | p50 1.14 ms, max 2.12 ms |
| frame table | 3 | the same walk beside 3 readers, 29 walks | p0 3.90 ms, p25 4.00 ms, p50 4.17 ms, p99 9.65 ms, max 10.47 ms |
| frame table | 3 | a fetch, 9,259,714 fetches | p0 0.05 µs, p25 0.11 µs, p50 0.51 µs, p99 6.54 µs, p99.9 13.86 µs, max 338.27 µs |

## 4. What each entry's cell found

**The log's syncs are the longest stalls measured, and one of them is not
FA's.**

- **A segment roll that meets a sync in flight stops its core for the sync's
  remainder, and at four cores stops core 0 with it** (KG-040, KG-095, KG-100:
  DY's, which the order's §5 sets outside FA). `upd_index` and `purge_cols`
  are bimodal for this alone: 52 ms to 57 ms and 186 ms to 236 ms where the
  rolls held 1.7 ms to 31.6 ms in all, 491 ms to 1,509 ms where they held 491
  ms to 1,248 ms. The slow mode's roll line says where: `sync_gate_us=489839` of
  `hold_us=491519` (`repeat-1/upd_index-c1.s.log`), a wait for the writer
  thread's interval sync of the log just written, taken under the stream
  latch. At `cores = 4` core 0's reactor is held outside any poll for the
  same time (518 ms to 770 ms, `sched_longest_unpolled_us`), though the
  statement ran on core 3. The work was identical in both modes, read from
  each record: for the purge 400,000 rows cleaned, 141.5 MB of log and 9,092
  page images; for the indexed write 117.5 MB of log and 11,429 page images.
- **Less its rolls, `PURGE DROPPED COLUMNS` holds its core 171 ms to 261 ms for
  400,000 rows at one core and 234 ms to 355 ms at four** (KG-161: the
  statement's time less `wal_roll_hold_us`), one foreground poll.
- **A transaction-id carve holds its core 327 ms to 1,025 ms** (KG-124), in a
  foreground poll: the `BEGIN` that drains the window persists the block
  whole, a data-file sync on its path. 77 to 86 carves in 5 s of 8 inserters;
  at `cores = 4` two cores were held at once (381 ms and 381 ms; 1,025 ms and
  1,014 ms). Beside 8 `strict` sessions at `cores = 4` the longest carve was
  1.3 ms and 13.9 ms, the second equal to the one hold outside any poll that
  cell showed (13.9 ms on core 2).
- **At one core a commit's log sync is on the reactor, at `strict` and at
  `group`** (KG-039, and wider than its text). Counted, run 1: `strict` made
  21,629 inline syncs for 21,629 commits (`contention_syncs_inline`), its
  longest hold 15.3 ms to 15.4 ms and 89 to 127 holds over 10 ms in 5 s;
  `group` made 11,993 inline syncs for 11,993 batches of 36,333 commits, in
  the drain and so outside any poll, 13.7 ms to 64.7 ms the longest and 221 to
  226 holds over 10 ms in 5 s. At `cores = 4` the same 8 `strict` sessions'
  10,075 syncs were all the writer thread's and no reactor was held over 2.8
  ms but for one early carve.
- **`relaxed`'s interval sync is the writer thread's at one core too** (453
  writer syncs and 2 inline in the carve cell), **and a reactor was still held
  25 ms to 27 ms outside any poll beside one, twice** (`for_update` and
  `ins_select`, run 2: besides the statement the core's counters show one or
  two writer syncs and nothing else). **Not located.**

**The statements that never yield hold 10 ms to 84 ms at this size, each one
poll, each linear in what it walks** (KG-087, KG-320):

- a join's inner walk under one outer page, 8 outer rows: 82 ms to 84 ms,
  10.4 ms a walk; the same driven by a set of 8;
- the collection of a write found through an index, 50,000 keys: 52 ms to 57
  ms in one hold, after which the write's key loop yields as DT built it;
- an index walk of 50,000 entries: 24 ms to 29 ms;
- the read pass of a write whose `WHERE` holds a subquery: 19.8 ms to 21.3 ms;
- a locking read's walk: 16 ms to 19 ms;
- a 1,000-row `INSERT` into a relation under an assertion: 14.2 ms to 14.5 ms
  (`assert_pending`'s foreground figure), against 1.6 ms to 2.1 ms for 1,024
  rows with none;
- a parent `DELETE`'s reverse foreign-key check: 10.8 ms to 12.1 ms a parent
  row, under that row's leaf;
- an `INSERT ... SELECT`: 10.0 ms to 10.5 ms for a source walk of 400,000
  rows and the 1,024 it places; the source is read whole before
  `max_insert_rows` is asked (a source of 10,000 rows was read and then
  refused at the cap in the driver's smoke run).

**Under the bar at this size**: an `INSERT ... VALUES` at the default cap
(1.8 ms to 2.2 ms; 113 ms at a cap of 16,384, which is the operator's to
raise), a write by one key, a 4,096-value set on one step (4.4 ms to 4.6 ms),
a write by a 4,096-key list (4.3 ms to 6.9 ms a slice), `WAYSTONE ON` over
1,500 opted rows (KG-197: no figure above the cell's floor of 3.2 ms), the
catalog's delete-mark purge over 2,000 relations (KG-199: 2.4 ms to 2.9 ms),
a checkpoint spanning 20,000 open assertion reservations (KG-382: 2.4 ms to
2.5 ms in a `system` poll), a cadence checkpoint at 262,144 dirty frames
(KG-126, KG-127: 1.2 ms to 1.3 ms). **A synchronous dirty-table walk is at
the bar** at 262,144 frames beside readers (KG-130: 10.5 ms the longest of
29), and a fetch waited 338 µs at most (KG-131).

**A write by list holds no slice over 6.9 ms, and a session beside it still
waited up to 25.6 ms** (KG-088's unlocated wait, reproduced: the probe's
longest was 15.6 ms to 25.6 ms in three of the four runs; in run 1, 16 and 13
probe samples over 10 ms against 1 and 0 holds over 10 ms). Read from the scheduler
and not measured apart: a ready task is polled once an iteration and a task
submitted by a poll waits for the next (`src/sched/scheduler.cpp`,
`RunReadyTasks`), so a statement that takes several steps pays one whole
slice of the write a step; each resume parses the 4,096-value text again.
FA-S1 measures it.

**The cold cells are weak.** A blocking read's mean is the device's - 61 µs
to 62 µs a leaf for the reverse walk (KG-340), 198 µs to 201 µs for a cold
write (KG-089, KG-092) - and the forward walk's read left the reactor (2 µs a
read booked, KG-093). But the dropper contends with the server on the file it
drops, every cold cell shows one read of 24 ms to 36 ms that the device's
probe (max 2.4 ms) does not explain, and the probe's own rows were cold. No
hold in these cells is attributed to a page read.

**KG-054 is not provoked.** The Cabin controller's `CREATE` of a first-time
column walks nothing - its seeds are empty by construction
(`src/exec/cabin_optimizer_exec.cpp`, `ApplyCreate`) - and held 1.3 ms to 7.1
ms. The whole-relation walk is an `EXTEND`'s seeded build, and an extend needs
coverage misses, which only a statement run under an administrator's plan
naming the Cabin records (`cabin-controller.md` PO11): read in the tree, not
exercised. Estimate: one unsliced walk of this relation, 16 ms to 25 ms here
(basis: the locking read's and the subquery pass's walks of the same size;
confidence: medium).

## 5. Beside the entries' earlier figures

Set beside, not subtracted: every earlier figure but DT's was taken on another
host, another shape or both, and this file's are one size on a shared host.

| entry | earlier figure, as its entry states it | here |
|---|---|---|
| KG-039 | 8 bookers at `strict`, one core: commit p99 2,114.5 µs (EG-S0, `v3.5.1-26-gd50d304f8`) | the longest sync on the reactor 13.9 ms; mean 184 µs to 217 µs a commit |
| KG-089 | a cold point `UPDATE` holds the reactor 87 µs to 91 µs a read (DT-S0, `v3.4.17-150-g60dc593af`, this device, by a memory limit) | 198 µs to 201 µs a read by the dropper; 86 µs in the discarded pass that used DT's method |
| KG-124 | a `relaxed` carve's longest stall 86 ms to 610 ms at `cores = 1` (DZ's close, `v3.4.17-209-g27e85e848`) | 327 ms to 360 ms at `cores = 1`, 381 ms to 1,025 ms at `cores = 4` |
| KG-126 | no poll over 10 ms at 64 Ki, 256 Ki or 1 Mi dirty frames (DZ's close) | no poll over 1.31 ms at 256 Ki |
| KG-130 | about 49 ms for a synchronous walk at 1 Mi dirty frames under three readers (DO) | 4.2 ms the median and 10.5 ms the longest at 256 Ki under three |
| KG-131 | a fetch waits up to 2.3 ms at 64 Ki and 4.4 ms at 1 Mi (DO) | 338 µs the longest of 9.26 million at 256 Ki |
| KG-320 | a 4,096-value set holds 8.3 ms on the tuple key over 100,000 rows (CU's close, `v3.4.11-40-g70a307ea`) | 4.4 ms to 4.6 ms over 400,000 rows |

## 6. The ranking, and what it says about the engine

By the longest hold the engine itself can remove, at this size:

| rank | what | held | stage |
|---|---|---|---|
| 1 | the transaction-id carve on a `BEGIN`'s path | 327 ms - 1,025 ms | FA-S4 |
| 2 | `PURGE DROPPED COLUMNS`, less its rolls | 171 ms - 355 ms | FA-S3 |
| 3 | a join's inner walks under one outer page | 82 ms - 84 ms for 8 | FA-S1 |
| 4 | a commit's log sync on a one-core reactor: `group`'s drain, `strict`'s commit | 13.7 ms - 64.7 ms, 89 to 226 holds over 10 ms in 5 s | FA-S4 |
| 5 | the collection of a write found through an index | 52 ms - 57 ms | FA-S1 |
| 6 | an index walk, a subquery's read pass, a locking read, an `INSERT` under an assertion, a reverse foreign-key check, an `INSERT ... SELECT`'s source | 10 ms - 29 ms each | FA-S1 |
| 7 | a synchronous dirty-table walk | 10.5 ms at 256 Ki frames | FA-S5 |
| - | a page read on the reactor | the device's time a read; not past the bar on this device | FA-S2 |

By stage: **S4, S3, S1, S5, S2**.

**The insight.** What stops a core in this engine is no longer a walk that
forgot to yield: the walks left are 10 ms to 84 ms at 400,000 rows, and DT's
slices hold (a write by list never passed 6.9 ms). It is a **device sync
waited for on a reactor** - the carve's, the one-core drain's and commit's,
and the roll's gate - and those are the stalls that are both the longest (to
1.2 s) and the least bounded, because their length is the device's and this
device's sync ranged from 0.2 ms to 0.6 s inside one run. A slice bounds a
walk; nothing bounds a sync but taking it off the reactor. The second thing
is that a hold is not the whole cost: beside a write whose every slice is
under the bar a co-located session waited several slices, which a
longest-poll bar does not see.
