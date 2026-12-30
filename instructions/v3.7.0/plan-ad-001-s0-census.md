# PLAN-AD-001-S0 - the census: who switches on an access kind, what a plan and a template hold of one, and what a heap asks of a union

Stage S0 of `workorder-plan-ad-001-an-or-served-by-several-indexes.md`, on
`wf-plan-ad-001` at `fd629d68f` (`v3.7.10-40-gfd629d68f`). No engine code was
changed. Tags: `[source-read]` at `fd629d68f` with `path:line`; `[measured]`
by `bench/v3.7.10/archive/plan-ad-001-s0/or_union_probe.py`, its output beside
it; `[design]` CLA's, unbuilt. `step_compiler.cpp`, `step_vm.cpp`,
`join_order.cpp` and `plan_printer.cpp` are under `src/exec/`,
`command_dispatcher.cpp` under `src/server/`, `step_chain.hpp` and
`admin_plans.hpp` under `include/kds/exec/`.

## 0. The answers

- **Q2 (a) holds: a kind of its own moves no stored number** (§1). An access
  kind is kept in memory alone. Six switches name every kind; the tests beside
  them do not, and the compiler warns of none.
- **Q7 (a) holds, and the printed form exists already** (§2): `ACCESS
  <relation> INDEX`, no name and no form. It reads back today.
- **R4 stands on a btree and says nothing on a heap** (§3.1): no sort is
  dropped there on the tuple key's order.
- **One tuple key can carry two rowids in one index, and either finds the
  row** (§3.2).
- **The order leaves rules unsaid that S1 needs** (§4): a value list inside an
  `OR` is a nested `OR`, which §6 shuts out and Q1 (a) admits; a btree's tuple
  key range has no phase 1 to collect from; the join planner would price a
  union as half its relation; a descending `LIMIT` is a reverse walk today; and
  the arm must not hang on a branch's values.
- **§1.2 stands under the lock** (§5): 7.363 ms against 0.041 ms for the sum
  of its branches.

## 1. Every switch on, and store of, an access kind (Q2) `[source-read]`

**Stored**: `stats::AccessStats` keeps the kind as a byte of a slot
(`include/kds/stats/access_stats.hpp`), in memory, emptied by a restart, and
prints it by name. A trail, `sys.plans`, a template's row and the plan
statistics hold no kind: a plan holds an arm's word and a form's
(`src/exec/plan_catalog.cpp:220` on). So the number may be appended.

**The six that name every kind, with no `default`.** The build has `-Wall`,
so a kind they miss is a warning and not an error (`CMakeLists.txt:12`).

| switch | the union's case |
|---|---|
| `EmitsTupleKeyOrder` `step_chain.hpp:196` | true: the keys are sorted (IX8a) |
| `ArmClassOf` `admin_plans.hpp:180` | the index class (§2) |
| `FormOf` `admin_plans.hpp:198` | none |
| `AccessKindName` `plan_printer.cpp:313` | `IndexUnion` |
| `AccessColumnsOf` `step_compiler.cpp:2642` | every column a branch was entered by |
| `Estimate` `join_order.cpp:608` | the branches' entries (§4.3) |

**The tests that would pass a new kind by**, each read for what it then does:

