# The rules of KEY-AB-001-S5's runs, written before any of them was started

2026-12-31. `A`: `fa8c027ae`, the commit the milestone was cut from. `A2`: the same file again, the noise floor. `B`: `50df13917`, S3,
the last commit that changed code. The driver is `tools/key_ab_001_close.py`.

**Method**: `DEV-TMPFS` for every timed cell, CLA's proposal, adopted under auto gate (runner run 1798718660876). What the milestone adds to a
statement is CPU, and `bench/README.md` reads such a cost where CPU binds.

**H1 and H2** (`keys`, 12 rounds). The unit is a load, one server process. A cell is refuted where `B`'s median over its loads lies outside
the spread, minimum to maximum, of the `A` and `A2` loads together, on the losing side, in throughput, p50 or p99: the order's words, "leaves
A's spread". Under that, a one-sided permutation of the loads below 0.01 is a **stated cost** and refutes nothing. H1 reads `int`
against `int`. H2 reads `bnd` on `B` against `emb` on `A`: the same columns and row, 46 bits of code against 48. `emb` against `emb` is
reported beside it. A cell whose server is busy under 0.95 of its one CPU did not reach its limit and is not read for throughput.

**H5** (`lines`): the pages ANALYZE counts for one order's lines, over 6,000 orders. Refuted where the bounded key reads more pages, by the mean,
than the hand-packed key of the same rows. The packed key is asked twice, without and with the columns it repeats, since a wider row
makes more leaves by itself; the same order of pages at a like row width is the question.

**C01 and C02** (`oltpc`, 6 rounds). A loss at p under 0.05 for the throughput, or under 0.01 for a transaction type's p50 or p99, `B` against
the `A` and `A2` loads together, one-sided permutation, Delivery left out (its latency is a deferred queue's). A loss so read stands, and is
repeated once at most, under a rule written before that run.

**Budget**: 80 minutes for the close, the two builds' 84 s inside it.

**Amendment, written after a smoke of one load an arm (1 s cells, 20,000 rows) and the first count of `lines`, before the timed runs.** The smoke read
the bounded range 10.6 % under `A`, with the plan, the pages and the rows examined equal; a checkpoint of the 15 s cadence falls at one moment of
every load. `keys` now runs with `checkpoint_interval_ms = 600000`, so no cadence run falls in a cell. The first count of `lines` read 2.1465 pages
bounded, 2.1400 packed as the archive has it, whose row is 4 bytes narrower, and 2.1208 packed with the key only. A packed key of exactly the
bounded row's width is added, and H5 is read against it; the narrower ones are reported beside it.

**Amendment, written after `keys` was read and before the run it speaks of.** H1 is refuted by one cell of five, the range of 100 rows: throughput -1.19 %,
p50 +1.12 %, p99 +1.13 %, each outside A's spread. The reading stands as `50df13917`'s. A profile shows fewer instructions and branches a range in
`B` and more cycles: placement, not work. `KeystoneIdOfPayload`, 15 % of a range in both engines, stalls on its own stack and is mended.
`keys` runs again whole, 12 rounds, with `B` the commit that mends it, under the same rule. That run decides H1 and H2 at the closing
commit; `lines` counts pages, which the mend does not touch, and is not run again. `oltpc` runs once, with that `B`.

The bar of 0.95 busy does not say what it was written to say: the softirq work of loopback traffic runs on the server's CPU and is charged to no thread
of it. `busy_cpu`, the CPU's own share of time not idle, from `/proc/stat`, is recorded beside it from this run on, and the bar is read on it.

**Amendment after the review of the driver, before the second run.** The first run's `keys` kept `emb` second in every load of `A` and gave `B` a third table: a
place is worth up to 1.3 % on `update` by itself. Every arm now has the three tables, `bnd` on `A` declared as `emb` is, and the two change places
by round on every arm; H2 is `bnd` against `bnd`. The round under ASH is one more round and is reported apart, not in the median. 8 rounds and that
one, not 12: the budget holds no more. The first run's throughput was not readable by the bar as first written (busy 0.76 to 0.92): its refutation
of H1 stands on p50 and p99.

H5 as first written is refuted by 0.3 % against the archive's packed row and 1.2 % against a row of the key alone; the equal-width table was added after that
count. The results file states both. `oltpc`: 5 rounds and the sampled one. Each format has one loaded volume, so a difference between two loads
would read as one between the engines; a loss is repeated on volumes loaded anew.

**Amendment, written after the second run and before the third.** At `11895e699` H1 holds in its five cells and C01 and C02 read no loss. H2 is refuted by one cell of
five, the bounded range: throughput -0.73 %, p50 +0.79 %, p99 +0.75 %, each outside A's spread. It runs the instructions `A` runs (381,522 against
381,466 a range): placement again. Not copying a range's two ends was tried and gave nothing (381,117), and is not kept. The filter's integer load, a byte
at a time over each key column of each row, is made one load, and the Keystone's with it. `keys` runs a third time, whole, 6 rounds and the sampled one, on
that commit under the same rule, and decides H1 and H2 at the close. `oltpc` is not run again: the budget is spent, and what changed since is the two loads.
**No run follows the third**: its reading stands whichever way it falls. It says whether the closing commit is slower than the opening one, not what a bounded
key costs by itself: the two loads speed every integer filter, and `A` does not have them. The second run's refutation is reported beside it.

**Amendment, written after the third run and before the fourth.** The sentence "No run follows the third" was CLA's and is withdrawn: the operator's instruction for this
run is that a measured regression is fixed and the gate re-run. At `2f434b801` H1 holds, the text read slower by 0.78 % as a stated cost. H2 is refuted by one figure:
the bounded point read's p50, +0.44 %, outside A's spread (throughput -0.57 %, inside). This one is work and not placement: a read by an embedded key copied each pinned value,
two strings with it, into a heap vector at every execution. `A` did so too, so mending it takes from the closing commit what the opening one still pays; the results file
says so. The values are now read where they lie.

`keys` runs a fourth time, whole, on the commit that carries this, with the third run's own arguments (6 rounds and the sampled one, the same rows, sessions and cell), and is judged by the same
rule: neither the load count nor the spread is widened. All four readings are reported, the three red ones in the same table as the fourth. Four runs of one rule
give it four chances to read green by noise, so a green fourth is given with its margins and not as "no difference". A red fourth is a red gate.
