| cell | dur | arm | rows | log bytes | log a row | split records | split bytes | split a record | split share | `commit.wal_flush` n | mean us | p50 | p95 | p99 (us, log2 bound) | rolls; roll-blocked waits (us) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| IB | group | off | 100,000 | 12,058,304 | 121 | 262 | 6,463,880 | 24,671 | 53.6 % | 1 | 357 | 512 | 512 | 512 | 0 rolls; 0 (0) |
| IB | group | pack | 100,000 | 8,071,040 | 81 | 262 | 2,476,616 | 9,453 | 30.7 % | 1 | 596 | 1024 | 1024 | 1024 | 0 rolls; 0 (0) |
| AI | group | off | 78,621 | 41,920,984 | 533 | 481 | 11,860,040 | 24,657 | 28.3 % | 78,621 | 691 | 256 | 512 | 16384 | 0 rolls; 0 (0) |
| AI | group | pack | 66,367 | 27,206,664 | 410 | 405 | 1,786,448 | 4,411 | 6.6 % | 66,367 | 857 | 256 | 4096 | 16384 | 0 rolls; 0 (0) |
| AI | strict | off | 27,300 | 15,549,344 | 570 | 267 | 6,587,080 | 24,671 | 42.4 % | 27,300 | 536 | 128 | 1024 | 16384 | 0 rolls; 0 (0) |
| AI | strict | pack | 39,073 | 14,408,096 | 369 | 384 | 1,668,864 | 4,346 | 11.6 % | 39,073 | 371 | 128 | 512 | 16384 | 0 rolls; 0 (0) |
| RI | group | off | 72,035 | 33,555,536 | 466 | 620 | 15,285,000 | 24,653 | 45.6 % | 72,035 | 713 | 256 | 2048 | 16384 | 0 rolls; 0 (0) |
| RI | group | pack | 72,727 | 23,128,048 | 318 | 634 | 4,738,904 | 7,475 | 20.5 % | 72,727 | 708 | 256 | 2048 | 16384 | 0 rolls; 0 (0) |
| RI | strict | off | 48,070 | 22,381,848 | 466 | 410 | 10,110,600 | 24,660 | 45.2 % | 48,070 | 299 | 128 | 512 | 16384 | 0 rolls; 0 (0) |
| RI | strict | pack | 47,628 | 14,821,128 | 311 | 405 | 2,636,864 | 6,511 | 17.8 % | 47,628 | 301 | 128 | 512 | 16384 | 0 rolls; 0 (0) |
| WR | group | off | 87,791 | 121,164,928 | 1,380 | 2,836 | 69,936,440 | 24,660 | 57.7 % | 87,791 | 591 | 256 | 2048 | 16384 | 1 rolls; 0 (0) |
| WR | group | pack | 95,172 | 86,714,992 | 911 | 3,078 | 31,177,600 | 10,129 | 36.0 % | 95,172 | 542 | 256 | 1024 | 16384 | 1 rolls; 0 (0) |
| WR | strict | off | 75,005 | 137,913,616 | 1,839 | 3,997 | 98,609,080 | 24,671 | 71.5 % | 75,005 | 185 | 128 | 256 | 1024 | 2 rolls; 0 (0) |
| WR | strict | pack | 86,483 | 92,279,224 | 1,067 | 4,568 | 47,058,464 | 10,302 | 51.0 % | 86,483 | 159 | 128 | 256 | 512 | 1 rolls; 0 (0) |
| S5_1 | group | off | 40,831 | 431,469,536 | 10,567 | 7,222 | 166,798,080 | 23,096 | 38.7 % | 37,631 | 336 | 256 | 512 | 4096 | 6 rolls; 0 (0) |
| S5_1 | group | pack | 35,312 | 273,469,280 | 7,744 | 6,214 | 42,641,072 | 6,862 | 15.6 % | 32,821 | 1,723 | 256 | 16384 | 16384 | 4 rolls; 0 (0) |
| S5_1 | strict | off | 27,386 | 293,519,328 | 10,718 | 4,837 | 111,795,480 | 23,113 | 38.1 % | 25,216 | 425 | 128 | 512 | 16384 | 4 rolls; 0 (0) |
| S5_1 | strict | pack | 29,072 | 228,602,304 | 7,863 | 5,153 | 35,263,880 | 6,843 | 15.4 % | 26,750 | 380 | 128 | 512 | 16384 | 4 rolls; 0 (0) |
| S5_4 | group | off | 57,458 | 626,398,320 | 10,902 | 9,982 | 232,237,880 | 23,266 | 37.1 % | 54,767 | 2,011 | 256 | 16384 | 16384 | 9 rolls; 26 (89,625) |
| S5_4 | group | pack | 63,938 | 513,497,728 | 8,031 | 11,072 | 79,358,480 | 7,167 | 15.5 % | 60,810 | 1,737 | 256 | 16384 | 16384 | 8 rolls; 21 (26,476) |
| S5_4 | strict | off | 40,792 | 441,936,680 | 10,834 | 7,010 | 163,271,800 | 23,291 | 36.9 % | 37,515 | 1,857 | 256 | 16384 | 16384 | 6 rolls; 13 (33,089) |
| S5_4 | strict | pack | 43,844 | 351,270,320 | 8,012 | 7,568 | 53,057,648 | 7,011 | 15.1 % | 40,361 | 1,680 | 256 | 16384 | 16384 | 6 rolls; 17 (34,159) |