| reader | today's test | what the union owes it |
|---|---|---|
| `RunStep` `step_vm.cpp:643` on | an `if` a kind, the walk last | an arm of its own; without one it walks, right and slow |
| `RecordIndexUse` `command_dispatcher.cpp:15770` | `step.index`, one a step, one set of counts | a use a branch's index (R7), so counts kept by branch |
| `PlanClauseOf` `:14847` | the name from `step.index` | nothing: no index, no name (§2) |
| `RecordOptimizerSignals` `:16221` | the first `kFilterScan`'s column is a Cabin's candidate | nothing: a union is served, as an index step is |
| `WalksItsRelation` `step_compiler.cpp:1321` | `kScan` without a build, `kFilterScan`, an open range | nothing, if the union is asked after it (§4.5): set before it, the drawn conjuncts lose their turn |
| `OrderedIndexChoiceOf`, `PinsItsIndexWhole` `:2030`, `:2087` | `kIndexProbe`, `kIndexRange` | nothing: neither takes a step holding an `OR` over a walk |
| the reverse walk `:5122` | `kScan`, `kFilterScan`, `kRange` | the union too, its keys resolved from the high end (§4.4) |
| the statement's class `:5151` on | `kLookup`, `kRange` | nothing: `kJoinSelect`, as an index step |
| `AdviseArms` `:3613` | the arm's class, then its price | nothing: `PriceArm` gives an index arm with no `step.index` no price, and `ADVISE PLAN` says it is not weighed |
| kept chain `src/exec/kept_chain.cpp:142` | `kLookup`, `kProbe` | nothing |
| the hand-off to slices `command_dispatcher.cpp:15654`, `:15740` | not a descent | nothing: handed on, and phase 2 yields as an index step's |
| the planner's descent test `step_compiler.cpp:4092`, the `kRange` tests `join_order.cpp:413`, `:502`, `:506`, `RecordPlanStats` `command_dispatcher.cpp:15995`, the Cabin candidate `:16212` | one kind each | nothing |
| `PrintStep` `plan_printer.cpp:180` | `key_set`, `home` and a range of the step | a line a branch |
| `IsTrailReplayableKind` `step_chain.hpp:176` | `kLookup`, `kProbe` | nothing: R9 holds by it |
| a write: `WriteByKeys` `command_dispatcher.cpp:17981`, `PinIsMet` `:18583` | the arms, read twice | an arm in each (S2) |

## 2. Plans, pins and templates (Q7) `[measured]`

On `v = 50 OR id = 7`, indexes on `v` and `w`:

| clause | today | after S1 `[design]` |
|---|---|---|
| `PLAN STRICT (ACCESS s INDEX)` | `PLAN_UNMET` | met by the union |
| `PLAN STRICT (ACCESS s INDEX s_by_v)` | `PLAN_UNMET` | same |
| `PLAN STRICT (ACCESS s INDEX (PROBE))`, `TUPLE_KEY` | `PLAN_UNMET` | same |
| `PLAN STRICT (ACCESS s SCAN)`, `NOT INDEX` | the walk | same |

- **`plan_clause=` prints `PLAN (ACCESS s INDEX)`**: the class's word, no
  name, no form. `INDEX` unnamed is grammar already, and on `v = 50` it is met
  today. No syntax is added.
- **A branch served by the tuple key does not make the step the tuple key's**:
  under `INDEX` the union stands with such a branch, and under `NOT TUPLE_KEY`
  it does not, a forbidden class being ruled out whole.
- **A template registered before the upgrade keeps its walk**: `v = $a OR
  id = $b` stores `PLAN (ACCESS s SCAN)`, logged, until `ALTER TEMPLATE ...
  REPLAN`. PLAN-AC-001-S0 found the same of its rewrites.
- **The placeholder `1` is safe only while the arm asks no value** (§4.5).
  Under `v > $a AND v < $b` every placeholder is `1` and the branch reads as
  empty; an arm that then stood aside would store `SCAN` for every call.
- `DROP INDEX` is restricted by a plan or a template that names the index. A
  union's pin names none, so it restricts neither, and after the drop the
  clause is declined and each call walks. S1's manual text says so.
- **A union of tuple key branches alone** (`id = 7 OR id BETWEEN 10 AND 20`)
  is taken too, is of the index class as any union, and declines under
  `indexes = off` with it: one rule for the kind, at the price of a name that
  holds no index.

## 3. A heap's two questions

### 3.1 The declined walk's order (R4)

