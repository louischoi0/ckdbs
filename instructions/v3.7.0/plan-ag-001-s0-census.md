# PLAN-AG-001-S0 - the census: who reads an index step's order, its pin's form and a clause's tokens, and what the four changes cost and serve

Stage S0 of `workorder-plan-ag-001-an-index-step-reads-what-it-needs.md`, on
`wf-plan-ag-001` at `dddffbe85` (`v3.7.10-51-gdddffbe85`). No engine code was
changed. Tags: `[source-read]` at `dddffbe85` with `path:line`; `[measured]` by
`bench/v3.7.10/archive/plan-ag-001-s0/index_step_probe.py`, its output beside
it; `[design]` CLA's, unbuilt. `step_vm.cpp`, `step_compiler.cpp`,
`plan_catalog.cpp` and `plan_printer.cpp` are under `src/exec/`,
`command_dispatcher.cpp` under `src/server/`, `step_chain.hpp` and
`admin_plans.hpp` under `include/kds/exec/`, `lexer.cpp`, `fingerprint.cpp`,
`kept_parse.cpp` and `plan_clause.cpp` under `src/parser/`.

## 0. The answers

- **A's `LIMIT` is 94 times**: 2,190 µs today, 23 µs by the walk that stops (§6).
- **A must not decline as an `ORDER BY`'s walk does, on a heap either** (§1.2):
  it dropped no sort, so the plain walk is today's answer on both kinds. **The
  key check must then be off, or the walk returns no row** `[quiet-wrong]`.
- **A leaf is too much for an `EXISTS`** (§2.2): a leaf holds 300 entries and
  more, so a run of 100 is read whole however soon the row is found. S1 bounds
  the first batch, and three rules keep that from losing rows `[quiet-wrong]`.
- **Three steps gain nothing from A and are left out** (§2.1): `UPDATE ...
  FROM`, which reads past its first row by design; a unique index; a key set.
- **The order's reading of a write is refuted** (§3.2): a write judges a row
  before it claims it. B saves a write its descents and not a lock.
- **`CAP`'s number must reach `plan_id`** (§4.1): today two clauses that differ
  in an integer alone would be one row of `sys.statement_stats`, where R7 asks
  that a good bound be told from a bad one.
- **Under a `LIMIT` on a heap, a fall to the walk returns other rows** (§4.3),
  with an `ORDER BY` that ties too. `CAP` and `SKIP` are unmet there.
- **`SKIP` at two descents a value loses before H6's line** (§5).
- **No statement of C01 to C04 is served by any of the four** (§7).

## 1. The order an index step emits in

### 1.1 Every reader of `emit_order` `[source-read]`

| reader | what it does | what A owes it |
|---|---|---|
| `RunIndexStep` `step_vm.cpp:1564`, `:1567` | hands the step to the reverse or the forward ordered run, before anything else | the entry of A; a hashed key's home (`:1601`), a key set and the correlated bounds (`:1627`) are all below it and are skipped; so are the correlated declines (`:1627` to `:1680`), which reach the plain walk |
| `RunOrderedDecline` `:2474` | walks, sorts by the index's key, reverses | not taken (§1.2) |
| `AcceptTupleAt` `:3669` | the key check of CV-R2 | kept (R2) for a row reached from an entry, and **not asked of one the decline's walk reaches** `[quiet-wrong]`: there `ordered_key_` is empty, `:2520` answers false and every row is dropped |
| `ResolveBatch` `:2416` | the `emitted` set: a row leaves once | kept: two entries under one key and tuple key (a covered column moved) both pass the key check |
| `KeepsEveryVisibleRow` `:3765` | no bytes fold on an ordered step | nothing: a fold is aggregated |
| `RunStep` `:664`, `RunIndexUnionStep` `:1998` | the tuple key's reverse walk | nothing |
| the elisions `step_compiler.cpp:5369`, `:5382`, `:5394` | drop the sort an order serves | nothing: A has no sort |
| the mask `:5435` | decodes the index's key columns, which the key check reads | **the same, and for a sub-chain's step too**: a sub-chain is compiled as a block of its own, before its kind is known to it (`LowerSubquery`, `:3153`), so whoever marks the step adds the columns `[quiet-wrong]` |
| `PrintStep` `plan_printer.cpp:209` to `:211` | `order=index_asc` | the same word (Q2) |
| `FormOf` `admin_plans.hpp:200` | `ORDERED` | **names the two orders and does not ask `IsIndexOrder`**: a new one prints `(PROBE)`, with no compile warning, until this line has it |

