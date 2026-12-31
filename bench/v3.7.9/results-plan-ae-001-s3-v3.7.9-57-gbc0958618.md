# PLAN-AE-001-S3 - how rough and how old an estimate still names the right arm

**H4 is refuted as it is written: a sample of 1 % of the leaves does not choose as
well as the exact count.** At 100,000 scattered rows it names the walk for a 0.3 %
value under `LIMIT 10` in 19 % of trials, where the index is 2.5 times faster; at
10,000 rows, where 1 % is one leaf, it misses six cells of 34; on clustered data,
seven of 17. **What decides is how many leaves are read, not what fraction**: 1 % holds at
1,000,000 rows (90 leaves), at the limit, and **200 evenly spaced leaves held at every counted
cell**, clustered data included, where leaves drawn at random need 400 of 901.

**H5 holds in one sense: age adds no error to a sample of the same number of leaves**,
the skew being kept by construction. A sample from before the doubling fails at 1 % as a
new one does, and a row count as old as the sample asks for about twice the leaves
under a `LIMIT`. It says nothing about a skew that moves.

**Rough is still far better than nothing.** The index the engine takes today is the
worse arm at 88 of the 185 cells counted. A 1 % sample leaves 15 whose expected p50 is
more than 15 % over the best arm's, a 5 % sample 3.

Stage S3 of
`instructions/v3.7.0/workorder-plan-ae-001-what-a-skewed-column-costs.md`; `H4`,
`H5`, `R2`, `R3` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-30, 11:18:43 to 11:20:21 UTC |
| Branch, commit | `wf-plan-ae-001` at `bc0958618` (`v3.7.9-57-gbc0958618`): the script, sha256 `74fdbe51...`, was committed with its rules before its first run and not changed since |
| Method | **none: offline** (order S3, R2). No server ran and nothing was timed; the arms and their p50s are S1's, `DEV-ASIS`, `v3.7.9-54-g6fbb56436` |
| Lock | `mlock build`. A first attempt waited 45 min on 2026-12-29 and was cut off seconds into its run, with an empty output; the second waited for nothing |
| Time | 98 s, and a tenth of the 45 min: about 6 of the stage's 25 minutes |
| Baseline | S1's best arm; and the index everywhere, which is what the engine does today |
| Raw | `bench/v3.7.9/archive/plan-ae-001-s3/`: `s3.json` (every cell, every sample size), `report.out`, and `extra.out`, `extra2.out`, computed from it afterwards |

## What was computed

`tools/plan_ae_001_s3.py`. A trial draws whole leaves of the generated relation (111
rows a leaf, 29 for `wide`: S1's rows over its walk's pages), takes the value's share of
the rows read, multiplies it by the relation's row count, and asks S1's price, fitted on
`n100k`, for the arm. 2,000 trials a sample size.

Rules fixed before an arm was read, in the script's docstring:

- **A cell counts where S1's arms pass the bar**: one is 15 % better at p50 in every
  round. 190 of S1's 210 cells do. At five, all `clustered` under `LIMIT 10`, the exact
  count is priced to the wrong arm; they are no sample's fault and are left out,
  which makes 185.
- **A sample holds** where no counted cell is named wrong in more than 5 % of trials.
  The order's H4 gives no tolerance; without one, a single stray trial in 2,000 would
  fail a sample.
- **An unseen value names the index**, today's arm. Taken instead as one row of the
  sample, it changed the smallest sample that held at one relation of eleven (`n1m`
  under `LIMIT 10`, 5 leaves to 1).
- Leaves are drawn at **random** for H4 and H5. **Spaced** leaves, every k-th from a
  random start, are read beside them.

## H4: the order's four fractions

Random leaves of S1's relations; counted cells named wrong in more than 5 % of trials.

