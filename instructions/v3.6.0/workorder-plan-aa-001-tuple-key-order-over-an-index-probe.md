# Work order PLAN-AA-001 - `ORDER BY <tuple key> [DESC] LIMIT n` over an index probe that pins its whole key: the index walked in entry order, the sort dropped, the LIMIT stopping it

Status: **OPEN 2026-12-08** on the operator's `/go-ahead-achieving-milestone plan 001`, Q1 to Q7 adopted on that standing go-ahead (`raft-marks-2026-12-08.md` §5), worked on worktree `plan-aa-001-tuple-key-order` from `540b5a9d3`. Written 2026-12-08. Written by CLA in a claude.ai
session in a clone's checkout at `9f1ddb36` (`origin/dev` and `origin/main`
both), documents only, on the operator's words of 2026-12-08, given in
Korean and rendered here: *"Write a milestone for the proposal below"*,
over CLA's proposal in the same session (`raft-marks-2026-12-08.md` §4).
**Nothing was built, run or measured.** Inside this file `S0`, `R1`, `Q1`
are `PLAN-AA-001-S0`, `-R1`, `-Q1`.

**Follows CV** (`instructions/v3.4.0/workorder-cv-ordered-index-walk.md`,
closed): CV built the ordered index walk (O1), its reverse (O3) and the
reverse tuple key walk (O2), and its survey set aside the case this order
takes - a lone tuple key order key over an index step - with the sentence
"the two elisions cannot meet" (CV §4, quoted in §1.1). A new id at `001`
in a new category, `PLAN` (`docs/rules/rule-document-ids.md` §3, §4); it
changes none of CV's stages.

**Sources**: `src/exec/step_compiler.cpp`, `src/exec/step_vm.cpp`,
`include/kds/exec/step_chain.hpp`, `docs/spec/index.md` (IX4b, IX6, IX8a,
IX8c, IX9) and `docs/inflight/known-gaps.md` (KG-342 to KG-345) at
`9f1ddb36`; the perf archive, `louischoi0/df-perf-archive` at `59ae64e`
(`cases/DBC02-KDS-0025/r1`, `cases/DBC02-PGS-0004/r1`,
`harness/oltpc/src/collect.rs:257`).

Tags: `[source-read]` at the commit named above beside the file;
`[design]` CLA's reading, unverified; `[measured]` another file's figure,
cited; `[quiet-wrong]` a point where a wrong build answers without an
error.

## 0. What PLAN-AA-001 is

`[measured]` The perf archive's OrderStatus reads a customer's latest
order with

    SELECT o_key, o_entry_d, o_carrier_id FROM oc_orders
    WHERE o_c_key = ? ORDER BY o_key DESC LIMIT 1

over `oc_orders` (a btree keyed `o_key`) and its one-column index
`oc_orders_cust (o_c_key)`. In `DBC02-KDS-0025` rep 1 (`v3.6.22`, 600 s)
the shape ran 110,763 times at **119.8 `rows_examined`, 120.8 `pages` and
471.5 us `cpu_us` a call** (477.4 us `total_us`), to return one row.

`[source-read]` The index already holds the order the statement asks for:
an entry sorts by its whole key and then its tuple key (IX4b), so the
entries under one `o_c_key` ascend by `o_key`. The compiler does not use
it: the step stays a plain index probe, every match is collected and
resolved, and a top-N sort picks the row (§1.1).

`[design]` The order makes that statement class - a driving index step
whose equalities pin every key column of its index, one order key that is
the tuple key, a `LIMIT` - an entry-order walk of the index (IX8c), forward
for ascending and from the high end down for descending, the sort dropped
and the walk stopped by the `LIMIT`. The executor's walks exist
(`RunOrderedIndexStep`, `RunReverseOrderedIndexStep`); what is missing is
the compiler's annotation and the proof that the two `[quiet-wrong]`
checks CV-R2 set still hold over it.

A customer's orders grow for the life of the data, so the cost today is
linear in a count nothing bounds; after the order it is the `LIMIT`'s.

## 1. Survey

### 1.1 What the code holds `[source-read]` at `9f1ddb36`

