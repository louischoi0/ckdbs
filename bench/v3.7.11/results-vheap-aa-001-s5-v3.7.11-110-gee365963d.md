# VHEAP-AA-001-S5 - a released var-heap slot filled again by a value of its length

**The dead share that opened the stage is gone where values have one length, and
a third lower where they vary.** At the random-update plateau 1.6 to 3.0 % of a
chain's value bytes stay dead at 3,072 B (33.7 % without S5) and 1.8 to 3.6 % at
200 B (76.2 to 76.6 %); with lengths uniform in 2,048 to 4,096 B, 23.1 % against
35.5 %. No slowdown is shown: the two arms' times cross inside the spread.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-vheap-aa-001-superseded-values-given-back.md`, S5 |
| Worktree | `wf-vheap-aa-001` at `ee365963d` (`v3.7.11-110-gee365963d`) **with S5 uncommitted** |
| Old | `f355fde665f672e1...`, S4's server as landed, `Release` |
| New | run 1: `bb8217935d0dd84b...`, S5 as first built. Run 2: `697b32f76c0b3295...`, with the review's fixes; the commit that adds this file differs from it in comments alone |
| Method | **`DEV-ASIS`**. CLA's proposal, adopted under auto gate (runner run 1798773613582), not the operator's. No drive probe was read; page counts and bytes are the figures, and a time is read only between the two arms of run 2 |
| Host | the ukjin workstation, the server not pinned. Load average 2.89 and 4.36 at the runs' starts, left by the builds before them, 0.68 to 1.81 from run 2's second server on |
| Shape | `cores = 1`, one client, `bytea` of random bytes, pool 131,072 frames, `checkpoint_interval_ms` 15,000 |
| Window | run 1 2027-01-01 12:48 (KST), 4m54s; run 2 from 12:59 to 13:09 (KST). Each under `mlock measure`, asked for as the rule says; the wait was not timed |
| Raw | `archive/vheap-aa-001-s5/`: `plateau.py` (S3's probe, the slots' counters and one cell added), `plateau-s5.txt`, `plateau-s4.txt`, `ab.sh`, `ab.txt`, `older_build.py` |

## Run 1, every cell once

Ten passes or turns each, as S3's. Pages of the chain at the end; dead share of
its value bytes once the driver has finished.

| cell | loaded | S4 | S5 | dead, S4 | dead, S5 |
|---|---|---|---|---|---|
| random 3,072 B x 5,000 | 2,500 | 3,854 | **2,576** | 33.7 % | **2.2 %** |
| random 200 B x 10,000 | 257 | 1,113 | **262** | 76.4 % | **1.8 %** |
| random 2,048 to 4,096 B x 5,000 | 2,336 | 3,716 | 3,086 | 35.5 % | 23.1 % |
| random 8,000 B x 3,000 | 3,000 | 3,143 | 3,154 | 0.0 % | 0.0 % |
| paced 3,072 B x 10,000 | 5,000 | 8,911 | 9,147 | 0.0 % | 0.0 % |
| run 3,072 B x 10,000 | 5,000 | 6,301 | 6,300 | 0.0 % | 0.0 % |
| run 200 B x 40,000 | 1,026 | 1,335 | 1,376 | 0.0 % | 0.1 % |

The last three rows' S4 column is S3's run 3, not run again here. The paced
cell holds 9,147 pages from pass 3 to pass 10, so the order's bar stands.

Of 50,000 and 100,000 slots released in the first two cells, 48,739 and 99,816
were filled again; with varying lengths, 24,595 of 50,000. A whole rewrite fills
almost none (12 of 100,000), its pages emptying first. None was dropped or refused.

## Run 2, four pairs in turn

| | 3,072 B, S4 | 3,072 B, S5 | 200 B, S4 | 200 B, S5 |
|---|---|---|---|---|
| seconds for the ten turns | 25.8, 25.6, 17.3, 17.5 | 22.5, 21.9, 21.8, 13.9 | 40.1, 42.7, 20.4, 29.6 | 47.1, 34.3, 28.9, 25.6 |
| mean | 21.6 | 20.0 | 33.2 | 34.0 |
| log written, MB | 261, 261, 241, 242 | 237, 239, 239, 224 | 82, 82, 72, 75 | 61, 62, 60, 60 |
| pages at the end | 3,855 to 3,882 | 2,612 to 2,632 | 1,118 to 1,123 | 262 to 266 |

**The times settle nothing.** Each arm varies by up to twice within itself;
S5 is the faster in three pairs of four at 3,072 B and in two at 200 B. Run 1 had read S5 slower in these cells
(34.7 s against 25.1, 52.4 against 42.3), its S5 arm behind three cells that
wrote 1.5 GB of log; the pairs do not repeat it. A cost under about 20 % is not
excluded here; the close's A/B reads it.

## What it says of the engine

- **The log falls with the chain**: 8 % at 3,072 B and 22 % at 200 B over the
  four pairs, for a fill writes a page its release has just written, where a page
  set back logs an image and a growth the old tail's.
- **Exact length is the limit.** With 2,049 lengths in play half the released
  slots found a value, and the rest wait for their page.

## The older build

S5's server filled five slots and was killed; S4's, given a copy of the volume,
exits with `recovery of core 0: redo: redo: no applier for record type UNKNOWN at
lsn 73888`. S5's opens another copy and reads the five values whole.

## Waits

**Not collected**: no cell here is read for throughput.

## Budget

Measuring took about 15 minutes of the lock, run 2 being added for run 1's times.
Cut: a cell above one core, and one larger than the pool, where a fill may read a
page from the drive that the tail would not have (S6's C03 reads it).
