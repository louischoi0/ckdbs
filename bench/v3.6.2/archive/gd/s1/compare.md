## A. Frames a statement, by cell and commit

| cores | rows | shape | S0 frames | S0 frame bytes | cut (a) frames | head frames | head frame bytes | S0 all allocations | head all allocations | head frees of frames on another thread |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1,000 | `insert1` | 2.00 | 1,888 B | 2.00 | 1.02 | 1,558 B | 51.19 | 50.44 | 0 |
| 1 | 1,000 | `ixinsert` | 2.07 | 1,908 B | 2.07 | 1.07 | 1,572 B | 54.41 | 53.59 | 0 |
| 1 | 1,000 | `join_point` | 8.00 | 4,536 B | 5.00 | 4.00 | 3,648 B | 127.96 | 123.96 | 0 |
| 1 | 1,000 | `named` | 2.09 | 1,914 B | 2.06 | 1.05 | 1,566 B | 44.06 | 43.12 | 0 |
| 1 | 1,000 | `named_point` | 6.00 | 4,168 B | 5.00 | 4.00 | 3,648 B | 63.00 | 61.00 | 0 |
| 1 | 1,000 | `point` | 6.00 | 4,168 B | 5.00 | 4.00 | 3,648 B | 64.99 | 62.99 | 0 |
| 1 | 1,000 | `range201` | 8.00 | 4,952 B | 8.00 | 8.00 | 4,968 B | 282.00 | 282.02 | 0 |
| 1 | 1,000 | `update1` | 2.00 | 1,888 B | 2.00 | 1.12 | 1,587 B | 53.26 | 52.76 | 0 |
| 1 | 1,000 | `update1_group` | 2.00 | 1,888 B | 2.00 | 1.00 | 1,552 B | 53.99 | 52.99 | 0 |
| 1 | 10,000 | `insert1` | 2.07 | 1,909 B | 2.00 | 1.07 | 1,573 B | 51.39 | 50.57 | 0 |
| 1 | 10,000 | `ixinsert` | 2.08 | 1,911 B | 2.10 | 1.08 | 1,577 B | 54.49 | 53.66 | 0 |
| 1 | 10,000 | `join_point` | 8.00 | 4,536 B | 5.00 | 4.00 | 3,648 B | 127.99 | 123.99 | 0 |
| 1 | 10,000 | `named` | 2.00 | 1,888 B | 2.07 | 1.11 | 1,586 B | 43.68 | 43.25 | 0 |
| 1 | 10,000 | `named_point` | 6.00 | 4,168 B | 5.00 | 4.00 | 3,648 B | 62.99 | 61.02 | 0 |
| 1 | 10,000 | `point` | 6.00 | 4,168 B | 5.00 | 4.00 | 3,648 B | 64.99 | 62.99 | 0 |
| 1 | 10,000 | `range201` | 8.00 | 4,952 B | 8.00 | 8.00 | 4,968 B | 281.96 | 281.98 | 0 |
| 1 | 10,000 | `update1` | 2.07 | 1,909 B | 2.00 | 1.13 | 1,590 B | 53.43 | 52.85 | 0 |
| 4 | 1,000 | `insert1` | 2.00 | 1,888 B | not run | 1.00 | 1,552 B | 50.22 | 49.31 | 0 |
| 4 | 1,000 | `ixinsert` | 2.00 | 1,888 B | not run | 1.06 | 1,570 B | 53.17 | 52.56 | 0 |
| 4 | 1,000 | `join_point` | 8.00 | 4,536 B | not run | 4.00 | 3,648 B | 125.72 | 122.38 | 0 |
| 4 | 1,000 | `named` | 2.00 | 1,888 B | not run | 1.00 | 1,552 B | 42.94 | 42.03 | 0 |
| 4 | 1,000 | `named_point` | 6.00 | 4,168 B | not run | 4.00 | 3,648 B | 62.63 | 60.65 | 0 |
| 4 | 1,000 | `point` | 6.00 | 4,168 B | not run | 4.00 | 3,648 B | 64.55 | 62.53 | 0 |
| 4 | 1,000 | `range201` | 8.00 | 4,952 B | not run | 8.00 | 4,968 B | 281.08 | 281.19 | 0 |
| 4 | 1,000 | `update1` | 2.00 | 1,888 B | not run | 1.06 | 1,569 B | 51.69 | 50.96 | 0 |
| 4 | 1,000 | `update1_group` | 2.00 | 1,888 B | not run | 1.00 | 1,552 B | 52.53 | 51.58 | 0 |
| 4 | 10,000 | `insert1` | 2.04 | 1,900 B | not run | 1.06 | 1,569 B | 50.29 | 49.47 | 0 |
| 4 | 10,000 | `ixinsert` | 2.00 | 1,888 B | not run | 1.06 | 1,569 B | 53.12 | 52.44 | 0 |
| 4 | 10,000 | `join_point` | 8.00 | 4,536 B | not run | 4.00 | 3,648 B | 126.16 | 122.46 | 0 |
| 4 | 10,000 | `named` | 2.02 | 1,894 B | not run | 1.05 | 1,567 B | 42.49 | 41.50 | 0 |
| 4 | 10,000 | `named_point` | 6.00 | 4,168 B | not run | 4.00 | 3,648 B | 62.62 | 60.63 | 0 |
| 4 | 10,000 | `point` | 6.00 | 4,168 B | not run | 4.00 | 3,648 B | 64.56 | 62.58 | 0 |
| 4 | 10,000 | `range201` | 8.00 | 4,952 B | not run | 8.00 | 4,968 B | 281.03 | 281.21 | 0 |
| 4 | 10,000 | `update1` | 2.02 | 1,894 B | not run | 1.05 | 1,566 B | 51.80 | 51.10 | 0 |

