# WAL-AF-003-S2: asking for the backlog sync every 128 or 256 pages cuts a run's data syncs to 29 to 60 % of the count at 64, but no arm moves the log's sync. 128 reads 5 % below the lower rep at 64, with delivery's p99 at 161 ms against 51 to 58. 256 doubles the data syncs of 16 ms and over. H1 holds at 128 only; H2, H3 at 256, and H4 are refuted. The default stays 64

[measured] Measured 2026-12-08 12:14 to 12:32 (KST), on `wf-wal-af-003` at
`288e3b364` (`v3.6.22-25-g288e3b364`, S1's build inputs as `3ad09cb22`), for
`instructions/v3.6.0/workorder-wal-af-003-backlog-sync-by-pages.md` S2. The
binary is a `build-release` of that tree (`-DCMAKE_BUILD_TYPE=Release
-DKDS_BUILD_SIM=OFF -DKDS_WAL_SEGMENT_POOL=ON`, target `kds_server`). It was
copied to `~/bench-runs/dpa/bin/kds_server-wal-af-003-s1-288e3b364` and
checked against its `.sha256` before the run.

Q5 and Q8 are CLA's proposals, adopted under auto gate (runner run
1796699565222). Q5 is (a) cut to 64, 128 and 256, with 64 run twice. Q8 is
(b).

## Stamp

- **Method**: the same as S0's (Q4 (a)). That is the perf archive's C02 on
  its measuring host (ICR-01, the ukjin host), interleaved, with the
  lone-syncer probe read and recorded before each rep but not gated on. The
  harness is `harness/run.py` at the archive's `59ae64e`. Its `harness/`
  holds another session's uncommitted queue file, which this run does not
  use. This is not one of `CLAUDE.md`'s `DEV-*` methods. Figures are compared
  only inside this method at the 120 s window, so with S0's pair 1 and
  nothing of the order's §1.2 (R7).
- **Cell**: C02, cut as S0 cut it. That is 1 warehouse, 16 terminals,
  4 delivery workers, `templates mixed`, the server on P-cores 0 to 7,
  `checkpoint_interval_ms = 15000`, 60 s ramp-up, a 120 s window and 40 s
  idle before each rep. Every arm uses `KDS-0027`'s parameters plus
  `checkpoint_backlog_pages`; `settings.json` confirms 64, 128, 256 and 64
  in effect.
- **Arms**: four configs that were never published (`KDS-9064`, `-9128`,
  `-9256`, `-9065`). They were written into the archive's checkout for the
  run and removed after it. Each loaded its own 1-warehouse base from the
  same seed. The order was 64, 128, 256, 64, with one rep each, in run
  `20261207-221445-smoke`. 192 was cut, and so were the second and third
  reps: four reps were what the stage's 25 minutes held. The 64 arm was run
  twice so that it has a spread.
- **Lock**: `mlock measure` was granted 3 s after the request, so there was
  no wait.
- **Budget**: the build took 0.7 min and the run 17.5 min, 18.2 of the
  stage's 25 in all.
- **Waits**: these are the `sys.wait_stats` instance rows, as window
  differences. `sys.ash` was not collected: the harness's collector took 0
  ASH samples at this cell (`collect.json` `samples = 0`), as at S0.
- **Raw**: `archive/wal-af-003-s2/`. It holds `read.py` (which reuses S0's
  `derive.py`), its output `read.jsonl`, and the following for each arm:
  `driver.json`, `host_load.json`, `settings.json`, `collect.json.gz` and
  the engine log's `[checkpoint] run:` lines. It also holds `run.sh`,
  `run.log`, `build.sh` and `run.json`. The whole logs and the arms' base
  dirs stay in `~/bench-runs/dpa/`.

## Readings