A heap's walk is page order. Key 3 deleted and placed again went to slot 10:
the walk then answers `1 2 4 5 6 7 8 9`, and an index range over the same
rows `1 2 3 4 ..` `[measured]` (the probe prints 8 of 10 rows; that 3 comes
last is read off its slot). **No sort rests on it**: the elision of `ORDER
BY <tuple key>` is refused a heap by name (`step_compiler.cpp:5096`), so the
sort stays over the union and over its declined walk. Without `ORDER BY`
emission order is no contract (`parser-v2.md` I11), and a heap's index step
differs from its walk today. **H1's "in its order" is therefore a btree's**;
on a heap it is read as the same rows, and byte for byte under `ORDER BY`.

On a btree the walk is in key order, so a sort dropped over the union stands
when it declines.

### 3.2 Two entries of one tuple key, two rowids `[quiet-wrong]`

They occur: after the same delete and insert, `v = 30` scanned 2 entries and
resolved 1 row `[measured]`, one entry naming slot 2 and one slot 10. Phase 1
keeps the first rowid met (`step_vm.cpp:1743`), which may be the old one.
`ResolveIndexedRow` (`:1884`) answers for either: a slot that holds another
key, no row, or this key's tombstone sends it to the Keystone index (IX1b).
**So the union may keep any one of them, or none**: a key a tuple key branch
found first has no rowid and is resolved through the Keystone index. An entry
that left a value and came back to it leaves no second entry in a plain index
(scanned 1 `[measured]`); one of a covering index does.

## 4. What the order leaves unsaid, and the rule for each `[design]`

### 4.1 A value list is a nested `OR`

