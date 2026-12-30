# The rules of PLAN-AD-001-S3's runs, written before any of them was started

Binaries: `base`, the engine at `fd629d68f` (sha256 `3736d5d9...`, S0's), run twice as `base` and `base2`; `new`, the
engine as S2 left it; `free`, `new`'s source with `kMaxUnionReads` at 1 << 20, for the crossover alone.

**`grid`, and the cap (Q3).** The crossover of a relation is the least number of keys at which the union's median is above its
walk's. The cap a relation bears is the largest power of two C at which no statement of the grid with at most C reads is above
1.2 times its walk (H3's figure). The constant is the largest C that
- the two relations of 200,000 rows and the one of 1,000,000 bear, in the pool and past it with the file in the page cache; and
- costs the relation of 20,000 rows no more than 1 ms over its walk, collected and dropped or resolved.

The runs with the file off the page cache are reported and set nothing: there the price of a page is the drive's, and the
drive's state is not held. `[design]`, CLA's rule: a loss against the walk is a statement made slower than it was, a union not
taken is only one not made faster, so the first bounds the constant.

**`narrow` (H2)**: refuted where the union's median is above three times the sum of its branches'.
**`decline` (H3)**: refuted where a declined statement's median is above 1.2 times its walk's, by relation. No `LIMIT`.
**`limit` (Q5), `write`, `beside`**: reported, no bar. Q5's adopted answer is reopened only in the order's marks.

**`compile` (H4)**: PLAN-AC-001-S4's driver and shapes unchanged, 12 rounds of 4,000. Refuted at a shape with no `OR` across columns
whose mean `compile_us` of `new` is above the highest of the 24 base rounds; under that, a one-sided permutation under 0.007 is a
stated cost. `update` is read with every file on tmpfs.

**`oltpc`**, C01 and C02, 6 rounds, `new` against both base arms, one-sided permutation: a loss at p under 0.05 for the throughput or
under 0.01 for a type's p50 or p99, Delivery left out. A loss so read stands, and is repeated once at most, under a rule written
before that run.

**The probe**: S0's file unchanged, once on `base` and once on `new`: orders of magnitude, and each form's plan and answer.

**Amendment, written after `grid` was read and before the binary it speaks of was built.** The rule gives C = 8,192: the relations of
200,000 rows and more bear 32,768, and at 8,000 keys the one of 20,000 loses 0.79 ms, where 16,384 would lose more than 1. It leaves
out that a larger cap also drops more: H3 is the order's, holds for every relation, and at 4,096 already reads 1.12 on the 20,000 rows.
So 8,192 is a candidate: `eight`, `new`'s source with that cap, runs `decline` and `limit` (`sweep-eight.json`), and is taken only where no
`decline` cell is above 1.2 of its walk. Otherwise 4,096 stands.
