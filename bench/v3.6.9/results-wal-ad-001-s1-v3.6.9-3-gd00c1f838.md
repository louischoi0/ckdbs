# WAL-AD-001-S1 - the page images, the log, the commit and the mount against `checkpoint_interval_ms`

[measured] Measured 2026-12-04 03:26:56-03:48:59 UTC on `wf-wal-ad-001` at
`d00c1f838` (`v3.6.9-3-gd00c1f838`; the binary is `906f9f021`'s, and
`d00c1f838` changed no build input), work order
`instructions/v3.6.0/workorder-wal-ad-001-page-images-and-checkpoint-cadence.md`
§2 A2, A3, §6 S1. **Method `DEV-GATED`** (WAL-AD-001-Q2 (a), CLA's proposal
adopted under auto gate): data file and log on the host's NVMe; before each
cell 90 s idle and the lone-syncer probe at or above 90 % of 81,480 syncs
(the fresh reading of 2026-12-03, `CLAUDE.md`). No figure here is compared
with a figure of another method; S0's `DEV-TMPFS` figures are not set beside
these.

**In one line**: moving the interval from 5 s to 30 s took 83 to 85 % of the
page-image bytes off a commit and the whole log a commit fell by those
bytes to within 11 B (8.4 to 8.8 % at one core, 11.6 to 12.4 % at four);
server CPU a commit is flat, and throughput and the commit wait sit inside
or just outside an A/A pair that spans 2.4 times (one cell's wait 5 % above
it, H3); the
price is the replay range - at 30 s the mount replayed the whole 45 s run,
like the cell with no cadence, 1.62 s against 0.40 to 0.47 s at one core and
3.40 s against 1.30 to 1.76 s at four. **Every mount came up and every census
matched (R6).** CLA's Q4 proposal: keep 5,000 ms (below).

## Stamp

