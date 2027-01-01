# VHEAP-AA-001-S4 - emptied var-heap pages found again after a mount

**The pages are found and used, and the walk that finds them reads no slower.**
After a mount, one more whole rewrite grows the chain by 1 to 133 pages with S4
and by 714 to 3,365 without it. The first insert, which walks the chain, has a
median of 37.9 ms with S4 and 37.7 ms without, over ten pairs.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-vheap-aa-001-superseded-values-given-back.md`, S4 |
| Worktree | `wf-vheap-aa-001` at `db120fe35` (`v3.7.11-108-gdb120fe35`) **with S4 uncommitted**; runs 2 and 3 are of the sources the commit that adds this file lands |
| A | `a316b2145e58a872...`, S3's run 3 server, `Release` |
| B | run 1: `27c3894373a22743...`, S4 as first built, which logged an image of a page already empty. Runs 2 and 3: `f355fde665f672e1...`, which does not |
| Method | **`DEV-ASIS`**. CLA's proposal, adopted under auto gate (runner run 1798769344337), not the operator's. No drive probe was read; A and B alternate, and a time is compared only inside one run |
| Host | the ukjin workstation, the server not pinned. Load average 6.35, 8.47 and 2.42 at the starts, builds having just ended before runs 1 and 2 |
| Shape | `cores = 1`, one client, `bytea` of random bytes, pool 131,072 frames, `checkpoint_interval_ms` 15,000 |
| Window | 2027-01-01 11:25, 11:47 and 12:16 (KST), each under `mlock measure`; the wait for the lock was not timed |
| Raw | `archive/vheap-aa-001-s4/`: `mount.py`, `mount-run1.txt` to `-run3.txt` |

## The cell

10,000 rows of 3,072 B rewritten whole once, the driver let finish, the server
stopped. Each run mounts its own copy of that volume, times three inserts of one
spilled value each, waits for the driver, rewrites the relation whole, and reads
the chain from the file. The three runs' volumes are made anew and differ in
length, so a row is read only against its own pair.

## Figures

| run | pairs | chain at the stop | of them empty | A after the rewrite | B after the rewrite |
|---|---|---|---|---|---|
| 1 | 3 | 8,500 | 3,500 | 9,302 to 11,519 | 8,501 to 8,502 |
| 2 | 3 | 7,700 | 2,700 | 8,602 to 8,702 | 7,701 to 7,702 |
| 3 | 10 | 8,279 | 3,279 | 8,993 to 11,644 | 8,280 to 8,412 |

The first insert after the mount, ms, each run's sorted values:

| run | A | B |
|---|---|---|
| 1 | 37.6, 38.1, 41.7 | 35.1, 37.6, 47.5 |
| 2 | 373, 373, 381 | 357, 369, 518 |
| 3 | 36.0, 36.7, 36.7, 37.1, 37.4, 38.0, 38.2, 43.8, 44.8, 45.7 | 35.0, 35.1, 35.2, 36.7, 37.2, 38.6, 44.2, 47.4, 49.3, 49.8 |

Run 3's means are 39.4 and 40.9 ms. Its three slowest are B's, as is run 2's
518 ms, so a cost of a millisecond or so in the slow runs is not excluded: the
spread inside each arm is ten times that.

## What it says of the engine

- **The first spilled insert after a mount is the chain's length.** About 38 ms
  over 8,000 pages in runs 1 and 3 and about 370 ms in run 2, in both binaries,
  by what the drive and its caches held, which the cell did not read. It was so
  before this order (`heap-and-tuple.md` §3.4); S4 adds no read to it.
- **A still reuses pages its own run emptied**, which is why it grows by less
  than a pass's 5,000 pages and why it varies.
- **Offering a page that is already empty costs no image.** The driver finished
  3,279 pages in 0.06 s in run 3, and run 1's build took 0.17 to 0.22 s over
  3,500, an image each.

## Not read

A chain longer than the pool; more than one core; a page count near the
table's 2^20. Waits through ASH were not collected: the cell is one client and
its figures are page counts.
