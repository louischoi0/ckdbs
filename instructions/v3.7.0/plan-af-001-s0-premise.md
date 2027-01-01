# PLAN-AF-001-S0 - the premise: what a search by distance costs today, and every reader of what S1 makes computed

Read on `wf-plan-af-001` at `d71c6cf4c`. No engine code. Everything in §2 to §4 is `[source-read]` unless a tag says
otherwise and none of it was reproduced; §1 is `[measured]`, in `bench/v3.7.11/results-plan-af-001-s0-v3.7.11-144-gd71c6cf4c.md`.

## 1. The figures, and the hypotheses `[measured]`

One core, the vector out of its row; `dist` is the native chain over the same rows with one distance a row, a forecast of the native form and no
reading of it.

| 768 dimensions | the layer's search | `dist` | a point read's p99 beside the search |
|---|---|---|---|
| 1,000 rows, resident | 2.63 ms | 1.06 ms | 2.5 ms (0.52 beside nobody) |
| 10,000, resident | 42 ms, 106 MiB held | 8.7 ms, 1.3 MiB | 43 ms |
| 100,000, resident | 422 ms, 1,065 MiB held | 60 ms, 9.5 MiB | 417 ms |
| 1,000, off the device | 112 ms | 109 ms | 134 ms |

- **H3 `[verified]`**, at 384, 768 and 1,536 dimensions: reaching a resident vector is 0.22 to 0.77 µs a row and its distance 0.03 to 0.09, but 0.45 (0.18 by server CPU) at 1,000 rows of 1,536, in both
  rounds and with no cause found.
- **H4, its first half `[verified]`**: a cold search of 1,000 rows is 81 to 86 % var-heap reads made one after another, 76 to 94 µs each, where its leaves, asked for
  ahead, wait 9 to 10 µs. The second half is S4's.
- **§0's memory was under-reckoned**: the layer holds 3.3 to 4.6 times the vectors, not one copy.
- `[hypothesis]` **Q4's gate will open**: `dist` cold sets a neighbour's p99 at 3.2 to 5.8 times its resident one, by the lower round of each cell.
- `[hypothesis]` **H2 may fail by its letter at 1,000 rows**: a statement shorter than a slice is one hold of its own length, 1.26 ms against a filter's 0.65. At 10,000 rows
  they are 1.31 and 1.14.

## 2. What the order's text has that the tree has passed

- **§1.3's third bullet and §2.4 are mostly built.** Since TYPE-AC-001-S3 a vector's var-heap pages count in the slice: as leaves in a
  walk, as descents in an index step (`ChainRunner::SliceSpent`, `src/exec/step_vm.cpp:3388`), and the clock is asked by that count
  (`SliceClock::Spent`, `include/kds/exec/step_vm.hpp:464`). What is left: a walk asks at the end of a leaf, so up to 57 vectors are
  read between two asks. S3 is a measurement first, and code only if its figures ask for it.
- **§1.3's first bullet holds in part.** A call between two columns is native in a `WHERE`; a constant argument is refused by the parser
  (`src/parser/parser.cpp:1686`) before a catalog is asked.
- **The native select list has no `AS` and no call at all.** `ParseSelect` keeps plain columns (`SelectStmt::projection`,
  `src/parser/parser.cpp:4013`); aliases are the query grammar's. §0's statement needs both, so S1 adds two things to that list and not one.

## 3. Every reader `[source-read]`

`[design]` **The cheapest shape is a slot of the frame past the last step's**: `ColumnRef{0, steps.size(), k}` names the k-th distinct
call. `OutputSort`, both result sinks, `LayerWalkSink` and a sub-chain's one value read a `ColumnRef` through `ChainFrame::Get` and then need
no change. What does is every reader that takes the ref for a place in a schema, and every reader of the parsed clause.

### 3.1 A sort key

