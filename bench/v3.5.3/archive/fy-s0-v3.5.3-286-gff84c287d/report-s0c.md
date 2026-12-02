| cell | dur | arm | rows | log bytes | log a row | split records | split bytes | split a record | split share | `commit.wal_flush` n | mean us | p50 | p95 | p99 (us, log2 bound) | rolls; roll-blocked waits (us) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | off | 27,177 | 293,704,576 | 10,807 | 4,801 | 110,818,240 | 23,082 | 37.7 % | 25,414 | 3,858 | 256 | 16384 | 16384 | 4 rolls; 0 (0) |
| S5_1 | group | pack | 31,135 | 245,309,456 | 7,879 | 5,465 | 37,700,800 | 6,899 | 15.4 % | 29,179 | 2,888 | 256 | 16384 | 16384 | 4 rolls; 0 (0) |
| S5_4 | group | off | 33,727 | 372,216,024 | 11,036 | 5,786 | 134,793,440 | 23,296 | 36.2 % | 32,073 | 4,040 | 256 | 16384 | 32768 | 5 rolls; 14 (42,048) |
| S5_4 | group | pack | 36,240 | 295,145,808 | 8,144 | 6,212 | 42,865,056 | 6,900 | 14.5 % | 34,591 | 3,712 | 256 | 16384 | 32768 | 5 rolls; 14 (110,846) |

Client-side latency a statement (ms) and scenario 5's mix:
- S5_1 group off: client None mix {'wall_s': 20.729640171, 'errors': {}}
- S5_1 group pack: client None mix {'wall_s': 20.004928693, 'errors': {}}
- S5_4 group off: client None mix {'wall_s': 20.004174491, 'errors': {}}
- S5_4 group pack: client None mix {'wall_s': 20.026729634, 'errors': {}}

Pages by role (the `pack` arm's `strict` runs):
| cell | role | pages | mean packed bytes | not packed | mean pack ns |
|---|---|---|---|---|---|

Log by record kind (bytes, share), every cell's `group` arms:
- S5_1 off: total 293,675,072: BTREE_SPLIT 110,818,240 (37.7 %), UNDO_WRITE 74,978,960 (25.5 %), HEAP_OVERWRITE 45,528,016 (15.5 %), PACKED_PAGE_IMAGE 23,572,640 (8.0 %), BTREE_INSERT 21,595,600 (7.4 %), VARHEAP_APPEND 7,921,024 (2.7 %), FULL_PAGE_IMAGE 3,503,424 (1.2 %), INDEX_INSERT 1,436,256 (0.5 %), HEAP_INSERT 1,367,400 (0.5 %), TXN_BEGIN 873,664 (0.3 %), TXN_COMMIT 801,152 (0.3 %), HEAP_DELETE_MARK 522,624 (0.2 %), PAGE_INIT 394,576 (0.1 %), CHECKPOINT_BEGIN 181,208 (0.1 %), TXN_ABORT 72,736 (0.0 %), SLOT_RETIRE 58,960 (0.0 %), VARHEAP_RELEASE 48,400 (0.0 %), CHECKPOINT_END 192 (0.0 %)
- S5_1 pack: total 245,292,832: UNDO_WRITE 85,662,760 (34.9 %), HEAP_OVERWRITE 52,053,184 (21.2 %), PACKED_BTREE_SPLIT 37,700,800 (15.4 %), PACKED_PAGE_IMAGE 25,668,616 (10.5 %), BTREE_INSERT 24,611,800 (10.0 %), VARHEAP_APPEND 9,026,032 (3.7 %), FULL_PAGE_IMAGE 3,988,640 (1.6 %), INDEX_INSERT 1,643,320 (0.7 %), HEAP_INSERT 1,569,328 (0.6 %), TXN_BEGIN 1,000,736 (0.4 %), TXN_COMMIT 916,736 (0.4 %), HEAP_DELETE_MARK 598,752 (0.2 %), PAGE_INIT 450,688 (0.2 %), CHECKPOINT_BEGIN 200,608 (0.1 %), TXN_ABORT 84,192 (0.0 %), SLOT_RETIRE 63,960 (0.0 %), VARHEAP_RELEASE 52,440 (0.0 %), CHECKPOINT_END 240 (0.0 %)
- S5_4 off: total 372,280,720: BTREE_SPLIT 134,793,440 (36.2 %), UNDO_WRITE 92,428,168 (24.8 %), HEAP_OVERWRITE 56,011,032 (15.0 %), PACKED_PAGE_IMAGE 41,100,392 (11.0 %), BTREE_INSERT 26,670,880 (7.2 %), VARHEAP_APPEND 9,781,824 (2.6 %), FULL_PAGE_IMAGE 4,317,600 (1.2 %), INDEX_INSERT 1,780,696 (0.5 %), HEAP_INSERT 1,718,280 (0.5 %), TXN_BEGIN 1,084,256 (0.3 %), TXN_COMMIT 992,640 (0.3 %), HEAP_DELETE_MARK 640,560 (0.2 %), PAGE_INIT 486,248 (0.1 %), CHECKPOINT_BEGIN 256,576 (0.1 %), TXN_ABORT 91,616 (0.0 %), SLOT_RETIRE 69,400 (0.0 %), VARHEAP_RELEASE 56,920 (0.0 %), CHECKPOINT_END 192 (0.0 %)
- S5_4 pack: total 295,124,792: UNDO_WRITE 99,124,432 (33.6 %), HEAP_OVERWRITE 60,039,408 (20.3 %), PACKED_BTREE_SPLIT 42,865,056 (14.5 %), PACKED_PAGE_IMAGE 41,660,616 (14.1 %), BTREE_INSERT 28,625,320 (9.7 %), VARHEAP_APPEND 10,498,560 (3.6 %), FULL_PAGE_IMAGE 4,638,336 (1.6 %), INDEX_INSERT 1,914,280 (0.6 %), HEAP_INSERT 1,849,920 (0.6 %), TXN_BEGIN 1,165,056 (0.4 %), TXN_COMMIT 1,066,816 (0.4 %), HEAP_DELETE_MARK 685,632 (0.2 %), PAGE_INIT 521,360 (0.2 %), CHECKPOINT_BEGIN 236,320 (0.1 %), TXN_ABORT 98,240 (0.0 %), SLOT_RETIRE 74,320 (0.0 %), VARHEAP_RELEASE 60,880 (0.0 %), CHECKPOINT_END 240 (0.0 %)

Waits (ASH, 10 Hz; every run is its cell's only run at its arm and durability):
- S5_1 group off: 1494 samples; commit.wal_flush (Commit) 970, cpu.on_cpu (CPU) 388, app.lock_wait (Application) 123, sysio.wal_write (System I/O) 8, sysio.checkpoint (System I/O) 5
- S5_1 group pack: 1425 samples; commit.wal_flush (Commit) 903, cpu.on_cpu (CPU) 363, app.lock_wait (Application) 141, sysio.wal_write (System I/O) 17, sysio.checkpoint (System I/O) 1
- S5_4 group off: 1473 samples; commit.wal_flush (Commit) 1282, cpu.on_cpu (CPU) 88, app.lock_wait (Application) 63, sysio.wal_write (System I/O) 32, sysio.checkpoint (System I/O) 8
- S5_4 group pack: 1442 samples; commit.wal_flush (Commit) 1271, cpu.on_cpu (CPU) 85, app.lock_wait (Application) 52, sysio.wal_write (System I/O) 29, sysio.checkpoint (System I/O) 5
