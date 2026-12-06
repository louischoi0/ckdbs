
### The bar: throughput, p50 and p99

rep1 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| throughput, driver (tps) | 2,771 | 2,683 | -3.20 % | ±6.71 % | inside, 1 of 6 up | 2,709 | -2.27 % | ±10.09 % | inside, 2 of 6 up |
| throughput, server (tx/s) | 2,738 | 2,651 | -3.23 % | ±5.37 % | inside, 1 of 6 up | 2,705 | -1.25 % | ±8.52 % | inside, 2 of 6 up |
| NOPM, server | 66,685 | 64,764 | -2.92 % | ±5.59 % | inside, 1 of 6 up | 66,053 | -0.96 % | ±8.67 % | inside, 2 of 6 up |
| NewOrder p50 | 1.816 ms | 1.683 ms | -7.61 % | ±4.54 % | **outside**, 0 of 6 up | 1.779 ms | -2.14 % | ±4.11 % | inside, 2 of 6 up |
| NewOrder p99 | 32.361 ms | 30.441 ms | -6.31 % | ±17.58 % | inside, 1 of 6 up | 28.481 ms | -12.75 % | ±17.59 % | inside, 2 of 6 up |
| NewOrder mean | 4.846 ms | 4.969 ms | +2.51 % | ±8.00 % | inside, 4 of 6 up | 4.880 ms | +0.69 % | ±10.75 % | inside, 3 of 6 up |
| Payment p50 | 3.258 ms | 3.257 ms | -0.04 % | ±2.70 % | inside, 3 of 6 up | 3.343 ms | +2.57 % | ±4.05 % | inside, 5 of 6 up |
| Payment p99 | 36.398 ms | 32.575 ms | -11.14 % | ±15.33 % | inside, 2 of 6 up | 34.005 ms | -6.97 % | ±16.83 % | inside, 2 of 6 up |
| Payment mean | 6.762 ms | 6.912 ms | +2.19 % | ±5.80 % | inside, 5 of 6 up | 6.997 ms | +3.42 % | ±10.06 % | inside, 4 of 6 up |
| `COMMIT` p50 | 0.195 ms | 0.182 ms | -7.18 % | ±5.04 % | **outside**, 0 of 6 up | 0.172 ms | -12.28 % | ±7.07 % | **outside**, 0 of 6 up |
| `COMMIT` p99 | 43.152 ms | 37.322 ms | -15.03 % | ±24.12 % | inside, 2 of 6 up | 35.917 ms | -18.65 % | ±27.16 % | inside, 1 of 6 up |

rep2 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| throughput, driver (tps) | 2,659 | 2,796 | +5.07 % | ±7.04 % | inside, 5 of 6 up | 2,648 | -0.39 % | ±7.84 % | inside, 3 of 6 up |
| throughput, server (tx/s) | 2,656 | 2,773 | +4.37 % | ±4.63 % | inside, 5 of 6 up | 2,616 | -1.48 % | ±6.05 % | inside, 3 of 6 up |
| NOPM, server | 64,837 | 67,536 | +4.13 % | ±4.66 % | inside, 5 of 6 up | 63,908 | -1.42 % | ±6.15 % | inside, 3 of 6 up |
| NewOrder p50 | 1.778 ms | 1.660 ms | -6.77 % | ±4.25 % | **outside**, 0 of 6 up | 1.798 ms | +1.13 % | ±3.11 % | inside, 4 of 6 up |
| NewOrder p99 | 30.942 ms | 33.638 ms | +8.47 % | ±16.21 % | inside, 4 of 6 up | 30.937 ms | -0.01 % | ±16.34 % | inside, 3 of 6 up |
| NewOrder mean | 4.996 ms | 4.646 ms | -7.16 % | ±7.15 % | **outside**, 2 of 6 up | 4.986 ms | -0.21 % | ±7.33 % | inside, 3 of 6 up |
| Payment p50 | 3.280 ms | 3.224 ms | -1.74 % | ±2.78 % | inside, 2 of 6 up | 3.251 ms | -0.90 % | ±3.17 % | inside, 3 of 6 up |
| Payment p99 | 34.301 ms | 37.581 ms | +9.23 % | ±14.46 % | inside, 4 of 6 up | 34.797 ms | +1.39 % | ±14.84 % | inside, 3 of 6 up |
| Payment mean | 7.052 ms | 6.673 ms | -5.44 % | ±5.57 % | inside, 1 of 6 up | 7.176 ms | +1.78 % | ±8.22 % | inside, 3 of 6 up |
| `COMMIT` p50 | 0.191 ms | 0.184 ms | -3.65 % | ±4.44 % | inside, 2 of 6 up | 0.184 ms | -3.91 % | ±4.48 % | inside, 2 of 6 up |
| `COMMIT` p99 | 40.184 ms | 44.281 ms | +9.57 % | ±17.65 % | inside, 5 of 6 up | 43.935 ms | +8.76 % | ±35.15 % | inside, 4 of 6 up |


### The pauses

rep1 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| pauses a second | 1.2 | 770.4 | +87.41 % | ±43.05 % | **outside**, 6 of 6 up | 1,868.3 | +212.18 % | ±104.08 % | **outside**, 6 of 6 up |
| of them before the first statement | not read | | | | | | | | |
| of them with no parked task resumed in the gap | not read | | | | | | | | |
| for the writer's kick, a second | 0.8 | 769.4 | +146.54 % | ±72.16 % | **outside**, 6 of 6 up | 803.4 | +153.01 % | ±73.96 % | **outside**, 6 of 6 up |
| for a lock release's, a second | 0.4 | 1.0 | +0.15 % | ±1.98 % | inside, 4 of 6 up | 1,059.0 | +299.49 % | ±149.45 % | **outside**, 6 of 6 up |
| pauses a NewOrder | 0.001 | 0.313 | +65.88 % | ±32.69 % | **outside**, 6 of 6 up | 1.107 | +233.65 % | ±115.85 % | **outside**, 6 of 6 up |
| pauses a Payment | 0.000 | 0.379 | +122.89 % | ±60.45 % | **outside**, 6 of 6 up | 0.545 | +176.77 % | ±88.43 % | **outside**, 6 of 6 up |
| a pause's gap, NewOrder | not read | | | | | | | | |
| a pause's gap, Payment | not read | | | | | | | | |
| paused time a NewOrder | 0.0 µs | 13.4 µs | +35.76 % | ±17.34 % | **outside**, 6 of 6 up | 98.5 µs | +263.86 % | ±132.01 % | **outside**, 6 of 6 up |
| paused time a Payment | 0.0 µs | 34.7 µs | +111.87 % | ±53.69 % | **outside**, 6 of 6 up | 58.2 µs | +187.70 % | ±95.18 % | **outside**, 6 of 6 up |

