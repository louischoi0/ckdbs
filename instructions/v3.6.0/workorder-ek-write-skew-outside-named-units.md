# Work order EK - the write skew that named units do not close: what `REPEATABLE READ` still admits, and whether the answer is a declaration, a lock or a level

Status: **CLOSED narrow 2026-11-30 (§7): EK-S0 landed at `ecc238ad9`, EK-S1
not opened (EK-Q0 (a)), EK-S2 the close. Opened under auto gate, every
item of §4 CLA's proposal (§4a); nothing was built in the engine.** Written 2026-11-28 on worktree
`service-txn-orders` (branch `worktree-service-txn-orders`) from
`72580aa04` (`v3.5.1-6-g72580aa04`) on the operator's word of 2026-11-28
(`instructions/v3.5.0/raft-marks-2026-11-28.md` §6, §7). **Exploratory, and it re-reads two
operator rulings** (AR0 D1 and D8, §1.1): EK-S0 is a census with its
demonstration cells, and no candidate of §2 is built by this order. Every
`[source-read]` claim of §1 with a `path:line` was read by CLA at
`72580aa04` in the session that wrote this order, and re-read by the
`critics-developer` pass of the same day (§7); `txn.md`'s lines have moved
since, and §7's S0 entry cites the tree it was run on.

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in DT's order.

Related: `docs/spec/txn.md` §1, §5, §9; `docs/spec/assertion.md` §4, §6,
§10; `docs/spec/foreign-keys.md` §2a-§2c; `docs/spec/index.md` §10.2;
`docs/spec/parser-v2.md` I11a;
`instructions/v3.0.0/ar0-architecture-revision.md` (D1, D8);
`instructions/v3.0.0/raft-marks-2026-09-28.md` §4, §5;
`instructions/v3.4.0/workorder-cp-lock-model-exploration.md` (CP);
`tests/bs/history.hpp`; EI, EJ and EL, written the same day.

## 0. What EK is

`[operator]` The operator's premise of 2026-11-28 and the word that asked
for this order are EI's §0. C3 is the survey's third constraint: **no
`SERIALIZABLE`; `REPEATABLE READ` is a snapshot with first-updater-wins,
so a write skew is admitted.**

`[source-read]` **"Build `SERIALIZABLE`" is not what the tree leaves
open.** The level is "out of scope and is not `[OPEN]`"
(`docs/spec/txn.md:213-219`), `txn.md` §9 repeats it
(`docs/spec/txn.md:1436-1440`), and the operator ruled the matter twice on
2026-09-28 (§1.1): two levels, and write skew "closed by named units, not
gap locks". EK does not assume either ruling moved.

`[design]` What the premise does add is a kind of writer the rulings were
not written against: services that each check a condition by reading and
then write a different row, in code the database's owner does not review.
**EK asks which of those shapes the named units leave open today, shows
one of them on the engine, and puts before the operator the three kinds
of answer** - widen what can be declared, add a lock a statement can ask
for, or add a level - with what each costs. Its null hypothesis is the
standing ruling: no level.

## 1. The tree as read `[source-read]`

### 1.1 The rulings EK re-reads

- **D1**: AR0 proposed "(b) SI + explicit gap/predicate locks on
  assertion and FK paths" over "(c) full serializable (SSI or S2PL)",
  because "(c) taxes every read for a guarantee only two paths need"
  (`instructions/v3.0.0/ar0-architecture-revision.md:82-84`). The
  operator's word: "this project only propose 2 levels (RR, RC)", as typed
  (`instructions/v3.0.0/raft-marks-2026-09-28.md:60-68`). **The mark's
  "Does not address" row**: D1's option (b) itself, which CLA read as
  standing with its premise narrowed to the two levels (`:67`).
- **D8**: "write skew is closed by named units, not gap locks - the
  assertion group via registre reservation, the FK parent row via D9(a)'s
  held S. GROUP BY is the declaration"
  (`instructions/v3.0.0/raft-marks-2026-09-28.md:70-78`; as typed but for
  the apostrophe, a backtick in the source). The same mark records that
  AR0-M3's item 3, "a gap needs a structure to name it in", falls away
  with gap locks (`:76`).

### 1.2 What closes a write skew today