| relation | 0.1 % | 1 % | 5 % | 100 % |
|---|---|---|---|---|
| `n10k`, 34 cells | 6 cells (1 leaf) | 6 cells (1 leaf) | 2 cells (5 leaves) | 0 cells |
| `n100k`, 36 cells | 8 cells (1 leaf) | **1 cell (9 leaves)** | 0 cells (45 leaves) | 0 cells |
| `heap`, 24 cells | 6 cells (1 leaf) | 2 cells (9 leaves) | 0 cells (45 leaves) | 0 cells |
| `wide`, 24 cells | 8 cells (3 leaves) | 2 cells (34 leaves) | 0 cells (172 leaves) | 0 cells |
| `pool`, 9 cells | 1 cell (1 leaf) | 0 cells (9 leaves) | 0 cells (45 leaves) | 0 cells |
| `n1m`, 9 cells | 0 cells (9 leaves) | 0 cells (90 leaves) | 0 cells (450 leaves) | 0 cells |
| `n10k-top`, 8 cells | 5 cells (1 leaf) | 5 cells (1 leaf) | 2 cells (5 leaves) | 0 cells |
| `n100k-top`, 8 cells | 5 cells (1 leaf) | 1 cell (9 leaves) | 0 cells (45 leaves) | 0 cells |
| `heap-top`, 9 cells | 6 cells (1 leaf) | 3 cells (9 leaves) | 1 cell (45 leaves) | 0 cells |
| `n1m-top`, 7 cells | 2 cells (9 leaves) | 0 cells (90 leaves) | 0 cells (450 leaves) | 0 cells |
| `clustered`, 17 cells | 10 cells (1 leaf) | 7 cells (9 leaves) | 4 cells (45 leaves) | 0 cells |

Examples of the misses at 1 %, on scattered data:

| cell | true share | crossing | named wrong | the wrong arm costs |
|---|---|---|---|---|
| `n100k`, `ld = 4 LIMIT 10` | 0.3 % | 0.5 to 0.6 % | 19 % of trials | 2.5 times |
| `wide`, the same | 0.3 % | 0.6 % | 17 % | 2.8 times |
| `heap`, the same | 0.3 % | 0.4 to 0.5 % | 19 % | 1.9 times |
| `n10k`, the same | 0.3 % | 1.2 to 1.3 % | 8 % | 3.5 times |
| `n100k-top`, the same | 0.3 % | 0.5 to 0.6 % | 19 % | 2.1 times |
| `n10k`, `ld BETWEEN 1 AND 6` | 4.4 % | 6.0 to 6.3 % | 38 % | 1.5 times |

So H4's exception, "near the crossover", does not cover them: the arms there are 1.5
to 3.5 times apart. `n1m-top`'s 0 cells at 1 % are at the limit: `ld = 3 LIMIT 10` is wrong in
4.1 % of trials, and in 5.8 % on the doubled data.

## The smallest sample that held

Fewest leaves from which every larger sample held too; the sizes tried were 1, 2, 5,
10, 20, 50, 100, 200 and 400 leaves and the four fractions.

| relation | no `LIMIT`, random | `LIMIT 10`, random | no `LIMIT`, spaced | `LIMIT 10`, spaced |
|---|---|---|---|---|
| `n10k` (91 leaves) | 50 leaves, 5,550 rows | 5 leaves, 555 rows | 50 leaves | 5 leaves |
| `n100k` (901 leaves) | 5 leaves, 555 rows | 45 leaves, 4,995 rows | 5 leaves | 45 leaves |
| `heap` (901 leaves) | 20 leaves, 2,220 rows | 45 leaves, 4,995 rows | 45 leaves | 45 leaves |
| `heap-top` (901 leaves) | 200 leaves, 22,200 rows | 45 leaves, 4,995 rows | 100 leaves | 45 leaves |
| `wide` (3,449 leaves) | 100 leaves, 2,900 rows | 172 leaves, 4,988 rows | 100 leaves | 172 leaves |
| `n1m-top` (9,010 leaves) | 5 leaves, 555 rows | 90 leaves, 9,990 rows | 5 leaves | 100 leaves |
| `clustered` (901 leaves) | **400 leaves, 44,400 rows** | **400 leaves, 44,400 rows** | **45 leaves, 4,995 rows** | **100 leaves, 11,100 rows** |

`n100k-top` reads as `n100k`; `n1m` and `pool`, whose few cells lie further from the
crossing, hold from 1 to 9 leaves. `n1m-top` without a `LIMIT` is one cell. `n10k-top`'s `zp = 3`
is wrong in 5.3 % at 50 leaves of 91, inside the noise of the 5 % line (Limits).

