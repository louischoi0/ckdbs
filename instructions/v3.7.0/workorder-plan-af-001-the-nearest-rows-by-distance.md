# Work order PLAN-AF-001 - the nearest rows by distance: `ORDER BY` a distance `LIMIT n` on the step chain, holding n rows, yielding its core, and never the query layer's

Status: **CLOSED 2027-01-01**, opened the same day under auto gate (runner runs 1798818293113, 1798820937784, 1798823475446, 1798825268260, 1798826515443 and 1798829283313, on `wf-plan-af-001` from
`d71c6cf4c`), S0 to S5 landed, S4 opened by Q4; **for the operator: whether an approximate index is worth an order; CLA recommends none now** (S5's results file); written 2026-12-30, gated on TYPE-AC-001's close, which came first. New
letters in `PLAN` (`docs/rules/rule-document-ids.md` rule 2.3); `001` follows
no order. It is the exact search TYPE-AC-001 leaves to "the next order", and
**its close gives the figures by which the operator judges whether an
approximate index is worth an order at all**.

Written by CLA in a claude.ai session on `plan-af-001-top-n-by-distance` from
`bd079c23e` (`origin/dev`, `v3.7.9-57-gbd079c23e`), documents only, on the
operator's words of 2026-12-30 (KST), given in Korean and rendered in
`raft-marks-2026-12-30.md` §3. **Nothing was built for this order, no suite
was run, nothing was measured and no `critics-developer` review was made of
it.** Inside this file `S0`, `R1`, `Q1`, `H1` are `PLAN-AF-001-S0`, `-R1`,
`-Q1` and this order's `H1`.

Tags: `[source-read]` read by CLA at `bd079c23e` with `path:line`;
`[measured]` quoted, with its file; `[design]` CLA's proposal, unbuilt;
`[assumed]` unverified; `[operator]` the operator's word; `[quiet-wrong]` a
rule whose breach is a wrong answer with no error.

Related: `workorder-type-ac-001-a-vector-column.md` (the type and the
distances); `docs/spec/parser-v2.md` I10, I11, I12, I19; `docs/spec/page.md`
§12; `docs/spec/sched.md` §3; `docs/inflight/known-gaps.md` KG-542;
`workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md` and
`workorder-io-ae-001-a-key-warmed-ahead.md` (the disk queue's one unbuilt
primitive).

## 0. What PLAN-AF-001 is

`[operator]` The scope is a conditioned search over vectors that belong to
OLTP rows (TYPE-AC-001-M1), and this order is written next.

`[design]` The statement:

    SELECT id, cosine_distance(embedding, ?) AS d
    FROM docs
    WHERE tenant_id = 7
    ORDER BY d
    LIMIT 10

Its `WHERE` picks the rows by the arms that exist; each one's distance is
computed; the nearest 10 are kept. The answer is exact, so the engine's rule
that a plan changes no result is not touched. No structure is added: this is
a sort key that is computed, on a path that already keeps `n` rows.

## 1. The tree as read `[source-read]`

### 1.1 Why the query layer cannot be left with it

The native grammar takes a column in an `ORDER BY` and nothing computed
(`src/parser/parser.cpp:3489`), so the statement is the query layer's (I19).
There it costs three things, and the memory is the least of them:

- **Its core is held to the end.** The layer's walk is a nested `SELECT` "run
  to its end where it stands" that "takes none" of its yields
  (`src/server/command_dispatcher.cpp:15949`, called at `:16253`). Every other
  session of the core waits for the whole search.
- **A cold page is read on the reactor**: "a walk the query layer drives to
  its end" is on `page.md`'s list of readers that block their core for the
  device's time (`docs/spec/page.md:187`).
- **Every row the `WHERE` kept is held, its vector with it**, and sorted whole
  before the `LIMIT` cuts (`Runner::SortAndCut`,
  `src/exec/query_layer.cpp:1746`). The bound, `sort_max_rows`, counts rows.

`ANALYZE` never reaches the layer, and no administrator's plan does (I19).

### 1.2 What the step chain already does

- **It keeps `offset + limit` rows** in a heap and refuses a row the heap's
  worst beats **before** the row is rendered
  (`include/kds/exec/sort.hpp`, `OutputSort::Admit`;
  `src/exec/sort.cpp:54`).
- **It reads a survivor's columns only**: the filter's columns are decoded
  first (`src/exec/step_vm.cpp:3276`) and the rest for a row that passed
  (`:3451`), so a vector the `WHERE` does not name is fetched for no row the
  `WHERE` drops.
- **It yields**: an outermost walk every 64 pages, an index step every 1,024
  descents, either at 2 ms, the clock asked every eighth
  (`include/kds/exec/step_vm.hpp:377`, `:394`).

### 1.3 What it lacks

- **A call takes columns only.** A literal argument is refused in a native
  `WHERE` (I10, `docs/spec/parser-v2.md:131`; `src/parser/parser.cpp:1664`),
  and a call's compiled form holds `ColumnRef`s and nothing else
  (`include/kds/exec/step_chain.hpp:474`). A distance to a given vector needs
  one.
- **A sort key is a column** (`SortKey`), and a tie falls to the order the
  rows arrived in (`include/kds/exec/sort.hpp:98`), which is the plan's
  `[quiet-wrong]`: two rows at one distance could change places, or one of
  them leave the answer, when an index is created.
- **The slice counts leaves and descents, not the vectors read under them.** A
  leaf of 57 rows names up to 57 var-heap pages, and a walk asks the clock
  every eighth leaf: 456 vector reads between two asks `[design:
  arithmetic]`.
- **A spilled value read under a walk or an index step blocks its core**
  (`docs/spec/page.md:187`), and nothing reads one ahead (`:189`).

### 1.4 Measured before `[measured]`

| what | reading | where |
|---|---|---|
| a distance, 768 dimensions, in cache | 87 to 122 ns by kernel | TYPE-AC-001 §1.4 |
| a page miss the page cache answers | 4 to 5 us | IO-AF-001 §1.2, quoting DE-S0 |
| a page miss the device answers, one at a time | 87 to 91 us in one report, 540 to 551 us in another | the same, quoting DT-S0 and DE-S0 |

`[design]` So a candidate costs what its page costs: resident, a search of
1,000 rows is a fraction of a millisecond; cold, the same search is 0.09 to
0.55 s of one core if its vectors lie on a page each. **The order's risk is
the cold search, not the arithmetic**, and neither figure is a forecast of
this path: S0 reads it.

## 2. The design `[design]`

### 2.1 What the native grammar comes to read

A distance call - one vector column and one constant, a literal, a parameter
or a template's name - in three places:

- an `ORDER BY` key, written out or by its alias, beside other keys or alone;
- the select list, under an alias or bare;
- a `WHERE` comparison, an `UPDATE`'s and a `DELETE`'s with it.

Everything else a distance can stand in stays the layer's. A statement the
native path answers today keeps its parse, its chain and its fingerprint.

### 2.2 One value a row

The chain computes each distinct call once a surviving row, into a slot of the
frame its sort key, its projection and its comparison read. Two calls are one
where the function, the column and the constant are the same.

### 2.3 The order

The computed key goes through `OutputSort` as any key. **The row's tuple key
is the last key of every sort that holds a distance**, ascending, so the
answer is one whatever arm found the rows. A row is asked of the heap before
its other columns are decoded, where S0 shows they cost anything.

### 2.4 The slice

A var-heap page read for a value counts as a page of the slice, and the clock
is asked by that count, on a walk and on an index step alike. No value is read
with a page held that was not held for it before.

### 2.5 The cold search, behind a gate

If S3 finds the reads hold the core or the statement (Q4): the step gathers a
batch of survivors without their vectors - the key, the value's pointer, the
other columns the answer needs - drops every page, hands the batch's var-heap
pages to the disk queue in page order, parks once, and computes on return.
Two to thirty-one values share a page, so page order also reads each once. The
statement's own snapshot keeps a gathered pointer good across the park
(VHEAP-AA-001-R1). It needs the submit-without-waiting primitive IO-AF-001
§1.4 names, built once by whichever order opens first.

### 2.6 Hypotheses

- **H1.** The native form answers the layer's rows, headings and refusals byte
  for byte, but for the order of ties, which the layer leaves to arrival.
- **H2.** A search of 1,000 resident candidates costs its neighbours no more
  than a filter scan of as many rows does today.
- **H3.** Most of a resident candidate's cost is reaching its value - the
  fetch, the latch, the copy into the frame - and not its distance.
- **H4.** A cold search holds its core for its reads, and §2.5 turns most of
  that into a park.
- **H5.** A statement with no distance pays nothing.

## 3. Rules

- **R1 `[quiet-wrong]`. The answer is one, whatever the plan**: each access arm,
  each core count, a walk and a key set, an index there and not there, give
  the same rows in the same order. The tuple key ends every tie.
- **R2 `[quiet-wrong]`. `n` rows are the nearest `n`**: a row leaves the heap
  only when `offset + limit` rows beat it, and a `LIMIT` past `sort_max_rows`
  refuses as it does today, never cuts.
- **R3 `[quiet-wrong]`. A distance is never lowered as a comparison of its
  column**: it is no bound, no key, no probe and no build, as a function
  conjunct is none (`step_chain.hpp`, `FunctionPredicate`'s note).
- **R4.** The layer is the oracle: a cell a form runs both ways, the native one
  and the same statement written so that only the layer reads it.
- **R5.** No page is held across a value's read that is not held today, and
  none across a yield or a park.
- **R6.** `ANALYZE` says what was done: the rows examined, the distances
  computed, the vector pages read, the rows held.
- **R7.** A constant whose dimension is not the column's is refused at the
  compile or the bind, with its byte (TYPE-AC-001-R4).
- **R8.** A shape the native path refuses is still the layer's: no statement
  answered at TYPE-AC-001's close is refused at this one's.
- The standing rules, as TYPE-AA-001's order lists them.

## 4. Items for the operator (PLAN-AF-001-Q), CLA's proposals

Q3 (a) and Q7 are the operator's of 2026-12-30 (`raft-marks-2026-12-30.md` §4).
Every other item is unmarked.

| | item | options | CLA proposes |
|---|---|---|---|
| Q0 | Is the order opened, and how far | (a) once TYPE-AC-001 has closed: S0 to S3 and S5, S4 by Q4; (b) S0 alone; (c) not opened | (a) |
| Q1 | What the native path takes | (a) the three distances alone; (b) every immutable function with a row form, `DATE(ts)` among them | (a): (b) moves statements nobody has asked to move |
| Q2 `[quiet-wrong]` | Ties | (a) the tuple key, ascending; (b) arrival, as every other sort | (a) |
| Q3 `[quiet-wrong]` | A NULL vector under `ORDER BY inner_product(...) DESC` | (a) the engine's rule stands, NULLs largest, so **such rows come first**; the manual says so and shows `AND embedding IS NOT NULL`; (b) a NULL distance is last in either direction, an exception to `null.md` D3 | (a), said plainly in the manual. **Marked (a)** (operator, 2026-12-30) |
| Q4 | The gate of S4, the cold search | (a) built if, at 1,000 candidates off the device, a point read on the same core has a p99 more than twice its p99 beside a resident search `[provisional]`; (b) built regardless; (c) left to IO-AF-001 | (a) |
| Q5 | No `WHERE`, or one that keeps most rows | (a) answered, as any scan is, under `max_rows_touched` and `statement_ceiling_ms`; (b) refused past a count of candidates | (a) |
| Q6 | No `LIMIT` | (a) answered up to `sort_max_rows`, holding keys and rendered rows and no vector the answer does not name; (b) refused | (a) |
| Q7 | The first consumer and its p99 | **answered by the operator, 2026-12-30: there is none** - a vector is a column a client uses as any other (TYPE-AC-001-M6) | no p99 bar: S5 reports the largest candidate count under 1, 5 and 10 ms at p99, resident and cold, and the manual carries the figures |
| Q8 | The README's sentence (TYPE-AC-001-Q9 (b)) | (a) corrected at this close, to the scope of M1; (b) left | (a) |
| Q9 | A `CALL`'s statement ordered by a distance | (a) outside: a body's window is by tuple key (`template.md`); (b) inside | (a) |

## 4a. Marks under auto gate

None is the operator's. Each is **CLA's proposal, adopted under auto gate (runner run 1798818293113)**, 2027-01-01, where §4 has no operator's mark:

| | adopted |
|---|---|
| Q0 | (a): TYPE-AC-001 closed 2027-01-01, so S0 to S3 and S5, S4 by Q4 |
| Q1, Q4, Q5, Q6, Q8, Q9 | (a) each |
| Q2 `[quiet-wrong]` | (a): the tuple key, ascending; over a join, each relation's in written order, since two joined rows share the driving one's (S0's §3.1) |
| S0's method | `DEV-TMPFS`, the data file on the NVMe: nothing is written in a timed cell, and it is TYPE-AC-001-S4's |
| where a computed key and a computed item are kept | **in the lists that exist**, `order_by` and `projection`, and in no list of their own: four `[quiet-wrong]` rows of S0's §3 are an empty list read as none asked for. Trade-off: every reader of a name there meets the new kind, which the compiler shows |
| a `?` inside a call of the select list or the `ORDER BY` | not kept by S1: the statement is parsed at each bind, as today. What that costs is S3's to read, and S5 names it if it stays |
| an output name and a column of one name in `ORDER BY` | the output's, the layer's rule today (S0's §3.1) `[quiet-wrong]` |

Marked while S1 was built, each **CLA's proposal, adopted under auto gate (runner run 1798820937784)**, 2027-01-01:

| | adopted |
|---|---|
| which calls are native | the three distances alone, over one column and one text literal or `?`; in a list or an `ORDER BY` of the outermost block that folds nothing. Two columns there, a `CAST`, a `NULL`, a call inside an expression or a subquery's list stay the layer's |
| an alias | native only where the text holds a distance; every other aliased statement stays the layer's, so its parse and its fingerprint do not move |
| what the native path refuses of such a statement | goes to the layer whatever the code, so the refusal read is the layer's (R4, R8) |
| a locking read `[quiet-wrong]` | refuses a distance or an alias in its list, and a distance in its `ORDER BY`: its keys are read as columns, and an alias of a column's name would claim another row |
| a view's body with a distance | is not absorbed, and is read as a derived table |
| a `?` inside a call of a `WHERE` | not kept either, as §4a's row of the list and the `ORDER BY` |
| a refusal past a `LIMIT` | not met: a walk that stops early computes no distance of the rows it does not read, as every native early stop, where the layer computes them all. H1's "refusals" is read with this exception |

Marked while S2 was built, each **CLA's proposal, adopted under auto gate (runner run 1798823475446)**, 2027-01-01:

| | adopted |
|---|---|
| which sorts end in the tuple key `[quiet-wrong]` | those a key of which holds a distance; every other sort's ties stay arrival's, and so do the layer's, so **R1 is the native path's** |
| when a row is asked of the heap | once every distance the statement names is computed, those the list alone reads too, so a refusal of one is not the order the rows came in |
| a corrupt cell of a beaten row | not read and not reported, as no column a statement does not read is |
| `vector_pages=` | the reads, a page two values share twice: what the slice counts |
| `ANALYZE UPDATE` and `ANALYZE DELETE` | print neither count: R6 is read as the search's |

Marked while S3 was run, each **CLA's proposal, adopted under auto gate (runner run 1798825268260)**, 2027-01-01:

| | adopted |
|---|---|
| Q4's reading | S4 is **opened**: the p99 beside a cold search of 1,000 rows is 3.0 to 4.2 times that beside a resident one, over 2 in both rounds at all three N |
| H2 refuted at 1,000 rows | left: a statement of two slices keeps a read that arrives in its first waiting to its end, as any walk's would, and the slice is the engine's and not this order's |
| no code in this stage | the p99 beside a cold search is past the slice's 2 ms and its last reads; a cold `filter`, which reads no vector, does as much or more, so by the run's rule nothing is asked of this order |
| the turn a yielded walk takes before a read that arrived meanwhile; a vector bound in binary, parsed as text | named with their figures in S3's results file, built by neither S4 nor S5; S5 puts both in `known-gaps.md` |

Marked while S4 was built, each **CLA's proposal, adopted under auto gate (runner run 1798826515443)**, 2027-01-01:

| | adopted |
|---|---|
| the batch | the rows that wait on `read_ahead_pages` distinct pages, 16 by default; no new setting, since this one already says how many named pages a statement asks for ahead, and 0 turns the batch off with the rows' window |
| how the pages are asked for | **not as §2.5 writes it**: all but the last by IO-AF-001's `AskAhead`, in page order, and the last alone handed to the disk queue, on which the statement parks. That is the submit-without-waiting primitive §2.5 needed, so none was built |
| what a gathered row keeps `[quiet-wrong]` | its version's bytes whole, not the key, the pointer and chosen columns: the row is answered by the path that answers any other, from the version the walk judged |
| which statements | a one-step chain whose order holds a distance, a hoisted subquery beside it included. Not a distance the `WHERE` compares or the list alone reads, a join, a key set, a subquery asked per row, a traced or `ANALYZE`d statement, the layer, a write |
| bounds | a page still missing on return is set aside again, and read where the walk stands after 4 parks; 1,024 rows set aside at most |
| which refusal is read | where two rows would each refuse, the one answered first, which the batch may change |
| the crash and the cancel in the park | cells on the two-core rig, not in `ckdbs-sim`: that harness has no reactor to park on |
| the width | 16 stays: 32 pages took the search from 28.1 to 23.5 ms and its neighbour's p99 from 1.87 to 2.47 |
| the tail beside 10,000 cold rows; the cold `filter` | named with their figures in S4's results file and built by nobody; S5 puts both in `known-gaps.md` |

Marked while S5 was run, each **CLA's proposal, adopted under auto gate (runner run 1798829283313)**, 2027-01-01:

| | adopted |
|---|---|
| the close's method | `DEV-TMPFS`, every stage's of this order |
| what is under a bar | a count whose p99 is under it in both rounds, as every smaller one's of the grid is |
| a red cell at one core | read again over ten link orders of both commits and not over the same two files, since the two files hold one placement each (`tools/relinked_keys.py`) |
| a loss of 1 % or more in throughput at p under 0.01 over those orders | a cost too, though inside the spread: found and fixed. A smaller one is stated |
| Payment's p50 beside the searches, red by the rule's letter | read as the queue for C02's one row, by a second run at ten warehouses whose condition was written first |
| an approximate index | **no order written**: the decision is the operator's, and CLA recommends none now |
| `manual/sql/sql.md`'s advice to say `IN ROW` for a search | kept, its factor off the device corrected from 5.8 to 7.5 down to 1.9 to 2.2 |

## 5. Stages

Tag groups, fixed here: **S0 and S1**, **S2 and S3**, **S4 and S5**.

| stage | what | ends in |
|---|---|---|
| **S0** | The premise, no engine code: the statement of §0 through the query layer, as TYPE-AC-001 left it, at 100, 1,000, 10,000 and 100,000 candidates and 384, 768 and 1,536 dimensions, resident and off the device, with a point read beside it on the same core; where a resident candidate's time goes (H3); every reader of a sort key, a projection and a call's arguments | `plan-af-001-s0-premise.md`; a verdict on H3; the figures S5 is read against |
| **S1** | The grammar and the compile (§2.1, §2.2): a call's constant, a computed sort key, the shared value; the `WHERE` form, an `UPDATE`'s and a `DELETE`'s | the suite; the fingerprint corpus unmoved |
| **S2** | The run (§2.3): the heap over a computed key, R1's and R2's cells over every arm, R4's oracle, `ANALYZE` | the suite; the index, Cabin and Waystone contract suites |
| **S3** | The slice (§2.4) and the same grid as S0's; Q4's reading | `[measured]`: H2, H4, the gate's verdict |
| **S4** | §2.5, only if Q4 opens it | the suite; the sim with a crash and a cancel in the park; S3's cold cells again |
| **S5** | The close: `parser-v2.md` I10, I11 and I19, `page.md` §12, `sched.md` §3, `manual/sql/sql.md`, the README by Q8, `known-gaps.md`, `CLAUDE.md`'s vector row; C02 beside a stream of searches, and the overhead A/B on C01 to C04 | the operator's word on landing; the tag; **the figures an approximate index would be judged by, and CLA's recommendation: the operator decides, no threshold does** |

A cell is judged by throughput, p50 and p99, server CPU beside them and no
bar; the last run of a repeated cell collects its waits through ASH. The
method is asked of the operator when S0 opens. FA's co-located point probe
(`instructions/v3.5.0/`, FA's order) is the instrument for the read beside a
search, and the perf archive is read before any cell is run.

## 6. What PLAN-AF-001 does not do

- No approximate search, no index over a vector and no `APPROXIMATE` clause:
  `VEC`'s, unwritten, and by S5's figures perhaps never.
- No search run by more than one core.
- No distance cut short when the heap's worst is already passed.
- No change to what the query layer answers or holds: its walks still run to
  their end, for every other statement it takes.
- No new arm and no statistic: the `WHERE` picks its rows as it does today.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-30

Documents only, from `bd079c23e`. Nothing built, run or measured; no review.
§1.1 to §1.3 were read from source and specs in the writing session; §1.4 is
quoted and its second and third rows were not re-derived from their results
files. Two of these readings corrected TYPE-AC-001, amended the same day (its
§7). Not read: the typer's path for a parameter inside a call, the reverse and
ordered index walks beside a computed key, how a key set's step counts its
slice, and a join whose driving step is not the vector's.

### Q3 and Q7 marked, 2026-12-30

`[operator]` Q3 (a); Q7 answered: no first consumer, so no p99 bar
(`raft-marks-2026-12-30.md` §4). S5's row says what stands in its place. Q4's
gate is a neighbour's p99 and does not rest on Q7.

### S0 - the premise, 2027-01-01

On `wf-plan-af-001` at `d71c6cf4c` (`v3.7.11-144-gd71c6cf4c`), runner run 1798818293113. No engine code. `plan-af-001-s0-premise.md`;
`bench/v3.7.11/results-plan-af-001-s0-v3.7.11-144-gd71c6cf4c.md`, its rule written before any timed run.

- [opened] Under auto gate, its items adopted in §4a.
- [measured] The layer's search at 768 dimensions: 1,000 resident rows 2.63 ms, 10,000 42 ms, 100,000 422 ms and 1,065 MiB held; 1,000 off the device 112 ms. The p99 of a point read
  beside it is the whole statement. The native chain that exists reaches the same rows with a distance in 1.06, 8.7 and 60 ms, and 109 ms cold.
- [verified] H3, at every dimension: 0.22 to 0.77 µs a row to reach the vector, 0.03 to 0.09 for its distance but in one cell (0.45, both rounds, cause not found).
- [verified] H4's first half: 81 to 86 % of a cold search of 1,000 rows is its vectors read one after another.
- [error] §1.3's third bullet and §2.4 describe what TYPE-AC-001-S3 had built: vector pages count in the slice already. S3 is a measurement first.
- [error] §1.2 to §2.1 missed that the native select list has no alias, which §0's statement needs.
- [hypothesis] Q4's gate will open, and H2 may fail by its letter at 1,000 rows, where a statement is shorter than a slice.

Review (`critics-developer`), twice. Of the driver before the run: six faults, fixed by it, two of which bent H3's arms (`seen` carried a vector's parse, `filter`
skipped the row's decode); its four proposals applied. Of the documents after it: a dozen figures and ranges corrected from the raw output, five conclusions
weakened to what was measured, five readers added to the census, two of them `[quiet-wrong]`, and one row that was wrong. None rejected. Its two open questions are
decided in §4a. Left open: the distance of 0.45 µs a row in the one cell of 1,000 rows at 1,536 dimensions, read twice and not explained, to be read again in S3.

Suite: **not executed in this stage**: no build input changed since `2a4d40d81`, on whose inputs `ctest -LE bs-nightly` in Debug read 6,898 passed, 2 skipped, 2 disabled,
0 failed (TYPE-AC-001-S5's log). Budget: about 24 of the stage's 25 minutes, no wait for the lock. Overhead not measured; measured at the milestone's close. No tag: the
group is S0 and S1.

### S1 - the grammar and the compile, 2027-01-01

On `wf-plan-af-001` from `5071baa83`, runner run 1798820937784. No superblock, fingerprint or file format moved.

- [implemented] A distance between a column and a constant on the step chain: in the select list, as an `ORDER BY` key written out or by its alias, and in a `WHERE`, an
  `UPDATE`'s and a `DELETE`'s with it. One slot of the frame a distinct call, past the last step, filled by the conjunct that compares it or after the last one;
  the sort key and the projection read it. The heap of a `LIMIT` was there and holds `n` rows of it now; ties still fall to arrival (S2's).
- [error] The layer pushed a distance compared with integer arithmetic (`l2_distance(v, '[0,0]') < 2 + 1`) to its native walk, which refused it. Present before this
  stage; the layer keeps the term now.
- [error] `[quiet-wrong]`, found by the review and never committed: a locking read took an alias beside a distance and read its `ORDER BY` as the column of that name, claiming and
  answering another row. Refused by name.
- [verified] H1, but for the early stop §4a names: the cells of `DistanceSelect` run each form both ways, and the review set 4,000 random statements and some 170 written
  ones against the build before the stage, with no difference in a row; replies with no `LIMIT` were compared as sets.

Review (`critics-developer`), once: four findings, all applied (the locking read; the sys-view refusal's words; the early stop recorded; a statement bound twice with two
vectors), with its corrections to `types.md`, `manual/sql/sql.md` and the comments that told history. Rejected: dropping the conjunct's fill of the slot, since §2.2 has the
comparison read it; dropping the lookahead for an alias, since the parser would then read every aliased statement to its end and could move what is recorded of it.
The fixes were read by CLA and by the suite, not by a second review.

Suite: Debug, `ctest -LE bs-nightly -j4`, on the build inputs committed: 6,905 passed, 2 skipped, 2 disabled, 0 failed (601 s before the review's fixes, 580 s after). The
fingerprint corpus is unmoved.
Budget: **past the stage's 25 minutes**: the two suites alone took 19.7, beside a build of the whole tree (2.0), its rebuilds and an 11-minute review run beside the first suite; the
stage's whole time was not read. Nothing was cut and nothing was measured. Overhead not measured; measured at the milestone's close. S0 and S1's tag group ends here; no tag is made from `dev` (`rule-dev-branch.md` rule 6).

### S2 - the run, 2027-01-01

On `wf-plan-af-001` from `e8286911a`, runner run 1798823475446. No superblock, fingerprint or file format moved.

- [implemented] A native sort whose keys hold a distance ends in every relation's tuple key, ascending, as written (R1). Under a `LIMIT` a row is asked of the heap once its distances
  are computed and before its other columns are decoded: in the cell of 120 rows with a text out of each, `LIMIT 1` reads 2 texts where no `LIMIT` reads 120. `ANALYZE` prints
  `distances=` and a step's `vector_pages=` (R6).
- [error] `[quiet-wrong]`, met by the stage's own join cell and never committed: the written order was taken from `step_id`, which a planned order has only once it is compiled, so a
  join's ties were the planner's. A bound relation carries its written place now.
- [verified] R1 and R2: `NearestRows` holds 17 arms - a walk, a probe, a declined `CAP`, `INDEX (SKIP)`, a key set, a range, an index union, a Cabin's miss and hits, over a btree,
  a heap and a relation with no index - in both directions at eight cuts, and a join in both written orders under three plans, each against rows worked out by the test. A `LIMIT`
  past `sort_max_rows` refuses. R4: the layer with its ties written answers the same.
- [verified] By the review: 1,528 seeded native replies against the layer or the uncut statement, no difference; 120 over KWP on 8 connections at two cores equal the text protocol's,
  which core served each not read. A statement runs whole on its session's core, so nothing merges rows across cores `[source-read]`.

Review (`critics-developer`), once: no wrong answer on the native path. Applied: the corrupt cell recorded, R1's reach said here and in the manual, `types.md`'s saving held to the cases
that have it, `vector_pages=` called reads, a stale comment in `sort.hpp`, and its three cuts. Not taken: dropping the sub-chain test of the ask, which it offered as an extension
with a cell of its own. The fixes were read by CLA and by the suite, not by a second review.

Suite: Debug, `ctest -LE bs-nightly -j4`, on the build inputs committed: 6,910 passed, 2 skipped, 2 disabled, 0 failed (591 s), the index, Cabin, Waystone and inner-build contract
suites in it; the Waystone suite has two searches more, one of them a join.
Budget: **past the stage's 25 minutes**: two full suites took some 20, the first on the inputs before the review's fixes, beside two builds of the tree (about 2 each) and the targeted runs. Nothing was
measured, so what the early ask saves in time is not read. Overhead not measured; measured at the milestone's close. No tag: the group is S2 and S3.

### S3 - the slice, read, 2027-01-01

On `wf-plan-af-001` at `50d9630ab` (`v3.7.11-150-g50d9630ab`), runner run 1798825268260. No engine code: §2.4 was built by TYPE-AC-001-S3, and by the run's rule none was asked for (§4a).
`bench/v3.7.11/results-plan-af-001-s3-v3.7.11-150-g50d9630ab.md`, its rule written before any timed run; `tools/plan_af_001_s3.py`.

- [measured] The native search at 768 dimensions: 1,000 resident rows 1.17 ms against the layer's 2.62, 10,000 rows 9.1 against 42.6, 100,000 rows 63 ms and 9.7 MiB held. 1,000 rows off the device 110 ms, as the layer's.
- [verified] Q4: a point read's p99 is 4.7 to 4.9 ms beside a cold search of 1,000 rows and 1.1 to 1.6 beside a resident one. **S4 is opened.**
- [refuted] H2 at 1,000 rows: 1.1 to 1.6 ms beside a search against 0.6 to 0.7 beside a `filter`. At 10,000 it holds at 384 and 768 dimensions and not at 1,536.
- [verified] H4's first half, of the native form: 85 to 87 % of a cold search is its vectors read one after another.
- [measured] A `?` inside a call costs each bind 31, 60 and 122 µs at 384, 768 and 1,536 dimensions, 21 to 41 % of a search of 100 rows.
- [refuted] S0's 0.45 µs a row for the distance at 1,000 rows of 1,536: it reads 0.08, by the clock and by server CPU.
- [verified] A read that meets a walk waits for the rest of its slice and the whole of the next, because a yielded walk is queued before the sockets are polled `[source-read]`: beside a cold search of 1,000 rows under 1 % of reads took 1 to 2 ms and half took 2 to 5.
- [measured] A cold `filter` of 1,000 rows sets a neighbour's p99 at 4.7 to 9.0 ms and reads no vector, so that S4 lowers a neighbour's p99 is for S4's cells to show.

Review (`critics-developer`), once, of the driver and the documents after the run: no fault in the driver; some six figures corrected from the raw output and four conclusions weakened or reworded, all in place. The one S4 opens on: **a cold `filter`, which
reads no vector, keeps a neighbour waiting as long**, so S4's own cells must show that batching the vectors lowers a neighbour's p99. Not taken: folding the two drivers' round loops into one, unless S4 reuses them. Left open: why that `filter` reads 7.6 to 9.0 ms.

Suite: **not executed in this stage**: no build input changed since `2d3397283`, on whose inputs S2 read 6,910 passed, 2 skipped, 2 disabled, 0 failed. Budget: 14.4 of the stage's 25 minutes, no wait for the lock. Overhead not measured; measured at the
milestone's close. S2 and S3's tag group ends here; no tag is made from `dev` (`rule-dev-branch.md` rule 6).

### S4 - the cold search, 2027-01-01

On `wf-plan-af-001` at `8ca3b10ab` (`v3.7.11-153-g8ca3b10ab`), runner run 1798826515443. No superblock, fingerprint or file format moved.
`bench/v3.7.11/results-plan-af-001-s4-v3.7.11-153-g8ca3b10ab.md`, its rule written before the timed run; `tools/plan_af_001_s4.py`.

- [implemented] A search by distance sets a surviving row aside where its vector's page would wait, and once rows wait on `read_ahead_pages` pages asks for them together, parks once under `io.var_heap_read` and answers them (§4a says where this is not §2.5's text).
  `page.md` §12.2, `sched.md` §3, `wait-events.md`, `manual/server/server.md` and KG-558 say so.
- [improved] 1,000 rows off the device with a point read beside: the search 107.8, 112.8 and 115.3 ms to 23.0, 28.1 and 51.1 at 384, 768 and 1,536 dimensions, the read's p99 4.94, 4.92 and 4.85 ms to 1.56, 1.87 and 2.59, in both rounds at all three. **The stage stands by its rule.**
- [verified] H4's second half: of a search of 1,000 cold rows 10 to 24 ms is CPU and heap pages read on the core, where A's vector reads held it 90 to 97. ASH's own figure, 0 to 6 ms, is too low, since its sampler runs between two polls.
- [measured] A resident search's p50 moves by -0.5 to +1.2 %, `filter`'s and `dist`'s by under 1.
- [measured] Left as it was: a cold `filter` of 1,000 rows, whose neighbour's p99 is 4.7 to 8.3 ms. Left in part: beside a cold search of 10,000 rows two to seven reads in some 310 wait 4 to 9 ms, the p99 1.5 to 5.3 ms where it was 6.8 to 10.3. Neither cause was looked for.
- [refuted] That a wider window helps both: 32 pages made the search 16 % faster and its neighbour's p99 a third higher.
- [verified] `SearchSetAside`, 10 cells on the two-core rig: windows of 1, 4 and 16 over every step kind on both cores, a page that never arrives, the statement's own transaction and its rollback, writes and a value's release during the park, a cancel in the park, a refusal in a round, a crash in the park and the mount after it.

Review (`critics-developer`), once, of the engine change: no wrong answer. Four defects fixed: the park's wait event named the relation where the page belongs, every sliced statement paid a second coroutine frame at a boundary, and two sentences of the specs were false. Cells it asked for were added
and one copy of the row's answer was kept. Not taken: dropping the trail test of `SetAsideRows`, moving a row's bytes on a second set-aside, reading at once after a park that ended on its fault net. The fixes were read by CLA and by the suite, not by a second review; the results file's figures were checked by CLA against the raw output, by no reviewer.

Suite: Debug, `ctest -LE bs-nightly -j4`, on the build inputs committed: 6,920 passed, 2 skipped, 2 disabled, 0 failed (592 s). `scripts/sim.sh`, release: 386 runs, 0 failures, its multi-core smoke not executed (`ckdbs-sim-mc` was not built).
Budget: **past the stage's 25 minutes**: the suite 9.9, the timed run 8.3, the smoke 3, the simulation 2, and the builds; no wait for the lock. Overhead not measured; measured at the milestone's close. No tag: the group is S4 and S5, and none is made from `dev` (`rule-dev-branch.md` rule 6).

### S5 - the close, 2027-01-01

On `wf-plan-af-001`, the engine at `c65df56c4` (`v3.7.11-156-gc65df56c4`), runner run 1798829283313. No superblock, fingerprint or file format moved in the milestone.
`bench/v3.7.11/results-plan-af-001-s5-v3.7.11-156-gc65df56c4.md`, its rule written before the runs and each addition before the run it governs; `tools/plan_af_001_s5.py`, `tools/relinked_keys.py`.

- [measured] An exact search stays under 1, 5 and 10 ms at p99 to 900, 5,000 and 11,000 rows in memory at 384 dimensions, 700, 4,000 and 6,000 at 768, 400, 3,000 and 7,000 at 1,536; off the device to 20, 160 and 360, 10, 100 and 290, 10, 100 and 310.
- [benchmark] C02 beside 200 searches a second of 1,000 rows runs 11,423 tps, 10,322 on the opening build and 13,309 with none. A session that searches with no pause took half of it in two rounds of three.
- [error] The milestone cost a keyed read sent as text 1.1 % at one core (p 0.0016 over ten link orders): the select list's item had grown, and was moved as the list grew.
- [improved] Two `reserve`s took its instructions back to the opening commit's; it reads -0.3 % (p 0.20).
- [verified] H5, but for what is under the noise: over ten link orders of both commits nothing of `keys`, C02 or C04 is a cost, and C01 is inside the spread. Payment's p50 was red on C02 and C04 with one file each and not over the orders; C02's order_status p99 was red there, and not over ten orders more (twenty together, p 0.15). C03 resolves nothing. A range runs some 12 instructions a row more, 0.4 %.
- [refuted] `keys-1`'s first reading, -1.2 to -4.5 % in 18 of 30 figures, as the engine's cost: over ten link orders the same cells read -1.1 to +0.9 %.
- [measured] S4's reading that 1,536 dimensions gains half of what the others do did not come back: its 1,000 cold rows read 23 ms here, as theirs, and 49.7 there. Why is not known.
- [implemented] The documents: `parser-v2.md` I10, I11, I19 and §7's order, `types.md` §2g, `page.md` §12.2, `sched.md` §3, the manual's counts, its NULL rule (Q3) and its `IN ROW`, the README (Q8), CLAUDE.md's types row, KG-554, KG-558 and KG-559, new.

**Recommendation on an approximate index: none now.** Basis: a condition over OLTP rows leaves few, 6,000 to 11,000 of them are answered exactly in 10 ms, and there is no first consumer. It would be reopened by one whose condition leaves more than about 10,000 rows in memory or 300 off the device at a 10 ms bar, or by a search over everything. Trade-off: that last search is not served.

Review (`critics-developer`), twice. Of the milestone's whole engine change, S1's, S2's and S4's fixes that no review had read first: **no defect**; 100 cells, and 5,754 searches beside writers and a cancelling ceiling, each against rows worked out in Python, none wrong. Its two inexact sentences (I19, `page.md` §12.2) are corrected. Not taken: one resume path for the three parks and two tests merged, some 7 lines with no gain. The second, of the fix and the
documents: the fix correct; in the documents it corrected the per-row slopes, the estimate for a million rows, what placement explains and the manual's figures, and **held the C02 gate to the rule's letter, which is why it was read a third time**. That third reading, its text and the merged documents were read by CLA alone. Its proposal on the searches' stall is in KG-559.

Suite: Debug, `ctest -LE bs-nightly -j4`, on the build inputs of `c65df56c4`: 6,920 passed, 2 skipped, 2 disabled, 0 failed (593 s). The simulation was not run again after S4's 386 of 386: the engine changed by two `reserve`s since.
Budget: **past the close's 80 minutes**: some 90 of runs, the suite's 10 and the builds. Overhead: measured, above. No tag: S4 and S5's group and the milestone end here, and none is made from `dev` (`rule-dev-branch.md` rule 6).
