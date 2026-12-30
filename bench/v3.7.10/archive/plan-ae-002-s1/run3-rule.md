# PLAN-AE-002-S1, the rule of run 3, written before it was started

2026-12-30 13:31 UTC. Run 2 read H2 **refuted by its rule 1** in one cell:
`past-1c paced`, p99, `manual`'s mean 1,949 us against `base`'s range 1,142 to
1,234. Three of `manual`'s eight rounds carry it (3,820, 3,382, 2,553); the other five
read 1,133 to 1,197. The same slow mode was read in `base` in run 1 (5,451,
`light`, round 0) and in `endless` in run 2 (2,032), so the question is
whether `manual` enters it more often, or whether it is the host's.

Run 3: that cell alone, 14 rounds, arms `base`, `base`, `manual`, rotated. The two
`base` arms are the A/A. Each read over 1,400 us is kept with its time in
the cell, and the host's dirty and writeback bytes at the cell's start.

**H2 is refuted at this cell** if `manual`'s rounds with a p99 over 1,400 us exceed
`base`'s share at a one-sided Fisher p under 0.05, or if its median p99 or p50
lies outside the `base` rounds' 5th to 95th percentile, worse. Otherwise run 2's
miss is attributed to the slow mode, and both runs are reported.
