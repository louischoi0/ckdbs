| cell | arm | rolls in the window (`wal_rolls`) | segments first seen in the window (files) | of them taken (inode seen under a `pool-*.body` name) | not taken | share taken | window: every body taken? | log syncs of 262 ms and over | the group's A cells (262 ms and over) | slowest transaction | the group's A cells (max) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 11 rolls | 11 segments | 0 bodies | 11 bodies | 0 % | (no pool) | 10 syncs | 10 syncs, 8 syncs | 595 ms | 595 ms, 1411 ms |
| r1c4-b | B | 9 rolls | 8 segments | 4 bodies | 4 bodies | 50 % | no | 4 syncs | 10 syncs, 8 syncs | 1093 ms | 595 ms, 1411 ms |
| r1c4-w | W | 11 rolls | 10 segments | 6 bodies | 4 bodies | 60 % | no | 3 syncs | 10 syncs, 8 syncs | 611 ms | 595 ms, 1411 ms |
| r1c4-a2 | A | 7 rolls | 7 segments | 0 bodies | 7 bodies | 0 % | (no pool) | 8 syncs | 10 syncs, 8 syncs | 1411 ms | 595 ms, 1411 ms |
| r1c8-a1 | A | 4 rolls | 4 segments | 0 bodies | 4 bodies | 0 % | (no pool) | 9 syncs | 9 syncs, 7 syncs | 1717 ms | 1717 ms, 1732 ms |
| r1c8-b | B | 4 rolls | 5 segments | 1 bodies | 4 bodies | 20 % | no | 6 syncs | 9 syncs, 7 syncs | 1513 ms | 1717 ms, 1732 ms |
| r1c8-w | W | 6 rolls | 5 segments | 1 bodies | 4 bodies | 20 % | no | 11 syncs | 9 syncs, 7 syncs | 1383 ms | 1717 ms, 1732 ms |
| r1c8-a2 | A | 4 rolls | 5 segments | 0 bodies | 5 bodies | 0 % | (no pool) | 7 syncs | 9 syncs, 7 syncs | 1732 ms | 1717 ms, 1732 ms |
| r2c4-a1 | A | 6 rolls | 7 segments | 0 bodies | 7 bodies | 0 % | (no pool) | 9 syncs | 9 syncs, 9 syncs | 1423 ms | 1423 ms, 1439 ms |
| r2c4-w | W | 9 rolls | 9 segments | 8 bodies | 1 bodies | 89 % | no | 5 syncs | 9 syncs, 9 syncs | 549 ms | 1423 ms, 1439 ms |
| r2c4-b | B | 5 rolls | 5 segments | 3 bodies | 2 bodies | 60 % | no | 5 syncs | 9 syncs, 9 syncs | 1355 ms | 1423 ms, 1439 ms |
| r2c4-a2 | A | 6 rolls | 6 segments | 0 bodies | 6 bodies | 0 % | (no pool) | 9 syncs | 9 syncs, 9 syncs | 1439 ms | 1423 ms, 1439 ms |
| r2c8-a1 | A | 9 rolls | 10 segments | 0 bodies | 10 bodies | 0 % | (no pool) | 8 syncs | 8 syncs, 10 syncs | 1105 ms | 1105 ms, 1726 ms |
| r2c8-w | W | 7 rolls | 7 segments | 1 bodies | 6 bodies | 14 % | no | 9 syncs | 8 syncs, 10 syncs | 1474 ms | 1105 ms, 1726 ms |
| r2c8-b | B | 5 rolls | 6 segments | 1 bodies | 5 bodies | 17 % | no | 5 syncs | 8 syncs, 10 syncs | 1495 ms | 1105 ms, 1726 ms |
| r2c8-a2 | A | 4 rolls | 5 segments | 0 bodies | 5 bodies | 0 % | (no pool) | 10 syncs | 8 syncs, 10 syncs | 1726 ms | 1105 ms, 1726 ms |