### 1.2 What a decline emits (the order's §2.1) `[measured]`

Key 1 deleted and placed again on ten rows, `w = 1 LIMIT 2`:

| statement | btree | heap |
|---|---|---|
| no clause, by the index | 1, 4 | 1, 4 |
| the same under `indexes = off` | 1, 4 | **4, 7** |
| `ORDER BY id LIMIT 2`, by the index and under `indexes = off` | 1, 4 | 1, 4 |

- **Where a sort was dropped, a heap's decline is right**: `RunOrderedDecline`
  sorts what the walk found by key, then by tuple key.
- **A drops no sort**, so its decline is the plain walk on both kinds. §2.1 of
  the order says so of a btree alone. On a heap the collecting decline would
  hold every match to give an order nobody asked for.
- So the step has to say which of the two it is. **S1 gives A an order of its
  own beside `kIndexKeyForward`**, not a flag beside it: every reader above
  names the order it means. The key check hangs on how the row was reached and
  not on the order. S1's cells hold the decline of a `LIMIT`, an `EXISTS` and a
  `NOT EXISTS`, under `indexes = off` and with the index dropped.
- **H1 cannot be read on a heap as it is worded**: the two arms differ there
  already. S1's heap cells compare a `LIMIT` with today's answer by the index.

### 1.3 Who prints another form after S1 `[measured]`

`plan_clause=` reads `PLAN (ACCESS s INDEX s_by_w (PROBE))` on a plain `LIMIT`
today, and `(ORDERED)` with `ORDER BY id`.

| what holds a form | what it does after S1 |
|---|---|
| a captured plan (`sys.plans`) | holds an order of relations and no form: nothing |
| an administrator's or a holder's plan, no form | the step stops; its report prints `ORDERED` |
| the same, with `(PROBE)` | keeps the collection (Q2 (a)) |
| `PLAN STRICT (... (ORDERED))` on a plain `LIMIT` | refused `PLAN_UNMET` today, met after |
| **a template registered before the upgrade** | **stores `1 registration PLAN (ACCESS s INDEX s_by_w (PROBE))`, logged, and so keeps the collection until `ALTER TEMPLATE ... REPLAN`** |
| `ADVISE PLAN` | gives no proposal for one relation where a `LIMIT` stops an arm (`step_compiler.cpp:3874`), which is A's own case: nothing |
| a sub-chain's step | takes no pin: a clause is the outermost block's |

The template's row is a cost and no wrong answer. S1's manual text says it.

## 2. What A leaves out, and how much it reads `[design]`

### 2.1 Three steps left out

- **`UPDATE ... FROM` (`at_most_one`) keeps the collection.** It stops only at a
  second row, which refuses the statement (`step_vm.cpp:443`, `:558`); every
  statement that succeeds reads its whole run. A would add the key check and
  save nothing. A scalar subquery is the same and was never in §2.1's list.
  R2's hazard under `at_most_one` then has no step to occur in, and its cell
  stays, to hold the exclusion. **A `LIMIT` has the hazard still**: both of
  R2's checks stay, with a cell over a covered column moved.
- **An index step pinned whole on a unique index, and one with a hashed key's
  home**, literal or correlated: each is one row. `PinsItsIndexWhole` says so
  for the literal (`step_compiler.cpp:2306`); for a sub-chain it has to be asked.
- **A key set** (`IN` beside the correlation) walks once a value into one seen
  set, and the ordered run reads one pair of bounds. It keeps the collection.

`NOT IN` stops at a match as `IN` does (`step_vm.cpp:486`), so it is in.

### 2.2 A leaf is not a few rows `[measured]`

The ordered run collects a leaf's matching entries before it resolves one. The
probe's `w = k`, `k` rows to the value, `LIMIT 1`:

