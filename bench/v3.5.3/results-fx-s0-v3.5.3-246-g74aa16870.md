# FX-S0: the stale root is every descent refusal at eight cores, a column DDL behind a purge is refused when a segment roll stalls the purge, and a `relaxed` roll holds the append latch for seconds

**Thesis.** On the engine at `74aa16870` (`v3.5.3-246-g74aa16870`, `origin/dev`
when FX opened), (1) **every** `refused_btree_descend` counted at `cores = 8`
carried the grown-over mark - 9 of 9 over six cells - so FX-Q1's condition
("more than half") holds and FX-S1 is built; (2) a column DDL issued 0.2 s
behind a `PURGE DROPPED COLUMNS` at 400,000 rows waited the purge out in two
rounds (0.67 s, 1.87 s, granted) and **was refused `TxnConflict retryable` after
16.5 s in the third**, where the purge itself took 16.7 s waiting 33 s on
`sysio.wal_write` - a segment roll (KG-040) stalled the purge and the purge's
fence refused the DDL; FX-R5's cell for the purge's fence is met; (3) at
`relaxed` under one bulk writer a roll held the append latch a mean 1.5 s to
3.6 s (max 16.3 s), against 330 ms p50 in BQ's pricing - the stall KG-040
names is paid, and larger on this host than it was priced.

| field | value |
|---|---|
| date executed | 2026-12-01 09:59:08 - 10:07:29 UTC (18:59 - 19:07 KST) |
| worktree, branch | `wf-fx`, branch `wf-fx`, tree clean but for the driver at `74aa16870` |
| commit | `74aa16870`, `git describe --tags` = `v3.5.3-246-g74aa16870` |
| work order | `instructions/v3.6.0/workorder-fx-cures-that-are-quiet-wrong.md` §4, FX-S0 |
| build | `build-release` (`CMAKE_BUILD_TYPE=Release`), target `kds_server`, copied to `$HOME/bench-runs/fx/kds_server_s0` and run from the copy |
| device | data file and WAL under `$HOME/bench-runs/fx/s0/run/` (ext4 on `/dev/mapper/fedora-root`), each server's directory removed at its stop |
| server | `buffer_pool_frames` 131,072, `log_level = warn`, `reactor_cpus` 0..cores-1; `append8` `cores = 8` `relaxed`; `purgefence` `cores = 2` `relaxed`; `roll` `cores = 1` at `relaxed`, `group`, `strict` |
| driver | `tools/fx_s0_census.py` (new), one fresh server a cell, 3 rounds a cell; the last round's server set `ash_interval_ms = 100` |
| host | 24 CPUs shared with other sessions; load average 8.0 at the start; a first launch was stopped after a driver error (a 2,000-row `VALUES` over `max_insert_rows`) and the whole run made again with 1,000-row statements |
| PostgreSQL floor | not measured: FX-S0 counts refusals and holds, which PostgreSQL has no twin for |
| raw | `$HOME/bench-runs/fx/s0/fx-s0.json` (not in the tree) |

## 1. The stale root (KG-056) - `append8`

32 sessions (4 a core), 1,500 statements each, from an empty relation;
`ins1` an issued-key `INSERT`, `named_ix` a random named key into a relation
with an index on another column.

| cell | round | statements | wall s | `refused_btree_descend` | of which `_stale_root` | `descent_hops` | client errors |
|---|---|---|---|---|---|---|---|
| ins1 | 0 | 48,000 | 0.66 | 2 | 2 | 22 | 0 |
| ins1 | 1 | 48,000 | 0.67 | 1 | 1 | 21 | 0 |
| ins1 | 2 | 48,000 | 0.67 | 2 | 2 | 11 | 0 |
| named_ix | 0 | 48,000 | 0.71 | 0 | 0 | 1 | 0 |
| named_ix | 1 | 48,000 | 0.72 | 0 | 0 | 0 | 0 |
| named_ix | 2 | 48,000 | 0.72 | 4 | 4 | 2 | 0 |

