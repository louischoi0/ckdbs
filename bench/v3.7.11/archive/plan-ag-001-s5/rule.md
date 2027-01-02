# The rules of PLAN-AG-001-S5's runs, written before any of them was started

2026-12-31. Binaries: `base`, `origin/dev` at `6a4f8f106`; `new`, that commit merged into the milestone, with the close review's fix, so the two differ by
the milestone alone; `s1`, S1's engine (`e44c5cd2d`), for H4. `base2` is `base` again, the noise floor.

**Methods** (CLA's proposal, adopted under auto gate). `DEV-TMPFS` for C01 to C04: the log on `/dev/shm`, the data file on the host's
NVMe. `DEV-ASIS` for the rest, which writes nothing while timed.

**H2**: `tools/plan_ae_001_s1.py`, `n100k`. Refuted where `st = 1 LIMIT 10` reads above twice `st = 3 LIMIT 10`, p50, no clause.

**H3, H4** (`close_cells.py`, `warm`: 8 loads of 4 rounds). A load is the unit, since a process differs from the next by more than a
block from a block. A cell refutes its hypothesis where the median over the loads of `new` over the base pair is 1.05 or more at p50 or p99.
Under that, `new` worse at p50 by a one-sided permutation of the loads under 0.01 is a stated cost. The order's own wording, every block of
a load 5 % worse, is counted beside the same count of `base2`: it refutes where `new` has at least two such loads more. H4's `EXISTS` is read
against `s1` by the same 1.05, the base being slower for S1's reason.

**`cold`** (3 loads of 2 rounds): reported, no bar. H3 is a warm cell's by its cells; a loss above 1.25 on `device` is named in the head of the file.

**H5** (`plan-ag-001-s3/cap_cost.py`, 3 loads): refuted where `CAP 10000`, 5 % of the rows, passed, reads above 1.25 of the walk at p50.
**H6** (`plan-ag-001-s4/skip_cost.py`, 3 loads): refuted where the walk is faster at p50 with fewer leading values than the relation has pages; the cells
with no `CAP` past 1,024 values are the default bound's and are S4's finding, read beside.

**S0's probe**, once on `new`: orders of magnitude, and the answers, whose rows must be those S0 kept.

**C01 to C04**: `tools/plan_ac_001_s4.py`, 6 rounds, three arms. A loss at p under 0.05 for the throughput or under 0.01 for a type's p50 or
p99, `new` against both base arms, one-sided permutation, Delivery left out. A loss so read stands, and is repeated once at most, under a rule
written before that run. C03 reads the drive and is reported by the same rule.

**Amendment, written after `warm` was read and before the run it speaks of.** By the count, H4 is refuted at "no conjunct on the key, no row
passes": 4 loads of 8 for `new` against 2 for `base2`; H3's `EXISTS` over half a key reads 1.0495 and 3 loads against 3. Those readings stand as
the first run's. Every arm's loads fall into two speeds some 10 % apart, `base`'s too, and what separates the arms there is how many loads fell in
the slow one, which 8 cannot tell. `again`: the two cells and "a conjunct keeps all", 24 loads of 3 rounds, `base`, `base2` and `new`. The hypothesis
of a cell is refuted where the mean of `new` is 1.05 or more of the base pair's, or where `new` has more loads in the slow speed by Fisher's exact
test, one-sided, under 0.05, the speeds split at the middle of the largest gap of all the cell's loads. Under that, the ratio inside the fast speed is the stated cost.

**Amendment, written after `oltpc` was read and before the run it speaks of.** One loss by the rule: C02, Stock-Level p99, +5.0 % at p 0.004,
one of 32 latencies asked at 0.01. It stands as that run's. `oltpc2`: C02 alone, 9 rounds, the same three arms. One question: that p99.
The loss is confirmed at a one-sided p under 0.05 and is then a regression to be fixed before the close; at 0.05 and over it is not confirmed.
Every other figure of the run is reported and judged by nothing.
