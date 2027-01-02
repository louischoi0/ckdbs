# VHEAP-AA-001-S3 - a var-heap rewritten whole and updated at random, its emptied pages used again

**H3 holds**: 10,000 rows of 3,072 B rewritten whole ten times keep 8,911
pages from the second pass to the tenth, no growth from pass 3 to 10, which is
the order's bar. **H4 holds, and Q6's bar is passed**: under random updates
33.9 % (two values a page) and 76.4 % (39 a page) of a chain's value bytes stay
dead at the plateau, over the 30 % that opens S5.

The first build missed the bar. Two causes were found and fixed inside the
stage, and the figures of both builds are below.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-vheap-aa-001-superseded-values-given-back.md`, S3: H3, H4, Q6 |
| Worktree | `wf-vheap-aa-001` at `0f5a95e93` (`v3.7.11-106-g0f5a95e93`) **with S3 uncommitted**. The commit that adds this file differs from run 3's sources in two error paths (an unreadable listed page, a failure logged once) and was not measured again |
| Server | `Release`. Runs 1 and 2: sha256 `b1ad25402bd47921...`, S3 as first built. Run 3: `a316b2145e58a872...`, the two fixes and the review's in it |
| Method | **`DEV-ASIS`**. CLA's proposal, adopted under auto gate (runner run 1798762930016), not the operator's. The figures are page counts and value bytes; the turns' times are printed by the probe and read by nothing here |
| Host | the ukjin workstation; the server not pinned. Load average 12.57 at run 3's start, left by the build just before it |
| Shape | `cores = 1`, one client, `bytea` of random bytes, pool 131,072 frames; `checkpoint_interval_ms` 15,000 in runs 1 and 3, 0 in run 2 |
| Window | run 2 from 2027-01-01 10:05 (KST), run 3 from 10:23 (KST), 2m36s; run 1 before them, 4m01s. Each under `mlock measure`, one run a cell |
| Raw | `archive/vheap-aa-001-s3/`: `plateau.py`, `plateau-run1.txt` to `-run3.txt` |

## The cells

- **paced**: every row's value assigned by one `UPDATE` a slice, and the driver
  let finish after each pass.
- **run**: the same with no pause.
- **random**: a uniformly chosen row at a time; a turn is as many updates as
  there are rows.

Ten passes or turns each. A page count is the chain's, by a walk.

## Figures

Pages of the chain at the end of ten passes.

| cell | loaded | run 1, first build | run 3, as landed | growth, pass 3 to 10, run 3 |
|---|---|---|---|---|
| paced 3,072 B x 10,000 | 5,000 | 10,001 | **8,911** | **0** |
| run 3,072 B x 10,000 | 5,000 | 28,720 | 6,301 | +201 pages (3.3 %), none after turn 5 but one |
| run 200 B x 40,000 | 1,026 | 3,145 | 1,335 | 0 |
| random 3,072 B x 5,000 | 2,500 | 9,479 | 3,856 | +28 pages |
| random 200 B x 10,000 | 257 | 1,414 | 1,111 | +128 pages, none after turn 8 |
| random 8,000 B x 3,000 | 3,000 | 11,549 | 3,147 | +25 pages |

Growth is read off the pages allocated since the load. The order's bar names
the relation rewritten whole; the paced cell meets it, and the unpaced 3,072 B
one grows in turns 4 and 5.

Dead share of the chain's value bytes, settled after the last turn (run 3):

| cell | values a page | dead |
|---|---|---|
| random 3,072 B | 2 | 33.9 % |
| random 200 B | 39 | 76.4 % |
| random 8,000 B | 1 | 0.0 % |
| whole, every cell | | 0.0 % |

It is what a page freed only with its last value gives: `1 - 1/H(k)` for `k`
values a page is 33.3 %, 76.5 % and 0 %. So the share is the design's, not the
driver's lag, and only a slot filled again alone (S5) lowers it.

No value and no page was dropped, refused or lost in any cell.

## What the first build got wrong

- **A checkpoint's run held every grace.** With the cadence off and the same
  binary (run 2), random 3,072 B ended at 4,371 pages against 9,479, and
  8,000 B at 3,757 against 11,549. The run is one task, parked through most of
  its spread, and a grace waits for every task begun before it. It reads
  nothing through the page ids it holds, so it is now submitted as no unit
  (`Checkpointer::SubmitTask`). The release of values (S2) had waited on it
  too.
- **The step ran too seldom.** 1 ms of pages every 50 ms set back about 1,900
  a second; the tick is now 10 ms.

Run 3 has both, so their shares are not told apart but by run 2.

## Waits

**Not collected**: no cell here is read for throughput. What the 10 ms tick
costs a workload's p50 and p99 is not measured; the milestone's close (S6)
reads it.

## Budget

Measuring took about 8 minutes of the lock. Every run
waited at the lock as the rule asks; how long was not recorded. The stage ran well over 25 minutes; its log says on what. Cut: a second
repetition of each cell, and a cell at more than one core.