## B. Frames by site, a statement, `cores = 1`, 1,000 rows

| shape | coroutine | frame size S0 | frame size head | S0 / statement | cut (a) / statement | head / statement |
|---|---|---|---|---|---|---|
| `insert1` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `insert1` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `insert1` | `WriteOffReactor` | - | 312 B | 0 | 0 | 0.020 |
| `ixinsert` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `ixinsert` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `ixinsert` | `WriteOffReactor` | 312 B | 312 B | 0.035 | 0.035 | 0.035 |
| `ixinsert` | `ParkOnLog` | 280 B | 280 B | 0.034 | 0.034 | 0.034 |
| `join_point` | `RunPointStep` | 184 B | - | 3.000 | 0 | 0 |
| `join_point` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `join_point` | `ExecuteChain` | 1,304 B | 1,304 B | 1.000 | 1.000 | 1.000 |
| `join_point` | `RunStep` | 416 B | 416 B | 1.000 | 1.000 | 1.000 |
| `join_point` | `Run` | 376 B | 376 B | 1.000 | 1.000 | 1.000 |
| `join_point` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `named` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `named` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `named` | `WriteOffReactor` | 312 B | 312 B | 0.044 | 0.031 | 0.025 |
| `named` | `ParkOnLog` | 280 B | 280 B | 0.043 | 0.030 | 0.024 |
| `named_point` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `named_point` | `ExecuteChain` | 1,304 B | 1,304 B | 1.000 | 1.000 | 1.000 |
| `named_point` | `RunStep` | 416 B | 416 B | 1.000 | 1.000 | 1.000 |
| `named_point` | `Run` | 376 B | 376 B | 1.000 | 1.000 | 1.000 |
| `named_point` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `named_point` | `RunPointStep` | 184 B | - | 1.000 | 0 | 0 |
| `point` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `point` | `ExecuteChain` | 1,304 B | 1,304 B | 1.000 | 1.000 | 1.000 |
| `point` | `RunStep` | 416 B | 416 B | 1.000 | 1.000 | 1.000 |
| `point` | `Run` | 376 B | 376 B | 1.000 | 1.000 | 1.000 |
| `point` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `point` | `RunPointStep` | 184 B | - | 1.000 | 0 | 0 |
| `range201` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `range201` | `ExecuteChain` | 1,304 B | 1,304 B | 1.000 | 1.000 | 1.000 |
| `range201` | `RunWalkStep` | 576 B | 576 B | 1.000 | 1.000 | 1.000 |
| `range201` | `RunStep` | 416 B | 416 B | 1.000 | 1.000 | 1.000 |
| `range201` | `Run` | 376 B | 376 B | 1.000 | 1.000 | 1.000 |
| `range201` | `AwaitStatementWaits` | 352 B | 352 B | 1.000 | 1.000 | 1.000 |
| `range201` | `Execute` | 200 B | 200 B | 1.000 | 1.000 | 1.000 |
| `range201` | `CompleteSelect` | 192 B | 192 B | 1.000 | 1.000 | 1.000 |
| `update1` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `update1` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |
| `update1` | `WriteOffReactor` | - | 312 B | 0 | 0 | 0.060 |
| `update1` | `ParkOnLog` | - | 280 B | 0 | 0 | 0.058 |
| `update1_group` | `DispatchAsync` | 1,536 B | 1,552 B | 1.000 | 1.000 | 1.000 |
| `update1_group` | `AwaitStatementWaits` | 352 B | - | 1.000 | 1.000 | 0 |

## C. Frame allocations by coroutine over the 34 statement cells


S0: 652,116 frame allocations

| coroutine | frame size | allocations | share |
|---|---|---|---|
| `DispatchAsync` | 1,536 B | 145,552 | 22.3 % |
| `AwaitStatementWaits` | 352 B | 145,552 | 22.3 % |
| `RunPointStep` | 184 B | 90,000 | 13.8 % |
| `ExecuteChain` | 1,304 B | 72,000 | 11.0 % |
| `RunStep` | 416 B | 72,000 | 11.0 % |
| `Run` | 376 B | 72,000 | 11.0 % |
| `RunWalkStep` | 576 B | 18,000 | 2.8 % |
| `Execute` | 200 B | 18,000 | 2.8 % |
| `CompleteSelect` | 192 B | 18,000 | 2.8 % |
| `WriteOffReactor` | 312 B | 678 | 0.1 % |
| `ParkOnLog` | 280 B | 334 | 0.1 % |

head: 436,836 frame allocations

| coroutine | frame size | allocations | share |
|---|---|---|---|
| `DispatchAsync` | 1,552 B | 145,552 | 33.3 % |
| `ExecuteChain` | 1,304 B | 72,000 | 16.5 % |
| `RunStep` | 416 B | 72,000 | 16.5 % |
| `Run` | 376 B | 72,000 | 16.5 % |
| `RunWalkStep` | 576 B | 18,000 | 4.1 % |
| `AwaitStatementWaits` | 352 B | 18,000 | 4.1 % |
| `Execute` | 200 B | 18,000 | 4.1 % |
| `CompleteSelect` | 192 B | 18,000 | 4.1 % |
| `WriteOffReactor` | 312 B | 1,692 | 0.4 % |
| `ParkOnLog` | 280 B | 1,592 | 0.4 % |
