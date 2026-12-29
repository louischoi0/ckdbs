# PLAN-AE-001-S0 - the census: what was read before, which statements a skewed column could touch, and whether the instruments work

Stage S0 of `workorder-plan-ae-001-what-a-skewed-column-costs.md`, on
`wf-plan-ae-001` at `f878c3287` (`v3.7.9-52-gf878c3287`). No engine code was
changed and **nothing was timed**. Tags: `[source-read]` at `f878c3287`;
`[measured]` by the kept scripts of §3 and §4, their output in
`bench/v3.7.9/archive/plan-ae-001-s0/` (a Release build of `f878c3287`,
`cores = 1`; counts and replies only), or by the older file named; `[design]`
CLA's, unbuilt. `S1`, `H1`, `Q1` are `PLAN-AE-001-S1`, `-H1`, `-Q1`.

## 0. The answers

| asked | answer |
|---|---|
| Has the index been read against the walk on a skewed column? | **No**, in neither `bench/` nor the perf archive (§1). S1 repeats no kept reading |
| Which scenario statements could the arm choice touch? | Few (§2): `recipe-read` matches 10.8 to 14.0 % of its relation, which is 93 rows, `books-by-genre` 6.25 %, `overdue` at most about 3 %; every other a few rows a key as loaded. None filters a skewed column at a share near a walk's |
| Does the `PLAN` clause force each arm? | **Yes**: 8 shapes, two storage kinds, both arms, `arm=plan` on step 0, nothing declined, the replies equal (the two `LIMIT` shapes by count and predicate only, their rows being no contract); and both orders of a join (§3) |
| Do the generator and the sampler work? | Yes (§4). **On clustered data a 1 % leaf sample misses a 1 % value in 90 % of trials**: H4 is at risk there, and S3 decides it |

## 1. What was read before

`db-perf-archive` at `0c0af0b`: its scenarios, reports, configurations and
queues hold C01 to C04 only, and no pair of an indexed read against a walk.
In `bench/`, beside the order's §1.2:

| statement, 10,000 loans | matched | indexed, p50 | unindexed, p50 | file |
|---|---|---|---|---|
| `books-by-genre` | 1/16 of `books` | 155.5 µs | 148.0 µs | `bench/v3.5.1/results-ef-s2-matched-v3.5.1-6-g72580aa04.md` |
| `books-by-genre` | the same | 58.2 µs | 70.7 µs | `bench/v3.5.1/results-eo-close-v3.5.1-63-g9543cf720.md` |
| `overdue` | about 2.9 % of `loans` | 365.8 µs | 446.5 µs | the first |
| `overdue` | the same | 101.8 µs | 217.4 µs | the second |

- **KG-012's loss is not repeated by the later file, and not refuted by it.**
  The means are 61.4 µs indexed against 73.3 µs, a gain of 16 %, inside the
  indexed cell's 34.6 % spread, which by that file's rule carries no claim.
  The two files differ in client and in storage kind (BTREE only, then
  `s3_books` a HEAP), so they are not one series.
- `books` holds 2,000 rows at that size (`matches` 5): 125 rows matched on
  average. It is a small case; S1's 10,000 rows is the
  smallest size it reads.

## 2. Which statements have an indexed, non-unique predicate `[source-read]`

`tools/eqbench/src/scenarios/` for scenarios 2, 3 and 5; the archive's
`harness/oltpc/src/oltpc.rs` for C01 to C04. Scenarios 0, 1 and 4 create no
such index. Shares are computed from each loader's rules, not counted on a
server.

