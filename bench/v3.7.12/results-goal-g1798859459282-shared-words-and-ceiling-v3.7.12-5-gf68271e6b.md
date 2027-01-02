# Goal run G1798859459282: shared writes and the transaction-id ceiling, `v3.7.12` against `v3.7.12-5-gf68271e6b`

**At 8 cores a point read over one relation is +18.1 % with the layout and
+20.6 % without it, an update +15.6 % with every change, and an insert +4.8 %
without the layout, in statements a second. Reads were not repeated with the
ceiling change in. No repetition of the new arms had a
ceiling stall; 6 of 16 update repetitions of the old ceiling did, 0.18 s to
1.52 s each.** [measured]

## Stamp

| | |
|---|---|
| **Written** | 2027-01-02, by CLA, worktree `goal-1798804801506-r2` |
| **base** | `08b0c1efe`, `v3.7.12` |
| **armA** | `f618e96ee`: four shared writes removed from a statement's path |
| **armB** | `7ee54bbca`: armA and the cache-line layout |
| **armC** | `e38fe66d8` with the layout reversed: armA, `storage::BufferPool` removed, the ceiling raised in memory |
| **armD** | `e38fe66d8`: armC and the layout. Its server sources are the branch's; `f68271e6b` above it changes the simulator, tests and documents only |
| **Method** | `DEV-TMPFS`: the log on `/dev/shm`. The data file is on the host's NVMe (`nvme0n1`, Sandisk Optimus 5100 500GB, XFS), which another session's suites were loading. Nothing here is durability |
| **Load** | closed loop over KWP, prepared statements, autocommit, `relaxed`, 8 connections a core, 8 statements in flight each, 50,000 rows; one relation for all connections, or one of 5,000 rows each where the cell says so. 3 s a repetition |
| **Host** | Intel Core Ultra 7 270K Plus; the server is not pinned by the harness beyond its own cores; load average about 5 at the cells' starts |
| **Config** | `checkpoint_interval_ms = 600000`: no cadence checkpoint inside a cell |
| **Order** | arms interleaved and reversed each repetition |
| **Lock** | every cell ran under `mlock measure`; the runs waited for the lock |
| **Harness** | `AUDIT/AUDIT_002_20270102_1415/measure/` (`load.cpp`, `cells.py`) |
| **Raw** | `~/bench-runs/audit-002/t1.*`, `t2.*`, `t3.*`, outside the tree |
| **Not collected** | ASH waits for the last repetition (`bench/README.md`); p0 and p25; C01 to C04; PostgreSQL |

## Result

Median statements a second, [lowest to highest repetition], p50 and p99 in
microseconds of the median repetition.

| Cell | Cores | Arm | Reps | Statements/s | Against base | p50 (us) | p99 (us) |
|---|---|---|---|---|---|---|---|
| point read, one relation | 8 | base | 3 | 928,572 [921,040 to 945,935] | | 489 | 1,534 |
| | 8 | armA | 3 | 1,119,819 [1,106,646 to 1,150,401] | +20.6 % | 445 | 1,369 |
| | 8 | armB | 3 | 1,096,879 [1,085,773 to 1,141,913] | +18.1 % | 366 | 1,130 |
| | 4 | base | 3 | 703,255 [695,547 to 705,849] | | 242 | 652 |
| | 4 | armA | 3 | 721,776 [721,487 to 722,545] | +2.6 % | 308 | 586 |
| | 4 | armB | 3 | 714,518 [711,168 to 717,881] | +1.6 % | 319 | 556 |
| point read, a relation a session | 8 | base | 3 | 1,322,297 [1,316,228 to 1,322,632] | | 336 | 1,317 |
| | 8 | armA | 3 | 1,432,600 [1,426,955 to 1,438,360] | +8.3 % | 391 | 1,129 |
| | 8 | armB | 3 | 1,438,779 [1,433,587 to 1,453,019] | +8.8 % | 364 | 492 |
| update, one relation | 8 | base | 4 | 573,499 [505,128 to 577,189] | | 907 | 2,180 |
| | 8 | armA | 4 | 646,628 [544,019 to 648,928] | +12.8 % | 762 | 1,937 |
| | 8 | armC | 4 | 647,140 [637,663 to 647,684] | +12.8 % | 774 | 1,960 |
| | 8 | armD | 4 | 663,030 [650,809 to 663,200] | +15.6 % | 790 | 1,998 |
| | 4 | base | 4 | 469,466 [362,976 to 472,417] | | 533 | 773 |
| | 4 | armA | 4 | 489,393 [418,984 to 489,738] | +4.2 % | 543 | 747 |
| | 4 | armC | 4 | 491,857 [486,338 to 493,336] | +4.8 % | 511 | 731 |
| | 4 | armD | 4 | 497,222 [487,975 to 498,234] | +5.9 % | 412 | 853 |
| insert, one relation | 8 | base | 3 | 409,664 [404,763 to 409,910] | | 1,241 | 2,542 |
| | 8 | armC | 3 | 429,457 [429,189 to 432,086] | +4.8 % | 1,126 | 2,337 |

The median of four repetitions is the upper of the middle two.

## What the ceiling change moves

It does not move the median; it removes the stall. `contention_carve_longest_us`
was non-zero in these repetitions and no other update repetition:

| Arm | Cores | Longest carve (s) | Statements/s of that repetition | The arm's best |
|---|---|---|---|---|
| base | 8 | 0.208 | 505,128 | 577,189 |
| armA | 8 | 1.323 | 544,019 | 648,928 |
| base | 4 | 1.187 | 417,953 | 472,417 |
| base | 4 | 1.517 | 362,976 | 472,417 |
| armA | 4 | 1.277 | 418,984 | 489,738 |
| armA | 4 | 0.184 | 489,738 | 489,738 |

Worst repetition at 4 cores: base 362,976, armC 486,338 (+34 %). An earlier
batch (t2), taken while the drive was saturated, had carves of 1.0 s to 6.8 s
and repetitions that completed no statement; its update cells are not read.
The size of a stall is the data file's sync, so it is this host's state; that
a stall exists is the engine's.

## What the layout moves

Updates at 8 cores +2.5 % (armD against armC, ranges disjoint). Every other
cell's ranges overlap; on reads over one relation its median is 2.1 % below
armA at 8 cores and 1.0 % below at 4. It is kept on the one cell.

## Scaling at `08b0c1efe` (single repetitions)

| Cores | Point read, one relation (statements/s) | Point read, a relation a session (statements/s) |
|---|---|---|
| 1 | 213,632 | 212,232 |
| 2 | 375,761 | 376,898 |
| 4 | 703,321 | 720,003 |
| 8 | 941,423 (4.4x) | 1,312,391 (6.2x) |

The gap between the two columns at 8 cores is the cost of sharing one
relation: 28 %. In the t2 batch it is 30 % at base, 22 % with armA and 24 %
with armB.
