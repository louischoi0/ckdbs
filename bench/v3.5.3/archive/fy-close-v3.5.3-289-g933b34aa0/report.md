Median over 3 passes [min, max]:

| cell | dur | arm | throughput | client p99 ms | log a row | commit.wal_flush mean us | split a record |
|---|---|---|---|---|---|---|---|
| IB | group | off | 0.109 [0.065, 0.110] | - | 121 [121, 121] | 39,798 [629, 45,719] | 24,671 [24,671, 24,671] |
| IB | group | pack | 0.081 [0.065, 0.183] | - | 81 [81, 81] | 17,561 [589, 119,425] | 9,453 [9,453, 9,453] |
| AI | group | off | 62,921 [49,197, 71,523] | 13.96 [13.86, 14.17] | 533 [532, 534] | 868 [769, 1,034] | 24,661 [24,659, 24,667] |
| AI | group | pack | 65,929 [35,775, 71,301] | 14.01 [13.95, 16.46] | 409 [405, 409] | 836 [739, 1,576] | 4,417 [3,906, 4,552] |
| AI | strict | off | 28,034 [13,588, 38,282] | 16.58 [16.08, 50.03] | 530 [526, 538] | 523 [381, 1,122] | 24,675 [24,665, 24,714] |
| AI | strict | pack | 36,824 [5,220, 37,396] | 16.04 [14.56, 290.85] | 359 [355, 359] | 396 [390, 2,858] | 4,188 [3,462, 4,199] |
| RI | group | off | 71,850 [24,515, 76,723] | 13.96 [13.83, 16.97] | 467 [463, 468] | 744 [710, 2,331] | 24,653 [24,652, 24,678] |
| RI | group | pack | 63,453 [37,873, 91,107] | 14.22 [11.37, 14.33] | 320 [299, 321] | 819 [590, 1,489] | 7,157 [6,215, 7,712] |
| RI | strict | off | 40,310 [37,025, 46,054] | 13.21 [12.74, 16.48] | 464 [454, 470] | 352 [315, 393] | 24,663 [24,662, 24,666] |
| RI | strict | pack | 42,070 [37,771, 46,096] | 13.07 [12.99, 16.08] | 311 [311, 313] | 342 [314, 385] | 6,332 [6,229, 6,493] |
| WR | group | off | 67,171 [42,742, 87,225] | 13.87 [11.33, 15.90] | 1,382 [1,380, 1,382] | 762 [548, 1,207] | 24,663 [24,660, 24,670] |
| WR | group | pack | 83,442 [25,806, 110,293] | 11.42 [11.16, 21.82] | 913 [901, 914] | 541 [416, 2,224] | 10,193 [9,790, 10,218] |
| WR | strict | off | 44,913 [24,066, 57,535] | 12.80 [12.22, 13.91] | 1,621 [1,620, 1,656] | 322 [249, 610] | 24,665 [24,661, 24,678] |
| WR | strict | pack | 45,515 [43,781, 75,253] | 12.65 [11.16, 13.01] | 977 [965, 980] | 317 [188, 330] | 10,110 [10,019, 10,158] |
| S5_1 | group | off | 28,239 [9,027, 36,954] | - | 10,821 [10,620, 11,811] | 3,976 [2,415, 14,088] | 23,110 [23,086, 23,123] |
| S5_1 | group | pack | 29,596 [23,984, 38,109] | - | 7,941 [7,749, 8,092] | 3,501 [2,311, 4,823] | 6,891 [6,881, 6,989] |
| S5_1 | strict | off | 30,151 [11,820, 31,026] | - | 10,732 [10,675, 11,387] | 432 [413, 1,516] | 23,115 [23,094, 23,175] |
| S5_1 | strict | pack | 29,002 [13,192, 32,565] | - | 7,891 [7,808, 8,324] | 458 [378, 1,339] | 6,888 [6,720, 6,905] |
| S5_4 | group | off | 45,774 [27,008, 55,370] | - | 10,975 [10,872, 11,219] | 2,768 [2,131, 5,247] | 23,270 [23,260, 23,282] |
| S5_4 | group | pack | 48,481 [31,401, 51,091] | - | 8,115 [8,097, 8,331] | 2,554 [2,400, 4,246] | 7,028 [6,912, 7,050] |
| S5_4 | strict | off | 13,956 [9,535, 39,785] | - | 11,386 [10,864, 11,408] | 5,736 [1,993, 8,420] | 23,268 [23,248, 23,323] |
| S5_4 | strict | pack | 18,500 [13,205, 37,336] | - | 8,494 [8,096, 8,538] | 4,878 [2,147, 6,057] | 6,954 [6,802, 6,974] |

