# The rule of TYPE-AC-001-S5's overhead run, written before any timed run

**What is asked** (R9, H6): a statement that names no vector pays nothing. `A`: `5f951b832`, the commit the milestone was cut from. `A2`: the same file, the noise floor.
`B`: the closing tree. No superblock moved, so in `oltpc` all three open copies of one volume `A` loaded.

**Method**: `DEV-TMPFS`, the log on tmpfs, the data file on the host's NVMe. CLA's proposal, adopted under auto gate (runner run 1798814372868), not the operator's. What
the milestone can cost a statement with no vector is CPU - another arm in a switch over types, a mask built for an `UPDATE` - so it is read where no device hides it. No sync cost is read.

**Cells**, both drivers as they stand in the tree, unchanged:
- `oltpc` (`tools/vheap_aa_001_close.py --only oltpc`): C01, C02 and C04 at a pool that holds them, and C03 cut to 10 warehouses in 256 MiB; four cores, templates
  `mixed`, 10 s after the ramp-up, 10 s of idle before each load. Five rounds and a sampled one.
- `keys` (`tools/key_ab_001_close.py --only keys`): one core, 16 sessions with no pause, so CPU binds: a point read, the same as text, a range of 100 rows, an
  update and an insert, over `int` (an int64 key) and `emb` (two columns). 1 s a cell. Five rounds and a sampled one. **Its third table, `bnd`, is declared one way on `A`
  and another on `B` by that driver, so it is read by nobody here.**

**The bar** (`bench/README.md`, "What a change is judged by"). A cell is **red** where `B`'s median lies outside the spread, minimum to maximum, of the `A` and `A2` loads
together, on the losing side, in throughput or in a type's p50 or p99. Delivery is left out, its latency a deferred queue's. The sampled round is in no median.
That bar reads red by chance: with no difference at all, the median of five loads falls beyond ten others on the losing side in 10 of 455 orders, 2.2 % a figure. 36 figures of `oltpc`
and 30 of `keys` read about 1.5 red so. So **a red figure is run again, its scenario or its table alone, with ten rounds, by the same bar, and that second run is the gate for it**. Red twice
is a cost of the engine: it is found and fixed, or it ends the run. A figure red in the first run is reported beside the second whatever that reads. There is no third run on an unchanged engine.

**C03 was wide before** (VHEAP-AA-001-S6: 1,554 to 7,235 tps on one binary). It is run because R9 names it, and what it cannot resolve is said.