| reader | what a computed key does to it | |
|---|---|---|
| `ReadColumnsOf`, `step_compiler.cpp:3235` | notes the key's own ref, and a slot past the steps is no step's: **the call's vector is then not decoded and the slot holds the row before's** | `[quiet-wrong]` |
| `DriverOrderOf`, `:2324` | resolves the key's written name. `ORDER BY far`, an alias, where the relation has a column `far`: an index on that column would emit its order and **the sort would be cleared** | `[quiet-wrong]` |
| the elision, `:5605` to `:5650` | `one_tuple_key` and `EmbeddedKeyOrderOf` test `rel_slot == 0`: a computed slot passes neither. `IsIndexOrder` clears every key, so it rests on the row above | holds, with a cell |
| `CompileBlock`, `:5554` | resolves a column. **An output name comes before a column of that name**: the layer's rule (`OutputColumn`, `query_layer.cpp:698`), and an ambiguous one is refused | `[quiet-wrong]` |
| `OutputSort::Before`, `PendingBefore`, `sort.cpp:59`, `:67` | ties fall to arrival. Q2 (a) needs the tuple key of every relation in the block, not of the driving one: with a join two rows share it | `[quiet-wrong]` |
| `EstimateChain`, `join_order.cpp:810` | reads `sorted()` and the heap's bound alone | none |
| `FormatPlan`, `plan_printer.cpp:524` | prints the ref; a slot past the steps prints as no column | the text |
| `StampBlock`, `view_absorb.cpp:106`, and `:94` for a list | stamps a view body's names. No body with an `ORDER BY` is absorbed (`NotAbsorbable`), so a key's call is not met here; an item's is not once §3.2's row names it | holds, with that row |
| the stream under a `LIMIT`, `step_compiler.cpp:5404` | over an index pinned whole, a `LIMIT` with `stmt.order_by` empty ends the step at its first rows. **A computed key kept in a list of its own reads as no order, and the first `n` rows leave for the nearest**; `DriverOrderOf` and `LockingReadPagination` ask the same field | `[quiet-wrong]` if kept apart |
| `LockingReadPagination`, `command_dispatcher.cpp:218` | asks `is_aggregate`; a computed key would pass it with an empty name, and `LockingReadFirstRowsOn` (`:236`) refuses that | refused one step later, in the same words |
| `HandleCatalogView`, `:15223` | resolves the key's column over a `sys` view | must refuse by name |

### 3.2 A projection

| reader | | |
|---|---|---|
| `ReadColumnsOf`, `step_compiler.cpp:3222` | as a sort key's: the arguments must be noted | `[quiet-wrong]` |
| `DescribeFields`, `command_dispatcher.cpp:11238`, and `WireResultSink`, `kwp_session.cpp:378` | take `col_pos == 0` for a tuple key and widen an integer. A `float64` passes unchanged, and the Keystone flag asks the FROM relation's slot. It would bite under Q1 (b), not (a) | holds |
| `CREATE VIEW`, `:18196`, and `Expand`, `view_absorb.cpp:146`, `:169` | name and absorb a view by its `projection`. **If computed items are kept in a list of their own, a view's body loses one without a word at the create**; `DP-Q1` calls such a body not absorbable, and today it is the layer's because the native parse fails | `[quiet-wrong]`: `NotAbsorbable` must name it |
| `HandleCatalogView`, `command_dispatcher.cpp:15205` | resolves the items of `projection` over a `sys` view: a computed item in a list of its own is left out of the reply, or alone reads as `*` | `[quiet-wrong]` if kept apart: refused by name |
| `CompileSelectList`, `step_compiler.cpp:3926`, called at `command_dispatcher.cpp:20814` and `:23354`, by `ProjectColumns` (`:3401`), as a block's list is | a `FOR UPDATE`'s list and a template's carried values: outside (Q9 (a)), so refused by name | loud |
| a subquery's list, `step_compiler.cpp:3369` | an empty `projection` is refused `Unsupported`, which the layer is **not** asked after (`command_dispatcher.cpp:16135` asks it on `NotImplemented`): a computed item there must be declined first, or a statement answered today is refused | R8 |
| `HoleWalk`, `kept_parse.cpp:103`, `:112` | walks the holes of a `WHERE` and a `HAVING` and no select list, `ORDER BY` or call's argument. A `?` there is not reached, so `KeptParse::Of` keeps nothing: the statement is parsed from its text at each `C_BIND`, its vector as text. Taught the new places, it makes the next row live | holds; a cost S1 decides |
| `SlotsOf`, `kept_chain.cpp:110` | keeps a key descent's chain and gives it new literals. A bound constant inside a call is in none of the places it covers, so it declines: `SELECT id, l2_distance(v, ?) FROM d WHERE id = ?` **must not be served the first vector bound** | holds, `[quiet-wrong]` if moved: a cell |
| `SelectBody`'s fold, and `star()` of the parse and of the chain (`ast.hpp:1014`, `step_chain.hpp:1309`), `view_absorb.cpp:256` and `step_compiler.cpp:3970` among their readers | the block is a star where `projection` is empty: **a list of computed items alone must not read as `SELECT *`** | `[quiet-wrong]` |