1. **The descending elision skips an index step.** Section 5a's
   `one_tuple_key` test (`src/exec/step_compiler.cpp:4397-4400`) finds the
   lone tuple key order key, and under a `LIMIT` the reverse walk is set
   only where the driver is `kScan`, `kFilterScan` or `kRange`
   (`:4421-4429`). The comment above it says so: "A key set, an index or a
   Cabin arm is another kind and keeps it too" (`:4393-4394`).
2. **The ordered index choice is never asked.** `DriverOrderOf`
   (`:1630-1651`) drops a last order key on the tuple key "because an entry
   sorts by its whole key and then its tuple key (IX4b)"; on a btree
   relation a statement whose only key is the tuple key is left with no
   column (`:1640-1646`), and `if (order.cols.empty()) return
   std::nullopt` (`:1649`). `OrderedIndexChoiceOf` (`:1693-1740`) runs only
   under a `DriverOrder` (`:4233`).
3. **The ascending elision fires, over a collection.** `EmitsTupleKeyOrder`
   lists both index kinds (`include/kds/exec/step_chain.hpp:196-205`), so
   an ascending lone tuple key sort is cleared (`:4419-4420`). The step
   then runs IX8a: it collects every matching entry's tuple key, sorts the
   set into tuple key order and resolves from it. **Whether a `LIMIT` stops
   that resolve, and what it has read by then, is not read here** (S0).
4. **The walks the annotation would select exist.**
   `EmitOrder::kIndexKeyForward` and `kIndexKeyBackward`
   (`step_chain.hpp:223-238`) dispatch at `src/exec/step_vm.cpp:1558-1563`
   to `RunOrderedIndexStep` (`:1995`) and `RunReverseOrderedIndexStep`
   (`:2101`); the key check runs for any `IsIndexOrder` step (`:3439-3445`,
   `OrderedKeyMatches` `:2274`), the seen set is the walk's own (`:2111`),
   and a decline keeps the index's order (`RunOrderedDecline`, `:2104`).
5. **CV set this case aside on purpose.** CV §4's survey of "every
   assumption of IX8a's order downstream of an index step": "An ordered
   index step does not emit tuple key order, but the two elisions cannot
   meet: the ascending one fires only for a lone tuple key key, and an
   ordered index walk is taken only for keys that begin with an index
   column" (`instructions/v3.4.0/workorder-cv-ordered-index-walk.md:292-298`).
   This order makes them meet, so that survey is done again (R2).
6. **The spec's rule reads on the case without saying so.** IX9's last
   rule takes "the indexes whose key columns are exactly the equality
   prefix the ladder's own index choice used, in any order, followed by
   the `ORDER BY` keys - one direction, a last key on the tuple key
   allowed" (`docs/spec/index.md:779-802`). With the tuple key the only
   order key, "followed by the `ORDER BY` keys" is followed by none: an
   index whose key is exactly the equality set. The spec does not exclude
   it; the code does, at item 2.
7. **Known gaps beside it**: KG-343 (a descending tuple key order without a
   `LIMIT`, or over a key set, a build or a Cabin arm, is a sort), KG-342
   (a reverse walk is priced without its descents), KG-345 (an ordered
   index walk resolves entry by entry, a residual's rejects included).
   None names an index probe under a lone tuple key order key.

### 1.2 What the perf archive reads `[measured]`

`df-perf-archive` at `59ae64e`; C02 is 1 warehouse, 16 terminals, 600 s;
`sys.statement_stats` read at the window's edges
(`harness/oltpc/src/collect.rs:257`: `calls`, `total_us`, `rows_examined`,
`pages`, `cpu_us`).

| | KDBS `DBC02-KDS-0025` rep 1 (`v3.6.22`) | PostgreSQL `DBC02-PGS-0004` rep 1 (17.12) |
|---|---|---|
| calls | 110,763 | 85,167 |
| a call | 471.5 us `cpu_us`, 477.4 us `total_us` | 2,203 us `mean_exec_time`, stddev 13,806 us |
| read a call | 119.8 `rows_examined`, 120.8 `pages` | 11,398 `shared_blks_hit` |
| OrderStatus p50 / p95 / p99 (3-rep median) | 0.62 / 5.98 / 14.1 ms | 0.18 / 0.68 / 81.5 ms |

- KDBS's `sys.access_stats` for the same rep (from the engine's start, the
  ramp-up included): `oc_orders` `IndexProbe` on `o_c_key`, 134,116 calls
  over 13,690,291 entries, 102 a call.