rep2 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| pauses a second | 1.9 | 807.8 | +95.49 % | ±46.95 % | **outside**, 6 of 6 up | 1,722.4 | +203.85 % | ±100.68 % | **outside**, 6 of 6 up |
| of them before the first statement | not read | | | | | | | | |
| of them with no parked task resumed in the gap | not read | | | | | | | | |
| for the writer's kick, a second | 1.0 | 806.4 | +155.31 % | ±76.44 % | **outside**, 6 of 6 up | 748.2 | +144.09 % | ±70.96 % | **outside**, 6 of 6 up |
| for a lock release's, a second | 0.8 | 1.4 | +0.18 % | ±0.49 % | inside, 4 of 6 up | 968.5 | +299.04 % | ±147.64 % | **outside**, 6 of 6 up |
| pauses a NewOrder | 0.001 | 0.313 | +66.82 % | ±33.11 % | **outside**, 6 of 6 up | 1.084 | +232.43 % | ±115.72 % | **outside**, 6 of 6 up |
| pauses a Payment | 0.001 | 0.381 | +129.05 % | ±63.33 % | **outside**, 6 of 6 up | 0.502 | +170.31 % | ±84.29 % | **outside**, 6 of 6 up |
| a pause's gap, NewOrder | not read | | | | | | | | |
| a pause's gap, Payment | not read | | | | | | | | |
| paused time a NewOrder | 0.1 µs | 13.6 µs | +37.56 % | ±18.25 % | **outside**, 6 of 6 up | 93.9 µs | +261.62 % | ±129.60 % | **outside**, 6 of 6 up |
| paused time a Payment | 0.1 µs | 36.3 µs | +124.63 % | ±59.93 % | **outside**, 6 of 6 up | 50.9 µs | +174.72 % | ±85.08 % | **outside**, 6 of 6 up |


### H4: the hand-off and the holds

rep1 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| BEGIN to commit staged, NewOrder | 1,326.7 µs | 1,334.3 µs | +0.55 % | ±1.63 % | inside, 4 of 6 up | 1,449.5 µs | +8.96 % | ±6.56 % | **outside**, 6 of 6 up |
| BEGIN to commit staged, Payment | 2,445.8 µs | 2,481.8 µs | +1.42 % | ±1.85 % | inside, 2 of 6 up | 2,696.6 µs | +9.87 % | ±8.55 % | **outside**, 6 of 6 up |
| a call's poll, NewOrder | 673.9 µs | 551.9 µs | -22.72 % | ±11.14 % | **outside**, 0 of 6 up | 385.2 µs | -53.76 % | ±25.68 % | **outside**, 0 of 6 up |
| a call's poll, Payment | 53.7 µs | 49.4 µs | -8.64 % | ±4.33 % | **outside**, 0 of 6 up | 46.3 µs | -14.89 % | ±8.75 % | **outside**, 0 of 6 up |
| polls a NewOrder | 1.439 | 1.754 | +16.36 % | ±8.11 % | **outside**, 6 of 6 up | 2.577 | +59.16 % | ±29.31 % | **outside**, 6 of 6 up |
| polls a Payment | 5.162 | 5.583 | +7.34 % | ±3.70 % | **outside**, 6 of 6 up | 6.484 | +23.01 % | ±11.84 % | **outside**, 6 of 6 up |
| `app.lock_wait` a wait | 737.2 µs | 728.2 µs | -1.26 % | ±2.77 % | inside, 2 of 6 up | 660.6 µs | -10.80 % | ±8.53 % | **outside**, 1 of 6 up |
| `app.lock_wait` waits a second | 5,702.5 | 5,567.3 | -2.27 % | ±5.66 % | inside, 1 of 6 up | 6,607.2 | +15.18 % | ±14.10 % | **outside**, 5 of 6 up |
| `app.lock_wait` tasks waiting | 4.201 | 4.027 | -4.11 % | ±6.57 % | inside, 1 of 6 up | 4.412 | +5.02 % | ±18.16 % | inside, 2 of 6 up |
| a slot's flip to its waiter's resume, cross core | 108.2 µs | 101.6 µs | -7.67 % | ±5.13 % | **outside**, 1 of 6 up | 46.6 µs | -72.03 % | ±35.07 % | **outside**, 0 of 6 up |
| same core | 35.4 µs | 22.9 µs | -43.46 % | ±21.81 % | **outside**, 0 of 6 up | 28.0 µs | -25.69 % | ±16.74 % | **outside**, 0 of 6 up |
| kick to resume, lock, busy destination | 240.0 µs | 229.6 µs | -5.97 % | ±3.79 % | **outside**, 1 of 6 up | 54.2 µs | -106.38 % | ±52.94 % | **outside**, 0 of 6 up |
| kick to resume, durable, busy destination | 284.7 µs | 89.3 µs | -126.85 % | ±62.86 % | **outside**, 0 of 6 up | 88.0 µs | -127.69 % | ±62.10 % | **outside**, 0 of 6 up |
| kick to resume, lock, sleeping destination | 6.3 µs | 6.6 µs | +5.32 % | ±5.97 % | inside, 5 of 6 up | 6.4 µs | +2.12 % | ±4.46 % | inside, 4 of 6 up |
| kick to resume, durable, sleeping | 13.7 µs | 12.9 µs | -6.03 % | ±8.26 % | inside, 1 of 6 up | 11.9 µs | -13.55 % | ±14.28 % | inside, 2 of 6 up |
| `w5_resume` | 112.6 µs | 45.6 µs | -99.11 % | ±48.62 % | **outside**, 0 of 6 up | 44.6 µs | -100.67 % | ±48.77 % | **outside**, 0 of 6 up |
| the five commit spans | 4,156.8 µs | 4,281.3 µs | +2.99 % | ±8.84 % | inside, 4 of 6 up | 4,036.6 µs | -2.89 % | ±16.82 % | inside, 4 of 6 up |
| `sched.run_queue` a wait | 10.5 µs | 12.2 µs | +13.20 % | ±7.87 % | **outside**, 6 of 6 up | 16.5 µs | +45.88 % | ±23.87 % | **outside**, 6 of 6 up |
| `sched.run_queue` waits a second | 35,583.6 | 35,368.7 | -0.60 % | ±4.52 % | inside, 2 of 6 up | 37,322.7 | +4.82 % | ±8.16 % | inside, 4 of 6 up |
| `commit.wal_flush` a wait | 4,157.2 µs | 4,280.9 µs | +2.97 % | ±8.85 % | inside, 4 of 6 up | 4,036.5 µs | -2.90 % | ±16.83 % | inside, 4 of 6 up |
| the writer's cycle | 534.6 µs | 533.6 µs | -0.20 % | ±4.86 % | inside, 4 of 6 up | 511.7 µs | -4.35 % | ±8.87 % | inside, 2 of 6 up |
| a device sync | 474.6 µs | 475.8 µs | +0.25 % | ±5.45 % | inside, 4 of 6 up | 443.8 µs | -6.62 % | ±11.53 % | inside, 2 of 6 up |

