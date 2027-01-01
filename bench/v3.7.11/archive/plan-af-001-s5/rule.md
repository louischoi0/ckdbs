# The rule of PLAN-AF-001-S5's runs, written before any timed run

`A`: `d71c6cf4c`, the commit the milestone was cut from; `A2` the same file, the noise floor. `B`: the closing tree's engine. All release with frame pointers. No superblock moved, so they open copies of one volume.

**Method**: `DEV-TMPFS`, the log on tmpfs, the data file on the host's NVMe. CLA's proposal, adopted under auto gate (runner run 1798829283313), not the operator's. No sync cost is read.

**The archive** (`db-perf-archive` at `0c0af0b`) holds no build between `v3.7.6` and this one, no search by distance and no neighbour beside an OLTP mix, so nothing here measures an item it holds; its figures are of another method and are set beside none of these.

**1. `overhead`** (H5): a statement with no distance pays nothing. The drivers of the last three closes, unchanged.
- `oltpc` (`tools/vheap_aa_001_close.py`): C01, C02, C04 at a pool that holds them, five rounds and a sampled one; C03 cut to 256 MiB, three and a sampled one, since it has resolved nothing at five (TYPE-AC-001's close: 2,598 to 6,671 tps on one binary). Four cores, templates `mixed`, 10 s after the ramp-up, 10 s of idle before each load.
- `keys` (`tools/key_ab_001_close.py`): one core, 16 sessions, 1 s a cell, five rounds and a sampled one; `int` and `emb` are read, `bnd` is declared differently on the two arms by that driver and read by nobody.
- **The bar**: red where `B`'s median lies outside the spread of all `A` and `A2` loads on the losing side, in throughput or a type's p50 or p99, Delivery left out. By chance alone about 2 % of the figures read red at five rounds. A red cell is run again alone, ten rounds, by the same bar, and that run is the gate. Red twice is a cost: found and fixed, or it ends the run.

**2. `count`** (Q7): the largest count of rows under 1, 5 and 10 ms at p99, resident and cold, at 384, 768 and 1,536 dimensions; one core, one session, nobody beside it. Two timed rounds, one under ASH. A count is **under** a bar where its p99 is, in both rounds, and so is every smaller count's of the grid; the grid's next count is given beside it. No bar is set and nothing is red.

**3. `stream`**: C02 beside a session that asks for the 10 nearest of 1,000 resident rows at 768 dimensions 200 times a second, on `B` and on `A`, whose query layer answers it; the same with no pause on `B`; and C02 alone on `B`. Three timed rounds, one under ASH. Read as throughput, p50 and p99 of each transaction type, described against the spread of `B none`. No bar: what a search costs its neighbours is a figure, and only `B` worse than `A` on the losing side of `A`'s spread, in throughput or a type's p50 or p99, at 200 a second would be a regression of this milestone.

**4. `place`**: the manual advises `IN ROW` for a table searched by distance, on a factor read before S4 (5.8 to 7.5 cold, 1.13 warm, 100 scattered rows). TYPE-AC-001-S4's own driver and cells, `search` alone, warm and cold, 128 and 384 dimensions, on `B`, two rounds and a sampled one. The manual then says what this reads.

**What an approximate index would be judged by** is read from 2 and from S3's and S4's files: the count a bar reaches, the microseconds a further row costs, and what a search costs its core.

**What the smokes showed before this** (one round, `8ca3b10ab`): 768 dimensions, 700, 4,000 and 10,000 resident rows and 10, 130 and 290 cold under 1, 5 and 10 ms; C02 13,025 tps alone, 11,627 beside 200 searches a second on `B` and 10,366 on `A`, 10,333 beside 598 a second.

**Cuts**: C03's rounds; no search in the other scenarios; no stream of cold searches.

## Added after `stream-1` was read and before `stream-2` was run

`stream-1` is **red by 3's letter in one figure of nine**: Payment's p50 beside 200 searches a second is 1,067 µs on `B` (1,056 to 1,088) against 978 on `A` (951 to 993). Throughput is 10.7 % higher on `B`, and the other p50s and every p99 lower.
`B none`, with no search at all, reads 1,012 (987 to 1,024) and is outside `A`'s spread too. The hypothesis: C02's sixteen terminals queue for one warehouse's row, and a mix that moves faster has Payment queue longer at its middle, so the figure reads the lock and not the search.

**`stream-2`**: the same two arms and `B none` at ten warehouses, C01's, where that queue is a tenth; three rounds and a sampled one; the pool 458,752 frames. **The hypothesis is held** where `B`'s Payment p50 beside the searches is at or below the high end of `A`'s spread, with no other figure of the nine outside it on the losing side. Otherwise the search of `B` costs Payment something `A`'s does not, and the stage stops until it is found.

## Added after `keys-1` was read and before `placed` was run

`keys-1` is **red** in 18 of `int`'s and `emb`'s 30 figures, a throughput loss of 1.2 to 4.5 % in text, range, update and the two-column read. `insn` then counted what an operation runs (`perf stat`, user instructions, three rounds, four binaries): an `int64` key's update runs 0.07 % more instructions on `B` and 2.9 % more cycles; the build before TYPE-AC-001 (`5f951b832`) runs 2.6 % **fewer** than `A` and takes 3.2 % more cycles.
So a good part of the loss is where the linker put the functions, and the ten-round re-run of the same two files would read the same placement again. Reads do run more: 0.3 to 1.0 % of their user instructions.

**`placed`, the second run the rule asks for, and the gate**: both commits' objects linked in ten random orders each (`relink.py`), the seeds shared, no flag changed; `int` and `emb`, the five cells, 1 s, one server lifetime an order, `A` and `B` alternating and the first of each pair changing. **The same bar**: a figure is red where `B`'s median lies outside the spread of `A`'s ten on the losing side. Beside it, since orders widen a spread, the difference of the means with its one-sided permutation p: **p under 0.01 with a loss of 1 % or more in throughput is a cost too**, to be found and fixed. A loss under 1 % is stated.

## Added after `placed-1`, and after `oltpc-2`

`placed-1` named one cost by the rule: an `int64` key's read sent as text, -1.14 % at p 0.0016. Found in the select list, whose item had grown by an alias and a call, moved as the list grew; two `reserve`s (`Parser::ParseSelectList`, `ProjectColumns`) took its instructions back to `A`'s (63,865 against 63,785, from 64,759). `placed-2` is the same run on the fixed tree and is the gate for `keys`. `count`, `stream` and `place` ran before the fix, on `8ca3b10ab`.

`oltpc-2` (the fixed tree, `server-fix1`; `oltpc-1` was stopped before its first load ended) is red in two figures of 27: Payment's p50 on C02, 1,016 µs over `A`'s highest 1,010, and on C04, 75 over 74, a figure read in whole microseconds. **The second run, `placed-oltpc`, is the gate for both**: C02 and C04 alone, ten rounds, each round's two files linked in an order of its own as in `placed`, no idle before a load. The same bar, and the same second test on throughput.

## Added after `placed-oltpc` and before `placed-c02`

`placed-oltpc` clears both Payment figures and reads another of C02's red: order_status p99, 1,351 µs over 1,341, means +3.1 %, p 0.043. This file says a red **cell** is run again and that red twice is a cost, and C02 is red twice, on two figures. That each was red once is a reading and not what was written, so the figure is read a third time.

**`placed-c02`**: C02 alone, ten rounds over ten **new** link orders (`--seed 2000`), everything else as before. The closing build passes where order_status p99 is inside `A`'s spread there **and** its one-sided p over the two runs' twenty orders together is 0.01 or more. Otherwise it is a cost of the engine, to be found and fixed, or it ends the run. Whatever else of the nine reads red there is reported with its own two earlier readings.