| where | index | statement | matched |
|---|---|---|---|
| library | `s3_loans (user_id)`, `(book_id)` | `loans-by-user`, `loans-by-book`, `count-by-user` | about 5 rows, at every size |
| library | `s3_reservations (user_id)` | `resv-by-user` | about 2.5 rows |
| library | `s3_books (author_id)` | `books-by-author` | about 4 rows |
| library | `s3_books (genre)` | `books-by-genre` | **6.25 %**, uniform |
| library | `s3_loans (status, due_day)` | `overdue`: an equality and a 61-day range | 0 to 2.9 % expected, median 2.9 % |
| freight | `s2_freights (operation_id)` | `manifest-scan`, `voyage-rollup`, the capacity sum | one operation's freights: about 10 at the defaults (3,000 bookings, 300 operations), growing with the bookings |
| freight | `s2_recipes (cargo_type)` | `recipe-read` | **10.8 to 14.0 %**, 8 types over 93 rows at the defaults |
| order entry | `s5_orders (o_c_key)` | a customer's latest order, `LIMIT 1` | one customer's orders: one as loaded, growing with the run |
| C01 to C04 | `oc_orders (o_c_key)` | the same | the same |
| C01 to C04 | `oc_customer (c_d_key, c_last, c_first)` | a customer by name | 3 a name on average; a district's commonest name 44 to 79 of its 3,000 in a simulation of the loader (870 districts) |

- **Every column here is uniform as loaded**, or nearly, but `c_last`, whose
  largest group is still about 2 % of a district and far less of the
  relation. In C01 to C04 a run then skews `o_c_key`: New-Order draws its
  customer by `NURand(1023)`. That statement reads one customer's orders under
  `LIMIT 1`, a small share of the relation whichever customer it is.
  `loans.status` is uneven (about 66 / 33 / 1 at the values 1, 2 and 0), but
  no statement asks for it alone.