| | 64 (rep a) | 128 | 256 | 64 (rep b) |
|---|---|---|---|---|
| ramp-up started (KST) | 12:16:00 | 12:20:25 | 12:24:47 | 12:29:09 |
| probe, syncs in 6 s | 69,732 | 76,924 | 78,479 | 51,918 |
| **NOPM** | **89,727** | **84,959** | **92,787** | **100,942** |
| log syncs; us each | 237,949; 460 | 236,001; 460 | 249,729; 437 | 272,062; 397 |
| log sync not beside a data sync, us | 384 | 411 | 372 | 346 |
| beside one: count, us each | 31,934 at 946 | 39,259 at 707 | 27,283 at 970 | 40,502 at 687 |
| commits a log sync | 1.59 | 1.52 | 1.57 | 1.56 |
| **data syncs (window)**; ms each | **2,536**; 8.62 | **1,511**; 10.92 | **905**; 20.71 | **3,160**; 5.37 |
| pages a data sync | 95 | 142 | 273 | 79 |
| data syncs a run | 317 | 189 | 113 | 395 |
| **data sync in flight, share of a run** | **0.65** | **0.53** | **0.61** | **0.55** |
| run wall, s (7 runs) | 4.20 | 3.87 | 3.82 | 3.88 |
| run's park on the log, ms | 1,706 | 496 | 1,008 | 700 |
| the publish's parked data sync (`data_park_us`), ms: median; range (7 runs) | 2.34; 1.4 to 74.8 | 10.46; 1.2 to 54.5 | 13.18; 1.4 to 20.9 | 2.22; 1.6 to 3.8 |
| inside a run: commits a second; `w3 + w4` us a commit | 1,806; 7,518 | 2,379; 4,647 | 2,079; 6,259 | 2,494; 4,891 |
| outside: commits a second; `w3 + w4` us | 3,581; 2,668 | 3,156; 2,779 | 3,596; 2,707 | 3,843; 2,392 |
| **log syncs of 8 ms and over** | **3,825** | **3,583** | **4,109** | **3,941** |
| **data syncs of 16 ms and over** | **138** | **137** | **284** | **84** |
| p50 / p99 ms: new_order | 2.36 / 18.83 | 2.46 / 19.38 | 2.22 / 24.87 | 2.25 / 16.48 |
| p50 / p99 ms: payment | 2.88 / 19.42 | 2.99 / 20.31 | 2.82 / 26.69 | 2.81 / 17.46 |
| p50 / p99 ms: delivery | 11.59 / 57.60 | 13.95 / 160.78 | 11.85 / 73.10 | 11.52 / 50.58 |
| p50 / p99 ms: order_status | 0.52 / 14.01 | 0.53 / 15.22 | 0.50 / 14.49 | 0.49 / 12.95 |
| p50 / p99 ms: stock_level | 1.24 / 13.14 | 1.25 / 14.02 | 1.15 / 13.42 | 1.18 / 12.02 |

Waits, in seconds summed over every waiting task in the window (so above
120), with `idle.background` left out:

| wait | 64 (a) | 128 | 256 | 64 (b) |
|---|---|---|---|---|
| `commit.wal_flush` | 1,278.7 | 1,191.7 | 1,286.0 | 1,212.9 |
| `app.lock_wait` | 401.3 | 489.2 | 412.9 | 444.1 |
| `cpu.on_cpu` | 232.1 | 219.2 | 230.8 | 252.0 |
| `sched.run_queue` | 32.3 | 43.0 | 30.8 | 36.9 |
| `sysio.wal_write` | 12.5 | 4.5 | 7.7 | 5.5 |
| `sysio.checkpoint` | 3.1 | 4.0 | 4.7 | 3.0 |

The log's flush is the cell's wait in every arm (61 to 65 % of the listed
time), as §1.3 item 1 reads. The log's device syncs sum to 107.9 to
109.3 s of each 120 s window in every arm.

