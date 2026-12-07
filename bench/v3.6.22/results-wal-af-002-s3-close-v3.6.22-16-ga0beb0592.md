# WAL-AF-002-S3: with a page's creation record stamping it, the publish writes 0.0 to 0.1 % of a run's pages, down from 8.8 to 10.4 %; no rate, p50 or p99 regression at four interleaved reps an arm; a commit inside a run waits 1.97 times one outside, up from 1.68, because a run now ends at half its spread

[measured] Measured 2026-12-08 01:06 to 01:43 (KST), on `wf-wal-af-002`, for
`instructions/v3.6.0/workorder-wal-af-002-a-creation-record-stamps-its-page.md`
S3. One pass reads H1 to H4 (the order's §2) and the close's interleaved A/B
(its Q7 (a)).

- **A** (`base`) is the order's opening commit `2a966a511`
  (`v3.6.22-13-g2a966a511`), exported with `git archive`.
- **B** (`close`) is `a0beb0592` (`v3.6.22-16-ga0beb0592`), S2's commit and the
  close's code. Nothing after it changes a build input.

Q6 (b) is CLA's proposal, adopted under auto gate (runner run 1796659472378).

## Stamp

- **Method**: `DEV-GATED`. A cell started only after 90 s idle, on the lone
  syncer's probe at or above 73,332 syncs in 6 s.
  - The gate refused 3 tries over the pass (32,769, 67,879 and 70,356 syncs)
    and admitted the cell on the next try.
  - Sources: `archive/wal-af-002-s3/probe.txt` and `probe-pair4.txt`.
- **Cell**: WAL-AF-001's S4 cell (that order's §8):
  - eqbench scenario 5: 8 cores, 32 terminals, 8 warehouses, `group`,
    `seconds = 60`, `warmup = 10`;
  - the server's settings: `checkpoint_interval_ms = 5000`,
    `checkpoint_publish = needed`, `checkpoint_spread_percent` and
    `checkpoint_backlog` at their defaults (50, `datasync`), and
    `buffer_pool_frames = 262144`;
  - the server ran on CPUs 0-7, and the harness and samplers on 16-23.

  **One change from S4's cell**: `log_level = info`, not `warn`, so that each
  run's `publish_left` line and each anchor's `redo_start` are logged (about
  5 lines a second). No figure here is compared with WAL-AF-001's.