rep2 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| BEGIN to commit staged, NewOrder | 1,310.3 µs | 1,314.3 µs | +0.30 % | ±1.55 % | inside, 4 of 6 up | 1,401.0 µs | +6.76 % | ±3.46 % | **outside**, 6 of 6 up |
| BEGIN to commit staged, Payment | 2,429.5 µs | 2,476.7 µs | +1.92 % | ±2.89 % | inside, 4 of 6 up | 2,469.0 µs | +1.61 % | ±2.17 % | inside, 4 of 6 up |
| a call's poll, NewOrder | 669.0 µs | 547.7 µs | -22.83 % | ±11.09 % | **outside**, 0 of 6 up | 377.3 µs | -54.91 % | ±27.21 % | **outside**, 0 of 6 up |
| a call's poll, Payment | 52.8 µs | 48.8 µs | -8.24 % | ±4.41 % | **outside**, 0 of 6 up | 45.9 µs | -14.09 % | ±6.88 % | **outside**, 0 of 6 up |
| polls a NewOrder | 1.436 | 1.748 | +16.29 % | ±8.03 % | **outside**, 6 of 6 up | 2.548 | +58.19 % | ±28.94 % | **outside**, 6 of 6 up |
| polls a Payment | 5.190 | 5.661 | +8.29 % | ±4.48 % | **outside**, 6 of 6 up | 6.169 | +17.26 % | ±8.33 % | **outside**, 6 of 6 up |
| `app.lock_wait` a wait | 705.5 µs | 714.7 µs | +1.33 % | ±2.93 % | inside, 4 of 6 up | 645.3 µs | -8.75 % | ±5.20 % | **outside**, 0 of 6 up |
| `app.lock_wait` waits a second | 5,531.5 | 5,920.6 | +6.68 % | ±5.61 % | **outside**, 5 of 6 up | 6,026.2 | +8.49 % | ±7.68 % | **outside**, 4 of 6 up |
| `app.lock_wait` tasks waiting | 3.885 | 4.193 | +7.73 % | ±6.67 % | **outside**, 5 of 6 up | 3.888 | +0.08 % | ±7.76 % | inside, 3 of 6 up |
| a slot's flip to its waiter's resume, cross core | 106.9 µs | 98.4 µs | -10.16 % | ±5.87 % | **outside**, 0 of 6 up | 44.8 µs | -74.44 % | ±36.53 % | **outside**, 0 of 6 up |
| same core | 33.7 µs | 22.9 µs | -39.31 % | ±21.34 % | **outside**, 0 of 6 up | 25.7 µs | -29.10 % | ±17.59 % | **outside**, 0 of 6 up |
| kick to resume, lock, busy destination | 239.9 µs | 226.5 µs | -7.73 % | ±4.58 % | **outside**, 0 of 6 up | 53.8 µs | -107.34 % | ±53.26 % | **outside**, 0 of 6 up |
| kick to resume, durable, busy destination | 283.8 µs | 83.3 µs | -133.64 % | ±66.20 % | **outside**, 0 of 6 up | 83.0 µs | -133.87 % | ±66.45 % | **outside**, 0 of 6 up |
| kick to resume, lock, sleeping destination | 6.5 µs | 6.2 µs | -5.00 % | ±4.50 % | **outside**, 1 of 6 up | 6.6 µs | +0.43 % | ±5.87 % | inside, 4 of 6 up |
| kick to resume, durable, sleeping | 14.2 µs | 12.4 µs | -13.01 % | ±11.52 % | **outside**, 1 of 6 up | 13.4 µs | -5.54 % | ±12.81 % | inside, 3 of 6 up |
| `w5_resume` | 111.4 µs | 41.9 µs | -106.15 % | ±52.23 % | **outside**, 0 of 6 up | 43.2 µs | -104.19 % | ±51.11 % | **outside**, 0 of 6 up |
| the five commit spans | 4,360.7 µs | 4,001.1 µs | -8.46 % | ±8.07 % | **outside**, 1 of 6 up | 4,384.1 µs | +0.55 % | ±10.21 % | inside, 3 of 6 up |
| `sched.run_queue` a wait | 10.0 µs | 12.0 µs | +15.61 % | ±9.83 % | **outside**, 6 of 6 up | 15.4 µs | +43.31 % | ±21.12 % | **outside**, 6 of 6 up |
| `sched.run_queue` waits a second | 34,371.1 | 36,893.8 | +7.07 % | ±4.65 % | **outside**, 5 of 6 up | 35,804.9 | +4.02 % | ±5.97 % | inside, 3 of 6 up |
| `commit.wal_flush` a wait | 4,361.0 µs | 4,000.8 µs | -8.48 % | ±8.07 % | **outside**, 1 of 6 up | 4,383.8 µs | +0.53 % | ±10.21 % | inside, 3 of 6 up |
| the writer's cycle | 542.0 µs | 513.4 µs | -5.35 % | ±4.11 % | **outside**, 1 of 6 up | 548.5 µs | +1.22 % | ±5.20 % | inside, 3 of 6 up |
| a device sync | 481.7 µs | 456.9 µs | -5.21 % | ±4.70 % | **outside**, 2 of 6 up | 489.1 µs | +1.56 % | ±6.09 % | inside, 3 of 6 up |


### A kick inside a call's poll

rep1 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| durable: stamps inside a call's poll, a second | 543.3 | 669.3 | +19.87 % | ±10.67 % | **outside**, 6 of 6 up | 689.2 | +23.01 % | ±15.14 % | **outside**, 6 of 6 up |
| durable: stamp to the poll's end | 334.7 µs | 35.8 µs | -219.17 % | ±108.84 % | **outside**, 0 of 6 up | 38.6 µs | -217.11 % | ±106.65 % | **outside**, 0 of 6 up |
| durable: stamp to the next boundary | 34.9 µs | 35.0 µs | +0.34 % | ±7.53 % | inside, 3 of 6 up | 38.1 µs | +8.89 % | ±17.40 % | inside, 2 of 6 up |
| durable: no boundary left | 35.71 % | 31.87 % | -11.78 % | ±6.01 % | **outside**, 0 of 6 up | 30.23 % | -16.83 % | ±8.92 % | **outside**, 0 of 6 up |
| lock: stamps inside a call's poll, a second | 583.4 | 574.8 | -1.17 % | ±4.46 % | inside, 2 of 6 up | 1,052.8 | +63.69 % | ±33.81 % | **outside**, 6 of 6 up |
| lock: stamp to the poll's end | 464.5 µs | 435.4 µs | -9.45 % | ±5.00 % | **outside**, 0 of 6 up | 23.7 µs | -143.18 % | ±71.08 % | **outside**, 0 of 6 up |
| lock: stamp to the next boundary | 20.3 µs | 20.2 µs | -0.62 % | ±5.12 % | inside, 2 of 6 up | 22.9 µs | +12.48 % | ±7.79 % | **outside**, 6 of 6 up |
| lock: no boundary left | 7.72 % | 7.85 % | +1.67 % | ±2.74 % | inside, 4 of 6 up | 7.54 % | -2.31 % | ±3.72 % | inside, 1 of 6 up |
| busy durable kicks that found a call's body | 52.82 % | 37.31 % | -36.07 % | ±17.88 % | **outside**, 0 of 6 up | 38.92 % | -32.33 % | ±15.84 % | **outside**, 0 of 6 up |
| a call's tail | 1.91 % | 1.03 % | -66.89 % | ±32.27 % | **outside**, 0 of 6 up | 1.00 % | -68.79 % | ±33.08 % | **outside**, 0 of 6 up |
| no poll | 6.05 % | 8.24 % | +29.34 % | ±14.29 % | **outside**, 6 of 6 up | 8.05 % | +26.77 % | ±13.36 % | **outside**, 6 of 6 up |
| busy lock kicks that found a call's body | 45.21 % | 44.82 % | -0.88 % | ±1.32 % | inside, 2 of 6 up | 45.73 % | +1.15 % | ±1.51 % | inside, 6 of 6 up |
| a call's tail | 0.99 % | 0.98 % | -1.94 % | ±6.62 % | inside, 2 of 6 up | 0.89 % | -10.93 % | ±6.90 % | **outside**, 0 of 6 up |
| no poll | 5.70 % | 5.85 % | +2.56 % | ±3.11 % | inside, 5 of 6 up | 5.50 % | -3.50 % | ±4.01 % | inside, 1 of 6 up |