- PostgreSQL holds the same index (`configs/PGS-0004.json`,
  `secondary_indexes`). Its mean is a few calls' - p95 of the whole
  transaction is 0.68 ms and p99 81.5 ms - so its usual call is cheaper
  than KDBS's every call. Why its slow calls are slow is not in the
  archive (no plan was captured); unverified.
- OrderStatus is 4 % of the mix, and C02's NOPM follows the commit wait
  (the archive's twelve reps of `KDS-0025`, `-0027`, `-0028`). **No NOPM
  gain is expected of this order** (H5).

### 1.3 What the readings say `[design]`

- The cost is the resolve: about 120 base descents and decodes a call for
  one row out, at about 4 us each. The entries themselves are one or two
  index leaves.
- It grows: the window added about 1.25 million orders over 30,000
  customers, about 42 a customer, to a base of about 100 an entry set. A
  longer run or a larger history reads proportionally more.
- The same shape is general, not the archive's alone: "the latest row of
  a parent" - a customer's last order, an account's last entry, a device's
  last reading - is an index on the parent's key and an order by the
  child's own key.

## 2. The hypotheses `[design]`

- **H1 - the order is already there.** Under equality on every key column
  of an index, the entries the probe's bounds admit are in tuple key order
  (IX4b), ascending; walked in entry order they are the statement's order,
  and from the high end down its descending order, ties vacuous (a tuple
  key is unique). Rows resolved are the `LIMIT`'s and `OFFSET`'s, plus the
  entries the key check and the residual drop.
- **H2 - the ascending form pays too.** IX8a's collection reads every
  matching entry before the first row leaves; whether it then resolves all
  of them under a `LIMIT` is S0's to read (§1.1 item 3). If it does, the
  ascending statement costs what the descending one does and the order
  covers both; if it stops, the ascending gain is the collection only.
- **H3 - a string column in the equality set does not break the order
  `[quiet-wrong]`.** IX6 truncates a string key, so entries of different
  values can share their encoded bytes; they then sit in tuple key order
  among themselves, the other values' entries interleaved. The residual's
  equality drops those, and what remains is still ascending by tuple key.
  CV-Q7 (a) excluded a string **order** key; here the order key is the
  tuple key and the string is pinned. To be proved by a cell, not argued.
- **H4 - a stale entry costs a descent and no answer `[quiet-wrong]`.**
  Maintenance is append-only (IX1): a row whose `o_c_key` moved keeps an
  entry at each value. `OrderedKeyMatches` lets a row out only from the
  entry its visible version is filed under, and it runs before the row is
  counted toward the `LIMIT`. To be read in S0 (the order of the check and
  the count) and pinned by a cell.
- **H5 - the gain is the statement's, not the mix's.** The shape's
  `rows_examined` falls from about 120 to about 1 a call and its `cpu_us`
  to the order of a keyed read through an index (tens of microseconds);
  OrderStatus's p50 and p95 fall; C02's NOPM does not move outside its
  rep-to-rep spread.
- **H6 - a heap is the same.** A heap relation's secondary index entries
  sort by key and then tuple key as a btree's do (IX4b), so the class
  holds there; `DriverOrderOf`'s heap arm (`:1642-1644`, EB-S1) already
  treats a heap's tuple key as an order column and must not be taken twice.

## 3. Rules

- **R1 `[quiet-wrong]` - byte for byte against the sort.** Every cell
  compares the elided statement's reply with the same statement's under
  `indexes = off` and under a plan that keeps the sort, as the index
  contract suite does. A reply that differs in order, in a row or in a
  count fails the stage.
- **R2 - CV's downstream survey is done again** for a step that is both a
  lone tuple key order and an index order: every reader of
  `EmitsTupleKeyOrder`, of `IsIndexOrder`, of `step.emit_order` and of
  `chain.sort_keys`, the join planner's price of an elided chain, CC-Q10's
  `written_sorted`, access statistics and Waystone. S0 lists each with its
  line and its verdict before S1 builds.
- **R3 - the plan stays `f(shape, catalog)`.** No statistic is read; among
  several indexes whose key columns are exactly the equality set, the
  lowest `index_oid`, as CV-Q3 (a).
- **R4 - nothing is displaced.** A lookup, a key set, a correlated probe, a
  longer prefix and a unique index pinned whole (one row at most) keep
  their arms. A pin that names another index, or a class the walk is not,
  is honoured as IX9 has it.
- **R5 - the `LIMIT` counts rows let out**: after the key check, the seen
  set and the residual, before nothing.
- **R6 - the decline keeps the order** (`RunOrderedDecline`): under
  `indexes = off` or an index gone under the chain the reply is the same
  rows in the same order (KG-344's cost stands).
- **R7 - under a `LIMIT` only** (CV-Q2 (a)); KG-343 stands for the rest.
- **R8 - the driving step only**, a statement with no aggregate, as CV.
- **R9 - no new setting and no new name.** `ANALYZE` shows the step as the
  ordered walk does today (`order=index_desc`, `plan_printer.cpp:188`).
- **R10 - the spec moves with the build**: `docs/spec/index.md` IX9's last
  rule and IX8a/IX8c's boundary, `docs/spec/parser-v2.md` I11/I12 where
  they name the elisions, and `docs/inflight/known-gaps.md` (KG-343's
  list, and a new entry for whatever the close leaves).

## 4. Items for the operator (PLAN-AA-001-Q), CLA's proposals

| | the question | options | CLA proposes | mark |
|---|---|---|---|---|
| Q0 | Is the order opened | (a) yes (b) no | - | `[operator]` (a), opened 2026-12-08 by `/go-ahead-achieving-milestone plan 001` |
| Q1 | The form | (a) the entry-order walk (IX8c) where the equalities pin the index's whole key - reads the `LIMIT`'s entries. (b) IX8a's collection kept and resolved from its high end under a descending order - any index step, reads every entry and resolves the `LIMIT`'s rows. (c) both: (a) where the key is pinned whole, (b) elsewhere | (a). It is the smaller statement of the class, its cost does not grow with the entry set, and its walks and checks exist. (b) is a second order if S0 finds a consumer for it | (a), adopted on the standing go-ahead |
| Q2 | The ascending direction | (a) both directions take the walk (b) descending only, ascending left on IX8a's collection | (a) if S0 finds the ascending form resolving or collecting every match (H2); else (b) | (a), adopted on the standing go-ahead (S0 census §1) |
| Q3 | Heap relations | (a) included (H6) (b) btree relations only | (a), behind its own cells | (a), adopted on the standing go-ahead |
| Q4 | A string column in the equality set | (a) included, on H3's cell (b) excluded: such an index keeps the sort | (a) if the cell holds; (b) at the first doubt - it costs the class nothing the archive's shape needs | (a), adopted on the standing go-ahead, on S2's cell |
| Q5 | The measurement | (a) the shape alone on a built data set: `rows_examined`, `pages`, `cpu_us` a call at 10, 100 and 1,000 rows under one key, both directions, base against build. (b) (a) and one C02 case in the perf archive, three reps | (a). The archive's `KDS-0025` is the base reading already (`CLAUDE.md`, Working Rules: the archive is read before anything is measured again), and H5 expects nothing of NOPM | (a) as revised: base and build interleaved in S3, `DEV-ASIS`; adopted on the standing go-ahead (`raft-marks-2026-12-08.md` §5) |
| Q6 | The close's bar | (a) `rows_examined` a call no more than `LIMIT + OFFSET` plus the dropped entries at every size of Q5, and no cell of the suite moved (b) (a) and a `cpu_us` figure | (a) | (a), adopted on the standing go-ahead |
| Q7 | The join planner's price of the new elided chain | (a) as CV's: the rows the `LIMIT` lets out, KG-342 standing (b) priced with its descents | (a) | (a), adopted on the standing go-ahead |

## 5. Stages

Four stages, one group; the close tags (`CLAUDE.md`, Version Management).

| stage | what | leaves |
|---|---|---|
| **S0** | **The census, nothing built.** (i) IX8a's step under a `LIMIT`, ascending: what it reads and resolves (H2). (ii) The order of `OrderedKeyMatches`, the seen set, the residual and the `LIMIT`'s count (H4, R5). (iii) R2's survey, each reader with its line and verdict. (iv) H3 and H6 read in the source. (v) The base figures of Q5 (a) on the build's parent commit | `plan-aa-001-s0-census.md`; Q1 to Q4 marked or re-proposed on it |
| **S1** | **The annotation.** The compiler takes the walk for the class of §6; `ANALYZE` shows it; the decline path reached | compile cells (`tests/index_compile_test.cpp`): the class taken, and each of §6's exclusions not taken |
| **S2** | **The answers.** Equivalence cells against the sort (R1) in `tests/ordered_walk_test.cpp` and the index contract suite: both directions, `OFFSET`, a `LIMIT` above the match count, no match, a residual on a non-key column, a stale entry (the key column updated, both views), a covered column's move (the seen set), a string column in the equality set (H3), a heap (H6), a multi-column index pinned whole, a divide and a root growth during the walk, a yield mid-walk, `indexes = off`, the index dropped under the chain | the cells green; the spec moved (R10) |
| **S3** | **The read and the close.** Q5's figures, base against build; the suite; the close | `results-plan-aa-001-s3-<describe>.md`; the close's entry here; `milestones.md`, `index.md` |

## 6. The design `[design]`

**The class.** A `SELECT` with a `LIMIT`, no aggregate, whose `ORDER BY` is
one key, the driving relation's tuple key, in either direction; whose
driving step the ladder left a `kIndexProbe` with no key set, no
correlated key and no range (`eq_prefix` equal to the index's `nkeys`, not
`ranged`); on an index that is not unique-pinned to one row by the same
equalities (that step is a lookup's work and needs no order).

**The change.** One place: where section 4 asks `OrderedIndexChoiceOf`
(`step_compiler.cpp:4233`), the class is recognised - by `DriverOrderOf`
returning an order with no column and a flag for "the tuple key alone", or
by a sibling test beside it; S1 chooses - and the step's `emit_order` is
set `kIndexKeyForward` or `kIndexKeyBackward` over the probe the ladder
already encoded. Section 5a then clears the sort through its existing
`IsIndexOrder` arm (`:4437-4439`), and its `one_tuple_key` arm must not
also act on the step (the ascending `EmitsTupleKeyOrder` clear at `:4420`
is harmless there but is read in R2's survey).

**Not taken, each a compile cell in S1**: no `LIMIT`; a second order key;
an order key that is not the tuple key (CV's own class, unchanged); an
index whose key the equalities pin only in part (its entries are then in
the next key column's order, not the tuple key's); an index range; a key
set, a build or a Cabin arm; a step that is not the driver; an aggregate;
a pin naming another arm.

**What it costs where it is taken.** Forward: one descent to the low
bound, then entries in place. Backward: a seek by key a leaf
(`index::IndexFetchLeafAtOrBelow`), as CV O3. Each row let out is one base
descent. A statement whose residual rejects most of the key's rows reads
entry after entry to find its `LIMIT` (KG-345's cost, no worse than the
collection it replaces).

## 7. What PLAN-AA-001 does not do

- An index pinned in part, a range on the index, or an order key past the
  tuple key: CV's rules stand as they are.
- Q1 (b)'s resolve of IX8a's collection from the high end, unless the
  operator marks it.
- A descending tuple key order with no `LIMIT`, or over a key set, a build
  or a Cabin arm (KG-343).
- The reverse walks' price (KG-342).
- An index-only read: an index is a filter and never a projection source
  (`docs/spec/index.md` §7); each row let out is still resolved.
- The archive's other read shapes: the StockLevel join and the customer
  search by last name read the rows they need today and cost more a row
  than PostgreSQL's; that is the executor's, not this order's.
- The perf archive's driver, and anything of PostgreSQL's plan.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-08, not opened

Written from `9f1ddb36`, documents only: this file, its rows in
`instructions/v3.6.0/index.md` and `instructions/milestones.md`, the
category `PLAN` in `docs/rules/rule-document-ids.md` §4, and
`raft-marks-2026-12-08.md` §4. Nothing built, run or measured; no review.
Q0 to Q7 open.

### S0 to S2, 2026-12-08, on worktree `plan-aa-001-tuple-key-order` from `540b5a9d3`

Opened on the operator's `/go-ahead-achieving-milestone plan 001`; Q1 to Q7
adopted on that standing go-ahead (`raft-marks-2026-12-08.md` §5), Q5 as
revised (base and build read side by side in S3, `DEV-ASIS`).

- **S0** - `plan-aa-001-s0-census.md`: IX8a under a `LIMIT` collects every
  match and resolves only the `LIMIT`'s rows (H2, Q2 (a)); the key check
  runs after the residual and before the count (R5, H4 hold); R2's survey
  finds one reader CV did not weigh, the pinned form (`FormOf`); H3 and H6
  read. The base figures move to S3 (§5 of the census).
- **S1** - `src/exec/step_compiler.cpp`: `DriverOrder::tuple_key_alone`;
  `DriverOrderOf` returns the lone tuple key order; `PinsItsIndexWhole`;
  section 4 sets the walk's `emit_order` on the ladder's own probe where CV's
  choice declined, the pin names no form or `ORDERED`, and the probe pins a
  non-unique index whole with no hashed home. Compile cells:
  `TupleKeyOrderTest.WhatTheWalkDoesNotTake` and `.APinnedFormIsHonoured`
  in `tests/ordered_walk_test.cpp`, beside the answers, rather than in
  `tests/index_compile_test.cpp` as §5 named - they read `ANALYZE` as that
  file does. Not given a cell: a non-driver step, an aggregate, a correlated
  probe, a build or Cabin arm (each declined before the class is asked, by
  `i == 0`, `DriverOrderOf` and `PinsItsIndexWhole`'s guard), and a hashed
  home.
- **S2** - the answers: `TupleKeyOrderTest` (both directions at windows
  below, at and above the match count, `OFFSET`, no match, a residual, a
  whole composite key permuted, moved keys, a moved covered column,
  deletes, a string key past its stored prefix (H3), a heap (H6), a heap's
  covered column), `PinnedOrderRigTest` (divides under the walk while it
  yields, both directions, `tests/walk_slice_rig_test.cpp`), and eight
  statements in the index contract suite's shared set (indexed, backfilled,
  `indexes = off`, no index). R10: `index.md` IX9, `parser-v2.md` I11 and
  FO-S2's exception, `known-gaps.md` KG-343, `manual/sql/sql.md`.
- **Review** (`critics-developer`): **a heap's covered column was read at
  the tuple key's end, not past its rowid**, in `CollectEntry` - CV's
  ordered walk on any heap index with `COVERING` could drop rows; fixed
  (`layout.covered_offset()`) with the cell
  `AHeapsCoveredColumnIsReadPastItsRowid`. A hashed key's home left out of
  the class (R4). The re-search of the indexes cut to a test of the
  ladder's own probe (the ladder already takes the lowest oid); the
  fixture's helpers taken from `KeyBoundTest`. **Rejected**: folding the
  rig's two loaders into one (their rows differ in shape and the fold would
  add a function argument for two callers). **Put to the record, not
  changed**: CV's ordered walk ignores a pinned form, so the two ordered
  arms differ under `INDEX (PROBE)`; FO-S2 now states the exception.

### S3 and the close, 2026-12-08 - closed narrow

- **The read** (`bench/v3.6.24/results-plan-aa-001-s3-v3.6.24-4-g851b5280a.md`,
  `DEV-ASIS`, base `v3.6.24-3-g540b5a9d3` against build
  `v3.6.24-4-g851b5280a` interleaved in one window, 5 rounds): the
  descending read's `rows_examined` falls from the key's row count to 1 at
  10, 100 and 1,000 rows and its `cpu_us` B/A to 0.65, 0.17 and 0.017; the
  ascending read examined 1 row at both and its `cpu_us` B/A is 1.01,
  0.59 and 0.14 (the collection gone); the point read's control 0.99.
  Every reply agrees across the arms. Q6 (a) is met. This read is also the
  milestone's close A/B (opening commit against closing commit).
- **Narrow, because the suite is not green**: 6,143 of 6,144 at
  `851b5280a`; `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
  fails with the same figures at `540b5a9d3` (68 against 40 pages), recorded
  in `docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`.
- **Not offered to `dev`** at S0 to S2 (rule 2b asks a green suite), and not
  landed: a push, a merge to `main` and a tag wait for the operator's word.
- What the close leaves: KG-343's remainder (an index pinned in part, a
  range, a key set, no `LIMIT`); CV's ordered walk under a pinned
  non-`ORDERED` form (FO-S2's exception names it); no cell for a hashed
  key's home under the class.
