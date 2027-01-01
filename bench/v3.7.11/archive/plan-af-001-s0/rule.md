# The rule of PLAN-AF-001-S0's run, written before any timed run

One binary, `d71c6cf4c` built in release with frame pointers, no engine change. The driver is `tools/plan_af_001_s0.py`; its head says what each cell is.

**Method**: `DEV-TMPFS`, the data file on the NVMe, CLA's proposal, adopted under auto gate (runner run 1798818293113), not the operator's. No timed cell writes; the cold cells read the drive, and the time of
a read is kept beside them (`sys.wait_stats`), since a cold figure is the drive's as much as the engine's.

**Rounds**: two timed, the median of the two read with both shown, and one under ASH at 10 Hz, the last, in no median.

**H3 is held** where, at 1,000, 10,000 and 100,000 resident candidates and every N, `seen` less `filter` (the value reached: fetch, latch, copy) is more than `dist` less `seen` (the distance), a row, and in
`dist`'s CPU samples the kernel (`Avx2<...>`, `DistanceOf`) is under the page's fetch and the copy (`memmove`, `DevicePageStore::*` and its hash table, `ValidatePageHeader`, `RawPageType`, `PageRef`, `ResolveSpills`).
It is **refuted** where either fails at any N. The second list holds the row's own fetch too, so it is the weaker of the two tests. 100 candidates are reported and not read for it.

**The probe** is read over the timed rounds' samples together, some 1,000 a cell, each round's p99 beside it: one stall of the drive sets a round's.

**Cold at 100,000 rows is the kernel's read-ahead**: half the relation in key order. It is no figure of a random read.

**The figures S3 and S5 are read against** are `search`'s and the probe's beside it. `dist` is a forecast of the native form, not a reading of it: it sorts nothing and lets no row out.

**What the smoke showed before this** (N 768, one timed round): a search of 1,000 resident rows 2.6 ms against `dist`'s 1.05; 100,000 rows held 1,065 MiB; the probe at 500 a second queued behind itself beside a step that
yields every 2 ms, so it is 200 a second, FA-S0's rate, and two smoke figures of it (33 and 320 ms) are the instrument's.

**Cuts, to fit 25 minutes**: `filter` has a probe beside it at N 768 alone; `seen` and `filter` are not run cold; no cell at more than one core.

**After the review and before any timed run.** `seen` was `v = ?`, whose vector is parsed as text, and `filter` was `a = 5`, which the scan kernel rejects on the page before the copy and the decode every other arm pays: both are an `OR` now, whose
answer needs the row decoded. The warm walk reads the index as well; the probe's relation is one leaf; `perf` runs over `dist` at every N; no statistics are gathered.