### 3.3 A call's arguments

| reader | | |
|---|---|---|
| `FunctionTerm::args`, `step_chain.hpp:574`; `SideValue`, `chain_frame.cpp` | columns alone; the constant is a second kind, parsed once at the compile and not a row | S1's |
| `ForEachColumn`, `:596`: `ReadColumnsOf`, `FilterColumnsOf`, the step a conjunct is placed at (`step_compiler.cpp:4945`), the planner | columns alone, so a constant is passed over by leaving it out. A call of two constants reads no column and is the first step's | holds |
| `ResolveCall`, `step_compiler.cpp:374` | checks a column's type and N; a constant's N is R7's, at its own byte | S1's |
| `ParseFunctionCall`, `parser.cpp:1669`, has three callers | a `WHERE`, its right side, and **`CREATE CABIN`'s key (`:2450`)**, which refuses a constant by the parser alone today; `cabin_expr.cpp:210` must refuse it once the parser does not. A distance keys no Cabin already | loud |
| `OwnCallTerm`, `step_compiler.cpp:2708`, for an expression or a predicate Cabin | makes a Cabin's term of a call's columns alone: a constant left out is a call without it, matched by its text. No Cabin is keyed on a vector, so nothing matches under Q1 (a); a call with a constant must answer no term | holds, `[quiet-wrong]` under Q1 (b) |
| `FormatFunctionSide`, `plan_printer.cpp:131` | prints the columns of a call: `ANALYZE` would show it without its constant | the text |
| `CallsNative`, `query_layer.cpp:347` | the layer hands a `WHERE` term whose function has a row form to the native walk. **So R4's oracle does not stand apart in a `WHERE`**: after S1 a comparison with a constant is run by the same code on both sides. The select list and the `ORDER BY` stay the layer's own | S2 compares a `WHERE` with the distances read out and filtered by the test |
| a write's `WHERE`, `command_dispatcher.cpp:19365`, `:25762` | reads through the same conjunct code; its slice counts vectors already | holds |
| the statement's hash | taken from tokens, not from the parse | the corpus does not move |

## 4. What this asks of the later stages `[design]`

- **S1**: the slot above; arguments noted for the sort, the list and the filter by one function, since the three are the same omission; the alias
  rule taken from `OutputColumn`; the refusals of §3 by name.
- **S2**: the tie is each relation's tuple key in written order. R4's `WHERE` cells compare with distances read out.
- **S3**: a probe slower than S0's 200 reads a second in the cold cells. It gets one answer a slice or two of 2 ms: at 500 it queued behind itself everywhere, at 200 likely in the slower
  cold rounds still. The collection of an index step's entries is read whole before its first yield, which the p99 of 6 to 8 ms at 100,000 rows is put down to, not timed apart: a filter's too, so not this order's to
  cut, and to be named in S5.
- **S4 and S5**: 100,000 cold rows of a relation of 200,000 are the kernel's read-ahead and price no random read.
