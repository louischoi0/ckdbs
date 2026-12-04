# WAL-AD-001-S0 - the page images a commit pays, by the writeback that re-armed them

[measured] Measured 2026-12-04 03:08:01-03:12:44 UTC on `wf-wal-ad-001` at
`906f9f021` (`v3.6.9-2-g906f9f021`, the order's opening commit), work order
`instructions/v3.6.0/workorder-wal-ad-001-page-images-and-checkpoint-cadence.md`
§2 A1, §6 S0. **Method `DEV-TMPFS`** (WAL-AD-001-Q2 (a), CLA's proposal
adopted under auto gate): the log on `/dev/shm` (tmpfs), a directory made new
per cell and removed after it; the data file on disk. No figure here is
compared with a figure of another method.

**In one line**: on scenario 5 at one core and four, `group`, the bench's
pool, every page image the write fetch paid in the mix window but one of
184 B was re-armed by a checkpoint's writeback copy (99.999 % to 100 % of
the image bytes); fault-in, the background drain and the on-demand sweep
re-armed none, because the working set (19.5 k and 40 k frames) sits inside
the 65,536-frame pool and nothing was evicted. **H1 holds** on these cells.

## Stamp

| | |
|---|---|
| Method | `DEV-TMPFS` (log on tmpfs, data file on xfs, `/dev/mapper/fedora-root`, NVMe) |
| Version | `v3.6.9-2-g906f9f021` (base); spike `7f3fd4192` on `wal-ad-001-s0-spike`, never landed |
| Binaries | `build-release` of each, `kds_server` copied to `$HOME/bench-runs/wal-ad-001/bin/`: base sha256 `04ff83ed4840511a...`, spike `190dd7e7aa603655...`; each started through `exec taskset -c 0-7` (the host is P/E hybrid) |
| Client | `eqbench` copied from IO-AA-001-S5's (`cda601dd8c6d539d...`), not pinned |
| Driver | `tools/wal_ad_001_s0.py` over GA-S0's `s5_cell` (`tools/ga_s0.py`). The 12 runs were taken before the review corrected it: they read `checkpoint_*` from whichever core one connection landed on and differenced `checkpoint_last_*`, which are point readings. No figure below rests on those fields except one-core `checkpoint_runs` (one core, so the right one); the corrected driver (every core read, `checkpoint_runs` summed) was run once at four cores |
| Cells | scenario 5 (eqbench `s5`, seed 5, `terminals=8`, `alone=50`, `warmup=5`, a 20 s mix), `durability = group`, `cores` 1 and 4, `buffer_pool_frames = 65536`, `checkpoint_interval_ms` default (5,000), `ash_interval_ms = 100`; a fresh volume each run |
| Design | 3 passes; a pass runs each cell on both arms back to back, the order alternating (`spike, base` then `base, spike`); 12 runs, every one `eq_rc = 0` with its five consistency checks |
| Lock | `mlock measure`; no wait warning printed. The two release builds under `mlock build` (43 s, about 30 s), a 47 s smoke of one cell (`smoke.jsonl`, not used below), the run 4 min 43 s, and after the review a 1 min check of the corrected driver (one pass at four cores, `check.jsonl.gz`): about 8 min of the stage's 25 |
| Host | 1-min load at the runs' starts 1.81 to 4.21 on 24 CPUs; no compiler or `ctest` running at any run's start (`builders` 0 in all 12) |
| Port | 27641 |
| Archive | `archive/wal-ad-001-s0-v3.6.9-2-g906f9f021/`: `runs.jsonl.gz` (every run's window deltas, end state, ASH, waits), `spike.patch` (`git format-patch` of `7f3fd4192`) |

## §1 re-read at the opening commit `[source-read]`

At `906f9f021` the order's §1 stands as written at `887763b5`:
`docs/spec/wal.md:147` (the image rule and "the volume follows the writeback
rate - the checkpoint's cadence and the pool's pressure"), `wal.md:155`
(one cadence run a period for the instance, a core's own run every `cores`
periods), `wal.md:241` (`pool_fetch_images`, `pool_fetch_image_bytes`),
`include/kds/server/config_file.hpp:18` (5,000 ms), and
`tools/eqbench/servers.sh:75` (65,536 frames). Only two sites arm the debt
(`src/storage/device_page_store.cpp:883` fault-in, `:2281` the writeback
copy); one re-arms a debt whose append failed (`:2908`).

## The spike (A1, WAL-AD-001-R2)

Branch `wal-ad-001-s0-spike`, commit `7f3fd4192`, 5 files, +46/-1; not
merged, not pushed, deleted with the order. A thread-local cause is set by
a scope at each writeback entry: the checkpoint target's
`WriteBackPages`, `StageWriteBack` and `FlushPages` (checkpoint - cadence
runs, and the mount's and shutdown's checkpoints, which fall outside the
window); the expeditor's tick drain (background); the fill path's drain and
`DrainForPressure` (on-demand sweep); `Flush()` (shutdown flush, and any
other whole-pool flush); anything else (other). The copy that sets
`owes_image` stores the running cause in the frame; fault-in stores
`fault`; the two sites that take the debt hand the frame's cause to
`LogTakenImage`, which counts the image and its bytes under it once the
append succeeds (`sys.meta` `spike_img_<cause>`, `spike_img_<cause>_bytes`).

**Its overhead** (the base arm beside it, 3 runs each): throughput at one
core 3,742 to 3,821 commits/s against 3,781 to 3,808; at four cores 8,063
to 8,110 against 7,925 to 7,962 (the spike arm higher, the direction the
spike cannot cause); log a commit and images a commit inside each other's
ranges. Estimate: no overhead readable at three runs (basis: the two arms'
ranges overlap at one core and the four-core gap runs against the spike,
confidence: medium). A1's figures are the spike's; nothing below that is
not attribution is read from it alone.

## Attribution (A1)

Image bytes in the mix window by the writeback that re-armed them, per run
(spike arm):

| cell | pass | images | image bytes | checkpoint | background | sweep | fault-in | shutdown flush | other |
|---|---|---|---|---|---|---|---|---|---|
| S5_1 | 0 | 12,117 | 30,751,264 | 30,751,080 (99.999 %) | 0 | 0 | 0 | 184 (1 image) | 0 |
| S5_1 | 1 | 12,096 | 30,585,472 | 30,585,472 (100 %) | 0 | 0 | 0 | 0 | 0 |
| S5_1 | 2 | 12,280 | 31,291,712 | 31,291,712 (100 %) | 0 | 0 | 0 | 0 | 0 |
| S5_4 | 0 | 28,507 | 81,325,728 | 81,325,544 (99.9998 %) | 0 | 0 | 0 | 184 (1 image) | 0 |
| S5_4 | 1 | 29,066 | 83,255,608 | 83,255,424 (99.9998 %) | 0 | 0 | 0 | 184 (1 image) | 0 |
| S5_4 | 2 | 28,649 | 82,186,592 | 82,186,408 (99.9998 %) | 0 | 0 | 0 | 184 (1 image) | 0 |

**The 184-byte image is a checkpoint's too** (the review's reading,
`[source-read]` on `7f3fd4192`): a checkpoint's publish syncs the store
through `SuperBlockCheckpointAnchor::SyncForAnchor` -> `Sync()` -> `Flush()`
(`src/server/superblock_checkpoint_anchor.cpp:162`), and the spike labels
every `Flush()` "shutdown flush"; no client `SYNC` runs in scenario 5. So the
checkpoint's share is 100 % of the image bytes in every run. A second
mislabel moves nothing here: the tick's `MaintainFreeReserve` drain runs
before the background scope opens and would read "other", which is 0 in
every run.

## Working set against the pool (Q1's cells)

At each run's end (`pool_*` from `sys.meta`, every run):

| cell | resident frames | of the 65,536 budget | reclaimed (inline, background) | dirty queued for eviction | data file |
|---|---|---|---|---|---|
| S5_1 | 19,285 to 19,622 | 29 to 30 % | 0, 0 | 0 | 159.4 to 162.0 MB |
| S5_4 | 39,701 to 40,155 | 61 % | 0, 0 | 0 | 326.6 to 330.3 MB |

**The working set fits the pool at both core counts and nothing is
evicted**, so eviction re-arms nothing by construction; and the volume is
created inside the run, so every resident page was created in the pool and
no fault-in owes an image (`pool_misses` count creates too). The eviction
share WAL-AD-001-Q1 (c) would read is not read here: Q1 (a) was adopted.

## The cells, both arms

Medians [min, max] of 3 runs. Log and images from `wal_append_lsn` and
`pool_fetch_image_bytes` over the mix window; client latency is eqbench's
over the mix (every transaction kind).

| cell | arm | commits/s | log a commit | image bytes a commit | images a commit | image share of the log | mean image | `commit.wal_flush` mean |
|---|---|---|---|---|---|---|---|---|
| S5_1 | spike | 3,795 [3,742, 3,821] | 5,391 [5,379, 5,393] B | 409 [405, 409] B | 0.161 | 7.5 to 7.6 % | 2,529 to 2,548 B | 20.6 to 21.1 us |
| S5_1 | base | 3,796 [3,781, 3,808] | 5,392 [5,389, 5,398] B | 409 [405, 411] B | 0.161 | 7.5 to 7.6 % | 2,533 to 2,550 B | 20.9 to 21.2 us |
| S5_4 | spike | 8,100 [8,063, 8,110] | 5,531 [5,527, 5,541] B | 507 [502, 516] B | 0.177 | 9.1 to 9.3 % | 2,853 to 2,869 B | 68.6 to 70.3 us |
| S5_4 | base | 7,942 [7,925, 7,962] | 5,535 [5,530, 5,548] B | 508 [508, 525] B | 0.178 | 9.2 to 9.5 % | 2,853 to 2,862 B | 67.5 to 69.4 us |

Client latency, us, medians [min, max]:

| cell | arm | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|
| S5_1 | spike | 76 [66, 76] | 672 [666, 672] | 1,690 [1,651, 1,712] | 5,420 [5,407, 5,523] | 7,961 [7,907, 8,164] | 19,551 [18,002, 20,303] |
| S5_1 | base | 79 [67, 82] | 668 [666, 669] | 1,674 [1,662, 1,694] | 5,416 [5,400, 5,498] | 8,098 [8,009, 8,187] | 18,726 [18,187, 20,590] |
| S5_4 | spike | 53 [53, 54] | 297 [294, 298] | 762 [758, 765] | 2,683 [2,667, 2,781] | 4,671 [4,662, 4,876] | 19,679 [17,423, 23,537] |
| S5_4 | base | 51 [50, 53] | 286 [281, 294] | 743 [735, 764] | 2,969 [2,838, 3,046] | 5,141 [4,898, 5,228] | 21,288 [17,246, 26,226] |

## Waits (the last run of each cell, pass 2, WAL-AD-001-R5)

ASH samples over the mix window at 100 ms, by state and event:

| cell | arm | samples | on CPU | `app.lock_wait` | `commit.wal_flush` | `sysio.checkpoint` |
|---|---|---|---|---|---|---|
| S5_1 | spike | 1,061 | 649 | 391 | 21 | 0 |
| S5_1 | base | 975 | 600 | 350 | 21 | 4 |
| S5_4 | spike | 777 | 319 | 329 | 123 | 6 |
| S5_4 | base | 763 | 316 | 320 | 120 | 7 |

`sys.wait_stats` in the same runs: `app.lock_wait` 39,230 to 40,694 waits
of 903 to 914 us mean at one core, 67,407 to 68,623 of 455 to 469 us at
four; `commit.wal_flush` as in the table above; `sysio.checkpoint` 434 to
441 waits of 94 to 95 us at one core, 939 to 943 of 724 to 785 us at four.
Scenario 5's row-lock queue is the largest wait at both core counts, as in
GA's close; the commit's sync on tmpfs is 21 us and 68 us.

## Against this engine's earlier figures

GA's close read scenario 5 at one core, `group`, 821 B of images a commit
in a 5,626 B log (`bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md`,
"By class") - on the host's NVMe as it was (`DEV-ASIS` by today's names) at
1,616 to 2,366 commits/s. **Not compared**: the method differs (CLAUDE.md,
the method rule). What the two readings agree on in kind is below.

