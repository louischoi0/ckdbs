# PLAN-AE-002-S5, the rules, written before the first measured cell

2026-12-30. Method `DEV-TMPFS`, as S1. Arms: `base` = origin/dev `2e183c7e2`, the
others the merged tree `1b03cdd81` with the close review's fix of one price.

**light** (`past-4c` light, 10 rounds of two orders; base, base2, manual, auto, endless). A pair is
refuted in a measure (tps; read and update p50 and p99) where the arm's mean lies
outside the other's range, worse, or the arm is worse in 9 of 10 rounds. H1: `auto` and
`endless` against `manual`. H2: `manual` against `base`. The same rule is applied to
`base2` against `base`: a measure that the A/A fails in either direction is read as not
decided by the rule, and is said to be.

**oltpc** (C01 to C04, 3 rounds; base, manual, auto). tps and each type's p50 and p99
but Delivery's, a deferred queue. A measure whose mean lies outside the other arm's
range, worse, is a doubt and not a verdict (S1: 7 of 90 by chance). A scenario with a
doubt in tps, or in two latencies, is run again with 6 rounds, both `base` arms among
them, by the light cell's rule with 5 of 6. The overhead of the milestone is `auto` against `base`.

**stops**: 5 rounds, medians, no bar: the order names none.