| rows to the value | today | ordered | entries the ordered run read |
|---|---|---|---|
| 1 | 18.0 µs | 18.6 µs | 1 entry |
| 30 | 19.2 µs | 19.0 µs | 30 entries |
| 100 | 21.7 µs | 19.9 µs | 100 entries |
| 300 | 30.1 µs | 21.8 µs | 300 entries |
| 1,000 | 60.9 µs | 18.6 µs | 1 entry: its first leaf held one |
| 10,000 | 611.1 µs | 20.8 µs | 200 entries |

About 3 µs of a statement for a full leaf is nothing to a `LIMIT` and is not
nothing once an outer row. The `EXISTS` over 2,000 outer rows with 100 inner
each costs 11,085 µs, and 1,992 with 1 inner each: 9.1 ms for 198,000 entries.
Read by the leaf it would still read most of them, at about 0.011 µs each
(300 entries in 3.2 µs): Estimate: 2 ms more than it needs (basis: that
figure; confidence: medium).

**Rule for S1**: a pass collects at most a bounded number of entries, then
resolves them; the bound begins small and doubles to a leaf's. For a `LIMIT` it
begins at `offset + limit`, floored at 1 and guarded against overflow; for a
sub-chain at a constant S1 reads. Each pass is one more descent, about 1 µs
(§5), and reads again the leaf the last one ended on, so the doubling bounds
what a run with no match pays.

**Three things in the ordered run hold only because a pass reads whole leaves**
`[source-read]`, and each loses rows or reads wrong ones if left `[quiet-wrong]`:

- **`from` is the leaf's last entry, not the last one read** (`:2276` to
  `:2278`). A pass its bound cut must set it to the last entry it read, or the
  rest of the leaf is passed over.
- **`end` is set wherever the leaf has no right sibling** (`:2281`). A cut pass
  must not take it from there.
- **The correlated bounds cannot stay in `corr_low_` and `corr_high_`.** They
  are the runner's, safe because only phase 1 reads them (`:3969` to `:3975`).
  The ordered run reads its high bound after `ResolveBatch` has re-entered
  `RunStep`, and a second correlated index step in the sub-chain has written
  over it. The run holds its own. Cell: a join inside an `EXISTS`, both steps
  by an index, the first spanning two passes.

A pass that filled its bound looks at the next entry before it ends: a run of
one entry then costs no second descent.

### 2.3 The cost where A saves nothing (H3) `[measured]`

One row to the value: 18.0 against 18.6 µs, +3 %, the `ORDER BY`'s own parse
in it. No row passing 40,107 entries: 9,725 against 6,576 µs, the ordered run
the faster.

**H3 is at risk in a sub-chain, not in a `LIMIT`.** `EXISTS` over 2,000 outer
rows of one inner row each is 1,992 µs, about 1.0 µs an outer row in all, so
5 % is 0.05 µs. The ordered run opens with a frame, two vectors, a set and a
key encode; the 0.6 µs above, part of it the parse, is twelve times that. S1
reads this cell first and keeps the allocations on the runner, one set for each
nesting. If it still loses, the sub-chain takes the collection for a run that
ends within its first bound.

**Unread**: a sub-chain over a range or a partial prefix resolves
in entry order where the collection resolves in tuple key order, which on cold
pages reads the relation at random. S1 has the cell in memory, S5 on a small pool.

## 3. The entry's test (B)

### 3.1 What decides on the bytes `[source-read]`

- Every key type's encoding compares as its values do (`EncodeIndexKeyColumn`,
  `src/exec/index_key.cpp`), so `=`, `<>`, `<`, `<=`, `>` and `>=` are read off
  one `memcmp`. A nullable column enters no index.
- **A `char`, `varchar` or `bytea` key is cut and padded with zeros**: unequal
  bytes decide any comparison, equal bytes decide none, `<>` and the inclusive
  ends included, since the values may differ past the cut or in the padding.
- A literal its column's encoder refuses is not kept as a test.
- A strict end on the ranged column is a conjunct outside the bounds, which
  hold its equal entries: B drops them.
- **The tests go with the probe, not the step**: `CollectBetween` serves a step
  and a union's branch alike (`step_vm.cpp:1789`), and a branch's entry may be
  judged by the branch's own conjuncts, its row being found by another branch
  if another admits it.
