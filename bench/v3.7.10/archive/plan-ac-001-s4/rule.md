# The rules of PLAN-AC-001-S4's runs, written before any of them was started

Arms: `base` and `base2`, the engine at `726dd41d9` (sha256 `024cf530...`, S0's binary); `new`, the
closing engine. Both base arms are pooled; their distance apart is the noise floor.

**`compile`** (H6), 12 rounds of 4,000 statements a shape and arm. H6 speaks of the seven shapes marked
`in H6`; three more, which hold an `OR`, are reported and gate nothing.
- H6 is **refuted** at a shape where the mean `compile_us` a call of `new` is above the highest of the 24 base rounds (the order's
  "beyond the rep spread").
- Under that, a difference whose one-sided permutation is under 0.007 (0.05 over seven shapes) is **stated as a cost**, not as none.
  It is judged by `oltpc`, since server CPU is no bar (`bench/README.md`).

**`oltpc`**, C01 and C02, 6 rounds, `new` against both base arms, one-sided permutation of the rounds. A loss is read
at p under 0.05 for the throughput or under 0.01 for a transaction type's p50 or p99 (Delivery left out, its reply being a
queue's), as PLAN-AE-002-S5 set it. A loss so read stands, and is repeated once at most, under a rule written before that run.

**The probe** (the order's section 1.2), S0's file unchanged, run once on each binary, the opening one first. Every part A, B and C
row must read its hand-written equal's plan, or no page.

**`compile-update`, added after `compile` was read and before this run was started**: `update` read nothing in `compile`
(2.8 to 7.8 us within the base arms), its log being on the drive. The same shape alone, 12 rounds, every
file on tmpfs, under `compile`'s rule.