rep2 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| durable: stamps inside a call's poll, a second | 527.9 | 694.0 | +26.54 % | ±12.90 % | **outside**, 6 of 6 up | 655.1 | +20.32 % | ±11.66 % | **outside**, 6 of 6 up |
| durable: stamp to the poll's end | 333.2 µs | 34.0 µs | -222.99 % | ±110.64 % | **outside**, 0 of 6 up | 35.3 µs | -222.03 % | ±110.08 % | **outside**, 0 of 6 up |
| durable: stamp to the next boundary | 33.6 µs | 33.4 µs | -0.60 % | ±5.01 % | inside, 3 of 6 up | 34.8 µs | +3.42 % | ±6.30 % | inside, 4 of 6 up |
| durable: no boundary left | 35.79 % | 32.25 % | -11.00 % | ±6.16 % | **outside**, 0 of 6 up | 28.45 % | -22.82 % | ±11.05 % | **outside**, 0 of 6 up |
| lock: stamps inside a call's poll, a second | 570.2 | 602.0 | +4.47 % | ±4.00 % | **outside**, 5 of 6 up | 961.1 | +54.96 % | ±26.45 % | **outside**, 6 of 6 up |
| lock: stamp to the poll's end | 459.9 µs | 425.3 µs | -11.44 % | ±6.13 % | **outside**, 0 of 6 up | 23.0 µs | -144.31 % | ±71.43 % | **outside**, 0 of 6 up |
| lock: stamp to the next boundary | 19.7 µs | 20.2 µs | +2.27 % | ±3.86 % | inside, 4 of 6 up | 22.2 µs | +11.68 % | ±5.95 % | **outside**, 6 of 6 up |
| lock: no boundary left | 7.98 % | 7.91 % | -0.95 % | ±5.39 % | inside, 2 of 6 up | 7.37 % | -7.95 % | ±6.68 % | **outside**, 0 of 6 up |
| busy durable kicks that found a call's body | 53.03 % | 37.52 % | -35.99 % | ±17.75 % | **outside**, 0 of 6 up | 38.79 % | -33.03 % | ±16.26 % | **outside**, 0 of 6 up |
| a call's tail | 1.96 % | 1.03 % | -69.01 % | ±33.47 % | **outside**, 0 of 6 up | 1.05 % | -67.99 % | ±32.46 % | **outside**, 0 of 6 up |
| no poll | 6.28 % | 8.33 % | +27.22 % | ±13.26 % | **outside**, 6 of 6 up | 7.96 % | +22.37 % | ±11.33 % | **outside**, 6 of 6 up |
| busy lock kicks that found a call's body | 45.83 % | 44.70 % | -2.49 % | ±1.47 % | **outside**, 1 of 6 up | 45.71 % | -0.28 % | ±1.31 % | inside, 3 of 6 up |
| a call's tail | 1.00 % | 0.98 % | -1.92 % | ±7.03 % | inside, 2 of 6 up | 0.93 % | -7.13 % | ±7.26 % | inside, 0 of 6 up |
| no poll | 5.84 % | 5.87 % | +0.57 % | ±3.33 % | inside, 3 of 6 up | 5.53 % | -5.45 % | ±3.77 % | **outside**, 1 of 6 up |


### Server CPU and the reactor

rep1 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| server CPU (cores) | 2.196 | 2.122 | -3.39 % | ±5.02 % | inside, 1 of 6 up | 2.215 | +0.85 % | ±9.46 % | inside, 2 of 6 up |
| server CPU a transaction | 802.2 µs | 803.9 µs | +0.20 % | ±0.96 % | inside, 2 of 6 up | 821.9 µs | +2.43 % | ±2.62 % | inside, 4 of 6 up |
| reactor rounds a second | 76,750.8 | 75,087.0 | -2.18 % | ±4.20 % | inside, 1 of 6 up | 77,474.6 | +0.95 % | ±6.41 % | inside, 2 of 6 up |
| idle share of the reactors | 66.31 % | 67.51 % | +1.80 % | ±2.54 % | inside, 5 of 6 up | 65.36 % | -1.44 % | ±6.23 % | inside, 4 of 6 up |
| durable resumes after a timeout-ended block, a second | 3.2 | 2.5 | -25.06 % | ±46.48 % | inside, 1 of 6 up | 2.1 | -40.74 % | ±47.85 % | inside, 2 of 6 up |
| wakes that ran nothing, a second | 775.5 | 742.0 | -4.41 % | ±6.85 % | inside, 1 of 6 up | 760.5 | -1.98 % | ±8.43 % | inside, 3 of 6 up |

rep2 (6 blocks of six 10 s windows):

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| server CPU (cores) | 2.105 | 2.201 | +4.49 % | ±4.21 % | **outside**, 5 of 6 up | 2.116 | +0.52 % | ±6.00 % | inside, 3 of 6 up |
| server CPU a transaction | 795.7 µs | 798.8 µs | +0.39 % | ±1.78 % | inside, 3 of 6 up | 808.4 µs | +1.59 % | ±1.40 % | **outside**, 4 of 6 up |
| reactor rounds a second | 74,977.4 | 78,446.6 | +4.56 % | ±3.53 % | **outside**, 5 of 6 up | 74,847.2 | -0.17 % | ±4.65 % | inside, 3 of 6 up |
| idle share of the reactors | 67.94 % | 66.58 % | -2.02 % | ±2.07 % | inside, 1 of 6 up | 67.85 % | -0.13 % | ±2.97 % | inside, 3 of 6 up |
| durable resumes after a timeout-ended block, a second | 3.2 | 3.0 | -7.55 % | ±34.28 % | inside, 4 of 6 up | 2.1 | -37.78 % | ±38.82 % | inside, 1 of 6 up |
| wakes that ran nothing, a second | 742.9 | 801.8 | +7.74 % | ±5.99 % | **outside**, 5 of 6 up | 736.0 | -0.91 % | ±5.69 % | inside, 3 of 6 up |


