Median over the passes [min, max] (scenario 5: 4 passes; a row is a commit there):

| unit | dur | arm | passes | throughput | client p50 | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|---|---|---|
| W64 insert | group | A | 4 | 1,489 [1,429, 1,561] rows/s | 2,476 [2,386, 2,553] us | 6,924 [6,277, 7,335] us | 330.8 [321.0, 335.5] us | 305 [305, 305] B | 494 [477, 517] us |
| W64 insert | group | B | 4 | 1,473 [1,462, 1,506] rows/s | 2,504 [2,439, 2,517] us | 6,999 [6,525, 7,232] us | 332.5 [330.0, 337.5] us | 305 [304, 305] B | 500 [495, 507] us |
| W64 update | group | A | 4 | 1,642 [1,545, 1,679] rows/s | 2,184 [2,148, 2,227] us | 7,312 [6,801, 8,178] us | 342.2 [339.5, 344.5] us | 263 [263, 263] B | 567 [558, 620] us |
| W64 update | group | B | 4 | 1,727 [1,688, 1,731] rows/s | 2,100 [2,092, 2,154] us | 6,861 [6,327, 6,929] us | 334.2 [331.5, 339.0] us | 209 [208, 209] B | 545 [542, 556] us |

The client's latency a statement (scenario 5: a transaction), the median over the passes of each quantile:

| unit | dur | arm | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| W64 insert | group | A | 886 us | 2,090 us | 2,476 us | 4,040 us | 6,924 us | 16,669 us |
| W64 insert | group | B | 862 us | 2,116 us | 2,504 us | 4,126 us | 6,999 us | 21,564 us |
| W64 update | group | A | 852 us | 1,857 us | 2,184 us | 3,909 us | 7,312 us | 15,556 us |
| W64 update | group | B | 834 us | 1,793 us | 2,100 us | 3,638 us | 6,861 us | 17,414 us |

`B` / `A` a pass, paired (each pass runs the two arms back to back; the order alternates by pass):

| unit | dur | throughput | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|
| W64 insert | group | 0.950, 0.969, 0.995, 1.054 (median 0.982) | 1.040, 1.021, 1.030, 0.958 (median 1.026) | 1.033, 1.027, 1.002, 0.984 (median 1.014) | 1.001, 1.000, 1.002, 0.998 (median 1.001) | 1.046, 1.036, 1.008, 0.959 (median 1.022) |
| W64 update | group | 1.118, 1.038, 1.028, 1.045 (median 1.041) | 0.774, 0.954, 1.010, 0.931 (median 0.942) | 0.988, 0.962, 0.978, 0.985 (median 0.982) | 0.793, 0.791, 0.792, 0.792 (median 0.792) | 0.883, 0.969, 0.971, 0.969 (median 0.969) |

`commit.wal_flush` over the passes summed: waits, total time, the quantiles (us, the log2 bucket's upper
bound), and the rolls and roll-blocked waits (count, us) a pass:

| unit | dur | arm | waits | total | mean | p50 | p95 | p99 | rolls a pass | roll-blocked a pass |
|---|---|---|---|---|---|---|---|---|---|---|
| W64 insert | group | A | 80,000 | 39.6 s | 495 us | 512 us | 1,024 us | 2,048 us | 0, 0, 0, 0 | 0 (0), 0 (0), 0 (0), 0 (0) |
| W64 insert | group | B | 80,000 | 40.1 s | 501 us | 512 us | 1,024 us | 2,048 us | 0, 0, 0, 0 | 0 (0), 0 (0), 0 (0), 0 (0) |
| W64 update | group | A | 80,000 | 46.2 s | 578 us | 512 us | 1,024 us | 2,048 us | 0, 0, 0, 0 | 0 (0), 0 (0), 0 (0), 0 (0) |
| W64 update | group | B | 80,000 | 43.8 s | 547 us | 512 us | 1,024 us | 2,048 us | 0, 0, 0, 0 | 0 (0), 0 (0), 0 (0), 0 (0) |

Arm B's row records and undo appends, the passes summed (`wal_packed_row_*`, `wal_row_*`):

| unit | dur | rows | log | packed records | packed bytes | logged as the row kind | their share of the log | a packed record |
|---|---|---|---|---|---|---|---|---|
| W64 insert | group | 80,000 | 24,380,512 B | 178,071 | 11,196,728 B | 0 (0 B) | 45.9 % | 62.9 B |
| W64 update | group | 80,000 | 16,684,944 B | 80,000 | 8,319,728 B | 0 (0 B) | 49.9 % | 104.0 B |

The log by class, bytes a row, the passes pooled (arm A has no row tally: its row records are its
untallied remainder less arm B's, which is every record that is neither a row's, a split nor an image):

| unit | dur | arm | the whole log | row records and undo appends | splits | page images | everything else |
|---|---|---|---|---|---|---|---|
| W64 insert | group | A | 305 B | 140 B (read) | 98 B | 2 B | 65 B (taken as B's) |
| W64 insert | group | B | 305 B | 140 B | 98 B | 2 B | 65 B |
| W64 update | group | A | 263 B | 159 B (read) | 0 B | 39 B | 65 B (taken as B's) |
| W64 update | group | B | 209 B | 104 B | 0 B | 39 B | 65 B |

The host's 1-min load at each run's start, by pass (`builders`, the compilers and `ctest`s running, in
parentheses where not 0):

| cell | dur | arm | load a pass |
|---|---|---|---|
| W64 | group | A | 0.12, 0.12, 0.12, 0.12 |
| W64 | group | B | 0.12, 0.12, 0.12, 0.12 |

Waits (ASH, 10 Hz, the unit's measured window), each unit's last pass: samples, the shares by class, the
five largest events, and the samples by core where there is more than one:
- W64 insert group A (pass 4 of 4): 313 samples; by class CPU 50 %, Commit 50 %; cpu.on_cpu (CPU) 158, commit.wal_flush (Commit) 155
- W64 insert group B (pass 4 of 4): 298 samples; by class CPU 54 %, Commit 46 %; cpu.on_cpu (CPU) 161, commit.wal_flush (Commit) 137
- W64 update group A (pass 4 of 4): 380 samples; by class CPU 51 %, Commit 49 %; cpu.on_cpu (CPU) 195, commit.wal_flush (Commit) 185
- W64 update group B (pass 4 of 4): 383 samples; by class Commit 51 %, CPU 49 %; commit.wal_flush (Commit) 197, cpu.on_cpu (CPU) 186