- `index_filtered` is one a row on the collection and one an entry on the
  ordered run (`step_vm.cpp:1722`, `:2398`; the audit's H18). B makes the
  second common. S2 says which it is in the text, or makes them one.
- Texts that say only `COVERING` buys it: `include/kds/exec/step_vm.hpp:157` to
  `:171`, `plan_printer.cpp:604`, `docs/spec/index.md` §7, `manual/sql/sql.md`.

### 3.2 A write (Q11)

**The order's assumption is refuted** `[source-read]`: `UPDATE`
(`command_dispatcher.cpp:19410`), `DELETE` (`:24949`) and the locking read
(`:20100`) each call `Qualify`, the whole `WHERE` asked, and `Claim` only a row
it passed. A row dropped by its entry is a descent and its leaf's hold saved,
and no lock.

**It is worth having all the same** `[measured]`: `acct = 7 AND grp = 11` over
`(acct, kd, grp)`, 1,983 entries and no row kept, is 829.6 µs as an `UPDATE`
and 769.9 as a `SELECT`. **A write's collection does not read covered columns
either**: with `grp` covered the `SELECT` falls to 119.0 µs and the `UPDATE`
stays at 827.0.

**The one place exists**: `AppendIndexRangeTupleKeys`
(`src/exec/index_maintain.cpp:409`), which both of a write's arms call
(`command_dispatcher.cpp:15895`, `:16029`). It has two callers more, the unique
check's `IndexRunTupleKeys` (`index_maintain.cpp:400`) and a heap's key-window
walk (`command_dispatcher.cpp:18286`): **neither may be given a test**. Q11 (a)
stands on the descents. **The write's cap goes on counting entries read**, not
kept: it bounds how long the collection holds the core, and a statement must
not lose that bound by gaining a test. Cap and the `entries` of `sys.indexes`
are both `named.size()` today, so S2 adds a counter across the ranges.

## 4. A clause that holds an integer (C)

### 4.1 Every reader of a clause's tokens `[source-read]`

| reader | today | with `CAP 5000` |
|---|---|---|
| the parser `plan_clause.cpp:160` | `INDEX [name] [(form)]`; an index name is any identifier but an item's word | `CAP` is the bound only before an integer. `INDEX s_by_w CAP 5` and `INDEX CAP 5` are refused today, so no statement changes meaning; `INDEX cap` stays a name |
| `Lexer::ReadToken` `lexer.cpp:138` | **every literal is an argument, a clause's too** | shifts each later `ARG(k)`, and `arg_hash` on the bound path, which is folded again from the arguments (`KeptParse`, `kept_parse.cpp:391`), against the text's, which is not. It has to ask whether the clause's window is open |
| `ArgumentsOf` `lexer.cpp:339` | the same rule, and a debug build aborts where the two disagree (`command_dispatcher.cpp:15395`) | the same change |
| `ADVISE PLAN`'s own count of `ARG(k)` `:23545` | a third counter, its own lexer loop | the same change |
| `FingerprintAccumulator` `fingerprint.cpp:276` | the window folds into `plan_id` alone and counts no literal | no `fetch_id`, `arg_hash` or `literal_count` moves |
| **`FoldPlan` `:319`** | **folds an integer's kind and not its digits** | **`CAP 500` and `CAP 5000` are one `plan_id`**, so one row of `sys.statement_stats`. S3 folds the digits; no clause with an integer has parsed before, so no stored hash moves |
| a template's body `template_catalog.cpp:473` | a `$name` in a clause is refused by FO-R7 | stays refused; FO-R7's three texts are amended (`plan_clause.hpp:28`, `template_catalog.cpp:474`, `docs/spec/template.md:116`) |
| `PinnedIndexNames`, `ParseAlterTemplate` `:1064`, `:1112` | read by the one production | nothing |
| the stored row `plan_catalog.cpp:162`, `:227` | `<position>:INDEX~FORM:name` | a field of its own, as `build=` is, written only where there is a cap: a row without one is byte for byte what it was |
| **`SpecFromItems` `plan_ddl.cpp:105`** | the one copy from a clause to an `ArmPin` | copies the cap, or `CREATE PLAN` stores none and says nothing |
| `PlanClauseOf` `command_dispatcher.cpp:14847` | prints `plan_clause=`; a template stores that text at registration (`:22540`) | prints the cap, or `REPLAN` and a registration lose it |
| `PlanAccessText` `plan_ddl.cpp:345` | `variants` of `sys.plans` | prints the cap |
| `WritePinAdmitted` `command_dispatcher.cpp:22988` | refuses a form on a write's pin | refuses `CAP` by name (Q10); `SKIP` is a form and is refused already |

**A named statement's kept chain** (the order's §8 left it open) is not
reached: only a chain of tuple key descents is kept, and none is an index step.