rep1: switch check {"switches": 29, "expected": 29, "mode_at_each_boundary": [0, 0, 1, 2, 2, 1, 0, 1, 2, 0, 0, 2, 1, 2, 0, 1, 1, 0, 2, 0, 1, 2, 2, 1, 0, 1, 2, 0, 0, 2, 1, 2, 0, 1, 1, 0, 2], "arm_before_each_boundary": ["-", "A", "B", "C", "C", "B", "A", "B", "C", "A", "A", "C", "B", "C", "A", "B", "B", "A", "C", "A", "B", "C", "C", "B", "A", "B", "C", "A", "A", "C", "B", "C", "A", "B", "B", "A", "C"], "pauses_by_mode_in_arm": {"A": {"a": 0, "b": 67, "c": 78}, "B": {"a": 0, "b": 92256, "c": 186}, "C": {"a": 0, "b": 58, "c": 224180}}, "p5_rounds_b": 0}
rep1: driver {"nopm": 73165, "tpm": 162650.16666666666, "aborts": {"deadlock": 0, "lock_timeout": 0, "other": 0, "serialization": 30}, "failed": 0, "tx": {"delivery": {"commits": 39271, "p50_ms": 108.949, "p90_ms": 1203.766, "p95_ms": 1543.79, "p99_ms": 1919.245, "p999_ms": 2237.161, "max_ms": 2287.762, "mean_ms": 387.9826851111507, "rt90_ok": true}, "new_order": {"commits": 438988, "p50_ms": 2.93, "p90_ms": 12.48, "p95_ms": 14.916, "p99_ms": 33.191, "p999_ms": 361.669, "max_ms": 826.428, "mean_ms": 5.966817749004528, "rt90_ok": true}, "order_status": {"commits": 39061, "p50_ms": 0.616, "p90_ms": 3.579, "p95_ms": 11.263, "p99_ms": 22.26, "p999_ms": 119.146, "max_ms": 524.589, "mean_ms": 2.284454801464376, "rt90_ok": true}, "payment": {"commits": 419638, "p50_ms": 3.491, "p90_ms": 14.519, "p95_ms": 17.682, "p99_ms": 33.546, "p999_ms": 365.437, "max_ms": 680.465, "mean_ms": 7.0338450616960335, "rt90_ok": true}, "stock_level": {"commits": 38943, "p50_ms": 1.505, "p90_ms": 3.042, "p95_ms": 6.654, "p99_ms": 17.759, "p999_ms": 76.96, "max_ms": 676.787, "mean_ms": 2.54004059779678, "rt90_ok": true}}, "tps_by_minute": [2850, 2817, 2810, 2636, 2632, 2521]}
rep1: boundary read {"max": 0.026942729949951172, "mean": 0.00988281113760812}; meta_end {"ash_dropped": "0", "ash_busy": "0"}

rep2: switch check {"switches": 29, "expected": 29, "mode_at_each_boundary": [0, 0, 1, 2, 2, 1, 0, 1, 2, 0, 0, 2, 1, 2, 0, 1, 1, 0, 2, 0, 1, 2, 2, 1, 0, 1, 2, 0, 0, 2, 1, 2, 0, 1, 1, 0, 2], "arm_before_each_boundary": ["-", "A", "B", "C", "C", "B", "A", "B", "C", "A", "A", "C", "B", "C", "A", "B", "B", "A", "C", "A", "B", "C", "C", "B", "A", "B", "C", "A", "A", "C", "B", "C", "A", "B", "B", "A", "C"], "pauses_by_mode_in_arm": {"A": {"a": 0, "b": 41, "c": 185}, "B": {"a": 0, "b": 96646, "c": 271}, "C": {"a": 0, "b": 55, "c": 206659}}, "p5_rounds_b": 0}
rep2: driver {"nopm": 72691, "tpm": 161635.5, "aborts": {"deadlock": 0, "lock_timeout": 0, "other": 0, "serialization": 25}, "failed": 0, "tx": {"delivery": {"commits": 39102, "p50_ms": 47.079, "p90_ms": 897.659, "p95_ms": 1128.576, "p99_ms": 1812.642, "p999_ms": 2035.412, "max_ms": 2113.061, "mean_ms": 297.8676434197739, "rt90_ok": true}, "new_order": {"commits": 436146, "p50_ms": 2.891, "p90_ms": 12.445, "p95_ms": 14.903, "p99_ms": 33.376, "p999_ms": 360.85, "max_ms": 670.295, "mean_ms": 5.952200155452532, "rt90_ok": true}, "order_status": {"commits": 38754, "p50_ms": 0.609, "p90_ms": 3.689, "p95_ms": 11.277, "p99_ms": 24.425, "p999_ms": 109.758, "max_ms": 646.42, "mean_ms": 2.355994942457553, "rt90_ok": true}, "payment": {"commits": 417105, "p50_ms": 3.449, "p90_ms": 14.487, "p95_ms": 17.644, "p99_ms": 34.275, "p999_ms": 368.207, "max_ms": 674.787, "mean_ms": 7.128993905611297, "rt90_ok": true}, "stock_level": {"commits": 38706, "p50_ms": 1.5, "p90_ms": 2.984, "p95_ms": 6.779, "p99_ms": 17.997, "p999_ms": 93.72, "max_ms": 499.148, "mean_ms": 2.530609621247352, "rt90_ok": true}}, "tps_by_minute": [2865, 2796, 2678, 2563, 2672, 2589]}
rep2: boundary read {"max": 0.018939733505249023, "mean": 0.009786803381783622}; meta_end {"ash_dropped": "0", "ash_busy": "0"}

### Whose poll a kick to a reactor that was not sleeping found (the kicker's read)

| rep | arm | cause | kicks, not sleeping | of all its kicks | no_body | pay_body | othercall_body | no_tail | pay_tail | othercall_tail | generic | between |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rep1 | A | durable | 283,552 | 53.5 % | 36.9 % | 15.9 % | 0.0 % | 0.9 % | 1.0 % | 0.0 % | 39.2 % | 6.0 % |
| rep1 | A | lock | 248,253 | 45.4 % | 37.4 % | 7.7 % | 0.0 % | 0.9 % | 0.1 % | 0.0 % | 48.2 % | 5.7 % |
| rep1 | B | durable | 207,449 | 46.7 % | 17.1 % | 20.2 % | 0.0 % | 0.1 % | 0.9 % | 0.0 % | 53.4 % | 8.3 % |
| rep1 | B | lock | 238,575 | 45.0 % | 37.2 % | 7.6 % | 0.0 % | 0.9 % | 0.1 % | 0.0 % | 48.3 % | 5.9 % |
| rep1 | C | durable | 209,184 | 46.0 % | 19.9 % | 19.1 % | 0.0 % | 0.3 % | 0.8 % | 0.0 % | 51.9 % | 8.0 % |
| rep1 | C | lock | 250,196 | 45.1 % | 38.1 % | 7.7 % | 0.0 % | 0.8 % | 0.1 % | 0.0 % | 47.8 % | 5.5 % |
| rep2 | A | durable | 277,191 | 53.7 % | 37.3 % | 15.7 % | 0.0 % | 1.0 % | 1.0 % | 0.0 % | 38.7 % | 6.3 % |
| rep2 | A | lock | 240,538 | 45.2 % | 38.0 % | 7.9 % | 0.0 % | 0.9 % | 0.1 % | 0.0 % | 47.3 % | 5.9 % |
| rep2 | B | durable | 213,400 | 45.6 % | 17.2 % | 20.3 % | 0.0 % | 0.2 % | 0.9 % | 0.0 % | 53.1 % | 8.3 % |
| rep2 | B | lock | 247,609 | 44.1 % | 36.9 % | 7.8 % | 0.0 % | 0.9 % | 0.1 % | 0.0 % | 48.4 % | 5.9 % |
| rep2 | C | durable | 196,879 | 45.5 % | 21.0 % | 17.8 % | 0.0 % | 0.3 % | 0.8 % | 0.0 % | 52.2 % | 7.9 % |
| rep2 | C | lock | 229,663 | 44.4 % | 38.3 % | 7.3 % | 0.0 % | 0.8 % | 0.1 % | 0.0 % | 47.9 % | 5.5 % |