- **An assertion's group**, for one shape only: "`COUNT(*)` and
  `SUM(int64 col)` upper bounds only", one relation, no `WHERE`-scoped
  assertion (`docs/spec/assertion.md:912-921`). A `DELETE` and a
  decreasing `UPDATE` are not checked, because they cannot violate an
  upper bound; a move between groups is an arrival, checked at its
  destination (`docs/spec/assertion.md:158-166`). The check is "stricter
  than snapshot visibility" and "can never produce a false admission",
  counting committed rows, reservations and holds
  (`docs/spec/assertion.md:172-181`).
- **A foreign key's parent row**, by the child writer's `S` held to its
  decide (`CLAUDE.md`, Foreign keys; `docs/spec/foreign-keys.md:234-240`).
- **A unique index's key**, by the `kIndexKey` unit
  (`docs/spec/txn.md:830-834`).
- **A row or a tuple key window a statement names**, by `SELECT ... FOR
  UPDATE`: `U` on each row, "or, where the `WHERE` bounds the tuple key,
  the window declared in `U` before the walk", and "rows are claimed that
  are not returned: every key of a declared window"
  (`docs/spec/txn.md:1107-1111`, `:1145-1146`). So an absent key inside a
  tuple key window **is** claimed, against inserts as well; over any other
  predicate only the rows returned are. Every other strength is refused by
  name (`docs/spec/parser-v2.md:135`), and a `U` excludes other claimers,
  so two readers of one row serialize where they need only exclude its
  writer.
- **A key window a write declares**, the same unit asked by an `UPDATE`
  or a `DELETE` (`docs/spec/txn.md:967-972`). No plain read declares
  anything finer than its relation's `IS`, for the statement and not the
  transaction (`docs/spec/txn.md:1169-1186`).

### 1.3 What the suite checks

- The history checker infers Adya's graph over list-append histories and
  refuses G0, G1a-c, G-single and G-nonadjacent under `REPEATABLE READ`;
  "G2 with adjacent rw edges - write skew - both levels allow (no
  SERIALIZABLE), so it is never reported" (`tests/bs/history.hpp:28-36`).
  **No cell counts how often it happens, or pins a shape of it.**

## 2. What is left open, and the candidates `[design]`

**The shapes named units do not close** - each to be confirmed or struck
by S0, none run yet:

1. **A lower bound.** "At least one row of the group stays in state X":
   two transactions each read two such rows and each remove a different
   one. The assertion surface has no lower bound, and a departure is not
   checked (§1.2). This is the textbook write skew. **One recipe closes
   part of it today**: where the population is fixed, an upper bound on
   the complementary group ("at most n - 1 rows in state not-X") is
   checked at the move's destination. Its limit is that one literal bound
   applies to every group of the `GROUP BY`. S0 runs it.
2. **A condition over two relations**, or over a filtered group: outside
   one relation's `GROUP BY` (§1.2).
3. **A check on absence over a predicate that is not a tuple key
   window**: "no row matches, so insert one", where no unique index names
   the condition. Inside a tuple key window `FOR UPDATE` already claims
   the absent keys (§1.2).
4. **Read-then-write on rows the writer does not update**, where the
   client did not ask `FOR UPDATE`, or asked and paid exclusion among
   readers it did not need.

**The candidates**, none designed past what S0 needs to judge it:

- **K0 - nothing built.** The manual gains a section naming the four
  shapes and the recipe for each (`FOR UPDATE` on a row or a key window
  both writers read; a row that materializes the condition; an assertion
  where the bound is an upper one, the complementary group included). The
  standing ruling as it is.
- **K1 - widen the declaration.** A lower bound on an assertion's group:
  a departure reserves against the floor as an arrival reserves against
  the ceiling. It is D8's own mechanism turned around, closes shape 1 for
  every writer whether or not its author thought of it, and leaves 2 to 4.
- **K2 - a share-strength locking read.** `FOR SHARE`: the unit `FOR
  UPDATE` takes - a row, or a tuple key window - asked in `S`, the mode a
  foreign key's check already takes on a parent row, held to the decide.
  Closes shape 4 without excluding readers from each other. It adds a
  strength, not a unit: shape 3 stays as open as it is today.