| | |
|---|---|
| Method | `DEV-GATED` (xfs on `/dev/mapper/fedora-root`, `nvme0n1`); each cell's probe readings are in its record (`gate`) |
| Version | `v3.6.9-3-gd00c1f838`, the order's opening build inputs (`906f9f021`) unmodified (WAL-AD-001-R2) |
| Binary | `build-release` `kds_server`, sha256 `04ff83ed4840511a...` (S0's base), started through `exec taskset -c 0-7` (the host is P/E hybrid) |
| Client | `eqbench` `cda601dd8c6d539d...` (S0's), not pinned |
| Driver | `tools/wal_ad_001_s1.py` (window deltas as GA-S0 and S0 read them; server CPU from `/proc/<pid>/stat`); every cell's figures from `tools/wal_ad_001_s1_report.py`, the ratios, the MiB and the seconds a million records worked from its rows. The runs do not record the `--bin` passed; `bin/base.sh` (`exec taskset -c 0-7 .../kds_server-base`) is the one wrapper beside that hash |
| Cells | scenario 5 (eqbench `s5`, seed 5, `terminals=8`, `alone=50`, `warmup=5`, **a 45 s mix**), `durability = group`, `cores` 1 and 4, `buffer_pool_frames = 65536`, `ash_interval_ms = 100`, a fresh volume each cell; `checkpoint_interval_ms` in the order 5,000, 30,000, 0, 5,000 at each core count (the two 5,000 cells are the A/A pair, bracketing the others) |
| A3 | at the end of the run (eqbench's closing checks done, the census read), `kill -9`; a mount on the same files with the same configuration, timed from the process start to the first accepted connection; core 0's `recovery_*`; the census again |
| Census (R6) | every relation's `COUNT(*)` and the sums the closing check compares (`o_ol_cnt`, `s_ytd`, `s_order_cnt`, `c_balance`, `h_amount`, `w_ytd`, `d_next_o_id`), before the kill and after the mount, compared whole |
| Lock | `mlock measure`, no wait printed. A 19 s smoke of one cell (`smoke.jsonl`, not used below), the run 22 min 3 s; nothing built. About 23 min of the stage's 25 |
| Host | 1-min load at the cells' starts 0.50 to 0.93 on 24 CPUs; no compiler or `ctest` at any cell's start (`builders` 0 in all 8) |
| Archive | `archive/wal-ad-001-s1-v3.6.9-3-gd00c1f838/runs.jsonl.gz` (every cell: window deltas, waits, ASH, the gate, recovery, both censuses) |

### Cut to fit the budget (R7)

- **The 300 s cell was not run.** In a 45 s mix no cadence run falls at
  300 s, so its window and its mount would be the 0 cell's (no cadence: the
  anchor stays the mount's, `wal.md` §11 step 4); what 300 s would read over a
  run long enough to hold its runs is not read.
- **The mix is 45 s, not the 300 s a 30 s interval at four cores needs** to
  reach its steady replay range (`(cores + 1) × interval` = 150 s). At 30 s
  the window held one cadence run (nine at 5 s), and the mount replayed the
  whole run at both core counts: the 30 s mount figure is a floor, and the
  steady-state one below is an estimate.
- **One run a cell; the A/A pair is the only spread.** Nothing below is a
  median.

## The cells

Over the 45 s mix window. "Log" is `wal_append_lsn`'s delta, "images"
`pool_fetch_image_bytes`'s, both a commit (`commits`, every core summed); CPU
is the server process's user + system over the window, a commit.

| cell | interval | run | commits/s | log a commit | image bytes a commit | log less images | images | cadence runs | images a run | server CPU a commit | `commit.wal_flush` mean |
|---|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | 5,000 | A | 2,494 | 5,575 B | 577 B (10.4 %) | 4,998 B | 24,486 | 9 | 2,721 | 231 us | 319 us |
| S5_1 | 30,000 | | 2,320 | 5,107 B | 98 B (1.9 %) | 5,009 B | 4,221 | 1 | 4,221 | 229 us | 792 us |
| S5_1 | 0 | | 2,441 | 5,023 B | 0 B | 5,023 B | 2 | 0 | - | 230 us | 708 us |
| S5_1 | 5,000 | A' | 2,421 | 5,599 B | 601 B (10.7 %) | 4,998 B | 24,532 | 9 | 2,726 | 230 us | 752 us |
| S5_4 | 5,000 | A | 4,654 | 5,829 B | 792 B (13.6 %) | 5,037 B | 57,225 | 9 | 6,358 | 322 us | 904 us |
| S5_4 | 30,000 | | 4,833 | 5,152 B | 123 B (2.4 %) | 5,028 B | 9,705 | 1 | 9,705 | 324 us | 819 us |
| S5_4 | 0 | | 4,828 | 5,027 B | 0 B | 5,027 B | 2 | 0 | - | 326 us | 833 us |
| S5_4 | 5,000 | A' | 3,523 | 5,884 B | 851 B (14.5 %) | 5,033 B | 45,519 | 9 | 5,058 | 326 us | 1,460 us |

The two images in each 0 cell, with no cadence run in the window, are not
attributed here (S0's spike is not in this build); 2 against 24,486 and
57,225 moves no figure.

Client latency over the mix, every transaction kind, us:

| cell | interval | run | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| S5_1 | 5,000 | A | 83 | 1,278 | 2,380 | 8,691 | 14,043 | 169,235 |
| S5_1 | 30,000 | | 74 | 1,209 | 2,303 | 10,376 | 14,788 | 770,732 |
| S5_1 | 0 | | 66 | 1,178 | 2,255 | 10,601 | 15,274 | 504,140 |
| S5_1 | 5,000 | A' | 68 | 1,168 | 2,256 | 10,374 | 14,959 | 360,579 |
| S5_4 | 5,000 | A | 53 | 379 | 868 | 4,526 | 14,617 | 1,154,464 |
| S5_4 | 30,000 | | 55 | 382 | 877 | 4,863 | 13,207 | 410,371 |
| S5_4 | 0 | | 51 | 379 | 876 | 4,504 | 13,383 | 561,068 |
| S5_4 | 5,000 | A' | 55 | 398 | 910 | 11,425 | 16,414 | 1,043,269 |

**The A/A spread reads as the device's** (an inference: no device reading
covers the window, and server CPU a commit does not move with it): the same
cell read `commit.wal_flush` 319 us and 752 us at one core and 904 us and
1,460 us at four (the four-core A' at 3,523 commits/s against 4,654), every
gate passed, so the probe at the cell's start does not hold the device
through a 45 s write load
(`CLAUDE.md`'s NVMe note: cell tps did not follow the probe). Server CPU a
commit is flat across all four cells at each core count (229 to 231 us, 322
to 326 us).

## The mount (A3)

"Replay as seconds of load" is FD-S1's estimate: the commits the mount
replayed (`recovery_committed`) over the window's rate of writing commits,
here `commits/s` times the writing kinds' share. `commits` counts a
transaction that wrote nothing (`src/server/command_dispatcher.cpp:17944`),
which ends with no commit record and is no recovery winner; in scenario 5
those are order status and stock level
(`tools/eqbench/src/scenarios/s5_orderentry.rs:21`). The share is read per
cell from eqbench's kind counts: new order, payment and delivery are 92.01
to 92.07 % of the committed transactions in every cell. With it the 0 cells
replay 45.3 and 45.2 s, the 45 s mix plus the load and alone phases.

| cell | interval | run | mount s | records replayed | redo applied | analysis ms | redo ms | mount's checkpoint ms | replay as seconds of load | against `(cores + 1) × interval` | WAL dir at kill | census |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | 5,000 | A | 0.47 | 549,637 | 0 | 83 | 106 | 227 | 4.6 | 0.46 | 128 MiB (2 segments) | equal |
| S5_1 | 30,000 | | 1.62 | 6,329,465 | 1,753,381 | 699 | 783 | 88 | 45.3 (the whole run) | 0.75 | 704 MiB (11) | equal |
| S5_1 | 0 | | 1.76 | 6,586,504 | 6,408,866 | 724 | 902 | 98 | 45.3 (the whole run) | - | 704 MiB (11) | equal |
| S5_1 | 5,000 | A' | 0.40 | 1,128,370 | 517,623 | 142 | 188 | 31 | 9.8 | 0.98 | 256 MiB (4) | equal |
| S5_4 | 5,000 | A | 1.76 | 5,076,332 | 919,117 | 637 | 969 | 109 | 23.1 | 0.93 | 704 MiB (11) | equal |
| S5_4 | 30,000 | | 3.40 | 11,622,923 | 3,493,358 | 1,337 | 1,808 | 177 | 45.1 (the whole run) | 0.30 | 1,280 MiB (20) | equal |
| S5_4 | 0 | | 3.62 | 11,603,993 | 11,243,990 | 1,328 | 2,045 | 187 | 45.2 (the whole run) | - | 1,216 MiB (19) | equal |
| S5_4 | 5,000 | A' | 1.30 | 3,838,661 | 834,165 | 477 | 686 | 85 | 23.0 | 0.92 | 576 MiB (9) | equal |

- **Every mount came up and every census was equal**, and eqbench's five
  closing checks passed in every cell (`eq_rc` 0): R6 is met.
- **The mount is linear in the records it replays**: 0.26 to 0.36 s a
  million records in every cell above one million (the one-core A cell's
  0.86 s a million carries a 227 ms checkpoint over 0.55 M records).
- **At 30 s the replay range is the whole run**, by two different causes.
  At four cores the one cadence run in the window was another core's (core
  0's `checkpoint_last_*` did not move), and `wal.md` §11's warm-up holds
  the anchor at the mount's until every core has published - four periods,
  120 s. At one core the one run published, and the reading is that its
  redo start is the lowest recLSN it found dirty (17,562 pages dirty at its
  start), a page dirty since the load - `wal.md` §11's "its redo start lies
  below that run by the age of the oldest page it found dirty"; the redo
  start itself is not recorded, so this is an inference. The 30 s mount
  reads lower than the 0 cell's mostly by the redo it skipped (1.75 M
  records applied against 6.41 M at one core).
- **The kill is not at the end of the load.** It follows eqbench's closing
  checks and the census, an idle tail the runs do not time, and the 5 s
  cadence keeps running through it with nothing to re-dirty. The one-core A
  cell's mount applied no redo at all (`recovery_redo_applied` 0): every
  page was written before the kill. So the 5 s replay ranges are read after
  an idle tail of unknown length and may sit below what a kill under load
  would replay; the 30 s and 0 cells are not shortened by it (their anchor
  did not move).

## The waits (each cell's ASH, R5)

One run a cell, so every cell's ASH is its last run's. Samples at 100 ms over
the mix window, by event:

| cell | interval | run | on CPU | `commit.wal_flush` | `app.lock_wait` | `sysio.wal_write` | `sysio.checkpoint` |
|---|---|---|---|---|---|---|---|
| S5_1 | 5,000 | A | 1,436 | 317 | 850 | 3 | 1 |
| S5_1 | 30,000 | | 1,223 | 815 | 712 | 7 | 2 |
| S5_1 | 0 | | 1,187 | 746 | 710 | 0 | 0 |
| S5_1 | 5,000 | A' | 1,260 | 771 | 639 | 9 | 4 |
| S5_4 | 5,000 | A | 400 | 1,826 | 322 | 22 | 7 |
| S5_4 | 30,000 | | 417 | 1,650 | 366 | 1 | 1 |
| S5_4 | 0 | | 399 | 1,646 | 357 | 0 | 0 |
| S5_4 | 5,000 | A' | 315 | 2,169 | 246 | 48 | 10 |

On the NVMe the commit's sync is the largest state at four cores in every
cell; at one core CPU is, then the commit's sync and the row-lock queue
(the sync above the lock queue in three cells of four, below it only in the
one-core A cell); `sysio.checkpoint` is 0 to 10 samples of 2,400 to 2,800
and goes to 0 without a cadence. No
`wal_roll_blocked_waits` in any cell.

## The hypotheses

| id | verdict | figure |
|---|---|---|
| H2 | **[verified]** | 30 s took 83 % of the image bytes a commit off at one core (98 B against 577 to 601) and 85 % at four (123 B against 792 to 851); the bar was a third. Images a cadence run grew 1.55 times (4,221 against 2,721 to 2,726) and 1.53 to 1.92 times (9,705 against 6,358 and 5,058) for six times the interval: the hot set is re-dirtied within one interval. The window held one 30 s run where 1.5 a 45 s window is the steady rate: Estimate: about 150 B (one core) and 185 B (four) a commit at steady state (basis: images a run times 1.5 over the window's commits; confidence: medium), still 74 to 78 % off |
| H3 | **log [verified]; wait [refuted] by the letter at one core and 30 s** (one run, 5 % above an A/A pair that spans 2.4 times); holds at four cores | The whole log a commit fell by the image bytes and nothing else (to within 11 B): less the images it is 4,998 to 5,023 B at one core and 5,027 to 5,037 B at four in every cell; 30 s read 5,107 B against the A/A's 5,575 to 5,599 and 5,152 B against 5,829 to 5,884, far outside the A/A spread. The wait: at four cores 819 us (30 s) and 833 us (0) inside the A/A's 904 to 1,460 us; at one core 0 reads 708 us, inside 319 to 752, and 30 s 792 us, 5 % above the A/A's top - by the letter of H3's refutation, refuted at one core and 30 s on one run, while the A/A pair itself spans 2.4 times. Server CPU a commit: flat (229 to 231 us, 322 to 326 us). Throughput: 30 s sits just outside the A/A pair in opposite directions - 2,320 commits/s against 2,421 to 2,494 at one core, 4,833 against 3,523 to 4,654 at four - so no direction is readable at one run |
| H4 | **[refuted] as written** at one core; within the band at four cores at 5 s; not readable at 30 s | At 5 s the replay was 0.46 and 0.98 of `(cores + 1) × interval` at one core and 0.93 and 0.92 at four: the range lies between about one interval and `cores + 1` intervals by where the kill falls in the cadence, not at `cores + 1`; every 5 s kill follows an untimed idle tail the cadence keeps running through (the mount section), so the one-core refutation may be the tail's, not the load's. At 30 s the 45 s run is replayed whole (0.75 and 0.30 of the prediction, capped by the run's length; the cut above). The mount's time is linear in records replayed, 0.26 to 0.36 s a million |
| H5 | **holds in the window** | No `ring-full` or roll stall (`wal_roll_blocked_waits` 0), no refusal, every census equal; the WAL directory at the kill 704 MiB and 1,280 MiB at 30 s, 704 and 1,216 MiB at 0 (the device's free space was not recorded by the runs; the volume read 324 GB free at this file's review). At 30 s the recycler had not moved in 45 s; at 0 nothing ever recycles (`wal.md` §11 step 4), so the directory grows with the log, about 12 MB/s at one core and 24 MB/s at four here. Estimate: at 30 s steady state the directory holds about `(cores + 1) × 30 s` of log, 0.75 GB at one core and 3.6 GB at four (basis: log a commit times commits/s times the replay range; confidence: medium) |

## Q4: CLA's proposal - keep `checkpoint_interval_ms` at 5,000

The two sides, at four cores, side by side:

| interval | image bytes a commit | log a commit | throughput, commit wait, CPU a commit | replay range | mount after a `kill -9` |
|---|---|---|---|---|---|
| 5,000 (today) | 792 to 851 B | 5,829 to 5,884 B | - | 23 s of load (0.92 to 0.93 of 5 intervals) | 1.30 to 1.76 s |
| 30,000 | 123 B measured (one run in the window); about 185 B at steady state (estimate) | 5,152 B measured; about 5,210 B steady (estimate) | no change readable | the whole 45 s run measured; Estimate: 150 s of load at steady state (`(cores + 1) × 30 s`; confidence: medium) | 3.40 s measured; Estimate: about 10 s at steady state (basis: 150 s at the 5 s cells' 220 k records a second, 33 M records at 0.3 s a million; confidence: low) |
| 0 | 0 B | 5,027 B | no change readable | everything since the last checkpoint of another path | grows without bound with the log |

**Proposal: keep 5,000 ms.** Basis: the image bytes are 10 to 15 % of the
log on these cells and 30 s takes about 8 to 12 % off the whole log, but
nothing a commit pays reads any different at four cores - the commit wait
and the server's CPU a commit sit inside the A/A spread, throughput just
above it - while the mount, which
is the instance's time back after a crash, grows by an estimated six times
at four cores and more at eight (FD-S1's `cores + 1`). For a financial OLTP
engine the recovery time is availability; the log bytes are device wear and
bandwidth that these cells do not show binding. Trade-off: 680 to 730 B a
commit of log (11.6 to 12.4 % at four cores) stays written. What would move the
proposal: a cell where the commit wait or throughput follows the log's
bytes (a device the log saturates), or a mount bar the operator sets (Q3)
that a longer interval meets - not measured here.

## Against this engine's earlier figures

FD-S1 read the replay range at eight cores, 5 s, 50 s of an update load, as
40.6 to 47.1 s of load, about `cores + 1` intervals, and the mount at 0.81 to
1.43 s (`bench/v3.5.3/results-fd-s1-v3.5.3-99-gedbfd3066.md`). Here at four
cores the 5 s replay is 23.0 to 23.1 s, 0.92 to 0.93 of `cores + 1` intervals, in the same
form; at one core one of two cells read 0.46. **Not compared as figures**:
FD-S1's method is `DEV-ASIS` by today's names, its load another, its core
count eight.

## Not executed

- The 300 s cell, and a mix long enough for the 30 s cell's steady state (R7, above).
- Eight cores (Q1 (b)) and a pool under the working set (Q1 (c)): not adopted.
- Repeats beyond the A/A pair: one run a cell.
