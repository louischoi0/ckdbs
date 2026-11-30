| cell | rows | arm | runs | stmt CPU/call us med [min-max] | spread | proc CPU/call us | qps med | p0 | p25 | p50 | p90 | p99 | max | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| S | 200 | A | 6 | 2.659 [2.626-2.719] | 3.5 % | 6.75 | 54424 | 16.6 | 17.4 | 18.2 | 18.7 | 19.8 | 262.5 | 6/6 ok |
| S | 200 | B | 6 | 2.623 [2.610-2.651] | 1.6 % | 6.50 | 54386 | 16.5 | 17.7 | 18.2 | 18.6 | 19.9 | 272.2 | 6/6 ok |
| S | 1000 | A | 6 | 2.666 [2.636-2.694] | 2.2 % | 6.50 | 54778 | 16.7 | 17.4 | 18.2 | 18.7 | 19.7 | 260.4 | 6/6 ok |
| S | 1000 | B | 6 | 2.670 [2.652-2.820] | 6.3 % | 6.50 | 54486 | 16.7 | 17.7 | 18.2 | 18.6 | 19.8 | 307.4 | 6/6 ok |
| S | 10000 | A | 6 | 2.715 [2.653-2.739] | 3.2 % | 6.25 | 54368 | 16.6 | 17.7 | 18.2 | 18.7 | 20.0 | 284.1 | 6/6 ok |
| S | 10000 | B | 6 | 2.657 [2.649-2.678] | 1.1 % | 6.50 | 54554 | 16.7 | 17.5 | 18.3 | 18.7 | 19.8 | 321.3 | 6/6 ok |
| U | 200 | A | 6 | 4.114 [3.987-11.200] | 175.3 % | 10.75 | 6809 | 123.4 | 136.6 | 138.2 | 162.3 | 203.1 | 6650.6 | 6/6 ok |
| U | 200 | B | 6 | 4.314 [3.931-8.213] | 99.3 % | 11.50 | 6762 | 123.5 | 136.7 | 138.6 | 162.6 | 238.0 | 5110.6 | 6/6 ok |
| U | 1000 | A | 6 | 4.175 [4.163-11.960] | 186.8 % | 11.00 | 6723 | 124.2 | 136.5 | 138.4 | 162.6 | 229.7 | 6065.6 | 6/6 ok |
| U | 1000 | B | 6 | 4.169 [4.066-13.287] | 221.2 % | 11.25 | 6685 | 125.1 | 136.6 | 138.4 | 163.0 | 238.3 | 9803.4 | 6/6 ok |
| U | 10000 | A | 6 | 4.564 [4.217-13.644] | 206.5 % | 12.00 | 3328 | 124.8 | 136.5 | 138.5 | 163.1 | 280.0 | 17717.2 | 6/6 ok |
| U | 10000 | B | 6 | 8.821 [4.157-12.716] | 97.0 % | 22.75 | 3588 | 128.6 | 144.9 | 157.8 | 220.2 | 5676.5 | 13813.1 | 6/6 ok |
| I | 200 | A | 6 | 7.195 [2.959-9.269] | 87.7 % | 24.25 | 2977 | 124.9 | 159.8 | 176.6 | 239.8 | 6611.1 | 13688.2 | 6/6 ok |
| I | 200 | B | 6 | 8.215 [2.892-8.381] | 66.8 % | 27.25 | 2681 | 127.6 | 168.9 | 186.2 | 238.1 | 10895.4 | 13546.2 | 6/6 ok |
| I | 1000 | A | 6 | 7.487 [2.873-9.563] | 89.3 % | 24.50 | 2956 | 126.5 | 155.4 | 176.9 | 252.6 | 6582.4 | 22265.6 | 6/6 ok |
| I | 1000 | B | 6 | 7.133 [4.420-9.891] | 76.7 % | 23.75 | 2984 | 127.8 | 154.8 | 172.8 | 239.3 | 2771.1 | 20598.2 | 6/6 ok |
| I | 10000 | A | 6 | 3.062 [2.785-9.955] | 234.2 % | 10.50 | 6655 | 122.1 | 135.2 | 137.3 | 162.0 | 257.5 | 4756.7 | 6/6 ok |
| I | 10000 | B | 6 | 2.872 [2.789-8.356] | 193.8 % | 10.00 | 6793 | 122.3 | 135.0 | 136.9 | 160.9 | 222.1 | 7303.5 | 6/6 ok |
| D | 0 | A | 6 | 3.225 [3.136-3.884] | 23.2 % | 10.00 | 6806 | 122.5 | 135.6 | 137.5 | 161.4 | 234.1 | 3597.1 | 6/6 ok |
| D | 0 | B | 6 | 3.209 [3.123-9.409] | 195.9 % | 9.75 | 6762 | 123.7 | 135.6 | 137.5 | 161.7 | 233.2 | 5591.1 | 6/6 ok |