### A stamp that landed inside a poll, by the poll's kind

| rep | arm | cause | poll | stamps | a second | to the poll's end | to the next boundary | no boundary left |
|---|---|---|---|---|---|---|---|---|
| rep1 | A | durable | no | 26,170 | 218.5 | 721.6 µs | 36.3 µs | 1,903 (7.3 %) |
| rep1 | A | durable | pay | 38,896 | 324.7 | 74.7 µs | 33.8 µs | 21,342 (54.9 %) |
| rep1 | A | durable | generic | 83,182 | 694.5 | 74.2 µs | 74.2 µs | 83,182 (100.0 %) |
| rep1 | A | lock | no | 45,075 | 376.3 | 660.8 µs | 23.6 µs | 1,897 (4.2 %) |
| rep1 | A | lock | pay | 24,788 | 207.0 | 106.9 µs | 14.4 µs | 3,504 (14.1 %) |
| rep1 | A | lock | generic | 94,732 | 790.9 | 81.2 µs | 81.2 µs | 94,732 (100.0 %) |
| rep1 | B | durable | no | 37,503 | 312.5 | 38.2 µs | 36.9 µs | 2,266 (6.0 %) |
| rep1 | B | durable | pay | 42,811 | 356.8 | 33.7 µs | 33.4 µs | 23,370 (54.6 %) |
| rep1 | B | durable | generic | 82,280 | 685.7 | 74.7 µs | 74.7 µs | 82,280 (100.0 %) |
| rep1 | B | lock | no | 45,451 | 378.8 | 609.9 µs | 23.8 µs | 1,894 (4.2 %) |
| rep1 | B | lock | pay | 23,524 | 196.0 | 94.2 µs | 13.0 µs | 3,535 (15.0 %) |
| rep1 | B | lock | generic | 91,489 | 762.4 | 80.7 µs | 80.7 µs | 91,488 (100.0 %) |
| rep1 | C | durable | no | 42,841 | 356.9 | 40.8 µs | 40.1 µs | 2,627 (6.1 %) |
| rep1 | C | durable | pay | 39,875 | 332.2 | 39.5 µs | 39.2 µs | 22,564 (56.6 %) |
| rep1 | C | durable | generic | 79,987 | 666.4 | 79.5 µs | 79.5 µs | 79,987 (100.0 %) |
| rep1 | C | lock | no | 101,265 | 843.7 | 26.1 µs | 25.3 µs | 5,658 (5.6 %) |
| rep1 | C | lock | pay | 25,099 | 209.1 | 15.1 µs | 14.4 µs | 3,943 (15.7 %) |
| rep1 | C | lock | generic | 94,561 | 787.9 | 80.2 µs | 80.2 µs | 94,562 (100.0 %) |
| rep2 | A | durable | no | 25,637 | 213.7 | 716.3 µs | 34.6 µs | 1,816 (7.1 %) |
| rep2 | A | durable | pay | 37,711 | 314.3 | 73.1 µs | 33.1 µs | 20,825 (55.2 %) |
| rep2 | A | durable | generic | 80,192 | 668.3 | 74.3 µs | 74.3 µs | 80,191 (100.0 %) |
| rep2 | A | lock | no | 44,265 | 368.9 | 653.2 µs | 23.1 µs | 1,896 (4.3 %) |
| rep2 | A | lock | pay | 24,158 | 201.3 | 101.7 µs | 13.4 µs | 3,584 (14.8 %) |
| rep2 | A | lock | generic | 90,116 | 751.0 | 79.5 µs | 79.5 µs | 90,116 (100.0 %) |
| rep2 | B | durable | no | 38,926 | 324.4 | 35.3 µs | 34.4 µs | 2,274 (5.8 %) |
| rep2 | B | durable | pay | 44,335 | 369.5 | 32.8 µs | 32.5 µs | 24,639 (55.6 %) |
| rep2 | B | durable | generic | 84,561 | 704.8 | 73.6 µs | 73.6 µs | 84,561 (100.0 %) |
| rep2 | B | lock | no | 47,149 | 393.0 | 597.9 µs | 23.6 µs | 2,004 (4.3 %) |
| rep2 | B | lock | pay | 25,079 | 209.0 | 94.4 µs | 13.9 µs | 3,734 (14.9 %) |
| rep2 | B | lock | generic | 94,561 | 788.2 | 80.6 µs | 80.6 µs | 94,561 (100.0 %) |
| rep2 | C | durable | no | 42,904 | 357.5 | 36.5 µs | 35.8 µs | 2,648 (6.2 %) |
| rep2 | C | durable | pay | 35,718 | 297.6 | 33.8 µs | 33.5 µs | 19,709 (55.2 %) |
| rep2 | C | durable | generic | 76,454 | 637.0 | 76.5 µs | 76.5 µs | 76,455 (100.0 %) |
| rep2 | C | lock | no | 93,207 | 776.6 | 25.2 µs | 24.2 µs | 5,163 (5.5 %) |
| rep2 | C | lock | pay | 22,139 | 184.5 | 14.1 µs | 13.4 µs | 3,333 (15.1 %) |
| rep2 | C | lock | generic | 87,215 | 726.7 | 81.6 µs | 81.6 µs | 87,215 (100.0 %) |

### A call, by arm