`pack` / `off` a pass (each pass interleaves the two arms; IB's throughput is its time):

| cell | dur | throughput | client p99 | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|
| IB | group | 1.006, 1.662, 0.740 (median 1.006) | - | 0.669, 0.669, 0.669 (median 0.669) | 0.936, 2.612, 0.441 (median 0.936) |
| AI | group | 0.922, 1.133, 0.727 (median 0.922) | 1.011, 0.999, 1.162 (median 1.011) | 0.767, 0.766, 0.761 (median 0.766) | 1.087, 0.852, 1.525 (median 1.087) |
| AI | strict | 1.314, 0.977, 0.384 (median 0.977) | 0.878, 0.997, 5.813 (median 0.997) | 0.677, 0.668, 0.676 (median 0.676) | 0.757, 1.022, 2.547 (median 1.022) |
| RI | group | 0.883, 1.187, 1.545 (median 1.187) | 1.026, 0.822, 0.838 (median 0.838) | 0.686, 0.691, 0.640 (median 0.686) | 1.101, 0.830, 0.639 (median 0.830) |
| RI | strict | 1.044, 1.001, 1.020 (median 1.020) | 0.983, 1.026, 0.975 (median 0.983) | 0.665, 0.684, 0.669 (median 0.669) | 0.972, 0.999, 0.980 (median 0.980) |
| WR | group | 1.242, 1.264, 0.604 (median 1.242) | 0.824, 0.984, 1.373 (median 0.984) | 0.662, 0.661, 0.652 (median 0.661) | 0.710, 0.759, 1.843 (median 0.759) |
| WR | strict | 1.013, 1.308, 1.819 (median 1.308) | 0.988, 0.913, 0.935 (median 0.935) | 0.603, 0.592, 0.596 (median 0.596) | 0.986, 0.753, 0.541 (median 0.753) |
| S5_1 | group | 1.048, 2.657, 1.031 (median 1.048) | - | 0.734, 0.685, 0.730 (median 0.730) | 0.881, 0.342, 0.957 (median 0.881) |
| S5_1 | strict | 1.050, 2.454, 0.438 (median 1.050) | - | 0.731, 0.693, 0.776 (median 0.731) | 0.917, 0.302, 3.102 (median 0.917) |
| S5_4 | group | 0.923, 1.059, 1.163 (median 1.059) | - | 0.746, 0.738, 0.743 (median 0.743) | 1.126, 0.923, 0.809 (median 0.923) |
| S5_4 | strict | 0.938, 1.326, 1.385 (median 1.326) | - | 0.745, 0.745, 0.750 (median 0.745) | 1.078, 0.850, 0.719 (median 0.850) |

`commit.wal_flush` quantiles over the passes' summed histogram (us, log2 bucket's upper bound),
and the roll-blocked waits (count, us) a pass:

| cell | dur | arm | p50 | p95 | p99 | roll-blocked a pass |
|---|---|---|---|---|---|---|
| IB | group | off | 65536 | 65536 | 65536 | 0 (0), 0 (0), 0 (0) |
| IB | group | pack | 32768 | 131072 | 131072 | 0 (0), 0 (0), 0 (0) |
| AI | group | off | 256 | 4096 | 16384 | 0 (0), 0 (0), 0 (0) |
| AI | group | pack | 256 | 4096 | 16384 | 0 (0), 0 (0), 0 (0) |
| AI | strict | off | 128 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| AI | strict | pack | 128 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| RI | group | off | 256 | 4096 | 16384 | 0 (0), 0 (0), 0 (0) |
| RI | group | pack | 256 | 4096 | 16384 | 0 (0), 0 (0), 0 (0) |
| RI | strict | off | 128 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| RI | strict | pack | 128 | 512 | 16384 | 0 (0), 0 (0), 0 (0) |
| WR | group | off | 256 | 2048 | 16384 | 0 (0), 0 (0), 0 (0) |
| WR | group | pack | 256 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| WR | strict | off | 128 | 512 | 16384 | 0 (0), 0 (0), 0 (0) |
| WR | strict | pack | 128 | 512 | 4096 | 0 (0), 0 (0), 0 (0) |
| S5_1 | group | off | 256 | 16384 | 65536 | 0 (0), 0 (0), 0 (0) |
| S5_1 | group | pack | 256 | 16384 | 32768 | 0 (0), 0 (0), 0 (0) |
| S5_1 | strict | off | 256 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| S5_1 | strict | pack | 128 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| S5_4 | group | off | 256 | 16384 | 32768 | 23 (90,159), 19 (52,104), 11 (301,214) |
| S5_4 | group | pack | 256 | 16384 | 32768 | 18 (50,432), 17 (49,775), 11 (1,671,189) |
| S5_4 | strict | off | 256 | 16384 | 65536 | 17 (14,148), 4 (22,915), 2 (31,759) |
| S5_4 | strict | pack | 256 | 16384 | 32768 | 10 (106,287), 7 (44,654), 4 (2,432) |

