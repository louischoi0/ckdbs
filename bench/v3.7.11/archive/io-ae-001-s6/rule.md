# IO-AE-001-S6's reading rule, written 2027-01-02 (KST) before the first timed cell

The gate is the operator's first condition of 2027-01-01: no performance regression. Read at C01 and C02 against the
opening commit `fd624122f`, whose two arms `A` and `A2` are one file and together the base, its spread the noise floor.
Nine figures a scenario: throughput, and p50 and p99 of New-Order, Payment, Order-Status and Stock-Level. Delivery is a
deferred queue and is left out. Server CPU is reported and is no bar.

1. **H7** (`B`, the option off, its default): a figure is **red** where `B`'s median of the timed rounds lies outside the
   base's spread on the losing side **and** the one-sided permutation of the loads gives p < 0.05. None red: H7 holds.
   A red one is read once more, that scenario alone with fresh rounds; red in the same figure again is a regression and is
   fixed before the stage lands. Two scenarios of nine figures expect about one p < 0.05 by chance, which is why it is read again.
2. **H4** (`P`, 8 wrong keys 255 times a second; `F`, 64 every 2 ms, the budget's rate): the same test. `P` and `F` both
   decide. Red and repeated: the cost is fixed (the budget's ceiling, the warm's pace), not explained.
3. An arm `P` or `F` whose asks brought in no page measured nothing and is void. `late` asks are reported.
4. The last round is sampled by ASH, reported apart, never in a median.

Amended before the first cell that counts: a first start was stopped after two cells of the opening engine, each 30 s for
12 s of load (1.1 GB of retired log copied a cell). The volumes' logs were trimmed by one start and stop under
`wal_pool_bodies = 1`, and the timed rounds cut from 5 to 4. The two cells are kept in `gate-0-stopped.json` and read by nobody.

## Gate 2, written before its first cell

Gate 1 (`gate-1-three-rounds.json`, engine `50cdcb98d`) read H7 held and H4 refuted: `F` cost C01 21.67 % and C02 14.04 %
of throughput. The fix: the option's setting is a rate, `warm_keys_per_second`, at most 2,000, in place of a bound on
reads in flight. Gate 2 reads the fixed engine with the same arms, the same asks and the same red rule, `P` and `F`
both at the key's widest, 2,000. Its figures are read alone: no cell of gate 1 is pooled into it. Three timed rounds and
one sampled round of arms `A` and `F`. A figure red in gate 2 is read once more with fresh rounds of that scenario; a
figure red in gate 1 and in gate 2 alike counts as repeated. A cell's server is killed at its end, its copy being thrown away.

## Gate 3, written after gate 2 and before its own first cell

Gate 2 (`gate-2.json`, engine `37a629e7c`): H7 holds, none of 18 red; `F` none of 18 red; `P` one of 18, C02's New-Order
p50 (+1.50 %, p 0.012), which gate 1 had red too (+0.56 %). By the rule that is repeated: a regression. The fix: the
rate's ceiling goes from 2,000 to 1,000 keys a second. Gate 3 reads C02 alone, where the red is, with arms `A`, `A2`, `P`, `F`
at the new ceiling, three timed rounds, none sampled, the same red rule. **Any** red figure of `P` in New-Order's p50 is a third
repeat; another figure red for the first time is read once more. C01 and arm `B` are not run again: C01 was not red at twice
the rate, and nothing of the path an instance with no `WARM` runs changes.

## Gate 3's second reading, written after gate 3 and before its first cell

Gate 3 (`gate-3.json`, engine `ecd736149`): `P` none of 9 red. `F` one of 9, Stock-Level p50 (+2.44 %, p 0.012), red for the first
time (gate 2, at twice the rate: +0.47 %, not red). It is read once more: C02, arms `A`, `A2`, `F`, three fresh rounds.
That one figure decides: red again is a regression; not red closes the gate. Any other red figure is reported.

## Gate 3's third reading, written after the second and the review of it, before its first cell

The second reading's rule above let one figure decide. That was narrower than rule 1, and was written after gate 3 was
known; the review found it unsound. `F`'s throughput (-0.74 %, p 0.045) and Stock-Level p99 (+2.53 %, p 0.012) were red there for the
first time and are owed a reading. C02, arms `A`, `A2`, `F`, **five** fresh rounds. Either of the two red again is a regression, and the ceiling
goes down or the stage stops. Neither red: the gate closes. Another figure red for the first time is reported and closes the gate as
narrow on that figure, no fourth reading being taken: nine figures read often enough give one by chance.