| rep | arm | type | calls | a second | BEGIN to body's end | BEGIN to commit staged | polls a call | a poll | boundary visits a call | pauses | a call | before statement 0 | nothing resumed in the gap | a pause's gap | paused a call |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rep1 | A | no | 133,086 | 1,111.2 | 1,308.0 µs | 1,326.8 µs | 1.439 | 673.5 µs | 22.64 | 97 | 0.001 | 10.3 % | 22.7 % | 62.8 µs | 0.0 µs |
| rep1 | A | pay | 142,025 | 1,185.8 | 2,429.1 µs | 2,445.9 µs | 5.163 | 53.7 µs | 9.25 | 48 | 0.000 | 62.5 % | 39.6 % | 126.4 µs | 0.0 µs |
| rep1 | B | no | 129,538 | 1,079.5 | 1,312.7 µs | 1,331.5 µs | 1.753 | 551.3 µs | 22.68 | 40,501 | 0.313 | 21.5 % | 29.7 % | 42.7 µs | 13.3 µs |
| rep1 | B | pay | 137,489 | 1,145.8 | 2,460.7 µs | 2,477.5 µs | 5.588 | 49.4 µs | 9.29 | 51,941 | 0.378 | 65.1 % | 39.4 % | 91.3 µs | 34.5 µs |
| rep1 | C | no | 132,133 | 1,100.9 | 1,438.1 µs | 1,459.1 µs | 2.580 | 388.4 µs | 22.68 | 146,931 | 1.112 | 11.2 % | 12.2 % | 89.3 µs | 99.3 µs |
| rep1 | C | pay | 139,818 | 1,165.0 | 2,718.7 µs | 2,738.4 µs | 6.539 | 46.9 µs | 10.07 | 77,307 | 0.553 | 67.3 % | 36.5 % | 107.6 µs | 59.5 µs |
| rep2 | A | no | 129,688 | 1,080.8 | 1,289.7 µs | 1,308.1 µs | 1.436 | 668.3 µs | 22.64 | 144 | 0.001 | 16.0 % | 16.0 % | 84.0 µs | 0.1 µs |
| rep2 | A | pay | 137,585 | 1,146.6 | 2,408.1 µs | 2,424.6 µs | 5.193 | 52.7 µs | 9.28 | 81 | 0.001 | 51.9 % | 38.3 % | 102.6 µs | 0.1 µs |
| rep2 | B | no | 135,024 | 1,125.4 | 1,292.1 µs | 1,310.9 µs | 1.748 | 546.5 µs | 22.65 | 42,184 | 0.312 | 21.3 % | 29.8 % | 43.4 µs | 13.5 µs |
| rep2 | B | pay | 143,930 | 1,199.6 | 2,456.7 µs | 2,473.2 µs | 5.670 | 48.6 µs | 9.38 | 54,734 | 0.380 | 66.4 % | 39.0 % | 95.4 µs | 36.3 µs |
| rep2 | C | no | 127,834 | 1,065.1 | 1,382.2 µs | 1,401.2 µs | 2.548 | 377.4 µs | 22.69 | 138,639 | 1.085 | 11.2 % | 12.9 % | 86.6 µs | 93.9 µs |
| rep2 | C | pay | 135,554 | 1,129.4 | 2,453.4 µs | 2,470.2 µs | 6.170 | 45.8 µs | 9.75 | 68,075 | 0.502 | 66.3 % | 38.5 % | 101.5 µs | 51.0 µs |

### A resumed task's round, and the resume, by arm

| rep | arm | cause | resumes | after a turn with no block | fresh polls before it | resumed polls before it | round's start to resume | kick to resume, busy | n | kick to resume, slept | n |
|---|---|---|---|---|---|---|---|---|---|---|---|
| rep1 | A | durable | 312,533 | 33.6 % | 0.6 µs | 25.3 µs | 26.2 µs | 284.8 µs | 103,707 | 13.7 µs | 146,621 |
| rep1 | A | lock | 677,062 | 32.9 % | 0.3 µs | 31.6 µs | 32.2 µs | 239.9 µs | 167,585 | 6.3 µs | 295,753 |
| rep1 | B | durable | 302,970 | 34.3 % | 2.5 µs | 7.8 µs | 10.6 µs | 89.2 µs | 104,043 | 12.9 µs | 140,488 |
| rep1 | B | lock | 662,703 | 32.3 % | 0.8 µs | 28.3 µs | 29.4 µs | 229.1 µs | 163,515 | 6.6 µs | 287,978 |
| rep1 | C | durable | 308,597 | 34.3 % | 2.0 µs | 6.4 µs | 8.7 µs | 89.7 µs | 105,747 | 11.6 µs | 146,844 |
| rep1 | C | lock | 787,687 | 40.1 % | 2.3 µs | 24.7 µs | 27.2 µs | 54.1 µs | 223,605 | 6.4 µs | 301,471 |
rep1 A: a slot's flip to its waiter's resume: same core 35.5 µs over 20,909; cross core 107.9 µs over 662,030; pauses by cause {"durable": 94, "lock": 51, "page_read": 0, "ceiling": 0, "other": 0}; by mode {"a": 0, "b": 67, "c": 78}
rep1 B: a slot's flip to its waiter's resume: same core 22.9 µs over 21,155; cross core 101.1 µs over 646,984; pauses by cause {"durable": 92327, "lock": 114, "page_read": 0, "ceiling": 0, "other": 1}; by mode {"a": 0, "b": 92256, "c": 186}
rep1 C: a slot's flip to its waiter's resume: same core 28.8 µs over 32,014; cross core 47.0 µs over 760,881; pauses by cause {"durable": 96425, "lock": 127105, "page_read": 0, "ceiling": 1, "other": 707}; by mode {"a": 0, "b": 58, "c": 224180}
| rep2 | A | durable | 303,614 | 33.4 % | 0.5 µs | 25.5 µs | 26.4 µs | 283.6 µs | 100,436 | 14.1 µs | 142,968 |
| rep2 | A | lock | 658,040 | 32.3 % | 0.3 µs | 31.1 µs | 31.7 µs | 239.2 µs | 161,581 | 6.5 µs | 288,298 |
| rep2 | B | durable | 317,010 | 33.5 % | 2.4 µs | 7.7 µs | 10.3 µs | 83.2 µs | 106,401 | 12.3 µs | 151,168 |
| rep2 | B | lock | 704,505 | 31.8 % | 0.8 µs | 27.6 µs | 28.7 µs | 225.7 µs | 169,716 | 6.2 µs | 310,075 |
| rep2 | C | durable | 299,329 | 33.6 % | 1.9 µs | 6.4 µs | 8.6 µs | 82.9 µs | 99,882 | 13.4 µs | 140,201 |
| rep2 | C | lock | 718,412 | 38.9 % | 2.2 µs | 22.7 µs | 25.2 µs | 54.0 µs | 204,883 | 6.6 µs | 284,414 |
rep2 A: a slot's flip to its waiter's resume: same core 33.6 µs over 20,247; cross core 106.3 µs over 643,377; pauses by cause {"durable": 125, "lock": 100, "page_read": 0, "ceiling": 0, "other": 1}; by mode {"a": 0, "b": 41, "c": 185}
rep2 B: a slot's flip to its waiter's resume: same core 22.9 µs over 22,032; cross core 97.6 µs over 688,300; pauses by cause {"durable": 96745, "lock": 171, "page_read": 0, "ceiling": 0, "other": 1}; by mode {"a": 0, "b": 96646, "c": 271}
rep2 C: a slot's flip to its waiter's resume: same core 25.8 µs over 28,091; cross core 44.8 µs over 695,262; pauses by cause {"durable": 89795, "lock": 116241, "page_read": 0, "ceiling": 0, "other": 678}; by mode {"a": 0, "b": 55, "c": 206659}

### Waits by arm (sys.wait_stats, the NULL-core rows)