- **Order**: base1, close1, base2, close2, base3, close3, then base4 and
  close4.
  - The fourth pair was added after the review. With three reps, one B cell
    (close3) read below A's spread on rate and on four types' p50 (the
    review's M1).
  - Four reps an arm are read here.
- **Binaries**: `Release` with frame pointers, no tests and no sim, by
  WAL-AF-001's recipe (`archive/wal-af-002-s3/bin/build_release.sh`).
  - sha256: A's `kds_server` `93a32c17...`, B's `adcebcd2...`, eqbench
    `cda601dd...` (`sha256-base.txt`, `sha256-close.txt`).
  - Both were built in 80 s under `mlock build`.
- **Lock**: both passes ran under `mlock measure`. The lock was granted at
  once each time, 2026-12-08 01:06:59 and 01:36:39 (KST), and nothing waited
  for it.
- **Budget**:
  - The first three pairs and the build took 22.5 minutes.
  - The fourth pair took 6 minutes more: 28.5 minutes against the stage's 25,
    3.5 over. It was taken inside the milestone's 80 to settle M1.
  - The close's suite took 5 minutes more.
  - **Cut**: C02 for the close (Q6's (a), "if it fits").
- **Host and device**: the data file and the WAL are on `/` (XFS, `nvme0n1`),
  under `~/bench-runs/wal-af-002/s3*/<cell>/`, removed after each cell. Every
  cell's `host.txt` names no build or test process at its start.
- **Raw**: `archive/wal-af-002-s3/`.
  - Each cell's `out.json`, `window.json` (with ASH), checkpoint lines,
    `kds.conf` and binaries.
  - The tables `s3-afsumm.md`, `s3-h.md` and `s3-h1run.md`, made by
    `afsumm.py`, `s3summ.py` and `h1run.py`.
  - The 1 Hz samples, 2.5 MB a cell, stay outside the tree.

## H1: the publish's share of a run's pages - held

How the share is read (`h1run.py`):
- The runs are serial and at least 2.2 s apart, from one run's `end_ns` to
  the next's `start_ns`.
- The first sample at or after a run line's second + 1 is taken less than
  2 s after the run ended.
- So `contention_checkpoint_pages_written`, sampled between one run's end
  and the next's, brackets that run's writes alone. The publish's pages are
  that bracket less the run's step pages.
- `pages=` counts the pages a step asked for, and the tally counts the pages
  written. No run's bracket reads below its `pages=`.
- Every cadence run is read that has a previous run and a sample after it,
  warm-up included.

| cell | runs | pages written | the publish's pages, share | `publish_left`, share of the publish's table |
|---|---|---|---|---|
| base1 | 15 | 151,431 | 15,115, 10.0 % | 42,326, 73.7 % |
| base2 | 14 | 165,187 | 17,165, 10.4 % | 48,368, 73.8 % |
| base3 | 13 | 172,913 | 16,818, 9.7 % | 48,377, 74.2 % |
| base4 | 15 | 143,672 | 12,679, 8.8 % | 42,942, 77.2 % |
| close1 | 14 | 182,304 | 128, 0.1 % | 69,893, 99.8 % |
| close2 | 14 | 190,304 | 77, 0.0 % | 74,118, 99.9 % |
| close3 | 15 | 166,087 | 93, 0.1 % | 61,735, 99.8 % |
| close4 | 14 | 214,159 | 110, 0.1 % | 76,343, 99.9 % |

**H1 holds**: the publish's share is 0.0 to 0.1 %, under H1's 3 %. The
publish now leaves 99.8 % of its table, against 74 to 77 % at A.

A reads about 10 %, where WAL-AF-001's S4 estimated about 17 %. Two things
differ:
- **The method.** S4's estimate is the window's pages written less the step
  pages of the runs that ended in it. Its error is about one run's pages
  (12,000, or 8 %). Here that estimate reads 3.0 to 16.9 % at A and -6.3 to
  1.5 % at B (`s3-h.md`).
- **The binary.** `2a966a511` carries BTREE-AC-001, beside S4's `65841fa6e`.

## The A/B: rate, p50 and p99 - no regression

| | base1 | base2 | base3 | base4 | close1 | close2 | close3 | close4 |
|---|---|---|---|---|---|---|---|---|
| probe at admission, syncs / 6 s | 78,187 | 74,243 | 78,378 | 81,283 | 78,601 | 79,094 | 78,072 | 78,380 |
| mix ops/s | 3,857 | 4,085 | 4,518 | 3,343 | 4,714 | 4,922 | 3,755 | 5,988 |
| mix p50 / p99, ms | 5.52 / 40.21 | 5.22 / 25.74 | 5.07 / 23.83 | 6.05 / 42.67 | 4.74 / 23.96 | 4.62 / 23.02 | 5.71 / 27.17 | 3.31 / 22.07 |
| server CPU, us an op | 1,106 | 1,122 | 1,165 | 1,149 | 1,095 | 1,117 | 1,138 | 750 |

The four interleaved pairs read +22.2 %, +20.5 %, -16.9 % and +79.1 %.

| | A: median, spread | B: median, spread | change of the median |
|---|---|---|---|
| ops/s | 3,971, 3,343 to 4,518 | 4,818, 3,755 to 5,988 | +21.3 % |
| mix p50, ms | 5.37, 5.07 to 6.05 | 4.68, 3.31 to 5.71 | -12.9 % |
| mix p99, ms | 32.98, 23.83 to 42.67 | 23.49, 22.07 to 27.17 | -28.8 % |

By type, the median of four for each arm, with A's spread:

| type | p50 A (spread) | p50 B | p99 A (spread) | p99 B | p99 change |
|---|---|---|---|---|---|
| delivery | 13.32 (12.75-14.46) | 12.03 | 39.64 (29.59-53.61) | 28.01 | -29.3 % |
| new-order | 8.56 (7.75-9.66) | 7.16 | 34.85 (24.78-43.31) | 24.72 | -29.1 % |
| new-order-rollback | 5.32 (5.02-5.60) | 5.22 | 16.35 (16.20-17.96) | 16.14 | -1.3 % |
| order-status | 0.71 (0.70-0.73) | 0.69 | 19.43 (12.91-27.29) | 12.54 | -35.5 % |
| payment | 2.83 (2.66-3.08) | 2.50 | 31.21 (20.54-42.34) | 19.76 | -36.7 % |
| stock-level | 2.98 (2.92-3.10) | 2.78 | 15.11 (12.08-31.54) | 12.16 | -19.5 % |

**Read: no regression, whether each B cell or B's median is compared.**
- No B cell's rate falls below A's spread; close3's 3,755 lies inside it.
- No B cell's p50 or p99 of any type rises above A's spread. close3's p50s,
  the review's M1, are inside A's spread at four reps: delivery 14.44 against
  14.46, new-order 9.31 against 9.66, payment 2.94 against 3.08, and
  stock-level 2.99 against 3.10.
- B's median and mean rate (4,818 and 4,845) lie above A's spread, and B's
  p99 median lies below A's median.

By `bench/README.md`'s wording that is a gain on the arm's median, **but not
on every cell**: close3 lies inside A's spread. This is a correctness change,
held to "no regression" ("What a change is judged by"), and no gain is
claimed for it.

Server CPU an op is a diagnostic only: 1,136 at A against 1,025 at B by the
mean. close4's 750 is the high-rate cell.

## H2: checkpoint pages written a commit - held

The window's pages written (meta) over the commits booked:
- A: 0.690, 0.643, 0.694 and 0.674, mean 0.675;
- B: 0.643, 0.622, 0.666 and 0.581, mean 0.628.

That is -7.0 %: no rise.

## H3: the commit's wait inside a run over outside - refuted on its first clause, held on p99

| | base1 | base2 | base3 | base4 | close1 | close2 | close3 | close4 |
|---|---|---|---|---|---|---|---|---|
| `w3 + w4` a commit, us | 4,271 | 3,512 | 2,771 | 5,627 | 2,641 | 2,165 | 4,388 | 2,395 |
| inside a run: us a commit | 5,769 | 4,491 | 3,252 | 7,440 | 3,866 | 3,314 | 8,059 | 4,004 |
| outside: us a commit | 3,219 | 2,640 | 2,358 | 4,056 | 2,264 | 1,804 | 3,474 | 1,983 |
| inside over outside | 1.79 | 1.70 | 1.38 | 1.83 | 1.71 | 1.84 | 2.32 | 2.02 |
| a run: wall ms | 2,459 | 2,509 | 2,492 | 2,525 | 1,283 | 1,285 | 1,362 | 1,329 |
| the window inside a run | 47.5 % | 52.8 % | 48.1 % | 53.1 % | 27.0 % | 27.0 % | 26.3 % | 25.6 % |

Inside over outside is 1.68 at A and 1.97 at B, by the means: up 18 %. By
H3's own words, **its first clause is refuted**.

**Why.** A run's wall halves, from about 2.5 s to about 1.3 s, and the share
of the window inside a run falls from about 50 % to about 26 %.
- In both arms the steps are paced over the spread's first half and the
  publish's batches over its second (WAL-AF-001-S3).
  `src/wal/checkpointer.cpp` is the same at both commits.
- With the publish near empty, a run ends when its steps end, at half the
  spread. The run's window loses the publish's lighter half and keeps only
  the steps' half, where the writes are dense.
- This is the case the order's Q5 named and kept out (WAL-AF-002 Q5 (a),
  KG-533's second form).

Across the window, a commit's `w3 + w4` falls by the mean, from 4,045 to
2,897 us (-28.4 %). Fewer commits fall inside a run, and those outside wait
less too: 3,068 to 2,381 us.

The second clause holds: no type's p99 median rises by more than 10 %. The
largest change is -1.3 %, new-order-rollback.

## H4: the anchor's redo start - held

Each cadence anchor's `redo_start` was read against its own begin record and
against the previous anchor's. The mount's and the stop's synchronous
anchors, whose redo start equals their begin, are left out (`s3summ.py`).

| | base1 | base2 | base3 | base4 | close1 | close2 | close3 | close4 |
|---|---|---|---|---|---|---|---|---|
| anchors | 17 | 15 | 15 | 16 | 15 | 15 | 16 | 16 |
| begin less redo start: median, max MB | 106.7, 163.3 | 121.4, 169.0 | 138.4, 170.2 | 98.4, 127.7 | 132.6, 178.6 | 143.7, 176.2 | 115.6, 154.0 | 144.2, 234.6 |
| that median in periods of log | 0.99 | 0.98 | 0.99 | 1.00 | 0.96 | 0.96 | 1.03 | 1.00 |
| redo start below the previous anchor's begin | 0 of 16 | 0 of 14 | 0 of 14 | 0 of 15 | 0 of 14 | 0 of 14 | 0 of 15 | 0 of 15 |

**H4 holds.** The redo start stays about one period below the begin record
in both arms, and no created page holds it across a run (0 of 117 anchors).

## Waits (last run)

The last run of each arm is base4 and close4. Every cell ran with
`ash_interval_ms = 100`, so no run is a configuration of its own. The window
is 58 s, and `sys.ash` is grouped by event over all 8 cores:

| | samples | `commit.wal_flush` | `cpu.on_cpu` (RUNNABLE) | `app.lock_wait` | `sysio.wal_write` | `sysio.checkpoint` | dropped |
|---|---|---|---|---|---|---|---|
| base4 | 16,471 | 61.7 % | 27.9 % | 9.8 % | 0.5 % | 0.1 % | 0 |
| close4 | 15,851 | 51.3 % | 35.6 % | 12.7 % | 0.3 % | 0.1 % | 0 |

The other cells' `commit.wal_flush` shares:
- A: 55.0, 51.2 and 43.5 % (base1 to base3);
- B: 44.1, 39.4 and 57.2 % (close1 to close3).

The commit's log sync is the largest class in seven cells of eight. A cell's
wait share follows its rate, not its arm: close3 is the slowest B cell and
the most `wal_flush`-bound.

What this rig does not show:
- the sampler cannot show ON_CPU (CPU reads as RUNNABLE) or `idle.client`;
- `sys.wait_stats`' exact deltas were not collected.

## What this reading supports

- The change does what the order built it for. The publish under `needed`
  writes almost nothing its run's anchor replays (H1), at no cost in
  checkpoint pages a commit (H2) or in the anchor's redo start (H4).
- A run now takes half its spread. A commit inside a run waits more,
  relative to one outside, and fewer commits fall inside a run. The steps
  taking the whole spread (Q5 (b), KG-533) is the form that would answer it,
  and it is not built here.
- Not read: C02 (cut, see the Stamp), the default interval of 15,000 ms, and
  any other scenario.
