# The rule of `light2`, written before it was started

`light` refutes nothing by its rule, but `manual`'s update p99 read 4,067 µs
against 3,135 and 3,220 in the two `base` arms, worse in 8 of 10 rounds, as `base2` was of
`base`; a permutation of the rounds gives 0.044 one-sided, one of 14 comparisons, and S1's
three rounds leaned the same way (4,398 against 2,957, 0.15). A cell holds about 180
updates, so its p99 is its second slowest.

`light2`: the same cell, base, base2 and manual, 15 rounds. H2 is refuted at the update
p99 if the one-sided permutation of `light2`'s rounds alone, `manual` against both `base`
arms pooled, is under 0.05. Otherwise the reading is not repeated. Both are reported.

# The rule of `oltpc2`, written before it was started

`oltpc` read doubts for `auto` in C01 (tps -3.8 % against `base`, tails), C02 (two p99s) and C03
(two modes, 2,000 and 4,700 tps, in every arm). **No gather took a step in any of
them**, so `auto` ran what `manual` ran, and differed by its volume: another file on the
drive, loaded once and mounted again under `auto`. `manual`, on `base`'s volume, read C01 at -0.2 %.

`oltpc2`: `base` and `auto`, **both on the volume with statistics**, C01, C02 and C03, 8
rounds, the order alternating. The overhead is refuted as "none" at a scenario where the exact one-sided
permutation of the rounds is under 0.05 for tps, or under 0.01 for a type's p50 or p99
(Delivery's left out; 8 measures a scenario). A loss so read stands as one. The `oltpc` figures are reported beside it.

# The rules of `nodrive` and `light3`, written before they were started

`light2` read **H2 refuted** at `past-4c` light's update p99 by its rule: 5,437 µs against 4,000,
p 0.032. The slow calls are stalls of 3 to 13 ms that hold all four sessions, in every arm;
`auto` and `endless`, which run all `manual` runs and more, showed no excess in `light`.

`nodrive`, a diagnostic and no figure of the engine's speed: the same cell with the data file on
tmpfs too, base, base2, manual, 15 rounds, the order drawn at random. **The loss is
the engine's** if the update p99 of `manual` is worse at p under 0.05, or if the stalls over 3 ms are as many
as on the drive; it is the drive's if neither, and the spread would have shown 10 %.

`light3`: on the drive, base, base2, manual, auto, 20 rounds, the order drawn at random, so no arm
keeps a neighbour. H2 stays refuted at this cell if `manual` against both `base` arms is under
0.05 again at the update p99, whatever `nodrive` says. If it is not, the four runs are reported
together, with the pooled reading.

# The rule of `updates`, the last run, written before it was started

`nodrive` read no loss for `manual` (-5.5 %, p 0.72; one stall a cell in every arm), and `light3`
none on the drive (-7.3 %, p 0.94): H2's miss is not repeated. **`light3` read `auto`'s update p99 worse,
+31 % against `manual` and +22 % against `base`, p 0.006 each**; `light` had read
-16 % against `manual`, and `endless`, with four times the steps, -13 %. A p99 over 180 updates is its second
slowest, so no more of these cells will settle it.

`updates`: the same volume, pool and pauses, the 4 sessions updating alone, 10 s a cell: some 3,400
updates, whose p99 is the 34th slowest. base, manual, auto, endless; 10 rounds, the order at
random. The gate is the update p99, one-sided permutation: **H1 is refuted** if `auto` or `endless`
is worse than `manual` at p under 0.017, **H2** if `manual` is worse than `base` at p under 0.017
(three comparisons). p50, p95 and tps are reported and gate at the same level. No run follows this one: if it refutes, the
gather is cut down as the order says, and that is a stage of work.
