# The rules of VHEAP-AA-001-S6's runs, written before any timed run

`A`: `7919c0ccd`, the commit the milestone was cut from. `A2`: the same file, the noise floor. `B`: the closing tree, `varheap_reuse` at
its default, on. The driver is `tools/vheap_aa_001_close.py`.

**Method**: `DEV-TMPFS`, CLA's proposal, adopted under auto gate (runner run 1798778372857), not the operator's. The milestone adds CPU and,
where a value's page is not resident, a read; the data file is on the NVMe, so C03 reads the second. No sync cost is read, and neither is what a shorter log
saves at a drive.

**The bar** (`bench/README.md`, "What a change is judged by"). A cell is **red** where `B`'s median over its loads lies outside the spread,
minimum to maximum, of the `A` and `A2` loads together, on the losing side, in throughput or in a transaction type's p50 or p99. Delivery is left out, its latency a
deferred queue's. Under that, a one-sided permutation below 0.01 is a **stated cost** and not red. Nine figures a scenario, three an update cell. A red
figure is looked into and run again under a rule written before that run; none is waved off as chance.

**What a smoke of one short round showed, before any timed run**: C01 to C04 supersede few spilled values (302 in C01's 5 s), since the load's
`c_data` is short and spills only once payments have lengthened it; most slots they free are a rollback's. So the two `spill` cells carry what the release costs, and C01 to C04 what
everyone else pays. In the smoke the `spill 200 B` cell's p99 was 478 us on `B` against 153 and 155 us.

**H6**: the `plain` cell, by the same bar. `idle` is a description: the tick's CPU a second, no gate.

**Rounds**: five and the sampled one, last, in no median. 10 s windows after 2 s of ramp-up (C03: 5 s), 3 s an update cell.

**C03 is a cut**: 10 warehouses under a pool of 256 MiB and no cap on the system's page cache, each load on a fresh copy of the volume. The archive's C03
is 100 warehouses in 8 GiB.

---

**After run 1 of the update cells (`updates-1.json`), which was red, and before run 2.**

Run 1: `spill 200 B` on `B` read -4.2 % in throughput, p50 +1.6 % and p99 467 us against 136 us, all outside `A`'s spread. `plain` and `spill 3072 B` held.
The cause was the release step; the engine was changed (a superseded slot handed over unreleased, `heap-and-tuple.md` §3.4d; the tick cut finer). Four short tries of two to
four loads (`try-c1` to `try-c3`, and `parts.txt`) led there, and are not results. They read throughput above `A` and a p99 about 14 us over it, all of it in
the cell's first second: a page's first write after a mount logs the page's image, and the fills write old pages where growth writes new ones. That recurs at each checkpoint, so a cell
of 3 s from a fresh mount counts it five times too often, and one that left it out would hide it.

So in run 2 **the two `spill` cells run 16 s at the default `checkpoint_interval_ms`, 15,000: one whole checkpoint period, its first writes included, nothing left out**. `plain` stays at 3 s with no
checkpoint. Four rounds and the sampled one. The bar is the same, and run 1's length is run again beside it for the same build (`updates-3s`), reported with
it and **not** the gate: a p99 outside `A`'s spread is expected there, and said.

**C01 to C04** run once, on the changed engine, by the rule above.

---

**After the review, and before run 2.** The engine changed again on the review's word, for its bounds and not for a figure: a batch is 4,096 values, batches
wait their graces side by side, and slots not taken are taken back before any is handed over. `try-c1` to `try-c3` were made before that and say nothing of it. Rules, rounds and bar stand.

---

**After run 1 of C01 to C04 (`oltpc-1`), which was red in C02 and C04, and before run 2.** The update cells were green by then (`updates-2`).

Run 1: C04 on `B` read -6.0 % in throughput with new_order and payment outside at p50 and p99; C02's payment p50 +2.9 %, outside. C01 and C03 held.
C04's loads stood in two groups, and `A2`'s last was in the slow one too, a read-only transaction's p50 rising with it. Looked into (`diag1`, three loads
an arm, 10 s of idle before each, C04 and C02): the same engine with `varheap_reuse` off, on, and on with the change below read alike, and no slow group appeared. Two causes are
read from it, neither proved: a load that began on the heels of the last met the drive still busy (C04 reads 450 MB cold), which the rotation did not spread evenly; and the
1 ms tick ran for a workload that moves some 30 values a second. **The engine was changed for the second**: 1 ms ticks only while 32 values or more move between two.

Run 2, on that engine (`server-D`): C01, C02 and C04, five rounds and the sampled one, **10 s of idle before every load of every arm**, the bar the same. And the update cells again as
in `updates-2`, since the tick is theirs (`updates-4`). C03 is not run again: its spread, 1,554 to 7,235 tps on `A`, shows nothing under a factor of two. Run 2 is the gate; run 1 is reported beside it.

---

**After run 2 (`oltpc-2`), which was red in one figure of 27, and before run 3.** The update cells were green (`updates-4`).

Run 2: C02's order_status p50 on `B` 413 us at the median, `A`'s largest load 412, p 0.0088. Looked into (`c02.py`, the same figure by load in every run that holds it): `oltpc-1`, on
`server-C`, read B 402 against A 406 and A2 400; `diag1`, two unsampled loads an arm, read `server-D` 398, `server-C` 404 and the key off 403. So the direction is not repeated, and `A`'s own loads reach 420. That is no
cause, and it is not a pass. What the bar does by itself: where nothing differs, the median of five loads lies beyond all ten of `A`'s on the losing side in 10 of 455 orders, 2.2 % a figure,
so 27 figures read about 0.6 red by chance (taken as independent, which they are not).

Run 3, C02 alone, the closing engine, **ten rounds and the sampled one**, 10 s of idle before every load, the nine figures. With twice the loads a median outside the spread says more and is less likely, so the
bar is made tighter, not looser. C02 is **red** where either holds, on the losing side:
1. any figure's median outside the spread of the 20 `A` and `A2` loads, as before; or
2. order_status p50, the figure under question, at a one-sided permutation p below 0.05.

Run 3 is the gate for C02 whatever it reads, and runs 1 and 2 are reported beside it. There is no run 4 on an unchanged engine: a red run 3 is a cost of the engine and is fixed or ends the run.
C01, C04 and the update cells keep `oltpc-2` and `updates-4` if the engine does not change before the close; if the review changes what a cell runs, they are run again with it.

---

**After the second review, before run 3, and no timed run between.** The engine changed once more (`server-E`): a release step keeps 0.1 ms for its values where the pages and the stage moves took more than
0.1 ms of its 0.2. A step whose moves are shorter runs as before. So:
- **C02's run 3 is made on `server-E`**, by the rule above.
- **The update cells run again on `server-E`** (`updates-5`), as `updates-4`, and are the gate in its place: they are the cells whose steps are busy.
- **C01 and C04 keep `oltpc-2`, on `server-D`.** They note 114 and 33 values a second, under two a step, and moving those is no part of 0.1 ms. Read, not measured.