Client-side latency a statement (ms) and scenario 5's mix:
- IB group off: client None mix None
- IB group pack: client None mix None
- AI group off: client {'p50': 0.24477500119246542, 'p95': 0.5461570108309388, 'p99': 13.70525298989378} mix None
- AI group pack: client {'p50': 0.22479399922303855, 'p95': 4.32044398621656, 'p99': 13.742504001129419} mix None
- AI strict off: client {'p50': 0.5123160080984235, 'p95': 14.092028985032812, 'p99': 16.506835003383458} mix None
- AI strict pack: client {'p50': 0.4758989962283522, 'p95': 13.569973001722246, 'p99': 15.829951007617638} mix None
- RI group off: client {'p50': 0.2352219889871776, 'p95': 2.265828981762752, 'p99': 13.669106992892921} mix None
- RI group pack: client {'p50': 0.23653398966416717, 'p95': 2.365352993365377, 'p99': 13.889972993638366} mix None
- RI strict off: client {'p50': 0.47016498865559697, 'p95': 4.485314013436437, 'p99': 12.360146996797994} mix None
- RI strict pack: client {'p50': 0.4685010062530637, 'p95': 10.63403399894014, 'p99': 12.484277016483247} mix None
- WR group off: client {'p50': 0.22791099036112428, 'p95': 1.384769013384357, 'p99': 11.194074002560228} mix None
- WR group pack: client {'p50': 0.2318659971933812, 'p95': 1.147634000517428, 'p99': 11.214333004318178} mix None
- WR strict off: client {'p50': 0.4300079890526831, 'p95': 1.2791090121027082, 'p99': 11.16055401507765} mix None
- WR strict pack: client {'p50': 0.4298209969419986, 'p95': 0.9345420112367719, 'p99': 10.848861013073474} mix None
- S5_1 group off: client None mix {'wall_s': 20.004949679, 'errors': {}}
- S5_1 group pack: client None mix {'wall_s': 20.001877127, 'errors': {}}
- S5_1 strict off: client None mix {'wall_s': 20.00383312, 'errors': {}}
- S5_1 strict pack: client None mix {'wall_s': 20.004645441, 'errors': {}}
- S5_4 group off: client None mix {'wall_s': 20.12411014, 'errors': {}}
- S5_4 group pack: client None mix {'wall_s': 20.350305175, 'errors': {}}
- S5_4 strict off: client None mix {'wall_s': 20.002677533, 'errors': {'conflict-retried': 4}}
- S5_4 strict pack: client None mix {'wall_s': 20.003656223, 'errors': {'conflict-retried': 2}}

