# WAL-AF-003-S0: v3.6.22 and v3.6.23 read apart at C02 only across days; two same-day interleaved pairs disagree in sign (-9.9 % and +21.9 % for v3.6.23), so H5 is refuted and the 18.8 % reads as the device's and the day's. What the binary does move, in every rep, is a run's length (3.8 to 4.0 s against 7.4 to 7.5 s) and the share of it a data sync stands beside the log (0.60 to 0.75 against 0.30 to 0.47)

[measured] Measured 2026-12-08 11:35 to 11:46 (KST), on `wf-wal-af-003` at
`fe5f788ff` (`v3.6.22-20-gfe5f788ff`), for
`instructions/v3.6.0/workorder-wal-af-003-backlog-sync-by-pages.md` S0. The
binaries measured are the perf archive's configs' own:
`kds_server-v3.6.22-522fd8c4a` (`KDS-0025`) and `kds_server-v3.6.23-8272997da`
(`KDS-0027`), checked against their `.sha256` before the run. Nothing was
built.

Q0 (a) and Q4 (a) are CLA's proposals, adopted under auto gate (runner run
1796696413926).

## Stamp

- **Method**: Q4 (a), the perf archive's C02 on its measuring host (ICR-01,
  the ukjin host), interleaved, the lone-syncer probe read before each rep,
  `harness/run.py` at the archive's `56b3792` with an uncommitted `run.py`
  change of another session (`git status` at the run: `harness/run.py`
  modified, 19 lines). Not one of `CLAUDE.md`'s four `DEV-*` methods: the
  probe is read and recorded, not gated on. Figures are compared only
  inside this method and within one window length.
- **Cell**: C02 as the archive's scenario states it (1 warehouse, 16
  terminals, 4 delivery workers, `templates mixed`, server on P-cores 0-7,
  `checkpoint_interval_ms = 15000`), **cut** to a 60 s ramp-up, a 120 s
  window and 40 s idle before each rep (the scenario's are 120 s, 600 s,
  and the archive's queues use 120 s idle).
- **Planned**: 3 reps an arm, A B A B A B (run `20261207-213528-smoke`,
  never published).
- **Run**: pair 1 only. The run was stopped by CLA at 11:46:04 (KST), 2 min
  2 s into rep 2 of `KDS-0025`'s ramp-up, on the operator's word in the session to
  read the revised `CLAUDE.md` and avoid re-measuring: its rule "The perf
  archive is read before anything is measured again" (`origin/dev`
  `1dee0bc69`, operator 2026-12-08) keeps a re-measurement of a case the
  archive holds to the least the question needs, and the archive already
  holds a same-day interleaved pair of both cases with the probe (rep 4,
  below). The cut rep is discarded, unread.
- **Lock**: `mlock measure`; the run waited about 14.2 min (from the request at 11:21 KST) for another session's
  `PGS-0004` rep (granted 11:35:27 KST).
- **Budget**: 10.6 min of run plus 1.4 min (10 % of the lock wait, the operator's run instruction of 2026-12-01) against
  the stage's 25.
- **Raw**: `archive/wal-af-003-s0/`:
  - `derive.py`, the kept script that re-derives the order's §1.2
    `[computed]` rows from a rep's `collect.json` and `engine.log`;
    `derived.jsonl`, its output for the 8 archive reps and pair 1;
  - `pair1/<case>/`: `driver.json`, `host_load.json` (probe and load),
    `collect.json.gz`, and the engine log's `[checkpoint] run:` lines (the
    whole logs, 83 and 96 MB, stay in
    `~/bench-runs/dpa/runs/20261207-213528-smoke/`);
  - `run.sh`, `run.log`.

## The archive's reps, re-derived (§1.2 re-read)

Source: `louischoi0/df-perf-archive` at `56b3792`, `cases/DBC02-KDS-0025/r2`
and `cases/DBC02-KDS-0027/r2` (r2 = r1's reps 1-3 plus rep 4), 120 s ramp-up,
600 s window each.

`derive.py` reproduces §1.2's `sys.commit_wait_spans` rows for reps 1-3.
Two corrections, both written into the order's §1.2:

- **Correction**: KDS-0025 rep 1's "pages a data sync" is 71 (1,666,477
  checkpoint pages over 23,497 data syncs), not 75. KDS-0027's 86 holds.