| rep | event | A count | A time | A tasks | A mean | B count | B time | B tasks | B mean | C count | C time | C tasks | C mean |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rep2 | commit.wal_flush | 301,683 | 1,301.3 s | 10.85 | 4,313.5 µs | 315,058 | 1,249.7 s | 10.42 | 3,966.4 µs | 297,195 | 1,296.9 s | 10.81 | 4,363.8 µs |
| rep2 | idle.background | 2,641 | 953.9 s | 7.95 | 361,175.7 µs | 2,585 | 959.7 s | 8.00 | 371,240.2 µs | 2,530 | 968.9 s | 8.07 | 382,961.3 µs |
| rep2 | app.lock_wait | 663,718 | 466.1 s | 3.88 | 702.3 µs | 710,350 | 503.1 s | 4.19 | 708.2 µs | 723,242 | 466.6 s | 3.89 | 645.1 µs |
| rep2 | cpu.on_cpu | 0 | 276.3 s | 2.30 | - | 0 | 288.7 s | 2.41 | - | 0 | 278.2 s | 2.32 | - |
| rep2 | sched.run_queue | 4,124,211 | 41.3 s | 0.34 | 10.0 µs | 4,426,514 | 52.9 s | 0.44 | 12.0 µs | 4,297,183 | 66.7 s | 0.56 | 15.5 µs |
| rep2 | sysio.wal_write | 2,004 | 16.9 s | 0.14 | 8,434.6 µs | 2,043 | 19.9 s | 0.17 | 9,726.9 µs | 2,165 | 16.4 s | 0.14 | 7,552.4 µs |
| rep2 | sysio.checkpoint | 6,820 | 6.9 s | 0.06 | 1,011.7 µs | 7,074 | 7.2 s | 0.06 | 1,020.8 µs | 6,696 | 7.4 s | 0.06 | 1,100.5 µs |
| rep2 | io.page_read | 4,607 | 0.9 s | 0.01 | 197.7 µs | 1,696 | 0.7 s | 0.01 | 396.2 µs | 1,040 | 0.4 s | 0.00 | 355.8 µs |
| rep2 | io.var_heap_read | 1,441 | 0.2 s | 0.00 | 116.6 µs | 117 | 0.0 s | 0.00 | 213.7 µs | 35 | 0.0 s | 0.00 | 542.9 µs |
rep2: arm seconds {"A": 120.0, "B": 120.0, "C": 120.0}
| rep1 | commit.wal_flush | 310,435 | 1,283.2 s | 10.71 | 4,133.6 µs | 301,089 | 1,279.2 s | 10.66 | 4,248.7 µs | 306,868 | 1,189.1 s | 9.91 | 3,875.1 µs |
| rep1 | idle.background | 2,605 | 980.1 s | 8.18 | 376,225.0 µs | 2,539 | 942.9 s | 7.86 | 371,368.3 µs | 2,667 | 956.1 s | 7.97 | 358,491.6 µs |
| rep1 | app.lock_wait | 682,934 | 503.3 s | 4.20 | 736.9 µs | 668,057 | 483.3 s | 4.03 | 723.4 µs | 792,984 | 529.5 s | 4.41 | 667.8 µs |
| rep1 | cpu.on_cpu | 0 | 290.9 s | 2.43 | - | 0 | 280.7 s | 2.34 | - | 0 | 301.3 s | 2.51 | - |
| rep1 | sched.run_queue | 4,262,237 | 45.1 s | 0.38 | 10.6 µs | 4,244,130 | 51.7 s | 0.43 | 12.2 µs | 4,479,392 | 74.6 s | 0.62 | 16.7 µs |
| rep1 | sysio.wal_write | 2,135 | 18.3 s | 0.15 | 8,571.0 µs | 1,945 | 16.8 s | 0.14 | 8,643.2 µs | 1,810 | 16.2 s | 0.14 | 8,953.0 µs |
| rep1 | sysio.checkpoint | 7,306 | 7.5 s | 0.06 | 1,031.5 µs | 6,575 | 6.8 s | 0.06 | 1,031.2 µs | 6,872 | 6.9 s | 0.06 | 1,007.6 µs |
| rep1 | io.page_read | 1,229 | 0.4 s | 0.00 | 347.4 µs | 3,593 | 0.6 s | 0.01 | 178.7 µs | 1,253 | 0.3 s | 0.00 | 217.1 µs |
| rep1 | sysio.wal_roll | 79 | 0.1 s | 0.00 | 759.5 µs | 85 | 0.1 s | 0.00 | 682.4 µs | 61 | 0.0 s | 0.00 | 737.7 µs |
rep1: arm seconds {"A": 119.8, "B": 120.0, "C": 120.0}

### sys.ash by arm

rep2: rows 65,754, outside the window 1,120, samples {"A": 21390, "B": 21573, "C": 21671}, late {"A": 15, "B": 8, "C": 13}

| rep | state | event | class | kind | A | A share | B | B share | C | C share |
|---|---|---|---|---|---|---|---|---|---|---|
| rep2 | WAITING | commit.wal_flush | Commit | session | 14,467 | 67.63 % | 14,069 | 65.22 % | 14,315 | 66.06 % |
| rep2 | WAITING | app.lock_wait | Application | session | 4,849 | 22.67 % | 5,012 | 23.23 % | 4,831 | 22.29 % |
| rep2 | RUNNABLE | cpu.on_cpu | CPU | session | 1,810 | 8.46 % | 2,202 | 10.21 % | 2,258 | 10.42 % |
| rep2 | WAITING | sysio.wal_write | System I/O | background | 170 | 0.79 % | 204 | 0.95 % | 164 | 0.76 % |
| rep2 | WAITING | sysio.checkpoint | System I/O | background | 81 | 0.38 % | 77 | 0.36 % | 90 | 0.42 % |
| rep2 | RUNNABLE | cpu.on_cpu | CPU | background | 10 | 0.05 % | 4 | 0.02 % | 7 | 0.03 % |
| rep2 | WAITING | io.page_read | User I/O | session | 3 | 0.01 % | 2 | 0.01 % | 3 | 0.01 % |
| rep2 | WAITING | sysio.wal_roll | System I/O | background | 0 | 0.00 % | 3 | 0.01 % | 3 | 0.01 % |

rep1: rows 65,897, outside the window 1,125, samples {"A": 21580, "B": 21580, "C": 21612}, late {"A": 17, "B": 8, "C": 10}

| rep | state | event | class | kind | A | A share | B | B share | C | C share |
|---|---|---|---|---|---|---|---|---|---|---|
| rep1 | WAITING | commit.wal_flush | Commit | session | 14,017 | 64.95 % | 14,229 | 65.94 % | 13,499 | 62.46 % |
| rep1 | WAITING | app.lock_wait | Application | session | 5,216 | 24.17 % | 4,910 | 22.75 % | 5,367 | 24.83 % |
| rep1 | RUNNABLE | cpu.on_cpu | CPU | session | 2,072 | 9.60 % | 2,191 | 10.15 % | 2,500 | 11.57 % |
| rep1 | WAITING | sysio.wal_write | System I/O | background | 180 | 0.83 % | 169 | 0.78 % | 163 | 0.75 % |
| rep1 | WAITING | sysio.checkpoint | System I/O | background | 83 | 0.38 % | 65 | 0.30 % | 77 | 0.36 % |
| rep1 | RUNNABLE | cpu.on_cpu | CPU | background | 9 | 0.04 % | 9 | 0.04 % | 5 | 0.02 % |
| rep1 | WAITING | io.page_read | User I/O | session | 3 | 0.01 % | 7 | 0.03 % | 1 | 0.00 % |