Waits, the last pass (ASH, 10 Hz, the cell's measured window):
- IB group off: 1 samples; commit.wal_flush (Commit) 1
- IB group pack: 1 samples; cpu.on_cpu (CPU) 1
- AI group off: 587 samples; commit.wal_flush (Commit) 505, cpu.on_cpu (CPU) 79, sysio.wal_write (System I/O) 3
- AI group pack: 561 samples; commit.wal_flush (Commit) 534, cpu.on_cpu (CPU) 24, sysio.wal_write (System I/O) 3
- AI strict off: 327 samples; cpu.on_cpu (CPU) 326, sysio.checkpoint (System I/O) 1
- AI strict pack: 258 samples; cpu.on_cpu (CPU) 258
- RI group off: 588 samples; commit.wal_flush (Commit) 578, cpu.on_cpu (CPU) 7, sysio.wal_write (System I/O) 2, sysio.checkpoint (System I/O) 1
- RI group pack: 589 samples; commit.wal_flush (Commit) 570, cpu.on_cpu (CPU) 17, sysio.checkpoint (System I/O) 1, sysio.wal_write (System I/O) 1
- RI strict off: 412 samples; cpu.on_cpu (CPU) 412
- RI strict pack: 414 samples; cpu.on_cpu (CPU) 413, sysio.checkpoint (System I/O) 1
- WR group off: 551 samples; commit.wal_flush (Commit) 491, cpu.on_cpu (CPU) 56, sysio.wal_write (System I/O) 4
- WR group pack: 599 samples; commit.wal_flush (Commit) 567, cpu.on_cpu (CPU) 23, sysio.wal_write (System I/O) 9
- WR strict off: 335 samples; cpu.on_cpu (CPU) 335
- WR strict pack: 405 samples; cpu.on_cpu (CPU) 405
- S5_1 group off: 1313 samples; commit.wal_flush (Commit) 851, cpu.on_cpu (CPU) 310, app.lock_wait (Application) 143, sysio.wal_write (System I/O) 7, sysio.checkpoint (System I/O) 2
- S5_1 group pack: 1291 samples; commit.wal_flush (Commit) 759, cpu.on_cpu (CPU) 348, app.lock_wait (Application) 174, sysio.wal_write (System I/O) 8, sysio.checkpoint (System I/O) 2
- S5_1 strict off: 1085 samples; cpu.on_cpu (CPU) 698, app.lock_wait (Application) 383, sysio.checkpoint (System I/O) 4
- S5_1 strict pack: 904 samples; cpu.on_cpu (CPU) 573, app.lock_wait (Application) 320, sysio.wal_write (System I/O) 6, sysio.checkpoint (System I/O) 5
- S5_4 group off: 1480 samples; commit.wal_flush (Commit) 1358, cpu.on_cpu (CPU) 61, app.lock_wait (Application) 39, sysio.wal_write (System I/O) 15, sysio.checkpoint (System I/O) 7
- S5_4 group pack: 1431 samples; commit.wal_flush (Commit) 1302, cpu.on_cpu (CPU) 69, app.lock_wait (Application) 37, sysio.wal_write (System I/O) 18, sysio.checkpoint (System I/O) 5
- S5_4 strict off: 1641 samples; commit.wal_flush (Commit) 745, app.lock_wait (Application) 581, commit.ceiling_wait (Commit) 239, sysio.wal_write (System I/O) 40, cpu.on_cpu (CPU) 35
- S5_4 strict pack: 1578 samples; commit.wal_flush (Commit) 762, app.lock_wait (Application) 565, commit.ceiling_wait (Commit) 167, cpu.on_cpu (CPU) 55, sysio.wal_write (System I/O) 26