| cell | rows | metric | A med | B med | B vs A | A spread | B spread | verdict | rounds B<A / n |
|---|---|---|---|---|---|---|---|---|---|
| S | 200 | stmt CPU us | 2.659 | 2.623 | -1.4 % | 3.5 % | 1.6 % | inside floor | 6/6 |
| S | 200 | proc CPU us | 6.750 | 6.500 | -3.7 % | 7.4 % | 7.7 % | inside floor | 4/6 |
| S | 200 | p50 us | 18.226 | 18.162 | -0.4 % | 2.2 % | 2.0 % | inside floor | 4/6 |
| S | 200 | p99 us | 19.839 | 19.946 | +0.5 % | 24.5 % | 10.7 % | inside floor | 3/6 |
| S | 200 | qps | 54424.457 | 54386.329 | -0.1 % | 2.7 % | 1.1 % | inside floor | 3/6 |
| S | 1000 | stmt CPU us | 2.666 | 2.670 | +0.2 % | 2.2 % | 6.3 % | inside floor | 3/6 |
| S | 1000 | proc CPU us | 6.500 | 6.500 | +0.0 % | 15.4 % | 23.1 % | inside floor | 3/6 |
| S | 1000 | p50 us | 18.222 | 18.180 | -0.2 % | 3.8 % | 2.2 % | inside floor | 3/6 |
| S | 1000 | p99 us | 19.682 | 19.810 | +0.7 % | 9.7 % | 43.0 % | inside floor | 3/6 |
| S | 1000 | qps | 54778.224 | 54486.206 | -0.5 % | 2.0 % | 4.8 % | inside floor | 4/6 |
| S | 10000 | stmt CPU us | 2.715 | 2.657 | -2.1 % | 3.2 % | 1.1 % | inside floor | 5/6 |
| S | 10000 | proc CPU us | 6.250 | 6.500 | +4.0 % | 8.0 % | 7.7 % | inside floor | 0/6 |
| S | 10000 | p50 us | 18.194 | 18.287 | +0.5 % | 3.6 % | 1.6 % | inside floor | 2/6 |
| S | 10000 | p99 us | 20.020 | 19.805 | -1.1 % | 5.2 % | 1.8 % | inside floor | 5/6 |
| S | 10000 | qps | 54368.242 | 54554.343 | +0.3 % | 4.2 % | 2.9 % | inside floor | 2/6 |
| U | 200 | stmt CPU us | 4.114 | 4.314 | +4.9 % | 175.3 % | 99.3 % | inside floor | 3/6 |
| U | 200 | proc CPU us | 10.750 | 11.500 | +7.0 % | 181.4 % | 100.0 % | inside floor | 3/6 |
| U | 200 | p50 us | 138.223 | 138.567 | +0.2 % | 34.3 % | 19.3 % | inside floor | 2/6 |
| U | 200 | p99 us | 203.060 | 237.981 | +17.2 % | 5236.9 % | 858.2 % | inside floor | 3/6 |
| U | 200 | qps | 6809.399 | 6762.124 | -0.7 % | 63.1 % | 51.4 % | inside floor | 3/6 |
| U | 1000 | stmt CPU us | 4.175 | 4.169 | -0.1 % | 186.8 % | 221.2 % | inside floor | 4/6 |
| U | 1000 | proc CPU us | 11.000 | 11.250 | +2.3 % | 186.4 % | 213.3 % | inside floor | 2/6 |
| U | 1000 | p50 us | 138.424 | 138.435 | +0.0 % | 37.0 % | 41.1 % | inside floor | 3/6 |
| U | 1000 | p99 us | 229.739 | 238.274 | +3.7 % | 4635.5 % | 5553.7 % | inside floor | 3/6 |
| U | 1000 | qps | 6723.492 | 6685.200 | -0.6 % | 63.0 % | 66.7 % | inside floor | 3/6 |
| U | 10000 | stmt CPU us | 4.564 | 8.821 | +93.3 % | 206.5 % | 97.0 % | inside floor | 3/6 |
| U | 10000 | proc CPU us | 12.000 | 22.750 | +89.6 % | 200.0 % | 94.5 % | inside floor | 3/6 |
| U | 10000 | p50 us | 138.483 | 157.838 | +14.0 % | 36.9 % | 31.1 % | inside floor | 3/6 |
| U | 10000 | p99 us | 279.987 | 5676.466 | +1927.4 % | 3880.6 % | 228.4 % | inside floor | 1/6 |
| U | 10000 | qps | 3327.930 | 3587.670 | +7.8 % | 146.0 % | 128.6 % | inside floor | 4/6 |
| I | 200 | stmt CPU us | 7.195 | 8.215 | +14.2 % | 87.7 % | 66.8 % | inside floor | 2/6 |
| I | 200 | proc CPU us | 24.250 | 27.250 | +12.4 % | 84.5 % | 67.9 % | inside floor | 2/6 |
| I | 200 | p50 us | 176.591 | 186.154 | +5.4 % | 30.1 % | 26.9 % | inside floor | 2/6 |
| I | 200 | p99 us | 6611.070 | 10895.359 | +64.8 % | 198.3 % | 98.5 % | inside floor | 2/6 |
| I | 200 | qps | 2977.190 | 2680.969 | -9.9 % | 146.0 % | 156.6 % | inside floor | 4/6 |
| I | 1000 | stmt CPU us | 7.487 | 7.133 | -4.7 % | 89.3 % | 76.7 % | inside floor | 3/6 |
| I | 1000 | proc CPU us | 24.500 | 23.750 | -3.1 % | 87.8 % | 77.9 % | inside floor | 3/6 |
| I | 1000 | p50 us | 176.920 | 172.839 | -2.3 % | 32.3 % | 31.5 % | inside floor | 3/6 |
| I | 1000 | p99 us | 6582.378 | 2771.082 | -57.9 % | 199.3 % | 465.0 % | inside floor | 3/6 |
| I | 1000 | qps | 2956.009 | 2984.077 | +0.9 % | 151.0 % | 75.7 % | inside floor | 3/6 |
| I | 10000 | stmt CPU us | 3.062 | 2.872 | -6.2 % | 234.2 % | 193.8 % | inside floor | 5/6 |
| I | 10000 | proc CPU us | 10.500 | 10.000 | -4.8 % | 219.0 % | 180.0 % | inside floor | 3/6 |
| I | 10000 | p50 us | 137.294 | 136.865 | -0.3 % | 37.1 % | 37.3 % | inside floor | 5/6 |
| I | 10000 | p99 us | 257.466 | 222.148 | -13.7 % | 4192.3 % | 4829.4 % | inside floor | 4/6 |
| I | 10000 | qps | 6654.619 | 6793.186 | +2.1 % | 70.5 % | 62.6 % | inside floor | 2/6 |
| D | 21K->1K | stmt CPU us | 3.225 | 3.209 | -0.5 % | 23.2 % | 195.9 % | inside floor | 3/6 |
| D | 21K->1K | proc CPU us | 10.000 | 9.750 | -2.5 % | 20.0 % | 194.9 % | inside floor | 3/6 |
| D | 21K->1K | p50 us | 137.499 | 137.501 | +0.0 % | 0.8 % | 33.7 % | inside floor | 4/6 |
| D | 21K->1K | p99 us | 234.110 | 233.153 | -0.4 % | 94.9 % | 4606.1 % | inside floor | 2/6 |
| D | 21K->1K | qps | 6805.994 | 6761.964 | -0.6 % | 65.4 % | 62.4 % | inside floor | 3/6 |

