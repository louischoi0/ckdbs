# The rule of PLAN-AF-001-S3's run, written before any timed run

One binary, `50d9630ab` built in release with frame pointers, no engine change in the stage. The driver is `tools/plan_af_001_s3.py`, over the volumes S0's run loaded (the format has not moved since).

**Method**: `DEV-TMPFS`, the data file on the NVMe, S0's (CLA's proposal, adopted under auto gate, not the operator's). No timed cell writes.

**Rounds**: two timed, the median of the two read with both shown, and one under ASH at 10 Hz, the last, in no median. A probe's p99 is read over the two rounds' samples together, each round's beside it.

**Q4, the gate of S4**: at 1,000 candidates, the p99 of a point read beside the cold search over its p99 beside the resident one. S4 is **opened** where that is more than 2 in both timed rounds at any of the three N. The warm side is `search`, not a server with nobody on it.

**H2 is held at an N** where the p99 beside a resident search of 1,000 rows is at most 1.1 times that beside `filter` over as many. Read at 10,000 and 100,000 too, which decide nothing.

**H4's first half**: the share of a cold search's time in `io.var_heap_read` (`sys.wait_stats`, the sampled round). That the core is held is the probe's p99.

**Code in this stage** only if the slice fails its own statement: a p99 beside a search past 2 ms, eight page reads and the statement's own first pass over its index entries, with no other walk of the engine doing as much.

**A bound vector's parse** is `search` less `dist` at a tenant with no row. **The 0.45 us a row** S0 could not explain is `dist` less `seen` at 1,000 rows of 1,536, by the clock and by server CPU.

**What the smoke showed before this** (N 768, the sampled round alone): a search of 1,000 resident rows 1.15 ms against the layer's 2.64; the probe's p99 1.36 ms beside it, 0.65 beside `filter`, 4.66 beside the cold search and 8.85 beside a cold `filter`;
a tenant with no row 75 us against 15.

**Cuts, to fit 25 minutes**: no cold cell of 100,000 rows, which is the kernel's read-ahead (S0); the layer at N 768 alone; no cell at more than one core.
