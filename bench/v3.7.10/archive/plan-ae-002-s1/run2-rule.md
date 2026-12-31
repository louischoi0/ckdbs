# PLAN-AE-002-S1, the rule of run 2, written before it was started

2026-12-30 13:24 UTC. Run 1 (3 rounds) read two cells outside a
spread in the worse direction: `past-1c paced`, `auto`'s p50 above every round
of `manual` (H1); `past-1c update`, `manual`'s mean tps below every round of
`base` (H2). Run 2 repeats those two cells alone, 8 rounds, all four arms,
the same binaries, volume and driver.

A comparison (`auto` and `endless` against `manual` for H1, `manual` against
`base` for H2; tps, p50, p99) is **refuted** where either holds:

1. the arm's mean lies outside the other's lowest-to-highest range, in the
   worse direction (the order's rule);
2. the arm is the worse one in 7 or more of the 8 rounds (one-sided sign
   test, 9 in 256 by chance).

Run 1's figures are reported beside run 2's whichever way it reads. If H1 is
refuted, the gather is cut down and both runs are made again.