- **K3 - a level.** `SERIALIZABLE` by tracking what each transaction read
  and refusing, at commit, the transaction that closes a dangerous
  structure (SSI), or by holding K2's locks for every read (S2PL), which
  still names no gap outside a tuple key window. It is D1's option (c),
  which the operator did not take; SSI is the only candidate that closes
  all four shapes without the writer's cooperation, and the only one that
  taxes every read.

## 3. Rules

- **EK-R1. No spelling before its guarantee** `[quiet-wrong]`: `ISOLATION
  LEVEL SERIALIZABLE` stays refused by name until a build forbids G2 in
  the history checker and the sim's corpus passes under it. A level
  accepted and enforced as snapshot isolation is the wrong answer this
  order exists to prevent.
- **EK-R2. A plain read keeps its contract**: under `READ COMMITTED` and
  `REPEATABLE READ` a `SELECT` without a locking clause is never refused
  and never waits for a borrow (`txn.md` §5), whatever is built.
- **EK-R3. A new claim says what it covers** `[quiet-wrong]`: a locking
  clause EK adds is documented, and tested, as claiming the rows returned
  and every key of a declared tuple key window and nothing else - what
  `FOR UPDATE` claims today. No spelling EK adds implies a claim on rows
  that do not exist outside such a window.
- **EK-R4. A lock a read asks follows the mode rule of `txn.md` §5**: a
  claim that must exclude a row's deletion or re-keying is not placed
  under a mode that admits one.
- **EK-R5. An assertion never admits falsely, in either direction**
  `[quiet-wrong]`: an upper bound counts committed rows and every reserved
  arrival, as now (`assertion.md` §4.3). A lower bound, if built, counts
  committed rows **less every reserved departure, and no uncommitted
  arrival**: an arrival counted toward a floor admits a departure that
  becomes a violation when the arrival rolls back.
- **EK-R6. D1 and D8 stand until the operator re-marks them in words**:
  S0's verdict is a proposal, and a green suite moves neither.
- The standing rules, as DT's order lists them.

## 4. Items for the operator (EK-Q), CLA's proposals

| | item | options | CLA proposes |
|---|---|---|---|
| EK-Q0 | Is EK opened, and how far? | (a) S0 only; (b) S0 and one proof of concept named by EK-Q3; (c) not opened: K0's manual section written and the order abandoned | (a) |
| EK-Q1 | Does EK re-open D1's level | (a) no: K3 is laid out in S0 with its cost and built by no stage of this order; a level is a new order on the operator's word; (b) yes, K3 is a candidate S1 may build | (a) |
| EK-Q2 | The history checker and G2 | (a) it **counts** G2 with adjacent rw edges per level and reports the count, failing nothing, so the sim shows how often the corpus's shapes skew; (b) left as it is | (a) |
| EK-Q3 | The first proof of concept, if one is opened | (a) K1, the lower bound: it is the engine's stated purpose - a declared invariant enforced on every write - applied to the textbook shape; (b) K2 | (a) |
| EK-Q4 | `FOR SHARE` (K2) against `parser-v2.md` I11a's one clause | (a) not opened by EK unless S0 shows shape 4 costing a workload its readers' exclusion, measured; (b) opened | (a) |
| EK-Q5 | The manual's section (K0) | (a) written at EK's close whatever else is built: the shapes S0 confirms are true of the engine today; (b) only if nothing is built | (a) |

## 4a. Marks

**No item of §4 carries the operator's word.** Each row below is CLA's
proposal, adopted under auto gate (runner run 1796020687400) on 2026-11-30,
and is the operator's to reverse.