**9 of 9 refusals name the stale root.** Every one was re-run by the
dispatcher (no client error). `refused_index_descend` (the secondary tree's,
outside KG-056) was 1, 2, 2 in `named_ix`. Prior number for this shape:
DK-S4's 24-25 refusals in 32 cells an arm at `cores` 2 and 4, at least 16 of
B's from a root leaf (`bench/v3.5.0/results-dk-close-v3.5.0-15-g9a551ddd.md`);
no eight-core count existed. Scenario 5 (FN's harness) was not run: FN is
paused (§6 of the order), so the append workload alone answers FX-Q1.

## 2. The purge's fence (KG-465) - `purgefence`

400,000 rows (`id`, `c0`, `c1`, `pad char(100)`, `SPARE 2`), `c1` dropped,
`PURGE DROPPED COLUMNS` on one session and, 0.2 s later,
`ALTER TABLE fx_cols ADD COLUMN c9 int64 NULL` on another.

| round | load s | purge s | DDL wait s | DDL answer |
|---|---|---|---|---|
| 0 | 10.0 | 2.07 | 1.87 | granted after the purge |
| 1 | 13.3 | 0.87 | 0.67 | granted after the purge |
| 2 | 16.7 | 16.70 | 16.49 | `TXN_CONFLICT retryable=1`: "relation oid 4000 is held by a positioned reader or a purge pass" |

**KG-465's "refused at the 1 s fault net" is not what was seen**: a DDL
waited 1.87 s and was granted, so the wait is not cut at 1 s; it was refused
only when the purge stalled for 16.5 s. The last round's waits say why the
purge was long: `sysio.wal_write` 4 waits, 33.3 s; `app.lock_wait` 2 waits,
27.3 s (the DDL's); ASH 48 samples `WAITING sysio.wal_write`, 38
`sysio.checkpoint`, 13 `RUNNABLE`, 6 `sysio.wal_roll`, 1 `app.lock_wait`. The
purge's longest stall is a segment roll, as KG-465 already recorded at
`8c1b97995` (7 ms to 2,079 ms), now 16 s.

## 3. The segment roll (KG-040) - `roll`

One bulk writer (1,000-row `VALUES`, rows of 200 bytes) and one probe session
(a single-row `INSERT` every 2 ms) for 40 s, `cores = 1`.

| rung | round | bulk rows | rolls | hold mean ms | hold max ms | of the hold: sync gate ms | create ms | probe p0 / p25 / p50 / p95 / p99 / max ms |
|---|---|---|---|---|---|---|---|---|
| relaxed | 0 | 1,180,000 | 22 | 1,543 | 3,094 | 33,190 total | 762 total | 0.28 / 0.76 / 0.87 / 2.97 / 1,360 / 3,096 |
| relaxed | 1 | 751,000 | 14 | 3,063 | 16,291 | 20,130 total | 21,987 total | 0.16 / 0.84 / 1.02 / 4.51 / 1,122 / - |
| relaxed | 2 | 590,000 | 11 | 3,610 | 11,243 | 25,650 total | 14,042 total | 0.31 / 0.77 / 0.90 / 3.22 / 2,374 / - |
| group | 0 | 671,000 | 12 | 25 | 61 | 30 total | 129 total | 0.60 / 15.2 / 34.3 / 102 / 710 / 1,545 |
| group | 1 | 726,000 | 13 | 18 | 43 | 38 total | 65 total | 0.86 / 11.7 / 18.9 / 108 / 941 / 6,504 |
| group | 2 | 684,000 | 12 | 24 | 156 | 22 total | 112 total | 0.80 / 12.0 / 22.7 / 95.7 / 1,465 / 5,012 |
| strict | 0 | 1,100,000 | 20 | 16 | 52 | 0 | 135 total | 1.88 / 9.85 / 15.1 / 67.4 / 547 / 1,890 |
| strict | 1 | 407,000 | 7 | 24 | 51 | 0 | 76 total | 3.48 / 12.4 / 15.9 / 135 / 2,248 / 5,921 |
| strict | 2 | 655,000 | 12 | 23 | 50 | 0 | 69 total | 8.92 / 22.9 / 33.0 / 71.5 / 1,412 / 1,741 |

(`-`: the max not kept in the short summary; the JSON has it.) **At
`relaxed` the hold is the sync gate and the next segment's creation**: a
roll waits at the sync gate for the sync the WAL writer is running (DY's
wait), 1,508, 1,438 and 2,332 ms a roll in the three rounds, and creates the
next segment (the body built inline when none is ahead), 35, 1,570 and
1,277 ms a roll - in round 1 the creation is the larger part. At
`group` and `strict` a roll holds 16-25 ms on the mean. The probe's p99 at
every rung is a second or more: the roll is not the only stall a commit meets
on this host (the last runs' waits: `relaxed` `sysio.wal_write` 28 waits,
73.1 s; `group` `commit.wal_flush` 2,734 waits, 163.7 s and `sysio.wal_write`
104 waits, 22.4 s, ASH 840 samples `commit.wal_flush`, 116
`sysio.wal_write`; `strict` `commit.wal_flush` 2,620 waits, 75.8 s,
`sched.run_queue` 20.1 s, `sysio.checkpoint` 19.2 s, ASH 303 `RUNNABLE`, 36
`sysio.checkpoint`). Prior numbers: BQ at `4cf30270` p50 ~330 ms, p99
~790 ms, max 1.2 s at `relaxed`; ~6 ms p50 at `group`; CZ's close cell hold
median ~250 ms. **This host's device is slower than BQ's and CZ's** (a create
of 22 s total in 14 rolls), so the figures are this host's, not the engine's
alone; what they show is that the roll still stalls every appender for the
whole of a sync the writer is running.

## 4. FX-R5, read against the figures

| entry | FX-R5's bar | read | consequence |
|---|---|---|---|
| KG-056 | the stale root in more than half of `refused_btree_descend` at eight cores | 9 of 9 | FX-S1 built (FX-Q1 (a)) |
| KG-465 | a cell that shows a DDL refused behind a purge | round 2: refused after 16.5 s | FX-S2 built (FX-Q2 (a)) |
| KG-040 | DY-S0's figures re-read after ET | the hold is paid, 1.5-3.6 s mean at `relaxed` | FX-S3 on paper (FX-R4) |

## 5. Waits (last run)

Kept per cell in the JSON (`waits_before`, `waits_after`: `sys.ash` rows,
`sys.wait_stats`, `sys.lock_waits`). `sys.ash` takes no aggregation over a
catalog view, so the rows were read and folded by the driver's reader. In
`append8` the only samples were `RUNNABLE cpu.on_cpu` (58 and 52) and the
waits `sched.run_queue` (96,012 waits, 248 ms; 96,016, 72 ms): the cells are
CPU-bound and wait on nothing but their own run queue. The other cells'
waits are in §2 and §3.

## 6. What was cut

Scenario 5 (FN paused). A PostgreSQL twin (no counterpart). A pinned A/B
(no comparison is made at S0). Rounds beyond three: the budget of 20 minutes
a stage held the run to 8 min 21 s of execution plus the restarted first
launch.
