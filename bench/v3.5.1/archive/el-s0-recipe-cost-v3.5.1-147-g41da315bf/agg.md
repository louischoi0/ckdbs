### per round (client wall time of one call, us; cps = n/elapsed)
| cell | round | cps | p0 | p25 | p50 | p90 | p99 | max | mean | server proc CPU us/call |
|---|---|---|---|---|---|---|---|---|---|---|
| A | 1 | 3330 | 124 | 141 | 159 | 228 | 2337 | 33320 | 300 | 22.0 |
| A | 2 | 6573 | 123 | 136 | 139 | 164 | 271 | 5738 | 152 | 11.7 |
| A | 3 | 3208 | 121 | 135 | 137 | 161 | 244 | 1036802 | 311 | 11.0 |
| A | 4 | 2648 | 124 | 166 | 187 | 245 | 13255 | 16567 | 377 | 30.0 |
| A | 5 | 6737 | 119 | 136 | 138 | 162 | 232 | 5439 | 148 | 11.0 |
| R16 | 1 | 3479 | 160 | 177 | 180 | 238 | 2213 | 84779 | 287 | 32.7 |
| R16 | 2 | 2673 | 167 | 182 | 201 | 251 | 10810 | 76914 | 374 | 37.0 |
| R16 | 3 | 3138 | 166 | 178 | 186 | 247 | 2361 | 73080 | 318 | 34.0 |
| R16 | 4 | 5302 | 166 | 177 | 178 | 202 | 280 | 4296 | 188 | 28.7 |
| R16 | 5 | 5298 | 167 | 177 | 179 | 203 | 290 | 4287 | 189 | 28.0 |
| R64 | 1 | 5366 | 156 | 173 | 174 | 198 | 264 | 5459 | 186 | 24.3 |
| R64 | 2 | 4449 | 159 | 173 | 175 | 202 | 1655 | 6146 | 225 | 25.0 |
| R64 | 3 | 3119 | 154 | 175 | 183 | 248 | 2373 | 26403 | 320 | 30.3 |
| R64 | 4 | 5415 | 161 | 173 | 174 | 198 | 259 | 7951 | 185 | 24.0 |
| R64 | 5 | 5381 | 159 | 172 | 174 | 198 | 285 | 3728 | 186 | 25.0 |
| RN | 1 | 4081 | 133 | 145 | 146 | 171 | 230 | 1516557 | 245 | 20.3 |
| RN | 2 | 2321 | 132 | 146 | 156 | 201 | 2305 | 2577231 | 431 | 26.0 |
| RN | 3 | 6439 | 130 | 145 | 146 | 170 | 227 | 7057 | 155 | 19.3 |
| RN | 4 | 6424 | 133 | 145 | 146 | 170 | 226 | 6093 | 156 | 19.0 |
| RN | 5 | 6443 | 132 | 145 | 146 | 170 | 232 | 6850 | 155 | 19.0 |

### median of rounds and run-to-run spread ((max-min)/median, %)
| cell | rounds | cps med | cps spread | p0 med | p25 med | p50 med | p50 spread | p90 med | p99 med | p99 spread | max med | proc CPU/call med | CPU spread |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| A | 5 | 3330 | 122.8 | 123 | 136 | 139 | 36.2 | 164 | 271 | 4811 | 16567 | 11.7 | 162.9 |
| R16 | 5 | 3479 | 75.6 | 166 | 177 | 180 | 12.6 | 238 | 2213 | 476 | 73080 | 32.7 | 27.6 |
| R64 | 5 | 5366 | 42.8 | 159 | 173 | 174 | 5.4 | 198 | 285 | 741 | 6146 | 25.0 | 25.3 |
| RN | 5 | 6424 | 64.2 | 132 | 145 | 146 | 6.8 | 170 | 230 | 904 | 7057 | 19.3 | 36.2 |

### EL-Q2 (a): recipe vs plain, medians of rounds
| cell | cps med | delta cps vs A | p50 med | delta p50 vs A (us) | larger of the two cells' p50 spread (us) | larger of the two cells' cps spread (cps) | beyond floor (p50, cps) |
|---|---|---|---|---|---|---|---|
| R16 | 3479 | +150 (+4.5%) | 180 | +42 (+29.9%) | 50.2 | 4089 | False, False |
| R64 | 5366 | +2037 (+61.2%) | 174 | +36 (+25.8%) | 50.2 | 4089 | False, False |
| RN | 6424 | +3095 (+92.9%) | 146 | +7 (+5.2%) | 50.2 | 4122 | False, False |

### wait_stats delta over the measured phase (core NULL = total row), per call: count/call, us/call; median of rounds
| event | A | R16 | R64 | RN |
|---|---|---|---|---|
| commit.wal_flush | 1.00 x, 258.1 us | 1.00 x, 210.9 us | 1.00 x, 124.2 us | 1.00 x, 122.5 us |
| sysio.checkpoint | 0.00 x, 0.1 us | 0.00 x, 0.1 us | 0.00 x, 0.1 us | 0.00 x, 0.0 us |
| sysio.wal_write | 0.00 x, 0.0 us | 0.00 x, 0.0 us | 0.00 x, 0.0 us | 0.00 x, 0.0 us |
| sched.run_queue | 1.00 x, 0.1 us | 4.00 x, 0.3 us | 4.00 x, 0.3 us | 4.00 x, 6.7 us |

### engine statement CPU (sys.statement_stats cpu_us/calls, whole run incl. warmup), us per call, median of rounds
| statement | A | R16 | R64 | RN |
|---|---|---|---|---|
| UPDATE acct SET bal = bal + 10 WHERE id = 1 | 4.24 | 4.68 | 3.75 | 3.61 |
| BEGIN | - | 0.60 | 0.49 | 0.49 |
| COMMIT | - | 0.79 | 0.65 | 0.60 |
| INSERT INTO tok16 | - | 7.22 | - | - |
| INSERT INTO tok64 | - | - | 2.90 | 2.84 |

bal check: A r1 ok, A r2 ok, A r3 ok, A r4 ok, A r5 ok, R16 r1 ok, R16 r2 ok, R16 r3 ok, R16 r4 ok, R16 r5 ok, R64 r1 ok, R64 r2 ok, R64 r3 ok, R64 r4 ok, R64 r5 ok, RN r1 ok, RN r2 ok, RN r3 ok, RN r4 ok, RN r5 ok
