# The rule of PLAN-AF-001-S4's run, written before any timed run

Two release binaries with frame pointers, interleaved: A, `50d9630ab` (S3's), and B, the stage's tree. `tools/plan_af_001_s4.py`, S3's cells over the volumes S0's run loaded.

**Method**: `DEV-TMPFS`, the data file on the NVMe, S0's (CLA's proposal, adopted under auto gate, not the operator's). No timed cell writes.

**Rounds**: two timed, the median of the two read with both shown, and one under ASH at 10 Hz, the last, in no median. A probe's p99 is over the two rounds' samples together, each round's beside it.

**The stage stands** where, at 1,000 rows off the device, B's search has a higher throughput than A's and a lower p50 and p99, and a point read beside it a lower p99, in both timed rounds at all three N. Where the neighbour's p99 is not lower the stage is not what Q4 opened it for, whatever the search gains.

**H4's second half** ("turns most of that into a park") is held where the time B's statement holds its core is less than half of A's var-heap time. A read made on the reactor is no wait to ASH and a park is, and both are `io.var_heap_read` in `sys.wait_stats`; so the core's time is the statement's less ASH's share of `io.var_heap_read` samples, over the sampled round's cells of 1,000 rows, alone and beside.

**A resident search pays nothing** where B's p50 at 100, 1,000 and 10,000 rows, and `filter`'s and `dist`'s, are within A's own spread between rounds or 2 %, whichever is more. That `filter` and `dist` read no slower is H5's check on this stage; the milestone's A/B is S5's.

**The width**: B32 beside B at N 768 decides nothing unless it lowers the neighbour's p99 and the search's both by more than a tenth in both rounds; then it is put to the operator, since the setting is shared with IO-AF-001's window.

**What the smoke showed before this** (N 768, the sampled round alone, before the review's fixes): 112 to 28.3 ms at 1,000 rows, the neighbour's p99 4.63 to 2.07 ms, `filter` beside 7.9 and 8.3, B32 23.9 and 1.83.

**Cuts**: warm at N 768 alone; no cell at more than one core; no 100,000 cold rows.
