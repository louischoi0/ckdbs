| cell | sampler's session on core | pool counts read | `wal_pool_pooled` | `_taken` | `_refused` | `_overflow` | `_held` | `_built` (window start to end) | `*.body` files, the most seen in the cell's `wal_dir` |
|---|---|---|---|---|---|---|---|---|---|
| c1-b | 0 | read | 0 to 0 | 0 to 0 | 0 to 0 | 0 to 0 | 0 to 0 | 9 to 16 | 0 files |
| c2-b | 1 | **not read: the sampler's session was never on core 0, and the counts are printed on core 0 only** | - | - | - | - | - | - | 2 files |
| c4-b | 3 | **not read: the sampler's session was never on core 0, and the counts are printed on core 0 only** | - | - | - | - | - | - | 4 files |
| c8-b | 1, 2, 3, 5, 6, 7 | **not read: the sampler's session was never on core 0, and the counts are printed on core 0 only** | - | - | - | - | - | - | 3 files |
| c4s-b | 1 | **not read: the sampler's session was never on core 0, and the counts are printed on core 0 only** | - | - | - | - | - | - | 3 files |
| c4r-b | 0 | read | 0 to 0 | 0 to 0 | 0 to 0 | 0 to 0 | 0 to 0 | 9 to 18 | 4 files |