waits (median per-call us, delta across measured phase, event: count/total_us per call), A then B
S 200 A sched.run_queue 1.00/call 0.05 us/call
S 200 B sched.run_queue 1.00/call 0.05 us/call
S 1000 A sched.run_queue 1.00/call 0.05 us/call
S 1000 B sched.run_queue 1.00/call 0.05 us/call
S 10000 A sched.run_queue 1.00/call 0.05 us/call
S 10000 B sched.run_queue 1.00/call 0.05 us/call
U 200 A commit.wal_flush 1.00/call 121.43 us/call; sched.run_queue 1.00/call 0.06 us/call; sysio.checkpoint 0.00/call 0.06 us/call; sysio.wal_write 0.00/call 0.03 us/call
U 200 B commit.wal_flush 1.00/call 121.64 us/call; sysio.checkpoint 0.00/call 0.62 us/call; sched.run_queue 1.00/call 0.07 us/call; sysio.wal_write 0.00/call 0.02 us/call
U 1000 A commit.wal_flush 1.00/call 122.97 us/call; sched.run_queue 1.00/call 0.06 us/call; sysio.checkpoint 0.00/call 0.06 us/call; sysio.wal_write 0.00/call 0.01 us/call
U 1000 B commit.wal_flush 1.00/call 123.17 us/call; sched.run_queue 1.00/call 0.07 us/call; sysio.checkpoint 0.00/call 0.06 us/call; sysio.wal_write 0.00/call 0.03 us/call
U 10000 A commit.wal_flush 1.00/call 266.34 us/call; sysio.wal_write 0.00/call 0.28 us/call; sched.run_queue 1.00/call 0.11 us/call; sysio.checkpoint 0.00/call 0.09 us/call
U 10000 B commit.wal_flush 1.00/call 245.90 us/call; sched.run_queue 1.00/call 0.15 us/call; sysio.checkpoint 0.00/call 0.10 us/call; sysio.wal_write 0.00/call 0.03 us/call
I 200 A commit.wal_flush 1.00/call 280.29 us/call; sched.run_queue 1.00/call 0.18 us/call; sysio.checkpoint 0.00/call 0.08 us/call; sysio.wal_write 0.00/call 0.04 us/call
I 200 B commit.wal_flush 1.00/call 307.50 us/call; sched.run_queue 1.00/call 0.20 us/call; sysio.checkpoint 0.00/call 0.07 us/call; sysio.wal_write 0.00/call 0.03 us/call
I 1000 A commit.wal_flush 1.00/call 282.42 us/call; sched.run_queue 1.00/call 0.17 us/call; sysio.checkpoint 0.00/call 0.08 us/call; sysio.wal_write 0.00/call 0.03 us/call
I 1000 B commit.wal_flush 1.00/call 278.61 us/call; sched.run_queue 1.00/call 0.17 us/call; sysio.checkpoint 0.00/call 0.11 us/call; sysio.wal_write 0.00/call 0.03 us/call
I 10000 A commit.wal_flush 1.00/call 124.66 us/call; sysio.checkpoint 0.00/call 0.28 us/call; sysio.wal_write 0.00/call 0.16 us/call; sched.run_queue 1.00/call 0.10 us/call
I 10000 B commit.wal_flush 1.00/call 122.87 us/call; sysio.checkpoint 0.00/call 0.40 us/call; sched.run_queue 1.00/call 0.07 us/call; sysio.wal_write 0.00/call 0.02 us/call
D 0 A commit.wal_flush 1.00/call 121.62 us/call; sysio.checkpoint 0.00/call 0.11 us/call; sched.run_queue 1.00/call 0.06 us/call; sysio.wal_write 0.00/call 0.04 us/call
D 0 B commit.wal_flush 1.00/call 122.68 us/call; sysio.wal_write 0.00/call 0.57 us/call; sysio.checkpoint 0.00/call 0.10 us/call; sched.run_queue 1.00/call 0.06 us/call