`v IN (10, 20) OR id = 7` lowers to `((v = 10 OR v = 20) OR id = 7)`
`[measured]`, and `v = 10 OR (w = 1 OR id = 7)` keeps its inner group. §6 of
the order gives a nested `OR` no arm; Q1 (a) admits a list. **Rule**: an `OR`
whose every leaf is an equality with a literal on one column is a list
(`ListConjunctOn`'s own test) and is one branch, or one conjunct of a branch.
An `OR` directly under the root `OR` that is no list is the root's: its
branches are counted as the root's own. Any other nested `OR` (`v = 10 AND
(w = 1 OR k = 2)`) is not read for an arm and does not take one away: the
branch is served by `v = 10`, the rest being the residual's. **This widens
§6's last sentence**, which would walk for it; R1's superset argument is the
same for it as for any conjunct the arm does not read. The same is said of a
function, a `LIKE` or a subquery beside a comparison that has an arm - but **a
tree that reads a sub-chain declines** in S1, to be asked separately.

`v = 1 OR v = 2 OR id = 7` is three branches of one index and stands as
written. Q8's 8 counts branches, a list being one; a list keeps its own bound.

### 4.2 A btree's tuple key range has nothing to collect from

Its rows are the leaves, and the arm the ladder gives (`kRange`) is a walk.
**Rule**: the branch's keys are read off the leaves of its window, a leaf at
a time, no leaf held across two, **live and delete-marked slots alike**
`[quiet-wrong]`: a row deleted since may be the version the statement's view
sees. Its keys count toward the cap as entries do. Each row is then read
twice, once for its key and once resolved. A heap's window is its Keystone
index's range, and an embedded key's prefix a btree window (both the ladder's
own functions). A window open at one end gives no arm (Q1).

### 4.3 What the planner would think of it

`Estimate` prices a step's conjuncts by their shares, and an `OR` keeps half
the relation (`kOtherSelectivity`, `include/kds/exec/join_order.hpp:70`): the
join of §5 is estimated at 50,000 rows for 2 (derived: half of the constant
prior's 100,000). An index arm costs 21 a row there against a walk's 1, so a
union priced as an index step would lose its place as the driver, where Q4 (a)
lets it stand. **Rule**: such an `OR` keeps the sum of its branches' rows, no
more than the relation's, **wherever it stands**, and the arm moves the cost
alone; priced by the arm, one join would have two sizes. An `OR` that takes no
union then reorders too, which H4 reads.

### 4.4 A `LIMIT` whose walk stops early

| statement | today | what a union does first |
|---|---|---|
| `v BETWEEN 1 AND 20000 OR id = 7 LIMIT 1` | 0.021 ms, 1 page | reads up to the cap; the branch alone reads 20,000 entries in 0.902 ms |
| `v = 199999 OR w = 199999 LIMIT 1` | 5.022 ms, 1,143 pages | two probes, 0.040 ms |
| `v = 199999 OR id = 7 ORDER BY id DESC LIMIT 1` | 0.020 ms, a reverse walk, 1 page | two probes |

The first is Q5's price, and **H3 as worded is refuted by it**: its walk is
one page. The cap bounds the loss at about 0.2 ms (§5). Under Q5 (a) H3 is
read of statements without a `LIMIT`, and S3 prints the three rows above
beside it.

**The reverse walk has to survive the decline.** It and its dropped sort are
the compile's, given to three kinds (`step_compiler.cpp:5122`). A union that
kept its sort would, past the cap, walk the relation whole and forward under
it, where the statement stops at its first match today: about 7 ms for 0.02
(derived), and a `LIMIT` past `sort_max_rows` could refuse. **Rule**: the union
takes `kTupleKeyBackward` as those three do, resolves its sorted keys from the
high end, and declines to the reverse walk; the sort is dropped either way.
The order is the tuple key's, so §6 permits it. A heap keeps its sort.

### 4.5 Smaller rules

- **The arm is asked once and last**: after the drawn conjuncts' second asking
  of the ladder (`step_compiler.cpp:4886` to `:4904`) and before the pin checks
  (`:4937`), of a step that is a plain `kScan` or a `kFilterScan`. Asked
  between the two, `(v = 5 AND a = 1) OR (v = 5 AND b = 2)` would lose the one
  probe PLAN-AC-001 gave it. A step over a one-sided tuple key range keeps it
  (R6). A build never stands beside an `OR` (`BuildAnnotationOf`, `:2630`).
- **"The driving step" (Q4) is the outermost block's, or that of a block run
  once.** A correlated sub-block's first step is step 0 too and runs once an
  outer row (`EvaluateSubChain`, `step_vm.cpp:405` on), so it declines, for the
  reason an inner step does.
- **The arm is the shape's, a branch's emptiness the bind's.** Every branch
  needs a structure, whether or not its values name a row; one that names none
  - by `EmptyBy` (`:3310`), a negative or NULL tuple key, a range below 1, a
  list of no keys - then collects nothing. Where every branch is such, the
  union stands and reads nothing. The ladder's functions decline some of these
  (`TupleKeyRangeOf` an inverted range, `TupleKeySetOf` a list of no keys), so
  S1 asks the structure first. Left to them, `(k = 5 AND k = :x) OR id = 7`, `k`
  unindexed, would walk at one value and not at another, against R5.
- **A strict end counts as an end** in a read's branch: `BoundEnds::kStrict`
  reads a superset, which the residual narrows. A write's ladder reads
  inclusive ends alone (EB-Q9 (a)) and its branches do too. A value the key
  encoder refuses declines the union, as it declines a list (CU-Q11).
- **A write's resume collects every branch without the cap**, as
  `CollectWriteKeys` (`command_dispatcher.cpp:15869`) does for one index: it
  has rows written behind its cursor, and a heap's walk cannot take them up.
- **A covering filter asks the step's top-level conjuncts alone**, as
  `CoveredRowSurvives` does; no branch's.
- **The cap counts what is read, not what is kept**: an entry, a leaf slot, and
  each pair of bounds or tuple key asked for, once each. A list of 4,000 absent
  values makes 4,000 descents and keeps nothing. Phase 1 yields to nobody
  today, so this count is what bounds the time a union holds its core before
  its first row.
- **A writer between two collections** changes nothing for a read: an entry is
  appended before its writer commits, and the statement's view was taken
  before the first collection. S1 asserts it.

## 5. The cost `[measured]`

Release binary of `50dba0256` (sha256 `3736d5d9f9241a6a...`), whose tree is
`fd629d68f`'s; `cores = 2`, 8,192 frames, `t` of 200,000 rows on xfs over
`/dev/mapper/fedora-root`, indexes on `v` and `w`, method `DEV-ASIS` (CLA's
choice; every read is of a warm page), the client's time, median of 7, under
`mlock measure`, which waited for this stage's own suite. Loadavg 4.15 at the
start, the suite's tail, so the host was not rested. The branches are asked
alone. The `FOR UPDATE` figures follow a warm run in the same transaction, so
neither the claim nor the commit is in them.

| `WHERE` | the `OR`, walked | its branches |
|---|---|---|
| `v = 5000 OR id = 7` | 7.363 ms | 0.022 + 0.019 ms |
| `v = 5000 OR w = 5000` | 6.767 ms | 0.020 + 0.019 ms |
| `v IN (5000, 5001, 5002) OR id = 7` | 9.203 ms | 0.027 + 0.018 ms |
| `v BETWEEN 5000 AND 5010 OR id BETWEEN 7 AND 17` | 10.083 ms | 0.027 + 0.024 ms |
| `(v = 5000 AND k = 0) OR id = 7` | 8.279 ms | 0.023 + 0.018 ms |
| `v = 5000 OR k = 5`, `k` unindexed | 7.188 ms | 0.020 + 2.736 ms (a walk) |
| `v > 0 OR id = 7`, every row | 61.179 ms | 60.891 (a walk) + 0.023 ms |
| `v BETWEEN 1 AND 2000 OR w BETWEEN 1 AND 2000`, 3,715 rows | 10.327 ms | 1.308 + 1.345 ms |
| `v BETWEEN 1 AND 20000 OR w BETWEEN 1 AND 20000`, 37,143 rows | 12.135 ms | 7.370 + 7.912 ms |
| the first, over a join | 7.299 ms | 0.022 + 0.021 ms |
| the first, `UPDATE` | 12.678 ms | 0.523 + 0.329 ms |
| the first, `FOR UPDATE` | 11.561 ms | 0.020 + 0.019 ms |

**What it says of the cap (Q3)**: an entry collected and dropped costs about
0.045 µs (20,000 in 0.902 ms), a walked row about 0.037 µs, a resolved one
about 0.37 µs. The union of 4,000 entries should win over a 200,000-row walk
and that of 40,000 lose, near 1 row in 10, which is what DU read for writes.
**S1 builds 4,096 entries, provisional**: dropped they cost about 0.18 ms, a
fifth of the walk of 25,000 rows, so H3's 1.2 is at risk under that size and
S3 reads it there. S3 also reads what the constant gives up: at 4,096 a
relation of a million rows walks where the union would win.

## 6. The cells that can be taken over (CU, DU)

| suite | what it gives |
|---|---|
| `tests/where_model.hpp` with `where_common_test.cpp` | the model that shares no code with the engine, over 15 types, `BTREE` and `HEAP`, blocks, joins, views and the query layer: H1's and H5's random differential, its generator given branches on indexed columns |
| `tests/index_contract_test.cpp:391`, `:475` | every configuration, `indexes = off` among them, the same bytes and the same relation after every write |
| `tests/index_contract_test.cpp:1111` | two index steps in one chain sharing one buffer |
| `tests/key_set_test.cpp:572`, `:1120`, `:1276` | a row under two values answered once; a stale entry; a snapshot older than the writer |
| `tests/key_set_test.cpp:693`, `:710` | a `LIMIT` that stops the descents; no trail |
| `tests/keyed_write_test.cpp:1081`, `:1192` to `:1370`, `:1412`, `:1450` | every indexed write leaves its walk's relation; row units, parks and resumes; the cap |
| `tests/plan_clause_test.cpp:304` | the printed clause reproduces the plan |
| `tools/cu_close_rows.py` `scan-or` | `u = k OR w = k2` timed as CU closed it, a walk then |

## 7. How often the form occurs

Searched by pattern in `tools/`, `scripts/bs/` and `db-perf-archive`, one line
at a time: an `OR` across columns stands in CU's and PLAN-AC-001's own
closing scripts and in one fuzz seed, and in no driver's statement. **No
application's statements were at hand: unread**, as the order says.