## What the attribution says about the cadence `[measured]`, and an estimate for S1

- At one core the window held 4 cadence runs and about 12,100 images:
  **about 3,000 images a cadence run**. At four cores (the corrected
  driver's check, `checkpoint_runs` summed over the cores) it held 4 runs,
  one a period for the instance as `wal.md` §11 states, and 28,723 to
  28,850 images: about 7,200 a run. How many pages each run copied is not
  read (the driver's first form differenced a point reading), so the share
  of a run's copy that is written again before the next is unread.
- **The images a cadence run re-arms are a count per interval, not per
  commit**: so the bytes a commit fall as throughput rises at a fixed
  interval. Estimate: GA's 821 B at roughly half this run's throughput is
  this mechanism (basis: images per run here times 4 runs per 20 s, divided
  over GA's commits, gives about 800 B a commit at 2,000 commits/s;
  confidence: low - different method, different build).
- For H2 (S1): a longer interval saves the images of pages written again
  more than once within it; S1 reads how much.

## The hypotheses

| id | verdict | figure |
|---|---|---|
| H1 | **[verified]** on Q1 (a)'s cells | checkpoint copies re-armed 100 % of the image bytes at one core and four (the one 184-byte "shutdown flush" image being a checkpoint publish's); fault-in, background and sweep 0 B |

H1's reach is bounded by the cells: a fresh volume (no fault-in owes
anything), a pool the working set fits (no eviction), `DEV-TMPFS`. A volume
mounted over existing data, or a pool under the working set (Q1 (c)), could
attribute images to fault-in and eviction; neither is read here.

## Not executed

- A pool under the working set (Q1 (c)) and eight cores (Q1 (b)): not
  adopted, not run.
- The spike's cost per image: not timed; its overhead is read only as the
  cells' throughput above.
- Pages copied per cadence run, and so the share re-paid within one
  interval: not read (above).