### 4.2 The mechanism that is there (R8)

PLAN-AD-001's allowance (`TakeUnionRead`, `step_vm.cpp:1893`) is a counter
`CollectBetween` is handed, null for a plain step. `CAP` hands it one. **The
unit differs**: the union's takes a read for every entry, before the filter,
and Q5 (a) counts descents, after it. So one counter, taken at one of two
places. A cap that a filter keeps from being reached leaves the collection
unbounded in time. That is today's state and R9's, and **it refutes H5 as
worded where a filter stands before the cap**: the excess is then the entries
read and not `n`. S3 reads H5 without a filter and prints the cell with one.

### 4.3 A fall under a `LIMIT` on a heap `[measured]`

§1.2's table is the case: the index answers rows 1 and 4, the walk 4 and 7. A
heap's walk is in page order, so a `CAP` that falls there would return other
rows, on one day's data and not on another's. **A plan can already do this**:
`PLAN (ACCESS h SCAN)` returns 4 and 7 today. So the order's Q3, "it would be
the first pin that changes a reply", holds of a btree only. It is legal by the
rule that emission order without an `ORDER BY` is no contract, but R1 says no
option changes a row. **An `ORDER BY` does not cure it**: a tie is broken by
arrival (`include/kds/exec/sort.hpp:98`), so `ORDER BY v LIMIT 2` cuts at
another row where `v` ties. **Rule** `[quiet-wrong]`: on a heap, under any
`LIMIT`, `CAP` and `SKIP` are unmet. Without a `LIMIT` the rows are the same and their
order is the walk's.

## 5. `SKIP`'s line (D, H6, Q9) `[measured]`

A 100-row range of `ts` over 200,000 rows, 2,000 pages:

| leading values | the walk | a list of every value |
|---|---|---|
| 5 | 3,147 µs | 76 µs |
| 100 | 3,143 µs | 125 µs |
| 2,000 (the list names 2,001) | 3,179 µs | 1,982 µs |

A value more is 0.98 µs (1,857 µs over 1,901 values), one descent and its
collection. `SKIP` needs up to two: Estimate: 3.9 ms at 2,000 values, the
relation's pages, against 3.2 for the walk (basis: that figure doubled;
confidence: medium). **So H6 is refuted on its own line if every value costs
two**, and the two cross near 1,600. The entry past the range names the next
value only where the range ends that value's run. Under a narrow range it names
the same value again, and the seek is owed. S4 reads the line; H6 is not reworded.

**Q9's 1,024 is on the safe side here**, about 2 ms, and is not on a relation of
fewer pages. Estimate: a walk of 300 pages is 0.5 ms (basis: 3.2 ms for 2,000;
confidence: medium).

## 6. §1.2 of the order, again `[measured]`

Release binary of `dddffbe85` (sha256 `14df6a7125dfa589...`), `cores = 1`,
`durability = relaxed`, 65,536 frames, server on CPU 2, client on CPU 4, the
ukjin workstation, data on xfs over `/dev/mapper/fedora-root`, 2026-12-30,
22:18 UTC. Method **`DEV-ASIS`** (CLA's proposal, adopted under auto gate, as
PLAN-AE-001-S1, whose cells H2 is read beside): reads of warm pages, 0 device
bytes read in every group. Under `mlock measure`, which did not wait. Loadavg
0.68 before. 0.4 s a cell in five alternating blocks, one session, the
client's time. **Waits were not collected**: one session on warm pages; S5 does.

