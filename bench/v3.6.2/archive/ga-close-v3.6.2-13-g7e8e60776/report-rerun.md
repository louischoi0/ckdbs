Median over the passes [min, max] (scenario 5: 6 passes; a row is a commit there):

| unit | dur | arm | passes | throughput | client p50 | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|---|---|---|
| S5_4 | strict | A | 6 | 585 [356, 854] rows/s | 1,967 [1,814, 2,563] us | 186,625 [129,637, 369,365] us | 391.9 [373.2, 575.6] us | 8,698 [8,537, 9,517] B | 6,490 [4,345, 10,901] us |
| S5_4 | strict | B | 6 | 765 [560, 812] rows/s | 1,893 [1,816, 2,074] us | 143,118 [125,051, 262,731] us | 385.1 [378.9, 396.0] us | 6,492 [6,358, 6,761] B | 5,360 [4,803, 6,969] us |

The client's latency a statement (scenario 5: a transaction), the median over the passes of each quantile:

| unit | dur | arm | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| S5_4 | strict | A | 54 us | 1,002 us | 1,967 us | 33,734 us | 186,625 us | 1,948,506 us |
| S5_4 | strict | B | 54 us | 1,005 us | 1,893 us | 23,166 us | 143,118 us | 956,509 us |

`B` / `A` a pass, paired (each pass runs the two arms back to back; the order alternates by pass):

| unit | dur | throughput | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|
| S5_4 | strict | 0.946, 1.045, 1.251, 1.369, 1.575, 1.075 (median 1.163) | 1.068, 0.928, 0.768, 0.692, 0.711, 0.886 (median 0.827) | 1.020, 0.658, 0.997, 0.980, 0.913, 0.999 (median 0.988) | 0.750, 0.765, 0.726, 0.731, 0.706, 0.779 (median 0.740) | 1.166, 0.988, 0.859, 0.797, 0.639, 0.895 (median 0.877) |

`commit.wal_flush` over the passes summed: waits, total time, the quantiles (us, the log2 bucket's upper
bound), and the rolls and roll-blocked waits (count, us) a pass:

| unit | dur | arm | waits | total | mean | p50 | p95 | p99 | rolls a pass | roll-blocked a pass |
|---|---|---|---|---|---|---|---|---|---|---|
| S5_4 | strict | A | 69,289 | 428.9 s | 6,189 us | 512 us | 16,384 us | 131,072 us | 3, 2, 2, 2, 1, 2 | 8 (34,674), 4 (2,853), 4 (8,538), 5 (19,309), 2 (7,505), 4 (3,046) |
| S5_4 | strict | B | 79,977 | 446.4 s | 5,582 us | 512 us | 16,384 us | 131,072 us | 2, 2, 2, 2, 2, 2 | 6 (94,661), 6 (53,876), 3 (10,917), 4 (41,021), 3 (5,605), 5 (41,606) |

Arm B's row records and undo appends, the passes summed (`wal_packed_row_*`, `wal_row_*`):

| unit | dur | rows | log | packed records | packed bytes | logged as the row kind | their share of the log | a packed record |
|---|---|---|---|---|---|---|---|---|
| S5_4 | strict | 86,743 | 564,830,400 B | 3,386,114 | 275,296,920 B | 0 (0 B) | 48.7 % | 81.3 B |

The log by class, bytes a row, the passes pooled (arm A has no row tally: its row records are its
untallied remainder less arm B's, which is every record that is neither a row's, a split nor an image):

| unit | dur | arm | the whole log | row records and undo appends | splits | page images | everything else |
|---|---|---|---|---|---|---|---|
| S5_4 | strict | A | 8,730 B | 5,254 B (read) | 1,153 B | 1,871 B | 452 B (taken as B's) |
| S5_4 | strict | B | 6,512 B | 3,174 B | 1,169 B | 1,717 B | 452 B |

The host's 1-min load at each run's start, by pass (`builders`, the compilers and `ctest`s running, in
parentheses where not 0):

| cell | dur | arm | load a pass |
|---|---|---|---|
| S5_4 | strict | A | 3.37, 4.03, 4.09, 4.16, 4.22, 4.41 |
| S5_4 | strict | B | 3.55, 4.08, 4.55, 4.37, 4.11, 4.50 |

Waits (ASH, 10 Hz, the unit's measured window), each unit's last pass: samples, the shares by class, the
five largest events, and the samples by core where there is more than one:
- S5_4 strict A (pass 6 of 6): 1570 samples; by class Commit 60 %, Application 36 %, CPU 2 %, System I/O 2 %; commit.wal_flush (Commit) 750, app.lock_wait (Application) 563, commit.ceiling_wait (Commit) 196, cpu.on_cpu (CPU) 37, sysio.wal_write (System I/O) 22
  - by core: core 0: 364 (commit.wal_flush 186, app.lock_wait 139, commit.ceiling_wait 29); core 1: 423 (commit.wal_flush 189, app.lock_wait 122, commit.ceiling_wait 82); core 2: 392 (commit.wal_flush 196, app.lock_wait 151, commit.ceiling_wait 32); core 3: 391 (commit.wal_flush 179, app.lock_wait 151, commit.ceiling_wait 53)
- S5_4 strict B (pass 6 of 6): 1580 samples; by class Commit 62 %, Application 34 %, CPU 2 %, System I/O 2 %; commit.wal_flush (Commit) 734, app.lock_wait (Application) 536, commit.ceiling_wait (Commit) 248, cpu.on_cpu (CPU) 37, sysio.wal_write (System I/O) 24
  - by core: core 0: 404 (commit.wal_flush 189, app.lock_wait 130, commit.ceiling_wait 68); core 1: 536 (commit.wal_flush 262, app.lock_wait 187, commit.ceiling_wait 73); core 2: 357 (commit.wal_flush 163, app.lock_wait 123, commit.ceiling_wait 52); core 3: 283 (commit.wal_flush 120, app.lock_wait 96, commit.ceiling_wait 55)
