# Foreign keys in KDS — implementation guideline (v1)

Status: **built and enforcing.** Foreign keys are declared *and enforced*;
decisions F1–F6 govern.
Depends on: `docs/rules/keystoneid-invariant.md` (K1/K2), the dispatcher's
write paths (`InsertInner`, `UpdateInner`, `DeleteInner`), the MVCC
in-place + undo model (`heap_page.hpp`: tuple header `trx_id` +
`undo_ptr`, no xmax), stoppable walks
(`VisitControl`).
Interlocks with: `docs/spec/cabin.md` (the reverse check),
unique-constraint semantics (fail-fast, same family).

Decisions:

- **F1 — FKs reference the parent's Keystone id.** The child fk column
  holds the parent's engine tuple key (52-bit id in a u64/int cell), never a
  business key. Consequences bought outright by K1/K2: *ON UPDATE
  CASCADE does not exist* (a referenced row's key `UPDATE` is refused, §3),
  and a
  stored reference can dangle but names a different committed parent
  only after the parent row was deleted and its key named again
  (`heap-and-tuple.md` §4.1d) - which needs the parent's `DELETE`
  committed, so RESTRICT refused it while any child named it. A reader old
  enough to see such a child still reads the parent it named: on a btree
  through the new row's chain, and on a heap because the key is not free
  until no such reader is left.
  A reference outside a declared foreign key points at the new row.
  Every relation is a parent, a hidden Keystone's named as `keyidentity`
  (DR-S3c, §1). A heap parent's row is found through its Keystone index
  (`exec::LocateRow`), and every check above holds over it unchanged.
- **F2 — Actions: RESTRICT / NO ACTION only.** The grammar is
  `REFERENCES <parent>` with no action clause; CASCADE and SET NULL are
  not accepted.
- **F3 — the check fails fast; the statement waits.** A constraint check
  that meets a conflicting *in-flight* writer returns `kBusy` immediately
  — the check itself never blocks, running as it does inside a write
  path with no suspension point. **The statement** parks on the
  writer's decide and runs again, on the same core (AO-S3), rather than
  handing the wait to the client; the check keeps the deterministic-error
  semantic unique checks use, and the code the client eventually sees. The busy verdict is `FkVerdict::kBusy` → `Status::TxnConflict`,
  wire-spelled `ERR TXN_CONFLICT retryable=1` — **one retryable code
  wide**, no separate busy code. A violation is `kFkViolation`,
  `ERR FK_VIOLATION retryable=0`. Retry-versus-wrong stays
  distinguishable; the wire's `retryable` bit stays one code wide.
- **F4 — One shared check, no trigger subsystem.** No trigger framework,
  no second evaluator, no SPI-style re-entry. INSERT compiles to no step
  chain and UPDATE/DELETE walk one `Step` from the dispatcher, so the
  checks are not steps: `exec::CheckParentPresent` and
  `exec::CheckNoChildReferences` (`include/kds/exec/fk_check.hpp`) are
  called from the dispatcher's write paths (§2, §3). Two consequences:
  the step VM's probe memo does not apply, and the checks reach
  statistics by hand (§2, Statistics).
- **F5 — There is no co-location to ask for.** Both checks run on the
  core the statement runs on and read every page through the instance's
  one buffer pool (§2a, §3a), so a parent and a child in two namespaces
  cost exactly what they cost in one.
- **F6 — Reverse check is Cabin's territory.** Parent-delete's "does any
  child reference me" is a stoppable walk that consults an active Cabin
  on the child fk column first: its verified empty set is the
  authoritative "no children" RESTRICT wants (§3). Nothing auto-creates
  that Cabin from a `REFERENCES` clause — `CREATE CABIN ON child(fk_col)`
  is the surface — and the reverse check records nothing into it: a tuple key
  is deleted once, so recording it would spend `cabin_max_values` on
  values no later check can ask about.

---

## 1. Catalog

`SysFkeyRow` in `include/kds/catalog/rows.hpp`, on the fixed catalog page
`kCatalogPageFkeys = 13`:

```
sys.fkeys                       28 bytes, offsets pinned by offsetof
  fk_id            u64          AllocateRowId(kSysFkeysTable)
  child_rel_oid    u64
  parent_rel_oid   u64
  child_column_no  u16          never 0
  flags            u16          (bit 0: kFkNullable — MATCH SIMPLE)
```

Field order is by descending alignment, so the struct's offsets and the
on-disk ones coincide — the discipline every catalog row follows. Two
absences are decisions: **no parent column**, because F1 fixes the
parent side to the Keystone id for every foreign key there can be, and
**no action field**, because F2 leaves exactly one action and a field
with one legal value records nothing. `Catalog::CreateForeignKey` stamps
`kFkNullable` from the child column's declared nullability; enforcement
never consults the bit (§2's NULL rule is realized by the row codec) — it
records the declaration for display.

`sys.fkeys` is a bootstrap relation: a data file without it is refused at
mount rather than read as an empty foreign-key list, because a constraint
that silently does not run is not a degraded mode.

CREATE-time validation, in `catalog::CheckForeignKeyDeclaration`
(`include/kds/catalog/foreign_key.hpp`):
both relations exist; the child column is not column 0 and its type can
carry a Keystone id; **the parent is a btree or a heap relation**, no catalog one; a
duplicate FK on the same (child, column) is rejected; any pair of
two relations is admitted (F5). They are free functions rather than `Catalog` methods
because **two doors ask the same questions**: `CREATE TABLE` checks before
the relation is created, so a refusable declaration writes nothing
(unlike a Cabin, a constraint may not degrade to a warning), and
`Catalog::CreateForeignKey` checks again because it is the door every
foreign key comes through — the argument `CreateCabin` already makes
about `NO CABIN`.

**A relation whose Keystone is hidden is a parent as any other is**
(DR-S3c, DR-Q4 (a); `catalog::CheckForeignKeyDeclaration`). F1 is
unchanged: the child's column holds the parent's Keystone id, which such
a relation names `keyidentity` (`heap-and-tuple.md` §3.1b) - read at the
parent's insert by `RETURNING keyidentity` and by its key afterwards
(`SELECT keyidentity FROM p WHERE <the key>`). So a parent with a declared
primary key that is not its Keystone is referenced by its Keystone, never
by its key's value: **the value may move under its children** (an
`UPDATE` of a key column changes no reference), and a value deleted and
inserted again names another parent, which no child of the first
references. A reference by the key's value is not built (DR-R3). The
child's value is an id the engine issued, so a load that carries its own
parent keys reads each parent's `keyidentity` first. **A heap is a parent
as a btree relation is** (DN-Q5 (a)), its row found through its Keystone
index. **A heap child is admitted**: its foreign-key column is a declared
column like any other.
A system relation as parent is refused `InvalidArgument`.

**A self-referencing key is refused, `NotImplemented`**
(`catalog::RefuseSelfReference`): at `CREATE TABLE`, a `REFERENCES` naming
the relation being created, in its namespace, at the clause's byte; at
`Catalog::CreateForeignKey`, a child that is its parent. Nothing on the
write path is built for one. The forward check resolves every parent before
any row is written (§2a), so a parent the same statement inserts would read
absent, and a multi-row `DELETE`'s reverse check runs per row under a view
holding the statement's own deletes, so it would admit or refuse by the
order its walk meets a parent and its child. **When self-reference is
built, a multi-row `DELETE`'s reverse check reads the relation as the
statement began** (operator's ruling of 2026-10-18): a parent with a child
live at the statement's start is refused whether or not the same statement
deleted that child first, so the walk's order decides nothing.

**Nothing back-checks existing rows**: a foreign key is declared only at
`CREATE TABLE`, on an empty relation; there is no `ADD CONSTRAINT`.

Compiler and write-path visibility: `TableAccess` carries `fkeys_out`
(this relation as the child) and `fkeys_in` (as the parent), both built
from **one** `sys.fkeys` scan when the relation is opened. Neither is
consulted per tuple. Note the direction that forces a global
invalidation rather than an in-place cache update: creating a *child*
stales the **parent's** `fkeys_in`, a relation the DDL statement never
names. A statement that bound the parent before the child's DDL committed
still holds the older list, so the reverse check does not rest on it alone
(§3a).

Surface: `<col> <type> REFERENCES <parent>` at `CREATE TABLE`,
unreserved like the `CABIN` suffix beside it and written before it when
both appear. `REFERENCES <parent>(<col>)` is refused with a position —
the only column it could name is the one F1 already picked, and any
other is a reference the engine cannot store. `SHOW FKEYS` lists them;
`DESCRIBE` carries `references=<parent>` on the declaring column.


## 2. Forward check — child INSERT / UPDATE of the fk column

**Where.** `exec::CheckParentPresent` plus `txn::CheckVisibility` (§4),
called from `InsertInner` **before the row id is allocated** and from
`UpdateInner`'s per-row lambda when the SET list touches an fk column.
The check has the shape of a correlated EXISTS probe on the parent:

```
probe parent_rel  key = <fk value being written>
      residuals: none    semantics: EXISTS
```

**Semantics.**

- NULL fk value → check skipped (MATCH SIMPLE). Realized without reading
  `kFkNullable`: the forward check's non-integer bail passes a NULL
  through, and the row codec then stores it (column declared `NULL`) or
  refuses it by name (`NOT NULL`) — so the NOT NULL refusal is the gate.
  On the reverse side a NULL child cell matches no parent tuple key, so a NULL
  child never blocks its parent's delete.
- An integer fk value that is no Keystone id - below 1 (negative or 0),
  above `2^52 - 1`, or a literal past int64 (a `uint64` above `INT64_MAX`)
  - names no parent that can exist: `kFkViolation`, with no `S` taken and
  no probe. A non-integer value stays the codec's refusal. The test is
  `KeystoneIdOf`, the one a named tuple key is refused `OutOfRange` by (BD-R5).
- Probe finds a version → apply **check visibility** (§4): visible
  committed parent → pass; overwritten by an in-flight foreign `UPDATE` →
  **pass**, its `U` having admitted the `S` (CP-S2b, §2a); inserted or
  delete-marked in flight → the `S` was refused before the read and the
  statement waits (with a lock table), or busy (`TxnConflict`, F3) without
  one; deleted-committed or not found → `kFkViolation`.
- Check runs **before** the heap write of the child row: on failure
  the statement aborts with no undo work. Ordering is free under
  run-to-completion; check-first is simply cheaper.

**Budget.** fk probes count into `Budget::touched()` like any other page
touches — no separate accounting.

**Statistics.** The checks are not steps, so `CommandDispatcher::
RecordFkAccess` records the shape by hand: a `kLookup` on the parent's
tuple key for the forward check, a `kFilterScan` (or `kCabinProbe` when the
Cabin answered) on the child's fk column for the reverse one. Both show
up in `SHOW ACCESS` beside ordinary query shapes, which is what lets an
operator compare constraint cost against query cost. An INSERT has no
plan, so ANALYZE carries no tag for the check.

## 2a. The forward check is hoisted

**Where the check runs.** On the core the statement runs on.
`CheckParentPresent` descends `parent.desc_page_id`, a page every core
faults through the instance's one frame table.

**Why it is hoisted.** Every parent tuple key a
statement needs is extracted **before any row work** — an INSERT's
from its `VALUES`, an UPDATE's from its `SET` body — and resolved at the
dispatch fork. Two things pay for it:

- **Deduplication** (AH-R2). The extracted tuple keys are one entry per distinct
  (parent relation, tuple key), so a thousand-row insert against one parent costs
  one descent and `SHOW ACCESS` reports one `kLookup`.
- **The wait has somewhere to happen.** The per-row check runs inside an
  open `WriteScope`, which is no place to park; the fork is before any row
  is written, so a statement refused there can be re-run whole.

**An expression assigned to a foreign-key column** (BJ-Q10). A SET value that
is a constant - no column reference, no `NOW()` - is folded at compile, and
its value is what the hoist resolves and what the per-row check applies. One
that reads a column, or the clock, is refused `NotImplemented` at its byte:
resolving its parent per row would descend the parent under the write walk's
exclusive leaf, the page-latch cycle `docs/rules/rules.md` §3's page latch
row forbids.
A scalar subquery is run once before the walk and is a constant from then on.

**Nothing inside an open `WriteScope` waits** (AH-R1): the per-row check answers from the resolved
verdicts and local state alone.

**The parent row is held before it is read, and held to the decide**
(D9(a), AY-S5). For each distinct parent the check takes `IS` on the parent
relation and `S` on the parent row, into the transaction's borrows, and only
then descends - under a check view minted after the grant, so a writer that
decided in between is visible rather than busy. Both are released with the
transaction's other borrows at commit or abort. So a parent `DELETE`, which
takes the row's `X` before its reverse walk, waits for every open child
writer of that row on whichever core either runs (§3a).

- **`S` before the descent, never after** (AY-Q2, `[quiet-wrong]` if
  reversed): after a passing descent a whole `DELETE` of the parent fits
  before the grant, and the check would have passed a row that is gone.
  With the `S` first, a parent row held by a writer is not read at all
  until the writer decides (`FkParentHoldTest`).
- **A refused `S` is the wait.** An `INSERT` or a `DELETE` of the parent
  row holds its `X` (AO-S6a), and a parent `DELETE` with a tuple key window
  holds a range `X` over it, met in the lock table's verify (AY-S2); an
  `UPDATE` holds `U`, which admits the `S` (CP-S2b); the refused ask registers a wake
  on the entry that refused it, and the statement - which has written
  nothing - parks and runs again at the release, from whichever core
  releases. The waiter records `waiter -> holder` in the wait-for graph,
  and a wait that would close a cycle is refused naming deadlock.
- **Counted against `max_locks_per_txn`**, one `S` per distinct parent a
  transaction references, and refused `ResourceExhausted` past it: no
  escalation (AO-R10).
- **Without a lock table** - a dispatcher built without one - nothing is
  held, and a busy parent is `NoteBlockingWriter`'s `IsInFlight` poll
  (AO-S3's wait, unchanged). **With a table, busy under a granted `S` has
  one cause, and it reads present** (CP-S2b): the view is minted after the
  grant, every writer that places or delete-marks the row holds `X` to its
  decide and `X` refuses `S` (a tombstone's retire stamps no transaction, so it
  is never busy), so the writer the view cannot see
  holds `U` - an `UPDATE`, whose head is not delete-marked and has a
  predecessor; the check passes. A busy head that is delete-marked or has
  no predecessor is a verb placed under the wrong mode (`txn.md` §5's
  rule), refused retryably as before and logged.
- **At every isolation level**, because the check view is minted at the
  check and not at `BEGIN` (`txn.md` §5): a commit makes the parent
  visible to the re-run and an abort makes the violation terminal, so
  neither arm is futile.

**It reads the transaction's own id**: a transaction writes on one core
under one id, so a parent it wrote itself is recognised as its own by the
ordinary `own_trx_id` rule (§4).

**The parent set must be enumerable.** F1 makes an fk value a literal or
a bound parameter, so the extraction pass is total. A statement whose
parent set cannot be enumerated at the fork is **refused**, with the
byte, rather than run against a partial set.

The write admission gate (`CheckWriteAdmission`) does not refuse a
write for carrying a foreign key.

**The load path is in scope.** The KWP load path enters through T1's
`ExecuteInsert` (`kwp_load_server.cpp`), so each chunk takes the same
hoist; it has no statement text to re-run, and handles no lock wait.

### 2c. What the held `S` costs (AY-Q1, AY-Q4)

D9(a) is built as ratified, and its costs are the engine's:

- **An `UPDATE` of a parent row proceeds past open child writers of it**
  (CP-S2b): its `U` admits their `S`, and a child's check reads a parent
  under an open `UPDATE` as present; only a `DELETE` - and `ON CONFLICT
  (tuple key) DO UPDATE`, whose up-front unit is `X` - waits for them. Before
  CP-S2b the `UPDATE` took `X` and waited, and two transactions that each
  wrote a child of P and then updated P deadlocked - "insert a trade, then
  update its account"; they now serialise on P's `U`
  (`FkCrossCoreRigTest.TwoChildWritersThatThenUpdateTheirParentSerialise`;
  two that then `DELETE` P still deadlock, the `X` family keeping that
  shape: `...TwoChildWritersThatThenDeleteTheirParentDeadlock`).
- **A locking read of a parent row is passed the same way** (DC-Q1 (a),
  `[quiet-wrong]`): `SELECT ... FOR UPDATE` takes the row's `U`, so a
  child `INSERT` naming a locked parent proceeds and commits while the
  claim stands, and the holder's later `DELETE` of that parent asks `X`
  then and is refused RESTRICT by the committed child
  (`LockingReadTest.AForeignKeyChildPassesTheClaimAndTheHoldersDeleteIsThenRefused`).
  A client that locks a parent to keep children out is not served by it:
  the spelling gives PostgreSQL's `FOR NO KEY UPDATE` (`txn.md` §5, "A
  locking read").
- **The class that replaces it is narrower** (CP-Q10 (a), `[loud]`): a
  parent updater granted `U(P)` over a child writer's share that then
  waits on that writer - at a `DELETE` of P, at another row the child
  wrote - deadlocks with it if the child writer then updates P; one of the
  two is refused retryably naming deadlock, where before CP-S2b the updater
  waited at P first, holding nothing there
  (`FkCrossCoreRigTest.AnUpdateThenADeleteOfAParentUnderAChildsShareWaitsAtTheDeleteAndDeadlocks`,
  the same row; `...AParentUpdaterThatThenWaitsOnTheChildWriterElsewhereDeadlocks`,
  another row). `txn.md` §5 states it.
- **Each distinct parent's `S` counts against `max_locks_per_txn`**
  beside the transaction's own row borrows, so a transaction reaches the
  cap sooner - a bulk insert whose every row names a distinct parent at
  about half the rows it reached before - and past it is refused
  `ResourceExhausted` (§2a).
- **A DDL that takes a parent relation's `X`** - `CREATE INDEX` but
  an online one (`index.md` §10.3), `DROP INDEX`, `CREATE ASSERTION` on
  it - **waits for
  every open child writer's `IS` on it**, and a steady stream of child
  writers can refuse the DDL `TxnConflict` at the lock family's 1 s fault
  net, as AO-0 item 25 accepts for `DROP TABLE` (AY-Q4).
- **An `UPDATE` that sets an fk column takes the `S` at the hoist**, before
  its walk, so one that matches no row still holds the parent it names
  until its transaction decides, or a later statement that resolves the key
  as absent fails its check. One whose WHERE is known to name no row
  (`parser-v2.md` §5) takes none.
- **A check that fails gives back the parent row's `S`, whoever took it**
  (AZ-S5; the operator's mark of 2026-10-02, `raft-marks-2026-10-02.md`
  §2). An absent parent answers `FK_VIOLATION`, which poisons the
  transaction, and holding the `S` would refuse every insert of that parent
  key until the client's `ROLLBACK`. PostgreSQL's `FOR KEY SHARE` locks
  nothing for a missing row either. **The `S` protects no row**: while any
  `S` is held no other transaction can take the row's `X`, so a parent the
  check reads as absent was absent at every grant - no child this
  transaction wrote references it, since every check runs before its row is
  placed and a failed one poisons the transaction - or was deleted by this
  transaction under its own `X`, which the release leaves alone (as it
  leaves a `U`, which changes neither existence nor key). So an `S` taken by an earlier
  statement (a zero-row `UPDATE`'s) goes too, and so does one this
  statement's run took before it parked and ran again. **The relation's `IS`
  stays**, since the statement's present parent rows stand under it.
  **Every absent parent the statement
  resolved goes with it** (`raft-marks-2026-10-02.md` §5): the hoist
  resolves every row's parents before any row is written, so a statement
  naming two absent parents holds both and fails at the first; the second's
  row is never reached, and its `S` protects no row either. A present
  parent's `S` stays. They go in one pass over the ledger
  (`LockTable::ReleaseIf`), O(ledger) however many there are.
  **An `INSERT` refused for any other reason gives them back too** (EZ-S1,
  KG-049; `CommandDispatcher::GiveBackAbsentParents`): a duplicate key, an
  assertion, the cap or a refused hoist, at the `VALUES` path's exits and
  in `ON CONFLICT`'s refusal - the same argument, since no row of the
  statement stands on a parent it resolved as absent. What that gives back
  is the insert hoist's: an `UPDATE`'s refusal keeps its own to the decide,
  and so does an `ON CONFLICT DO UPDATE` arm's, which is an `UPDATE`'s
  hoist - its `SET` value is constant, so that is at most one absent parent
  per foreign key column.

The existence/version split is built as a **mode** since CP-S2b - `U`,
`txn.md` §5 - on the deadlock above, not on a measured cost (CP-S0 found
the `S` unpriceable on the uncontended path and its contender in no
scenario).

## 3a. The reverse check sees every child

A parent's `DELETE` asks *"does any child still reference me"*, and
RESTRICT needs that answer to be **authoritative**: a "no children" that
saw only some of the children is a dangling foreign key with the
constraint reporting success, which §1 names as the one degraded mode a
constraint may not have.

**So the check sees all of them.** `CheckNoChildReferences` walks the
child relation whole - its clustered tree from `desc_page_id`, every user
relation being one - on the core the statement runs on.

**And it asks every child declared by then** `[quiet-wrong]`. `CREATE TABLE
... REFERENCES` takes the parent's `IS`, which a parent writer's `IX`
admits, so a child can be declared and filled after a statement bound the
parent. The check therefore asks, per row and after the row's `X`, whether
the schema word is still the one the statement's memo was built at; where
it moved, the children are read from `sys.fkeys` instead of `fkeys_in`. That
moment is late enough: a child row naming the parent row was written under
the row's `S`, so its writer decided before the `X` was granted and its
relation's DDL moved the word before that. The memo itself is not dropped,
the statement holding pointers into it. A parent's key `UPDATE` (§3) asks
the same way.

**It runs per row inside the walk.**
There is nothing to hoist: a check that asks nobody needs no answer in
hand before the walk starts, and a DELETE on the synchronous path runs
exactly as it does on a served one. A read and this check walk the same
structure: a relation is one structure headed by `desc_page_id`.

Verdicts are the local check's: no visible child → clear; a committed
visible child → `kFkViolation` (terminal); a row with an in-flight
`trx_id` → busy, which the `DELETE` waits out (below), whichever core is
writing it.

**Both intervals of a child write are closed since AY-S5.** A child writer
holds the parent row's `S` from its check to its decide (§2a), and the
parent's `DELETE` takes that row's `X` before it walks, so the `DELETE`
waits for the child writer on whichever core either runs - before the
child's row is written as well as after it. The interval before the
write - a `DELETE` walking an honest empty child between another
statement's passing check and its row write - is pinned on one thread,
`FkParentHoldTest.AParentDeletedBetweenAChildsCheckAndItsWriteIsRefused`.

**A child writer that holds no `S` on the parent is met by the walk
instead** (AY-Q8): a child `DELETE`, an `UPDATE` of other columns, or
one moving the fk column off it. The walk answers busy and carries that writer's id and the row's tuple key
out; the `DELETE` parks mid-walk on the row, nothing of the parent row
written yet, and runs the check again at the writer's decide. **The
`DELETE` gets its slot from a probe in `U` on the child row** (CP-S2b):
refused by the row's own writer in `U` or `X`, or by a bulk child write's
range over the row, and parked on the refusing entry's wake; admitted by a
grandchild writer's `S` on the row and given back at once. **A granted
probe means the writer has released** (a writer still in flight that holds
nothing on the row would be granted too; none is known, and the wait is
then a poll of its decide), and what the `DELETE` does then
depends on whether a fresh check view would see its decide. Where it would,
the check runs again at once. Where it would not - the writer committed
above the snapshot ceiling, which another commit's marker holds down for
up to one `strict` sync - the `DELETE` waits for the ceiling to cover that
commit, counted into its core's ceiling waiters, and is kicked at the
marker's lift. Re-running at once there would meet the same busy row with
no yield in between, until the 1 s net, and on the marker's own core it
would hold off the publish that lifts it. This is the operator's ruling of
2026-11-17 ("proceed with $!B2"), over refusing that writer retryably at
the walk or at the grant. The probe takes
no intention above it, since nothing of it outlives the ask. In `S` the probe would be admitted by a child `UPDATE`'s `U` and the
`DELETE` would re-run on a pre-flipped slot until the writer decided. The
probe is asked over a share this transaction holds on the child row (a
grandchild of its own), since the give-back matches by mode. A commit
leaves the parent unreferenced, a rollback puts the reference back and the
re-check refuses. The check's view is minted per checked row, after the
row's `X`: every child writer that set the fk to the parent has decided by
then and is visible to it, where a view taken at the statement's start
would read a child committed since as never inserted. **A row an undecided `UPDATE` moved off the parent holds
another value in its page**, so the key test alone would skip it; the walk
copies such a row out and, after the walk, reads the version before it
through the undo log, answering busy if that version references the
parent; skipping it would let the writer's rollback leave a child of a
deleted parent.

**The Cabin finds a child and clears a parent** (F6; restored at AY-S6).
A hit is authoritative and returns without walking, and so is an
**exhausted** set - every entry checked, none a live or undecided child -
which answers "no children" and records a `CabinProbe`, no walk. It rests
on three things:

- **One store for the instance** (AT-S7), so a child written on any
  core reaches the set.
- **D9(a)'s `S`** (§2a). A set's count is fixed when the check reads it,
  and a child is placed before its hook appends it; a writer that sets the
  fk to the parent holds the parent row's `S` from before its descent to
  its decide, and the check runs under that row's `X`, so no such writer is
  mid-write while the set is read.
- **The banking gate and the announce** (`cabin.md` §6, §6a), on both
  builds - the serve path's and, since AY-S6, the controller's. A set
  banked while a child insert was open would lack it, the insert's hook
  having found the value unobserved; the gate declines such a bank. A
  child written behind a build's walk is appended into the announced set.
  A writer whose table access predates a `CREATE CABIN` writes without the
  hook, but it is open while it does, which the gate declines, and its
  rows are committed and visible to any later bank.

**A loop that gives the set up is not exhausted**, and the walk answers:
a row an undecided writer moved off the parent, whose tuple key
stays in the set while its page holds the new value (AY-Q8).

## 3. Reverse check — parent DELETE

`exec::CheckNoChildReferences` is called from `DeleteInner`'s per-row
lambda, before the mark. Per incoming FK it is an existence walk over the
child relation:

```
walk child_rel
      residual: child.fk_col == <parent tuple key being deleted>
      stop:     VisitControl::kStop on first visible match
```

- First visible child → `kFkViolation` (RESTRICT). An undecided child
  row → busy, and the `DELETE` parks on that row's writer and re-checks at
  its decide (§3a, AY-Q8) - the in-place row with a foreign `trx_id` names
  the writer, and the wait is on the row's own entry in the lock table. A
  child writer that *set* the fk column to the parent - an insert, or an
  update of the column - never reaches this: its `S` refused the `DELETE`'s
  `X` first. Every other undecided writer of a referencing row does: a
  child `DELETE`, an `UPDATE` of other columns, one moving the column off.
  A violation costs a prefix; only a pass costs the relation.
- Cost: a full child walk per deleted parent. `CREATE CABIN ON
  child(fk_col)` (F6) pays for both halves of it: the reverse check
  consults an active Cabin on the child's fk column **read-only**, an
  observed value's entry set is resolved and key-re-checked, a live match
  there answers `kFkViolation` or busy without walking, and a set that
  drains answers "no children" without walking (§3a). A row an undecided
  writer moved off the parent gives the set up and walks.

**A parent's key `UPDATE` runs the reverse check on its old key**
(KEY-AA-001 Q3 (a), `heap-and-tuple.md` §4.1f): the row leaves the key, so
it is judged as the parent's `DELETE` is - RESTRICT, under the row's `X`,
before anything is written, a child whose writer is undecided parking the
statement. An assignment that leaves the key as it is runs none. A child's
own key `UPDATE` resolves its parents again at the new key, as an `INSERT`
does. An `UPDATE` that assigns no key runs no reverse check.

## 4. Check visibility — one MVCC mode, not a second implementation

Constraint checks cannot read at the statement snapshot alone: a
parent committed-deleted *after* this snapshot was taken must still
fail the check (latest-state semantics), and an in-flight writer must
be *seen* to fail fast (F3). `txn::CheckVisibility` is a sibling of the
snapshot visibility routine over the same three tuple fields, against a
read view **minted at check time** (`TransactionManager::MintCheckView`,
which registers nothing and holds no horizon) rather than the statement's.
Latest-state semantics means the answer is the version on the page, so the
check steps back through undo in one case only - the reverse check's row an
undecided writer moved off the parent (§3a), whose page holds the writer's
value; its busy verdict is still this table's:

| tuple's own version, against a freshly minted view | verdict |
|---|---|
| writer visible, not delete-marked | pass |
| writer visible, delete-marked | `kFkViolation` |
| writer not visible (in flight) | busy (`TxnConflict`) |

It cannot call `Classify` verbatim, and the case that proves it is an
in-flight *insert* of the parent: `undo_ptr == 0` with an invisible
writer, which `Classify` answers `kNoVersion` and the check must answer
**busy**, not violation. A transaction's own pending image needs no
special case — a fresh view carries `own_trx_id`, so it is visible to
its own check by the ordinary rule (§5).

**The moved row's step back is read as a seqlock reads** (KG-051). The
check's view holds back no floor, and the walk runs after the visit that
read the row's `undo_ptr`: the row's writer can end in between, the page
its head record lies on be settled (`txn.md` §4.1), and a growth reuse it.
So the check trusts a walk only when two things held across it:

1. **No undo page was reused**: the undo recycle epoch
   (`UndoLog::RecycleEpoch`, `include/kds/txn/undo_log.hpp`), a process-wide
   counter raised before a reused page's bytes change, is loaded before the
   visit - before any row's writer is judged undecided - and after the
   row's walk, and the two loads are equal. Every record the walk followed
   is then the one its link named; without this a record of another
   relation's row with the same Keystone id passes the walk's identity
   check (`txn.md` §3.7).
2. **The row's writer is still one the view cannot see**, asked again
   after the walk. A view's answer for a writer moves one way only
   (`txn.md` §4.1), so it could not see the writer at any step. Without
   this a writer that wrote the row twice and rolled back, once the floor
   is past its id, has its own first version answered visible.

Either failing, nothing the walk read or concluded is used - a `Corruption`
from its identity check included - and the check collects and walks again;
by then a writer that ended is read as decided, off the page. After 4
rounds it answers `TxnConflict`, a refusal. The cost is one atomic load a
round on every reverse check that walks, one more and one window lookup
for each moved row walked, and one atomic increment for each undo page
reuse on any core. **Each round takes its snapshot after its first load**:
the purge reuses a page once every snapshot sees its writers' commits
(`txn.md` §4.1), and one taken before the load could be older than a commit
whose page was already reused, with the pair equal. A round's span is the child's visit and its walks, and
the epoch is the process's, so a reuse of any page loses the round
(`known-gaps.md` KG-051 carries what that leaves).

Implementation rule: this mode lives beside the snapshot visibility
routine in the same translation unit. A second, FK-private visibility
implementation is the failure mode to refuse in review.

## 5. What is deliberately absent

- **No gap locks.** D8 as ratified closes write skew by named units; the
  foreign key's is the parent row's `S` (§2a), and an absent parent is
  held by the same `S` on its key, which a concurrent insert of that
  parent's `X` meets - for as long as the check stands; a failed one gives
  back the `S` (§2c).
- **Both checks wait, on the lock table** (AY-S5): the forward check on
  the parent row's `S`, the reverse check on the undecided child row's
  writer. A waiter records `waiter -> holder` in the wait-for graph and a
  wait that would close a cycle is refused naming deadlock rather than
  netted (AO-S4a, `txn.md` §5). Past the lock family's fault net with the
  holder undecided the answer is a retryable refusal, which is the net's
  shape rather than the ordinary one.
- **A transaction's own pending image answers at once**, which needs no
  special case now that the check reads the row itself: §4's `own_trx_id`
  rule sees the transaction's own uncommitted parent and answers pass or
  violation rather than parking on it. **The reverse check's view is
  minted the same way**, with the deleter's id, so a transaction's own
  child rows answer violation to its own reverse check rather than busy.
- No ON UPDATE actions of any kind: a referenced row's key `UPDATE` is refused (§3).
- No cross-relation write hooks: both checks are *reads* injected into
  the writing statement's own path; FK never writes to the other
  relation.
- No trigger framework: F4 forecloses it on purpose.

## 6. Milestones

Every v1 milestone is built; the contract is §1–§5. Nothing further is
recorded here.

## 7. Out of scope

Not in this engine, all refused at the statement: composite
(multi-column) foreign keys; a reference to any column but the parent's
Keystone id (`REFERENCES p(col)` is refused with a position, F1);
and `DEFERRABLE` semantics (checks are immediate).
