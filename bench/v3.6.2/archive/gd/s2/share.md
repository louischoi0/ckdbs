| shape | rows | allocations replayed | of them frames | replay, a statement | frames alone | server CPU a statement (median, [min, max]) | allocator floor, share | frames' floor, share |
|---|---|---|---|---|---|---|---|---|
| `point` | 1,000 rows | 63 allocations | 4 frames | 12,022 ns | 856 ns | 709.87 us [658.68, 799.05] | 1.7 % | 0.1 % |
| `named_point` | 1,000 rows | 61 allocations | 4 frames | 11,282 ns | 870 ns | 581.22 us [480.80, 702.33] | 1.9 % | 0.1 % |
| `insert1` | 1,000 rows | 50 allocations | 1 frames | 9,147 ns | 222 ns | 1128.87 us [1099.35, 1250.27] | 0.8 % | 0.0 % |
| `update1` | 1,000 rows | 53 allocations | 1 frames | 9,671 ns | 217 ns | 1209.61 us [1172.51, 1254.27] | 0.8 % | 0.0 % |
