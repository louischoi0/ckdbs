| cell | dur | arm | rows | log bytes | log a row | split records | split bytes | split a record | split share | `commit.wal_flush` n | mean us | p50 | p95 | p99 (us, log2 bound) | rolls; roll-blocked waits (us) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | off | 33,557 | 359,101,096 | 10,701 | 5,910 | 136,413,800 | 23,082 | 38.0 % | 31,519 | 2,593 | 256 | 16384 | 16384 | 5 rolls; 0 (0) |
| S5_1 | group | pack | 37,185 | 288,077,992 | 7,747 | 6,548 | 45,005,408 | 6,873 | 15.6 % | 34,880 | 2,116 | 256 | 16384 | 16384 | 5 rolls; 0 (0) |
| S5_4 | group | off | 59,880 | 647,928,016 | 10,820 | 10,365 | 241,248,600 | 23,275 | 37.2 % | 56,971 | 1,898 | 256 | 16384 | 16384 | 9 rolls; 24 (56,471) |
| S5_4 | group | pack | 53,063 | 429,055,960 | 8,086 | 9,189 | 64,863,464 | 7,059 | 15.1 % | 50,381 | 2,219 | 256 | 16384 | 16384 | 7 rolls; 19 (20,202) |

Client-side latency a statement (ms) and scenario 5's mix:
- S5_1 group off: client None mix {'wall_s': 20.269007233, 'errors': {}}
- S5_1 group pack: client None mix {'wall_s': 20.001751991, 'errors': {}}
- S5_4 group off: client None mix {'wall_s': 20.002562406, 'errors': {}}
- S5_4 group pack: client None mix {'wall_s': 20.009475753, 'errors': {}}

Pages by role (the `pack` arm's `strict` runs):
| cell | role | pages | mean packed bytes | not packed | mean pack ns |
|---|---|---|---|---|---|

Log by record kind (bytes, share), every cell's `group` arms:
- S5_1 off: total 359,029,232: BTREE_SPLIT 136,413,800 (38.0 %), UNDO_WRITE 92,018,368 (25.6 %), HEAP_OVERWRITE 55,856,544 (15.6 %), PACKED_PAGE_IMAGE 27,190,160 (7.6 %), BTREE_INSERT 26,493,120 (7.4 %), VARHEAP_APPEND 9,716,464 (2.7 %), FULL_PAGE_IMAGE 4,292,928 (1.2 %), INDEX_INSERT 1,772,416 (0.5 %), HEAP_INSERT 1,693,888 (0.5 %), TXN_BEGIN 1,078,560 (0.3 %), TXN_COMMIT 988,192 (0.3 %), HEAP_DELETE_MARK 639,552 (0.2 %), PAGE_INIT 484,064 (0.1 %), CHECKPOINT_BEGIN 174,360 (0.0 %), TXN_ABORT 90,624 (0.0 %), SLOT_RETIRE 69,240 (0.0 %), VARHEAP_RELEASE 56,760 (0.0 %), CHECKPOINT_END 192 (0.0 %)
- S5_1 pack: total 288,052,672: UNDO_WRITE 101,600,944 (35.3 %), HEAP_OVERWRITE 61,557,544 (21.4 %), PACKED_BTREE_SPLIT 45,005,408 (15.6 %), BTREE_INSERT 29,367,560 (10.2 %), PACKED_PAGE_IMAGE 27,204,384 (9.4 %), VARHEAP_APPEND 10,771,568 (3.7 %), FULL_PAGE_IMAGE 4,761,696 (1.7 %), INDEX_INSERT 1,963,680 (0.7 %), HEAP_INSERT 1,877,248 (0.7 %), TXN_BEGIN 1,195,200 (0.4 %), TXN_COMMIT 1,094,368 (0.4 %), HEAP_DELETE_MARK 701,040 (0.2 %), PAGE_INIT 534,520 (0.2 %), CHECKPOINT_BEGIN 177,192 (0.1 %), TXN_ABORT 101,088 (0.0 %), SLOT_RETIRE 76,440 (0.0 %), VARHEAP_RELEASE 62,600 (0.0 %), CHECKPOINT_END 192 (0.0 %)
- S5_4 off: total 647,963,024: BTREE_SPLIT 241,248,600 (37.2 %), UNDO_WRITE 164,686,584 (25.4 %), HEAP_OVERWRITE 100,054,480 (15.4 %), PACKED_PAGE_IMAGE 57,045,128 (8.8 %), BTREE_INSERT 47,277,640 (7.3 %), VARHEAP_APPEND 17,337,968 (2.7 %), FULL_PAGE_IMAGE 7,656,544 (1.2 %), INDEX_INSERT 3,158,152 (0.5 %), HEAP_INSERT 3,054,328 (0.5 %), TXN_BEGIN 1,925,056 (0.3 %), TXN_COMMIT 1,764,224 (0.3 %), HEAP_DELETE_MARK 1,152,096 (0.2 %), PAGE_INIT 866,432 (0.1 %), CHECKPOINT_BEGIN 348,992 (0.1 %), TXN_ABORT 160,928 (0.0 %), SLOT_RETIRE 124,080 (0.0 %), VARHEAP_RELEASE 101,600 (0.0 %), CHECKPOINT_END 192 (0.0 %)
- S5_4 pack: total 429,240,848: UNDO_WRITE 145,604,960 (33.9 %), HEAP_OVERWRITE 88,350,832 (20.6 %), PACKED_BTREE_SPLIT 64,863,464 (15.1 %), PACKED_PAGE_IMAGE 55,135,104 (12.8 %), BTREE_INSERT 41,897,720 (9.8 %), VARHEAP_APPEND 15,366,384 (3.6 %), FULL_PAGE_IMAGE 6,776,576 (1.6 %), INDEX_INSERT 2,798,328 (0.7 %), HEAP_INSERT 2,710,288 (0.6 %), TXN_BEGIN 1,705,760 (0.4 %), TXN_COMMIT 1,563,232 (0.4 %), HEAP_DELETE_MARK 1,013,712 (0.2 %), PAGE_INIT 766,024 (0.2 %), CHECKPOINT_BEGIN 348,464 (0.1 %), TXN_ABORT 142,688 (0.0 %), SLOT_RETIRE 108,440 (0.0 %), VARHEAP_RELEASE 88,680 (0.0 %), CHECKPOINT_END 192 (0.0 %)

Waits (ASH, 10 Hz; every run is its cell's only run at its arm and durability):
- S5_1 group off: 1483 samples; commit.wal_flush (Commit) 875, cpu.on_cpu (CPU) 449, app.lock_wait (Application) 146, sysio.wal_write (System I/O) 8, sysio.checkpoint (System I/O) 5
- S5_1 group pack: 1457 samples; commit.wal_flush (Commit) 753, cpu.on_cpu (CPU) 539, app.lock_wait (Application) 153, sysio.wal_write (System I/O) 10, sysio.checkpoint (System I/O) 2
- S5_4 group off: 1395 samples; commit.wal_flush (Commit) 1171, cpu.on_cpu (CPU) 139, app.lock_wait (Application) 64, sysio.wal_write (System I/O) 17, sysio.checkpoint (System I/O) 4
- S5_4 group pack: 1328 samples; commit.wal_flush (Commit) 1104, cpu.on_cpu (CPU) 132, app.lock_wait (Application) 71, sysio.wal_write (System I/O) 17, sysio.checkpoint (System I/O) 4
