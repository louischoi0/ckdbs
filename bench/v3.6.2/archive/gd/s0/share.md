| shape | rows | allocations replayed | of them frames | replay, a statement | frames alone | server CPU a statement (median, [min, max]) | allocator floor, share | frames' floor, share |
|---|---|---|---|---|---|---|---|---|
| `point` | 1,000 rows | 65 allocations | 6 frames | 12,514 ns | 1,276 ns | 348.12 us [344.19, 352.49] | 3.6 % | 0.4 % |
| `named_point` | 1,000 rows | 63 allocations | 6 frames | 11,879 ns | 1,311 ns | 321.88 us [312.08, 328.83] | 3.7 % | 0.4 % |
| `insert1` | 1,000 rows | 51 allocations | 2 frames | 9,537 ns | 429 ns | 416.80 us [410.50, 419.93] | 2.3 % | 0.1 % |
| `update1` | 1,000 rows | 53 allocations | 2 frames | 9,780 ns | 433 ns | 426.78 us [420.27, 433.92] | 2.3 % | 0.1 % |