- **Correction**: §1.2's run-line rows (wall, steps, step pages, park,
  inside against outside) took the engine log's last 39 `[checkpoint]
  run:` lines; at every archive rep two of those were logged after the
  window ended (the last a 73-page run with no commits, KDS-0025 rep 1).
  `derive.py` takes the lines stamped inside the window less the first.
  A run's wall moves by -0.04 to +0.19 s, its share by at most 0.01;
  nothing read below changes direction.

| rep | day (KST) | probe, syncs in 6 s | NOPM | log sync, us | data sync, ms | run wall, s | data sync in flight, share of a run |
|---|---|---|---|---|---|---|---|
| KDS-0025 1-3 | 2026-12-07 | not read | 125,015; 120,732; 114,050 | 255; 264; 269 | 3.84; 4.16; 4.08 | 7.47; 7.37; 7.47 | 0.30; 0.32; 0.30 |
| KDS-0027 1-3 | 2026-12-08 08:13-08:52 | not read | 99,078; 97,978; 96,211 | 389; 398; 401 | 6.20; 6.87; 6.03 | 3.90; 3.91; 3.86 | 0.71; 0.72; 0.69 |
| KDS-0025 4 | 2026-12-08 10:16 | 76,457 | 94,622 | 415 | 6.86 | 7.43 | 0.42 |
| KDS-0027 4 | 2026-12-08 10:30 | 80,274 | 85,244 | 488 | 8.21 | 4.00 | 0.75 |

Rep 4 is the archive's own same-day interleaved pair (queue
`harness/queues/queue-c02-kds0025-0027-0028-rep4.sh`, idle 120 s, the
probe at 88 to 99 % of the host's fresh 81,480). Every config, PostgreSQL's
`PGS-0004` included, read 17 to 24 % below its earlier reps that morning
(the archive's commit message).

## Pair 1 (this run, 120 s window)

| | KDS-0025 (v3.6.22) | KDS-0027 (v3.6.23) |
|---|---|---|
| started (KST) | 11:36:16 | 11:40:09 |
| probe, syncs in 6 s | 78,233 | 78,303 |
| NOPM | 87,117 | 106,191 |
| log syncs; us each | 227,188; 484 | 296,474; 366 |
| log sync not beside a data sync, us | 389 | 318 |
| beside one: count, us each | 40,187 at 923 | 44,721 at 635 |
| data syncs; ms each | 3,144; 8.89 | 3,532; 5.15 |
| pages a data sync | 72 | 74 |
| commits a log sync | 1.61 | 1.50 |
| run wall, s (last 7 runs) | 7.46 | 3.76 |
| data sync in flight, share of a run | 0.47 | 0.60 |
| p50 / p99, ms: new_order | 2.35 / 19.06 | 2.10 / 17.04 |
| p50 / p99, ms: payment | 2.87 / 19.83 | 2.79 / 18.29 |
| p50 / p99, ms: delivery | 12.22 / 54.67 | 11.60 / 63.71 |
| p50 / p99, ms: order_status | 0.53 / 15.79 | 0.47 / 13.46 |
| p50 / p99, ms: stock_level | 1.22 / 14.29 | 1.08 / 11.77 |

Waits (`sys.wait_stats` instance rows, window differences, `idle.background`
left out; s of the window's 1,972 and 1,947 s of DB time):

| wait | KDS-0025 | KDS-0027 |
|---|---|---|
| `commit.wal_flush` | 1,321.7 (67.0 %) | 1,163.5 (59.8 %) |
| `app.lock_wait` | 385.0 (19.5 %) | 483.0 (24.8 %) |
| `cpu.on_cpu` | 221.1 (11.2 %) | 256.4 (13.2 %) |
| `sched.run_queue` | 30.5 (1.5 %) | 36.6 (1.9 %) |
| `sysio.wal_write` | 8.8 (0.4 %) | 3.3 (0.2 %) |
| `sysio.checkpoint` | 4.1 (0.2 %) | 3.1 (0.2 %) |

The log's sync is the cell's wait in both arms, as §1.3 item 1 reads. The
`sys.ash` samples were not read for this one-pair cut.

## H5 read

H5: `v3.6.22` and `v3.6.23`, interleaved on one day with the probe read
before each rep, read apart by more than both spreads.

**[refuted]**. The two same-day interleaved pairs disagree in sign:

- rep 4 (600 s): v3.6.23 9.9 % below v3.6.22 (85,244 against 94,622);
- pair 1 (120 s): v3.6.23 21.9 % above (106,191 against 87,117).

The data sync is not ordered by binary either: v3.6.23's is longer in
rep 4 (8.21 against 6.86 ms) and shorter in pair 1 (5.15 against 8.89 ms,
four minutes apart at a probe 0.1 % apart); which of device and binary
moved it inside a pair is not separable from one rep an arm. Across days,
with the binary held, KDS-0025's own data sync went from 3.84-4.16 ms on
2026-12-07 to 6.86 and 8.89 ms on 2026-12-08. The 18.8 % between the
cases' reps 1-3 (medians, 120,732 against 97,978) reads as the device's
and the day's, not as the binary's (confidence: low: one rep an arm in
each pair, so neither pair has a spread, and the sign comparison crosses
the 600 s and 120 s windows the Stamp otherwise keeps apart).
Q3's condition ("if H5 holds") does not arise: S1 is built on
`origin/dev`'s tip (Q3 (a)).

**What does follow the binary, in all 10 reps**: a v3.6.23 run lasts 3.76
to 4.00 s against v3.6.22's 7.37 to 7.47 s with about the same pages, so a
run's data syncs stand beside the log for 0.60 to 0.75 of it against 0.30
to 0.47. This is WAL-AF-002's "a run now ends at half its spread"
(`results-wal-af-002-s3-close-v3.6.22-16-ga0beb0592.md`), and it is the
quantity H1's second clause reads at S2.

## What was cut, and what is unverified

- Pairs 2 and 3 and the 600 s window: cut by the operator's archive rule.
  The archive's same-day pair is used in their place.
- No ASH breakdown, no per-rep `sys.ash` reading for pair 1.
- Whether the 8 to 16 ms data sync is the device's cache flush or the
  filesystem's log force: not read (the order's §7).
