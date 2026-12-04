Median over the passes [min, max] (scenario 5: 4 passes; a row is a commit there):

| unit | dur | arm | passes | throughput | client p50 | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|---|---|---|
| S5_4 | group | A | 4 | 188 [187, 191] rows/s | 34,600 [33,418, 35,165] us | 146,723 [137,350, 150,539] us | 7,589.9 [7,326.1, 7,711.4] us | 8,249 [8,152, 8,416] B | 1,440 [1,367, 1,525] us |
| S5_4 | group | B | 4 | 183 [180, 184] rows/s | 35,743 [34,508, 36,678] us | 145,915 [137,283, 152,053] us | 7,799.9 [7,727.6, 7,826.9] us | 7,893 [7,878, 7,913] B | 1,504 [1,494, 1,508] us |

The client's latency a statement (scenario 5: a transaction), the median over the passes of each quantile:

| unit | dur | arm | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| S5_4 | group | A | 2,331 us | 13,514 us | 34,600 us | 101,371 us | 146,723 us | 240,313 us |
| S5_4 | group | B | 2,328 us | 13,900 us | 35,743 us | 103,686 us | 145,915 us | 272,977 us |

`B` / `A` a pass, paired (each pass runs the two arms back to back; the order alternates by pass):

| unit | dur | throughput | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|
| S5_4 | group | 0.986, 0.956, 0.985, 0.957 (median 0.971) | 0.950, 1.000, 1.013, 1.038 (median 1.006) | 1.009, 1.067, 1.009, 1.041 (median 1.025) | 0.951, 0.963, 0.940, 0.966 (median 0.957) | 0.988, 1.099, 1.033, 1.052 (median 1.042) |

`commit.wal_flush` over the passes summed: waits, total time, the quantiles (us, the log2 bucket's upper
bound), and the rolls and roll-blocked waits (count, us) a pass:

| unit | dur | arm | waits | total | mean | p50 | p95 | p99 | rolls a pass | roll-blocked a pass |
|---|---|---|---|---|---|---|---|---|---|---|
| S5_4 | group | A | 14,267 | 20.6 s | 1,442 us | 2,048 us | 4,096 us | 8,192 us | 1, 0, 1, 1 | 2 (10,766), 0 (0), 3 (18,062), 2 (12,572) |
| S5_4 | group | B | 13,867 | 20.8 s | 1,503 us | 2,048 us | 4,096 us | 8,192 us | 1, 1, 1, 1 | 3 (14,949), 3 (18,029), 2 (12,317), 2 (14,657) |

Arm B's row records and undo appends, the passes summed (`wal_packed_row_*`, `wal_row_*`):

| unit | dur | rows | log | packed records | packed bytes | logged as the row kind | their share of the log | a packed record |
|---|---|---|---|---|---|---|---|---|
| S5_4 | group | 15,089 | 119,117,136 B | 424,945 | 39,305,368 B | 0 (0 B) | 33.0 % | 92.5 B |

The log by class, bytes a row, the passes pooled (arm A has no row tally: its row records are its
untallied remainder less arm B's, which is every record that is neither a row's, a split nor an image):

| unit | dur | arm | the whole log | row records and undo appends | splits | page images | everything else |
|---|---|---|---|---|---|---|---|
| S5_4 | group | A | 8,265 B | 3,165 B (read) | 1,073 B | 3,626 B | 402 B (taken as B's) |
| S5_4 | group | B | 7,894 B | 2,605 B | 1,072 B | 3,815 B | 402 B |

The host's 1-min load at each run's start, by pass (`builders`, the compilers and `ctest`s running, in
parentheses where not 0):

| cell | dur | arm | load a pass |
|---|---|---|---|
| S5_4 | group | A | 0.12, 0.12, 0.12, 0.12 |
| S5_4 | group | B | 0.12, 0.12, 0.12, 0.12 |

Waits (ASH, 10 Hz, the unit's measured window), each unit's last pass: samples, the shares by class, the
five largest events, and the samples by core where there is more than one:
- S5_4 group A (pass 4 of 4): 1423 samples; by class CPU 75 %, Application 20 %, Commit 4 %, System I/O 0 %; cpu.on_cpu (CPU) 1073, app.lock_wait (Application) 288, commit.wal_flush (Commit) 60, sysio.checkpoint (System I/O) 2
  - by core: core 0: 347 (cpu.on_cpu 280, app.lock_wait 56, commit.wal_flush 11); core 1: 382 (cpu.on_cpu 266, app.lock_wait 95, commit.wal_flush 20); core 2: 317 (cpu.on_cpu 234, app.lock_wait 69, commit.wal_flush 13); core 3: 377 (cpu.on_cpu 293, app.lock_wait 68, commit.wal_flush 16)
- S5_4 group B (pass 4 of 4): 1410 samples; by class CPU 73 %, Application 24 %, Commit 3 %, System I/O 0 %; cpu.on_cpu (CPU) 1024, app.lock_wait (Application) 333, commit.wal_flush (Commit) 48, sysio.checkpoint (System I/O) 4, sysio.wal_write (System I/O) 1
  - by core: core 0: 373 (cpu.on_cpu 282, app.lock_wait 75, commit.wal_flush 14); core 1: 312 (cpu.on_cpu 225, app.lock_wait 75, commit.wal_flush 11); core 2: 382 (cpu.on_cpu 264, app.lock_wait 103, commit.wal_flush 14); core 3: 343 (cpu.on_cpu 253, app.lock_wait 80, commit.wal_flush 9)