- **Under a `LIMIT` the rows needed grow with the relation**, about 555, 4,995 and 9,990 from
  10,000 to 1,000,000 rows, since the crossing share falls (S1: 1.3 to 0.14 %) and a
  sample must hold enough matches to tell two small shares apart. These are steps of a
  coarse ladder of sizes. As a fraction they are 5, 5 and 1 %.
- **Without a `LIMIT`, at `n10k`, the heap and `wide`, most of what is needed makes up for
  the price, not for the sample.** The price crosses at 4.8 % at every size where S1
  measured 6.0 to 6.3 % at 10,000 rows and 7.7 % on the heap, so a 4.4 % value sits beside
  the price's line and far from the true one. Judged by each relation's own measured
  crossing instead, 5 leaves (555 rows) hold at 10,000 rows, 9 on the heap (999 rows) and
  10 on `wide` (290 rows). `n100k-top` gains nothing: its 3.3 % value is close to its own
  crossing of 3.9 to 4.6 %, and needs 10 leaves at 4.3 % (`extra.out`; an exact tail, worked
  out after the arms were read).
- **200 spaced leaves is the one count to carry forward**: no counted cell of any
  relation, as loaded, doubled or sampled before it doubled, is wrong in more than 5 % of
  trials (3.1 % at the worst; the 10,000-row relations have 91 leaves, read whole). 100
  fall short: `wide`'s `ld = 4 LIMIT 10` is wrong in 9.0 % spaced and 5.2 % random, and `heap-top`'s `zp = 3` in 10 to 11 %
  spaced on the doubled data.

## Clustered data, where a leaf sample is at its worst

- **A random 1 % leaves nearly as many cells past 15 %**, 9 of 17 in expectation against 10
  today, though far smaller losses: the worst is 3.5 times where today's is 284. The
  10 % value goes unseen in 38 % of trials and keeps today's arm, 1.5 times slower, 7.7
  under `LIMIT 10`. The hot 95 % value is never missed.
- **Seen, a rare value is overstated**: one leaf of nine makes a 1 % value 11 %, and it
  is sent to the walk, 3.5 times slower, in 8 % of trials.
- **From 45 leaves up, spacing repairs most of it**, since a run longer than the spacing
  cannot be missed: 1 cell wrong against 4 random. At 9 leaves it repairs little, 7 cells
  either way.
- **At five of the 11 `LIMIT` cells the exact count itself names the wrong arm**, the
  five left out. At three of them that arm is today's. At two, the 4 and the 1 % value of
  `st`, the price says walk, 7 and 23 times slower than the index the engine takes today
  (S1): there a statistic does harm, however exact.

## H5: a sample older than the doubling

`before` is a sample of the first 50,000 of 100,000 rows (5,000 of 10,000, 500,000 of
1,000,000), judged by the arm measured at the full size.

| random leaves, scattered, 168 cells | 1 % | 5 % | the whole |
|---|---|---|---|
| a sample of the relation as it is | 20 cells wrong | 5 cells wrong | 0 cells wrong |
| a new sample of the doubled relation | 19 cells | 5 cells | 0 cells |
| a sample from before it doubled | 30 cells | 10 cells | 0 cells |

