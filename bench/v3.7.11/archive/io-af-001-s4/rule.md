# The rules of IO-AF-001-S4's runs, written before any timed run (2027-01-01)

`o` / `A` / `A2`: dev at `006810a8a` with this milestone's engine taken out (S2's diff `97f5f75c2..c922fdb6b` over src and include
reversed; S3 is not in `006810a8a`). `B`: `dc9d4637e`. So VHEAP-AA-001 is on both sides and no difference is its own.

**H5** (`sweep`, part `close`): cold, paced, two never-miss sessions beside; off, 4, 8, 16, 32 pages; nine shapes; four rounds.
Three figures a shape: the statement's p50, its p99, the neighbours' p99 from the due instant; the neighbours' from the send is stated beside. H5 is
**refuted** where, for every width taken as the one for the rest, some shape's best other width is better by 15 % or more in the median and in
each of the four rounds. The p99 of a slice of fewer than 100 statements is its slowest one and is stated, and decides nothing.

**H6** (part `close-park`): off against 32, five shapes, four rounds. Refuted where the parked sessions' p99 at 32 is above off's highest
round in every round.

**Q5** (part `close-held`): `o`, off, 32; cells `warm` (eight rounds) and `pool` (four); ten reads closed. A figure is **worse** where its
median of the paired ratios is on the losing side and at least 7 of 8 rounds (4 of 4) are. By chance 7 of 8 is 3.5 % a figure, 4 of 4 6.3 %.
CLA's proposal on Q5 is (a): the default stays 0 unless H3 and H4 both stand and H5 names one width.

**Overhead** (`oltpc`): `A`, `A2`, `B` at the default the sweep leaves; C01, C02, C04; the bar of `vheap-aa-001-s6/rule.md`: red where `B`'s median lies outside
the spread of `A`'s and `A2`'s loads together on the losing side, in tps or a type's p50 or p99, Delivery left out. A red figure is looked into and run again.
C03 is not run: VHEAP-AA-001-S6 read its cut form 1,554 to 7,235 tps on one binary.

**Method**: the rig's cells `DEV-ASIS`, as S0 to S3; `oltpc` `DEV-TMPFS`, as the last close. Both CLA's, adopted under auto gate (runner run 1798793707112).

---

**After `sweep`, `warm` and `pool`, before `pool2`.** `pool` read 7 of 30 figures worse for off and 8 for 32 against `o`, where chance gives about two: the 64- and 512-row index
steps by 0.9 to 3.0 %, off and 32 alike. `warm` has off better than `o` on 7. Four rounds do not settle it. `pool2`: the same cell, twelve rounds, a slice of 1.0 s; a figure is worse where the median
ratio is on the losing side and at least 10 of 12 rounds are (1.9 % by chance). **`pool2` is the reading, `pool` is reported beside it.**

---

**After `pool2`, before `oltpc`.** `pool2`: 0 of 30 figures worse at 32 pages, 1 of 30 with the window off: H4 stands. H3 (S2, S3) and H5 (`sweep`: 16 and 32 each serve every shape) stand, so
Q5 (a) gives a default. **16**, since 32 reads the 512 clustered rows slower than off in each round and 16 does not. `B` in `oltpc` is the engine with that default, `read_ahead_pages = 16`.
C01, C02, C04, and **C03w**, which the first rule did not have and a default of 16 makes owed: C01's volume under a pool of 256 MiB, the file held by the operating system's cache. Four rounds and the sampled one; 5 s of rest. The
bar is the one above; a red figure is run again at twice the rounds, and that run is the reading.

---

**After `oltpc-1`, before `oltpc-2`.** Red: C02's tps (-1.5 %) and payment p50 (+3.8 %), C01's order_status p50 (+2.8 %); CPU an operation is 1 to 3 % over in every cell. `oltpc-2`: C01 and C02, eight rounds and the
sampled one, a fourth arm `F`, `B`'s binary with `read_ahead_pages = 0`. `B` against `A` and `A2` by the same bar is the gate. `F` is read to find the cause: red in `F` too is the build's, red in `B` alone the window's.
If the window's stands, the default goes back to 0; if the build's stands, the engine is changed and run again.

---

**After `oltpc-2`, before `oltpc-3`.** `oltpc-2` is red again for `B` (C02 tps -0.8 %, C01 order_status p50 +2.3 %) and `F` is red too, so the build's. The engine was changed: the store asks a miss first without waiting only
inside `storage::ReadWatch`, which a loop holds around a row with others behind it, where every blocking miss of the instance did. `stat1` (four rounds of C02 under `perf stat`): user instructions an operation 1,266 k `A`, 1,274 k
`F`, 1,263 k for the changed engine `W`; cycles 1,061 k, 1,081 k, 1,056 k. `oltpc-3` is the gate for `W` at the default: C02 and C01, `A`, `A2`, `B` = `W`, eight rounds and the sampled one, the same bar. C04 and C03w are not run again: `W` makes
fewer reads without waiting than the engine they held for, and nothing else differs. `sweep2`: `W`'s cold cells, off and 16, three rounds: the gain must be there still. `stall`: the resident `UPDATE`, `A`, off, 16, six rounds, slices that held the core 50 ms counted.

---

**The run above was stopped in `oltpc-3`'s first loads and nothing is read from it.** Two reasons. The rig's `off` wrote no key, so on a build whose default is 16 it was a window of 16: `sweep2` and `stall` had no off (kept as `void-*`).
And the review changed the engine (a key set's watch ends with its descent; an off watch changes nothing). `off` now writes `read_ahead_pages = 0`. All three are run again on the changed engine, `server-W2`, by the same rules; `stall` has fourteen rounds.


---

**After the results file's review, before `twin`.** The review read `b:in64` at 16 pages parking 3.26 to 3.85 times a statement on `server-W2` (`sweep2`) against 1.15 to 1.93 on `server-B` (`sweep`), and its p50 1.5 times as long; the two never ran side by side. `twin`:
`server-B16` at its default (arm `o`) against `server-W2` at 16 (arm `w16`), the nine cold shapes, six rounds, the arms shuffled. The landed engine is **worse** where the median of the paired ratios is on the losing side and at least 6 of 6 rounds are
(1.6 % by chance a figure), on the statement's p50 or the neighbours' p99, or in parks a statement. A worse figure of 5 % or more in the median is a regression: it is looked into and the milestone does not close on it.

(The first `twin` ran one arm, the rig's part `close` having no `o`; void, `void-twin`, nothing read. `twin.py` adds the arm.)