| | adopted | what follows from it |
|---|---|---|
| EK-Q0 | (a) S0 only | EK-S1 is not opened; no candidate is built in the engine by this order |
| EK-Q1 | (a) no | K3 is laid out in §7 and built by no stage; D1 stands (EK-R6) |
| EK-Q2 | (a) counted | `history::Result::g2_pivots` and `g2_pairs`, printed per history, failing nothing |
| EK-Q3 | (a) K1 | recorded as the first proof of concept **if** one is opened; none is (EK-Q0 (a)) |
| EK-Q4 | (a) not opened | S0 measured no workload paying readers' exclusion; `FOR SHARE` stays refused by name |
| EK-Q5 | (a) written | the manual's section, at EK-S2 |
| S0's verdict (§5, "the operator's word") | K0 built at the close; K1 proposed for an order of its own; K2 and K3 not built | §7, "The verdict" |

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **EK-S0** | The census: each shape of §2 written as two transactions over a named schema, and for each, on the two-core rig, a cell that runs it at `REPEATABLE READ` and at `READ COMMITTED` and records whether both commit - shape 1 first, as the demonstration, with and without the complementary-group recipe; the units of §1.2 read against each shape with a `path:line`; the checker's G2 count (EK-Q2) over the sim's corpus; K1 to K3 each laid out with the rule it must keep and the structure it needs | the four shapes confirmed or struck, `[measured]`; a verdict among K0 to K3 as a proposal; the operator's word |
| **EK-S1** | (gated on EK-Q0 and EK-Q3) One proof of concept, in the engine, behind its own refusal cells: S0's demonstration cell for its shape turns from "both commit" to "one refused or waiting", and for K1 a cell in which an arrival that rolls back does not leave a departure admitted (EK-R5) | the suite, the sim corpus, the contract suites; what the proof did not carry |
| **EK-S2** | The close: `txn.md` §1 and §9 state what was decided; `assertion.md` or `parser-v2.md` where a surface moved; the manual's section (EK-Q5); `known-gaps.md`; the overhead measurement if S1 built anything | the operator's word on landing |

## 6. What EK does not do

- No `SERIALIZABLE` spelling, and no third level, without EK-Q1 (b).
- No gap lock on a secondary index, and no predicate lock over a
  non-key condition: D8's mark is "no gap locks".
- No deferred constraint and no trigger.
- No change to first-updater-wins, to `READ COMMITTED`'s re-run rules or
  to what a plain read borrows.
- No `SKIP LOCKED` or `NOWAIT` (EJ-Q4 names the first as outside EJ too).

## 7. Stage log (CLA, appended as stages land)

### Written 2026-11-28

On `service-txn-orders` from `72580aa04`, on the operator's word. No stage
is opened and no code is written. §2's four shapes are `[design]`: each
follows from §1.2's reading and none has been run on the engine.

**The opening review** (`critics-developer`, the same day, at `5d8dd1ddf`)
found the first writing wrong in three places, each corrected above: it
said `FOR UPDATE` claims no absent row, where a tuple key window's absent
keys are claimed (`txn.md:1107-1111`, `:1145-1146`), so shape 3 is
narrowed and a fifth candidate, a declared read range, is folded into K2
as already built but for its strength; EK-R5 said a lower bound is checked
"as the upper one is", which would admit falsely; and a sentence of
AR0-M3's was attributed to D8's mark. It added shape 1's partial recipe.
Rejected: writing D8's quotation with the source's stray backtick, which
would break the line's Markdown; the difference is stated beside the
quotation instead.

### EK-S0 landed 2026-11-30 - the census

On `wf-ek`, cut from `origin/dev` at `4eb48a535` (`v3.5.1-152-g4eb48a535`),
under auto gate (§4a). Nothing under `src/` or `include/` changed: the
stage is one test file in the push gate, the checker's count, and this
entry. Every `path:line` below was read on that tree.