- **At equal leaves age makes no difference**; a percentage of half the relation is half
  the leaves, which is the third row's difference. `n100k` holds from 5 leaves without a `LIMIT`
  either way, and from 23 under it (a size only the half's fractions tried) against 45.
- **The last column is no finding with today's row count**: both halves are generated with
  the same counts, so the whole old half is the exact count.
- **A row count as old as the sample** still names every arm from the whole old half,
  which is a finding, but a sample then needs more leaves under a `LIMIT` at six of the ten
  scattered relations, about twice as many (`n1m-top` 200 for 100, `n100k` 50 for 23), and fewer at two.
- On clustered data the cells without a `LIMIT` hold from 200 of the
  old half's 451 leaves at random and from 23 spaced; the doubled relation sampled anew holds
  from 200 and 45 of 901. Its `LIMIT` cells were not read, S1 having measured no relation
  that holds a value in two runs.

## What a sample is worth, against the index everywhere

Expected p50 over the best arm's, a cell's misses weighed by how often they come.
Geometric mean over the counted cells, then the worst cell.

| relation | today | 1 % random | 5 % random | 1 % spaced | 5 % spaced |
|---|---|---|---|---|---|
| `n10k` | 1.71, 30 times | 1.03, 1.19 times | 1.01, 1.16 times | 1.03, 1.18 times | 1.01, 1.18 times |
| `n100k` | 2.72, 286 times | 1.01, 1.28 times | 1.00, 1.03 times | 1.01, 1.28 times | 1.00, 1.01 times |
| `heap` | 3.81, 512 times | 1.01, 1.17 times | 1.00, 1.02 times | 1.01, 1.17 times | 1.00, 1.00 times |
| `wide` | 3.28, 289 times | 1.02, 1.32 times | 1.00, 1.03 times | 1.02, 1.36 times | 1.00, 1.01 times |
| `n1m-top` | 3.85, 92 times | 1.01, 1.03 times | 1.00, 1.00 times | 1.01, 1.04 times | 1.00, 1.00 times |
| `clustered` | 2.75, 284 times | 1.33, 3.5 times | 1.09, 2.0 times | 1.24, 3.3 times | 1.04, 1.9 times |

- **The means weigh S1's list of cells, not an application's statements**, and 84 of
  the 185 are `LIMIT 10`. They rank the samples; they predict no gain.
- **A sample can make a well-served statement worse, which today's rule cannot do to
  it.** At 1 % the worst such cell is 1.34 times its best in expectation (`clustered`,
  `ld = 4`); at 5 % 1.16 (`n10k`). An advised plan is fixed, so in practice it is one draw:
  2.5 times slower, one time in five, for the 0.3 % value above.

## What it says for PLAN-AE-002 `[design]`

None of it is decided here. **H4 being refuted, the order (§2) has that reported to the
operator before PLAN-AE-002 is opened**; S4 does it.

- **Recommendation: size a gather in leaves, about 200, spaced evenly, and not in per
  cent.** Basis: they held at every counted cell, on every layout, up to 1,000,000 rows, where they are
  2.2 % of the leaves; by the reasoning above a larger relation needs a smaller part of its
  leaves, which serves the order's first priority. Trade-off: under a `LIMIT` the count still grows past
  1,000,000 rows, unread here; at 100,000 rows it is 22 % of the leaves; and evenly spaced
  leaves can fall in step with data that repeats, which no layout here does.
- **Recommendation: advise the walk only where the sample puts the share clear of the
  crossing, and say nothing otherwise.** Basis: at 5 % of the leaves every scattered miss is a share
  within 1.2 times of the price's crossing; at 1 %, 15 of 20 are within twice, the other five at
  10,000 rows, where the sample is one leaf. Silence costs only what today costs.
  Trade-off: a hot value just past the crossing gets no advice.
- **Recommendation: leave plain `LIMIT` shapes out of the advice.** Basis: on clustered
  data the exact count itself sends two of them to an arm 7 and 23 times slower than
  today's. Trade-off: the largest losses (`st = 1 LIMIT 10`, 30 to 1,470 times) stay with S1's other
  remedy, a walk that stops.

## Limits

- **The price is judged where it was made**: fitted on `n100k`, S1's data, one host.
  Another host moves the crossing, and nothing here says how a server would learn it.
- **The 5 % line has noise of half a point** (2,000 trials), so "smallest that held" is good to
  one step of the sizes tried.
- **The 185 cells are not independent**: the `-top` relations' data is the main ones' again,
  and `n100k`, `heap` and `pool` share one placement; `ld = 4 LIMIT 10` at 100,000 narrow rows is
  counted four times.
- One placement of the rows a relation, sampled 2,000 times. Against the exact
  hypergeometric tail of 1,890 scattered cell and size pairs the widest gap is 6 points,
  at one leaf of 91, where one placement is not every placement; the median is 0.
- The stand-in keeps a count for every value it sees. A real statistic keeps the
  commonest few and lumps the rest; what that loses was not read. Nor was an estimate
  put through S2's join orders.
- A gather's cost was not read; no column gather exists (order §6).
- The skew never drifts, by construction of the data.