- So no scenario statement can show H1's harm, as CY-S0 found of the join
  order. **Q2's columns stand in for an application, and S1's result says what
  such a column would cost, not that one exists** (order Q2's own caution).

## 3. The `PLAN` clause forces each arm `[measured]`

`tools/plan_ae_001_arms.py`, 10,000 rows, narrow, scattered; output
`arms.out`, every `ANALYZE` reply in `arms.json`. The two storage kinds gave
the same counts in every row, so one is shown. With no clause every shape took
its index (IX9).

| shape | rows returned | index arm: entries read, pages | walk: rows examined, pages |
|---|---|---|---|
| `st = 1` (95 %) | 9,500 | 9,500, 9,501 | 10,000, 91 |
| `st = 3` (1 %) | 100 | 100, 101 | 10,000, 91 |
| `st = 1 LIMIT 10` | 10 | **9,500**, 11 | 10, 1 |
| `st = 3 LIMIT 10` | 10 | 100, 11 | 765, 7 |
| `zp = 1` (13.4 %) | 1,336 | 1,336, 1,337 | 10,000, 91 |
| `un = 50` (1 %) | 100 | 100, 101 | 10,000, 91 |
| `ld BETWEEN 1 AND 5` (1.44 %) | 144 | 144, 145 | 10,000, 91 |
| `ld BETWEEN 7 AND 9` (95.56 %) | 9,556 | 9,556, 9,557 | 10,000, 91 |

What S1 and S2 take from it:

- **The index arm asks for a page a matched row, plus one**, and gives no
  credit for two rows on one leaf. A page here is a request to the pool, not
  a device read. The same arm on clustered data therefore asks for as many
  pages, more of them in a row (reasoned, not run: S0 loaded no clustered relation); S1 reads one clustered cell to say whether
  that moves the crossover.
- **A `LIMIT` does not stop the index's collection**: 9,500 entries are read
  to return 10 rows, where the walk examines 10. `st = 1 LIMIT 10` is the
  likeliest witness for H1, and its loss grows with the relation while the
  walk's cost does not. Whether it reaches Q1's 15 % is S1's.
- **A step is numbered by its written position and printed in the order it
  ran**, so S2 reads an order from the lines, not from the numbers.
- The clause is written after `LIMIT` and takes `AS` for an alias. Five
  examples of `manual/sql/sql.md` used a bare alias (`FROM users u`), which
  the grammar refuses; they are corrected with this stage.

## 4. The generator and the sampler

`tools/plan_ae_001_data.py`: one relation of six `int64` columns, the tuple
key first, **each value's count exact**, so a share is a fact of the
data and not an estimate.

| column | distribution | for |
|---|---|---|
| `st` | 95 / 4 / 1 % | Q2's status column |
| `zp` | Zipf, s = 1, 1,000 values: 13.4 % to 0.013 % | Q2's Zipf column |
| `un` | 100 values at 1 % | the control: the planner's 0.01 is right |
| `ld` | 0.01, 0.03, 0.1, 0.3, 1, 3, 10, 30 and 55.56 % | added to Q2: H2's crossover needs shares the other three do not have |

Scattered or clustered along the tuple key (R3), narrow or with a
`char(200)`, and `doubled` for H5: a second block of the same distribution
after the first, which stays as it was. **H5's doubling therefore keeps the
skew by construction**; a skew that drifts is outside it.

`tools/plan_ae_001_sample.py` reads whole leaves at random, 200 trials, on the
rows a leaf the loaded relation showed (110, narrow). 100,000 rows, the
estimate of a value's share:

| layout | value, true share | leaves read | p5 to p95 | never seen |
|---|---|---|---|---|
| scattered | `st = 3`, 1 % | 1 % (990 rows) | 0.51 to 1.52 % | 0 % |
| scattered | `st = 2`, 4 % | 1 % | 3.03 to 5.35 % | 0 % |
| scattered | `st = 3`, 1 % | 0.1 % (one leaf) | 0 to 2.73 % | 29 % |
| clustered | `st = 1`, 95 % | 1 % | 88.9 to 100 % | 0 % |
| clustered | `st = 2`, 4 % | 1 % | 0 to 11.1 % | **72 %** |
| clustered | `st = 3`, 1 % | 1 % | 0 to 11.1 % | **90 %** |
| clustered | `st = 2`, 4 % | 5 % (5,060 rows) | 0 to 8.7 % | 18 % |
| clustered | `st = 3`, 1 % | 5 % | 0 to 4.35 % | 61 % |

- On scattered data a 1 % sample puts a 1 % value within a factor of 2.5 in
  90 % of trials (0.40 to 1.62 % over the 1 % values of `st`, `un` and `ld`).
- On clustered data it is all or nothing for a rare value. **An unseen value
  is not by itself a wrong arm**: read as "at most a few in 990 rows" it says
  index, which is right for a value that rare if the crossover is above it.
  The harm is a clustered value past the crossover and unseen: `ld = 7`,
  10 %, is unseen in 39 % of trials. What an unseen value is taken as is
  fixed by S3 before it reads the arms.
- At 10,000 rows there are 91 leaves, so the least sample, one leaf of 110
  rows, is already 1.1 %, just over H4's bound of 1 %. What it says of a share
  is this table's one-leaf row, not its 1 % one; S3 states the leaves read
  beside every fraction.

## 5. Corrections to the order's §1.1 `[source-read]`

- **The equality's 0.01 is a floor where a Transition closes the column**: it
  is raised to one in the number of states (`src/exec/join_order.cpp:37-43`).
  A status column with a declared Transition of three states is priced at
  0.33. That is nearer for a hot value and further for a rare one, and it
  reaches the join order only. S2 leaves the column undeclared and says so.
- **A tuple key range closed at both ends is priced by its span**, not by 0.3
  an end; one open at an end still keeps 0.3 (`src/exec/join_order.cpp`,
  `Estimate`). The constants are otherwise for the other columns.

## 6. What this leaves to the next stages

- **S1**: Q4, the method, is marked at its opening. Cells in this order, so
  that a cut falls on the last: `st` and `ld` at 10,000 and 100,000 rows on a
  btree, with and without `LIMIT 10`; one clustered cell, which S3 needs for
  H4; the heap; the wide row; `zp` and `un`; 1,000,000 rows; the cell past
  the pool. Replies are
  compared in every cell (R6).
- **S2**: a fresh server on a fresh volume a capture, since `fixed` keeps the
  first order and `sys.plans` carries it across a restart.
- **S3**: the meaning of an unseen value, fixed before the arms are read.

**Suite: not executed** - no build input changed. **Overhead: not measured**,
nothing was built. The arm check waited for another session's
measurements under the build lock.