Pages by role (the `pack` arm's `strict` runs):
| cell | role | pages | mean packed bytes | not packed | mean pack ns |
|---|---|---|---|---|---|
| AI | amended_internal | 767 | 1,943 | 0 | 1,960 |
| AI | anchor | 1 | 147 | 0 | 360 |
| AI | new_internal | 1 | 152 | 0 | 305 |
| AI | split_leaf | 384 | 389 | 0 | 553 |
| RI | amended_internal | 809 | 2,052 | 0 | 1,438 |
| RI | anchor | 1 | 147 | 0 | 563 |
| RI | new_internal | 1 | 156 | 0 | 301 |
| RI | split_leaf | 405 | 2,336 | 0 | 1,649 |
| WR | amended_internal | 9,137 | 4,525 | 0 | 2,305 |
| WR | anchor | 2 | 148 | 0 | 786 |
| WR | new_internal | 13 | 455 | 0 | 479 |
| WR | split_leaf | 4,568 | 1,176 | 0 | 671 |
| S5_1 | amended_internal | 18,625 | 2,840 | 0 | 2,123 |
| S5_1 | anchor | 9 | 150 | 0 | 693 |
| S5_1 | new_internal | 27 | 1,538 | 0 | 1,017 |
| S5_1 | split_leaf | 9,925 | 973 | 0 | 1,040 |
| S5_4 | amended_internal | 23,198 | 2,859 | 0 | 1,969 |
| S5_4 | anchor | 9 | 150 | 0 | 659 |
| S5_4 | new_internal | 29 | 1,641 | 0 | 986 |
| S5_4 | split_leaf | 12,339 | 1,122 | 0 | 1,133 |

Log by record kind (bytes, share), every cell's `group` arms:
- IB off: total 0: 
- IB pack: total 0: 
- AI off: total 0: 
- AI pack: total 0: 
- RI off: total 0: 
- RI pack: total 0: 
- WR off: total 0: 
- WR pack: total 0: 
- S5_1 off: total 0: 
- S5_1 pack: total 0: 
- S5_4 off: total 0: 
- S5_4 pack: total 0: 

Waits (ASH, 10 Hz; every run is its cell's only run at its arm and durability):
- IB group off: 2 samples; commit.wal_flush (Commit) 2
- IB group pack: 3 samples; commit.wal_flush (Commit) 2, cpu.on_cpu (CPU) 1
- AI group off: 579 samples; commit.wal_flush (Commit) 549, cpu.on_cpu (CPU) 27, sysio.wal_write (System I/O) 3
- AI group pack: 590 samples; commit.wal_flush (Commit) 580, cpu.on_cpu (CPU) 8, sysio.wal_write (System I/O) 2
- AI strict off: 440 samples; cpu.on_cpu (CPU) 439, sysio.checkpoint (System I/O) 1
- AI strict pack: 443 samples; cpu.on_cpu (CPU) 443
- RI group off: 585 samples; commit.wal_flush (Commit) 514, cpu.on_cpu (CPU) 69, sysio.checkpoint (System I/O) 2
- RI group pack: 583 samples; commit.wal_flush (Commit) 521, cpu.on_cpu (CPU) 62
- RI strict off: 445 samples; cpu.on_cpu (CPU) 444, sysio.checkpoint (System I/O) 1
- RI strict pack: 446 samples; cpu.on_cpu (CPU) 445, sysio.checkpoint (System I/O) 1
- WR group off: 559 samples; commit.wal_flush (Commit) 509, cpu.on_cpu (CPU) 47, sysio.wal_write (System I/O) 2, sysio.checkpoint (System I/O) 1
- WR group pack: 569 samples; commit.wal_flush (Commit) 536, cpu.on_cpu (CPU) 29, sysio.wal_write (System I/O) 3, sysio.checkpoint (System I/O) 1
- WR strict off: 444 samples; cpu.on_cpu (CPU) 442, sysio.checkpoint (System I/O) 2
- WR strict pack: 445 samples; cpu.on_cpu (CPU) 443, sysio.checkpoint (System I/O) 2
- S5_1 group off: 1345 samples; cpu.on_cpu (CPU) 819, app.lock_wait (Application) 379, commit.wal_flush (Commit) 139, sysio.checkpoint (System I/O) 5, sysio.wal_write (System I/O) 3
- S5_1 group pack: 1362 samples; commit.wal_flush (Commit) 569, cpu.on_cpu (CPU) 548, app.lock_wait (Application) 235, sysio.wal_write (System I/O) 7, sysio.checkpoint (System I/O) 3
- S5_1 strict off: 1197 samples; cpu.on_cpu (CPU) 793, app.lock_wait (Application) 395, sysio.checkpoint (System I/O) 9
- S5_1 strict pack: 1156 samples; cpu.on_cpu (CPU) 753, app.lock_wait (Application) 393, sysio.checkpoint (System I/O) 7, sysio.wal_write (System I/O) 3
- S5_4 group off: 1395 samples; commit.wal_flush (Commit) 1173, cpu.on_cpu (CPU) 126, app.lock_wait (Application) 77, sysio.wal_write (System I/O) 16, sysio.checkpoint (System I/O) 3
- S5_4 group pack: 1364 samples; commit.wal_flush (Commit) 1092, cpu.on_cpu (CPU) 148, app.lock_wait (Application) 102, sysio.wal_write (System I/O) 15, sysio.checkpoint (System I/O) 7
- S5_4 strict off: 1486 samples; commit.wal_flush (Commit) 762, app.lock_wait (Application) 484, commit.ceiling_wait (Commit) 138, cpu.on_cpu (CPU) 82, sysio.wal_write (System I/O) 14
- S5_4 strict pack: 1453 samples; commit.wal_flush (Commit) 734, app.lock_wait (Application) 420, commit.ceiling_wait (Commit) 151, cpu.on_cpu (CPU) 117, sysio.wal_write (System I/O) 25