**The spread at 64 is wide.** The two reps of the same arm read 89,727 and
100,942 NOPM, 12.5 % apart. Their data syncs read 8.62 and 5.37 ms, and
their log syncs 460 and 397 us. The rep with the lower probe (51,918) read
the higher rate. This is the drift `CLAUDE.md` records ("cell tps did not
follow the probe"). No difference below about 12 % is resolved by one rep
an arm.

## Hypotheses

- **H1** (at 128, data syncs fall to 60 % or less of the count at 64, and
  the share of the run with one in flight falls): **holds at 128, narrowly.**
  - The count fell to 1,511, which is 60 % of rep a's 2,536 and 48 % of
    rep b's 3,160. A request is not simply absorbed.
  - The share fell to 0.53, against 0.65 and 0.55. Against rep b that is
    inside the noise.
  - At 256 the count fell to 905 (29 to 36 %), but the share, 0.61, did
    not fall: each sync is longer (20.7 ms).
- **H2** (commits a second inside a run rise, and log syncs of 8 ms and over
  fall): **refuted.**
  - At 128, inside a run: 2,379 commits a second, inside the 64 arm's
    1,806 to 2,494.
  - At 128, log syncs of 8 ms and over: 3,583, 6 to 9 % below the 64 arm's
    3,825 and 3,941, outside the 64 pair's 3 % spread on this row. But the
    arm also made fewer log syncs: as a share of them, 1.52 % against 1.61
    and 1.45 %, inside the pair. The first clause alone refutes H2.
  - At 256: inside a run 2,079, inside the spread, and log syncs of 8 ms
    and over rose to 4,109.
  - The log's sync stayed at 437 to 460 us against 397 to 460.
- **H3** (data syncs of 16 ms and over do not rise by count): **holds at
  128, refuted at 256.**
  - At 128: 137, against 138 and 84: inside the 64 pair's range, not a
    resolved rise (63 % above rep b).
  - At 256: 284, 2.1 to 3.4 times the 64 arm. 256 is rejected, and the
    largest size holding H3 is 128.
- **H4** (NOPM's median rises, and no p99 rises more than 10 %):
  **refuted.**
  - At 128: 84,959, below both reps at 64. Delivery's p99 was 160.8 ms,
    against 57.6 and 50.6 (2.8 to 3.2 times), and every other type's p99
    rose 16 to 18 % over rep b (3 to 9 % over rep a).
  - At 256: 92,787, inside the spread. new_order's p99 was 24.9 ms against
    18.8 and 16.5 (+32 % or more), and payment's 26.7 against 19.4 and
    17.5.
  - The operator's figure of 130,000 NOPM is reached by no arm (the
    highest, 100,942, is 78 % of it).

## What this reads

- The cost the order's §6 names is read: the publish's parked data sync,
  which inherits what the steps left unsynced, has a median of 10.5 ms at
  128 and 13.2 ms at 256, against 2.2 and 2.3 ms at 64 (4.5 to 5.9 times;
  seven runs a rep, one rep an arm). The run's publish waits on that sync,
  so the larger setting lengthens the anchor's step it was meant to spare.

- Fewer and larger data syncs do not shorten the log's sync at this cell.
  A log sync beside a data sync costs 1.7 to 2.6 times one not beside it in
  every arm. Halving how often the data file is synced only moves the time
  a data sync stands beside the log from many short syncs to fewer long
  ones: the share of a run is 0.53 to 0.65 in all four reps.
- §1.3 item 3 holds in this run, read from the `data_sync` histogram
  (`derive.py`'s `data_sync_hist`, which `read.py` drops), not from the arm
  means, which grow about with the pages (0.07 to 0.09 ms a page in every
  arm). At 64 and 128 a sync carries about the same pages in every bucket
  from 256 us to 16 ms (63 to 77 at 64, 120 to 132 at 128), so its length
  follows the sync, not the pages. At 256 the short buckets empty: 751 of
  905 syncs (83 %) take 8 ms and over, against 24 % and 19 % at 64 and
  36 % at 128. That is §1.3 item 6's "few large ones" side.
- Since no arm gains, Q2 (a) stands: the default stays 64. What S2 reads
  for the order's §7 question is that the next form is not by pages. The
  log's own latency, or a cap on what stands in the kernel, is the
  remaining direction. This is a reading, not a decision.

## Q8 (b): the close's A/B

At the default the closing commit runs the opening commit's path, except
for a step of fewer than 64 pages, which now carries its count into the
next step (S1's Stage log). The two 64 reps are the closing commit's
reading.

No interleaved rep of the opening commit was run in this stage, because the
stage's budget held the arms. The nearest reading inside this method is
S0's pair 1 at the same window, about 40 minutes earlier: v3.6.23, which
the opening commit's path matches (S1's Stage log), read 106,191, and
v3.6.22 read 87,117. Both 64 reps read below v3.6.23's one rep, by 4.9
and 15.5 %. S0 read that pair's 21.9 % between two binaries as the day's
(H5 refuted), so one rep of either side resolves nothing inside about
22 %. **No regression is resolvable**, and none is excluded. This is
confidence low: it crosses sessions and is not interleaved.

## What was cut, and what is unverified

- The 192 arm, and the second and third reps of each arm, were cut by the
  stage's budget.
- A 600 s window was not run. Every figure here is the 120 s cut's.
- An interleaved opening-commit rep was not run (Q8 (b) above).
- No `sys.ash` samples were collected.
- Whether the 128 arm's delivery p99 of 161 ms is the arm's or the rep's
  is unverified with one rep. A second 128 rep would check it.