| | statement | today, p50 (p99) | read as the change would, p50 (p99) |
|---|---|---|---|
| A | `st = 1 LIMIT 10`, 40,107 entries | 2,190 (2,407) µs | 23.3 (25.0) µs, 12 entries |
| A | the same, no row passing | 9,725 (10,046) µs | 6,576 (7,703) µs |
| A | `EXISTS`, 2,000 outer rows, 1 inner each | 1,992 (2,156) µs | no such spelling |
| A | `EXISTS`, 2,000 outer rows, 100 inner each | 11,085 (11,282) µs | no such spelling |
| A | `EXISTS`, 99 outer rows, 2,000 inner each | 9,959 (10,265) µs | no such spelling |
| B | `(acct, kd, grp)`: `acct = 7 AND grp = 11` | 769.9 (843.6) µs | 119.0 (246.4) µs |
| B | the same, a tenth of the rows kept | 861.9 (1,033.5) µs | 273.4 (490.3) µs |
| B | the first, an `UPDATE` | 829.6 (909.0) µs | no such spelling |
| D | §5 | | |

- An entry collected and dropped costs 0.054 µs ((2,190 - 22) over 40,107);
  PLAN-AE-001-S1's fit was 0.050. `CAP 5000` that falls wastes about 0.27 ms,
  a twelfth of this walk.
- **S1's `LIMIT 10` cells of PLAN-AE-001 are quoted and not re-run**: 4,754 µs
  by the index and 17 by the walk for a value on 95 % of 100,000 rows.
- Two dry runs are used nowhere: one at 30,000 rows, outside the measurement
  lock, and one full run whose printout was too coarse.

**The collection beside the slice (R9)** `[source-read]`: phase 1 calls no
`SliceSpent`; the first yield is phase 2's (`step_vm.cpp:1767`). It releases each
leaf before it fetches the next (`src/storage/index/index_tree.cpp`), so what it
holds is the core and not a page: about 2.2 ms for the 40,107 entries, past the
2 ms a slice is given. **Its leaves are not counted either**: `pages` reads
40,108 where the ordered run's reads 40,442. The 335 past its 40,107 descents
are about 168 leaves, each but one read twice: a pass seeks the leaf the last
one ended on. A ends
this for the steps it takes. For the rest B, C and D leave it as it is; S4's
values are a yield each, as a union's walks are (`step_vm.cpp:1909`).

## 7. Which statements the changes serve `[source-read]`

| workload | A | B | C, D |
|---|---|---|---|
| C01 to C04 (`db-perf-archive` at `0c0af0b`, `harness/oltpc/src/oltpc.rs`, `tmpl.rs`) | none | none | none |
| `tools/eqbench` scenario 3 | `exists-correlated` | none | `CAP`: `books-by-genre` (KG-012's shape), `overdue` |
| scenario 1 | its `EXISTS` has no index: none | none | none |
| scenario 2 | none | none | `CAP`: `recipe-read`, an eighth of a small relation |
| scenarios 0, 4, 5 | none | none | none |

C01 to C04 reach an index twice: `c_d_key = ? AND c_last = ? ORDER BY c_first`
pins two of three key columns with no conjunct past them and no `LIMIT`, and
`o_c_key = ? ORDER BY o_key DESC LIMIT 1` is PLAN-AA-001's already. **So S5's
A/B on them reads for no loss and can show no gain.** No application's
statements were at hand: unread.

## 8. The cells that can be taken over (H1)

| suite | what it gives |
|---|---|
| `tests/ordered_walk_test.cpp` | the ordered run's cells: stale entries, a covered column moved, a writer between two leaves, the decline |
| `tests/index_contract_test.cpp` | the same bytes under every configuration, `indexes = off` among them, after every write |
| `tests/key_set_test.cpp` | a row under two values answered once; a snapshot older than the writer |
| `tests/where_model.hpp` with `where_common_test.cpp` | the model that shares no code with the engine, 15 types, 14 of which an index admits (no `interval`), `BTREE` and `HEAP`: B's comparisons by type, given a composite index |
| `tests/keyed_write_test.cpp` | every indexed write leaves its walk's relation |
| `tests/plan_clause_test.cpp` | the printed clause reproduces the plan |
| `tests/index_union_test.cpp` | the decline past an allowance |