**The four shapes, `[measured]`** - `tests/write_skew_census_test.cpp`, 20
cells over `TwoCoreRig`, transaction 1 a session on core 0 and transaction
2 one on core 1, each cell at `REPEATABLE READ` and at `READ COMMITTED`.
The interleave is fixed: the test thread dispatches each statement in
turn, so both transactions' reads precede both writes; under `REPEATABLE
READ` each reads at its `BEGIN`'s view, under `READ COMMITTED` at its
statement's. A dispatch
with no reactor to park on names the holder where a served statement
waits, so "refused `TXN_CONFLICT`" in the table reads "waits for the
holder's decide". **Every outcome is the same at both levels.**

| shape | schema and the two transactions | plain | with today's recipe |
|---|---|---|---|
| 1, a lower bound | `oncall (id, ward, off)`, two rows of ward 7 with `off = 0`; each reads the ward's rows with `off = 0` (two), then sets `off = 1` on a different one | **both commit**, no row of the ward left with `off = 0` | `CHECK SUM(off) <= 1 GROUP BY (ward)`: the second `UPDATE` refused `ASSERTION_VIOLATION` at its statement, one row left on call. **Its limit, run**: under the same bound a ward of three has its second departure refused though one doctor would remain |
| 2, two relations | `checking (id, bal)`, `savings (id, bal)`, 100 in each; each reads both and debits 150 from a different one | **both commit**, the two balances summing to -100 | each reads the `checking` row `FOR UPDATE` first: the second read refused `TXN_CONFLICT` |
| 3, absence outside a key window | `booking (id, room, s, e)`; each reads the rows overlapping its interval in room 7 (none) and inserts its own | **both commit**, two overlapping rows | **none over the predicate**: the same reads with `FOR UPDATE` claim nothing and both commit. Inside a tuple key window the clause does claim the absent keys, which the census does not run again: `tests/locking_read_test.cpp`'s `AnInsertIntoADeclaredWindowWaitsForTheHolder` |
| 4, a row read and not written | `acct (id, bal)`, 100 in each of two rows; each reads the other's row and debits 150 from its own | **both commit**, summing to -100 | each read asks `FOR UPDATE`: the first `UPDATE` meets the other's claim, refused `TXN_CONFLICT`. **Its cost, run**: two transactions that only read row 1 `FOR UPDATE` exclude each other |

**All four shapes are confirmed and none is struck.** EK-R1 and EK-Q4
(a) are pinned by cells that stood before this order and are not run
again: `BEGIN ISOLATION LEVEL SERIALIZABLE` is refused saying why
(`tests/txn_session_test.cpp`,
`AnUnknownIsolationLevelIsRefusedAndSerializableSaysWhy`) and `FOR SHARE`
by name (`tests/locking_read_test.cpp`,
`EveryUnbuiltShapeIsRefusedAtTheByteOfForAndFailsNothing`).

**The units of §1.2, read against each shape** `[source-read]`:

- Shape 1: an assertion is an upper bound, and a departure is not checked
  (`docs/spec/assertion.md:158-166`, `:917`). The recipe works because a
  departure from "on call" is a positive delta of `SUM(off)`, checked
  against committed rows and reservations (`assertion.md:172-180`).
- Shape 2: one relation an assertion (`assertion.md:918`), and no filtered
  group (`:921`). No unit names a condition over two relations.
- Shape 3: a locking read claims `U` on each row it returns, or the window
  where the `WHERE` bounds the tuple key (`docs/spec/txn.md:1185-1189`),
  and "every key of a declared window" (`txn.md:1224-1225`); a predicate
  that bounds no tuple key walks the relation and declares no window. A
  unique index's `kIndexKey` unit (`txn.md:889`) names one value, so it
  closes the shape only where the condition is an equality on the indexed
  columns - which an overlap is not.
- Shape 4: a `SELECT` without the clause declares its relation and nothing
  finer, for the statement and not the transaction (`txn.md:1250-1262`).

**A correction to §2's K2** `[source-read]`: K2 as written asks the unit
"in `S`, the mode a foreign key's check already takes on a parent row".
That mode does not close shape 4. `S` and `U` are compatible
(`include/kds/txn/lock_table.hpp:256-269`: "a key share protects a row's
existence and its key, and a version claim changes neither"), so a reader
holding `S` admits the `UPDATE` whose absence it depends on, and
`docs/spec/parser-v2.md:135` already says so: "`FOR SHARE` is never served
by the lock table's `S`, which admits another writer's claim". A
share-strength read therefore needs **a sixth mode** - compatible with itself and with `S`, in conflict with `U` and
`X` - and every cell and `static_assert` of the matrix filled for it.

**The checker's G2 count (EK-Q2 (a))** - `tests/bs/history.hpp`:
`g2_pivots` counts the transactions an rw edge enters and an rw edge
leaves on one cycle (G2 with the two rw edges adjacent), `g2_pairs` the
pairs with an rw edge each way, the two-transaction write skew. Neither is
an anomaly and neither fails a cell; three checker cells pin them on
histories with a known answer. **"The sim's corpus" is read as the
checker's own**: `scripts/sim.sh`'s corpus runs one session
(`sim/workload.hpp:328-329`), so no two of its transactions are concurrent and it
has no G2 to count; the histories the checker reads are `BsHistory`'s
seeded ones, four sessions on two cores, label `bs-nightly`.

`[measured]` One run of `kds_bs_tests --gtest_filter='BsHistory*'` (Debug,
`./build`), 19 of 19 passing, on the tree this entry's commit carries. The
histories are raced, so a second run's counts differ. The table is the two
plain cells' seeds; the run's other histories - the read-modify-write
cells' seeds 31 to 33 and the crash cells' 21, 22, 31 and 32 - print the
same two counts and are left out, being a control built to lose appends,
a locking variant and histories cut half way:

| level | seeds | committed | rw edges | G2 pivots | G2 pairs |
|---|---|---|---|---|---|
| `REPEATABLE READ` | 1, 2, 3, 4 | 689 | 600 | 24 | 10 |
| `READ COMMITTED` | 11, 12, 13, 14 | 936 | 884 | 75 | 22 |

So about 3.5% of the `REPEATABLE READ` commits and 8% of the `READ
COMMITTED` ones stood at the pivot of a write skew, on six keys and four
sessions - a contended corpus written to provoke anomalies, **not a rate
any workload would see**. What it shows is that the shape occurs unasked
wherever transactions read keys they do not write.

**K1 to K3, each with the rule it must keep and the structure it needs**
`[design]`:

- **K1, a lower bound on an assertion's group.** Rule: EK-R5 - a floor
  counts committed rows less every reserved departure, and no uncommitted
  arrival. Structure: the group header keeps one `count` and one `sum`,
  "committed + reserved" (`assertion.md:252-259`), which is the ceiling's
  figure and the wrong one for a floor, so a floor needs a second running
  aggregate a group or the two components kept apart; a departure, which
  today takes no admission (`assertion.md:158-166`), becomes a held and
  logged reservation given back on rollback and at the mount, as an
  arrival's is. The header and its per-checkpoint snapshot are persisted,
  so the format moves and the superblock with it. Three matters a K1 order
  must decide, each `[quiet-wrong]`: what a floor says of a group with no
  row (the first arrival into a group whose floor is above 1 is below it);
  whether `DELETE` and a move out of a group are refused or wait when an
  uncommitted arrival would make them admissible; and how `PURGE` and a
  dropped column meet it. **Unverified by S0**: whether today's header
  applies a departure at its statement or at its decide (method: read
  `assertion.md` §6.3 and the registry's departure apply). K1 closes shape
  1 for every writer, with no recipe limit, and leaves 2 to 4.
- **K2, a share-strength locking read.** Rules: EK-R3, EK-R4. Structure:
  the sixth mode above; `FOR SHARE` read by `Parser::ParseLockClause` in
  place of its refusal; the write walk's claim pass asked in that mode. It
  adds no unit, so shape 3 stays as open as it is. It removes the
  exclusion the last cell of shape 4 shows, and S0 measured no workload
  that pays that exclusion (EK-Q4 (a)).
- **K3, a level.** Rules: EK-R1, EK-R2. Structure for SSI: every read of
  a `SERIALIZABLE` transaction recorded in a structure shared across cores
  (rows, and the ranges its walks covered - the gap structure D8's mark
  set aside), kept past the reader's commit while a concurrent transaction
  lives; rw edges found at write and at read; an abort at the commit that
  closes a dangerous structure; and the history checker forbidding G2
  before the spelling is admitted. It is the only candidate that closes
  all four shapes without the writer's cooperation, and the only one that
  adds work to every read of a transaction at that level and a new refusal
  to its commit. S2PL in K2's mode closes shapes 2 and 4 and leaves 3
  outside a tuple key window.

**The verdict** - CLA's proposal, adopted under auto gate (§4a), a
proposal still under EK-R6:

1. **D1 and D8 stand.** Nothing S0 measured contradicts either: the four
   shapes are what "no `SERIALIZABLE`" and "closed by named units" leave,
   and each has a recipe today but shape 3 over a non-key predicate with
   no unique index, whose recipe is a row that materializes the condition
   (`[design]`: no cell of S0 runs that recipe).
2. **K0 is built at this order's close** (EK-Q5 (a)): the manual names the
   four shapes and the recipe for each, the recipe's limit included.
3. **K1 is the candidate to build next, in an order of its own**: it is
   the engine's stated purpose applied to the textbook shape, it needs no
   cooperation from the writer, and the complement recipe's limit is
   measured. It is not opened here (EK-Q0 (a)), and its three open matters
   above want the operator's word before a line is written.
4. **K2 is not opened** (EK-Q4 (a)), and is costlier than §2 read it: a
   mode, not a spelling.
5. **K3 is not built** (EK-Q1 (a)).

**EK-S1 is not opened** (EK-Q0 (a)): no proof of concept is built, so no
cell turned from "both commit" to "one refused or waiting", and EK-R5's
rollback cell does not exist.

**The stage review** (`critics-developer`, 2026-11-30, on `wf-ek` over
the uncommitted change above `4eb48a535`). Aspects: correctness of the
count and of the cells, and the record against the tree; **no engine
source changed, so the recovery, on-disk format, cross-core protocol and
per-statement overhead aspects do not apply**. It found the checker's
count correct against its definition and the three checker cells'
expected counts right by hand. It fixed one defect itself: `RowCount`
answered 0 for an `ERR` reply, so a cell that expects no row would have
passed on a refusal; a refusal is now a failure there. Applied from its
findings: this entry said "EK-R4 refuses" K2's placement under `S`, which
is false - `S` does exclude a deletion, and what it admits is an update -
so the sentence is gone and `parser-v2.md:135` is the ground; "both
transactions hold a view before either writes" was true of `REPEATABLE
READ` alone and is restated; the matrix's citation was four lines off;
the count table now says which histories it leaves out; the recipe for
shape 3 is tagged `[design]`; and two cells that repeated standing tests
(the tuple key window's absent keys, the two refused spellings) were cut
and are cited instead. **Rejected**: cutting the cell in which two
locking readers of one row exclude each other, as a repeat of
`locking_read_test.cpp`'s wait cell - it is the one cell a build of K2
would turn, it runs at both levels, and the census is where shape 4's
cost is read.

**The suite** (the push gate's range, `ctest --test-dir build -LE
bs-nightly -j4`, Debug, after the review's fixes, on the tree this
entry's commit carries): **5,496 of 5,496 passed, 0 failed**, two disabled
cells not run and two skipped, as at the base; the census's 20 cells
among them. `kds_bs_tests`'s `BsHistory*`, outside that range, was run by
hand: 19 of 19. **Overhead not measured**: no engine source changed in
this stage, so there is nothing for an A/B to compare.

### EK-S2 landed 2026-11-30 - the close, narrow

On `wf-ek` above `ecc238ad9` (`v3.5.1-153-gecc238ad9`), under auto gate.
Documents only; no build input changed.

- **`docs/spec/txn.md` §1 and §9** state what the two levels admit and
  what was not built. D1 and D8 are restated as they stood (EK-R6).
- **`manual/sql/sql.md` §5** has the section EK-Q5 (a) asks for: the four
  shapes, the recipe for each and each recipe's limit, every row of it a
  census cell or a standing test's, but one - the row for a check on
  absence names "a row that stands for the condition", which is shape 2's
  recipe on another schema and is run by no cell on a booking schema.
- **`docs/inflight/known-gaps.md`**, Transactions: the admission, what no
  recipe covers and what is not built, verified at `ecc238ad9`.
- **`assertion.md` and `parser-v2.md` are unchanged**: no surface moved.
- **The register and the index** carry the close.

**Why the close is narrow**: the order wrote three stages and two ran.
EK-S1 was not opened (EK-Q0 (a)), so no demonstration cell turned and
EK-R5's rollback cell was not written. **The overhead measurement was not
run and is not owed**: §5 asks it "if S1 built anything", and the
milestone's whole change from `4eb48a535` is tests and documents, with no
file under `src/` or `include/`.

**What EK leaves for the operator**, none of it decided here:

1. Every row of §4a, and S0's verdict, are CLA's proposals adopted under
   auto gate.
2. Whether K1 is written as an order, and its three matters (§7, S0).
3. `cws` holds no record of this run: `GET /help` on the default server
   answered 401 to an unauthenticated request and the run was given no
   credential, so no milestone or task was registered there. The order,
   the register and this log are the record.

**The stage review** (`critics-developer`, 2026-11-30, over the
uncommitted documents above `ecc238ad9`; aspects: every claim against
the tree, the documents' own rules, consistency across the six files; no
code, so no other aspect applies). It fixed three errors itself: the
manual said a waiting statement "is refused `TXN_CONFLICT` at the 1 s
fault net", which describes the net for a stuck holder as the normal end
of a wait - the paragraph now says a wait ends at the holder's decide,
names first-updater-wins, the deadlock refusal and the net each for what
it is, and rests on `tests/locking_read_test.cpp`'s served waits, since
the census's dispatcher cannot park; `txn.md` carried two clauses of
history ("added by EK", "which built none"); and the known gap said no
recipe covers shape 1 with groups of unequal size and that every shape is
open to a writer that does not cooperate, both against the manual and the
second false for a declared unit. Its four findings were all applied:
the register's `landed` names a commit that is **on `wf-ek` and, at the
close, `dev` - not on `main`** (`docs/rules/rule-dev-branch.md` rule 7;
EN's row is the precedent), said here; the manual says each *shape* was
run and marks the unique index's recipe as not run by the census; the
known gap names what is not built without the order's letters or a plan;
and `txn.md` §9's paragraph is cut to a pointer at §1. None rejected.

**The suite**: not run again for this stage. It ran green at
`ecc238ad9` - 5,496 of 5,496 - and this stage changed no build input
(`docs/`, `instructions/`, `manual/` only; no test or CMake file reads
any of them).

### The land, 2026-11-30 - `origin/dev` merged, the suite run again

`origin/dev` had moved from `4eb48a535` to `d1e735717` (FA's close and
its records, EI's and EL's closes, DY abandoned, the `v3.5.3` record:
1,772 files, engine source among them), so the suite at `ecc238ad9` no
longer covered what lands. Merged on `wf-ek` at `d16b44101`
(`docs/rules/rule-dev-branch.md` rule 1). **Two conflicts, both in
records and both resolved by keeping each side's rows**: the register
(`instructions/milestones.md`: EK's closed row beside FA's, EI's, EL's and
DY's new ones, the two stale `written` rows dropped) and
`instructions/v3.2.0/index.md` (EK's row from this branch, EL's from
`dev`). Against `origin/dev` each file differs by EK's row alone. Every
other file merged without a conflict, `docs/spec/txn.md`,
`docs/inflight/known-gaps.md`, `manual/sql/sql.md` and
`tests/CMakeLists.txt` among them. The `path:line` citations of the S0
entry are of the tree it names, `4eb48a535`, and were not re-read on the
merged one.

**The suite on the merged tree**, `d16b44101` (`v3.5.2-34-gd16b44101` by
`git describe --tags` in this clone), Debug, `ctest -LE
bs-nightly -j4`: **5,549 of 5,549 passed, 0 failed**; the census's 20
cells among them, so FA's changes moved none of the four outcomes.
`BsHistory*` by hand: 19 of 19.

**Milestone totals.** Reviews: two `critics-developer` passes, one a
stage; 4 errors fixed by the reviewer, 12 findings applied, 1 rejected
(S0's entry). Suites: 5,496 of 5,496 at `ecc238ad9`, 5,549 of 5,549 at
`d16b44101`. Close measurement: none, and none owed - no engine source
changed. Landing: `wf-ek` merged with `--no-ff` onto `origin/dev`'s
`d1e735717` as the local branch `dev`, under auto gate; **`dev` is not
pushed, and neither is `wf-ek`**. A first attempt ran the pre-push hook
and was cut off inside its serial suite when the session ended, nothing
having left; the session that resumed was refused the push by its
permission layer and told to keep the work local. `origin/dev` was still
at `d1e735717` when the local merge was made, so the suite at `d16b44101`
covers the merged tree. The push is retried later, by the runner or the
operator; nothing is pushed to `main`.

**The auto gate's run ids.** §4a names runner run 1796020687400, under
which every item was adopted; the same adoption was asked under run
1796006321689 before it (no mark had been written then) and stands under
run 1796026392650 after it, in which nothing new was adopted.
