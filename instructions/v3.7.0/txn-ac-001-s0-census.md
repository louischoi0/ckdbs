# TXN-AC-001-S0 - the census: who reads a lock key, a transaction's holdings and its view, and what a grant must wait for

Stage S0 of `workorder-txn-ac-001-an-advisory-lock.md`, on `wf-txn-ac-001` at
`93590eb3e` (`v3.7.11-66-g93590eb3e`). No code was changed, nothing was built
or run. Tags: `[source-read]` at `93590eb3e` with `path:line`; `[measured]`
from the perf archive, named where it is used; `[design]` CLA's, unbuilt.
`command_dispatcher.cpp`, `sys_views.cpp`, `tcp_server.cpp` and
`kwp_session.cpp` are under `src/server/`; `D:` before a line number is
`command_dispatcher.cpp`. H, R and Q are the order's.

## 0. The answers

- **R13 stands, and Q6 does not return to the operator.** A transaction's view
  is a private member with six readers, and for an explicit transaction every one
  that decides a row stands behind one function, `StartStatement`. The fact is
  set there (§3).
- **H2 is false of a bare grant, at both levels** `[quiet-wrong]`: another
  core's commit in progress can hold the snapshot ceiling below the previous
  holder's commit, and a view minted then does not see it. The grant has to
  carry a bound (§4). Under `READ COMMITTED` the session's existing wait at its
  next statement serves; under `REPEATABLE READ` the grant waits before it
  mints.
- **After that wait the view is minted in place, never by running the statement
  again** `[quiet-wrong]`: the second run finds the key already held, adds no
  hold, and by R13 takes no view (§4.3).
- **H6 is narrower than written**: the graph has one edge a waiter, so a cycle
  through the second of several `SHARED` holders is seen only when the first
  lets go, or at the bound (§5.3).
- **A failed statement does not fail its transaction by itself**, against the
  order's §1.3: a write's end does it, a read's refusal does not. The four
  `failed` rows of R8 are this statement's own `Poison()` (§6.2).
- **Six places take a unit apart by name or print it, and must learn the new
  one**; every other reader compares a whole key (§1).
- **No view shows a held unit** (§7), so Q11 (a) applies.
- **1,000 ms is about 24 times** the slowest C02 transaction's p99.9 (§8).

## 1. Readers of a lock key `[source-read]`

### 1.1 In the table (`src/txn/lock_table.cpp`)

| reader | what it does with the key | an advisory key |
|---|---|---|
| `LockKey::operator==` | all four fields | the class in `rel_oid`, the id's 64 bits in `lo`, `hi` 0, the unit: two keys are equal only when all are. **`hi` is not `lo + 1`**, which wraps at id -1 |
| `PartitionOf` `:99` | `rel_oid`, unit, `lo` | a collision shares a partition's latch, never an entry |
| `Overlaps` | skips `kIndexKey` by name | **must skip `kAdvisory` too**. With `hi` 0 the interval test is already false in both directions; the name is written beside it, so that the property does not rest on a chosen `hi` |
| `IsFenceUnit`, `IsFence` | the range unit alone | not a fence: no counter moves, no verify scan |
| `FenceCoversKey` | same `rel_oid` **and** a fence unit | skipped, whatever relation the class equals |
| `ConflictingOverlap` | `Overlaps` | as above |
| the verify in `AcquireInner` | a fence, or `kTuple` | neither: a grant is final under one latch |
| `IntentionWriters` | the relation's own entry | never the same entry |
| `LockUnitName` | a switch with no default | **gains a case** |

**H1 from the source**: a grant is decided under the one latch of the key's
partition, against every other holder on the entry, by the compatibility table.
A second mode by one transaction is a second holder record, so `S` then `X` is
asked against the others and never passes silently. The class is stored as
`uint32` widened with zeros, so a negative class is one value and cannot run
into another. What is left to S1 is the cells H1 names.

### 1.2 Outside it

| reader | | an advisory key |
|---|---|---|
| `LockWaitRow` D:471 | `rel_oid`, and `lo` as `key` | the class and the id; rendered as signed |
| `LockWaitLog::Record` `src/stats/lock_wait_log.cpp:22` | counts the row into relation `rel_oid` | **must not**, by unit (R10) |
| `LockWaitsView` `sys_views.cpp:1827` | prints `rel_oid`, `key` | `rel_oid` NULL for the unit; the class in a column of its own, the id in `key` as `int64` |
| `AwaitRelationLock` D:1079 | names the unit and `oid` in two messages and a log line, restarts its bound while a build reports progress | **not reused as it is** (§5) |
| `BorrowOrWait` D:21341, `BorrowChain` D:21107 | take the relation's intention first | not used: there is no relation. The ask is `TryAcquire` itself, as `BorrowRelationForDdl`'s is (D:21023) |
| `AwaitWriteBlock` D:488 | reads `write_block`, whose writers are the row paths | not reached |

## 2. Walks of a transaction's holdings `[source-read]`

| walk | selects by | an advisory hold |
|---|---|---|
| `Release` from `src/txn/manager.cpp` (commit, abort) and `~TransactionManager` | everything | released, last, after the commit is visible |
| `ReleaseIf` D:9265 (absent parents) | `S` and `kTuple` | kept |
| `ReleaseIf` D:12125, D:12814 (a row's own give-back), D:21409 (`UniqueKeyHolds`) | equality with a named key | kept |
| `ReleaseIf` in `index_purge.cpp:103`, `read_borrow.hpp:139` | their own holders' lists | never there |
| `Holds`, `HoldsAt`, `HoldsCovering` | equality | no effect on a relation or a row |
| **`HoldsOnlyReadModes`** (`wrote_nothing`) | mode alone | **reads an advisory `X` as a write: leaves the unit out by name** (R9). Its one caller is `wrote_nothing` |
| the cap, `held_.size()` | count | counted, one a hold |

So **R4 holds with nothing added**: no statement-level give-back can take an
advisory hold, and a failed statement leaves it.

## 3. Readers of a transaction's view, and R13's fact `[source-read]`

`Transaction::view_` is private and its only friend is `TransactionManager`, so
the list is closed by the compiler:

| reader | reached through |
|---|---|
| `TransactionManager::SnapshotFor`, one caller, D:20841 - every `SELECT` (D:15099, before the parse), a walked write (D:16572), a query layer (D:17294), `ON CONFLICT` (D:12483), `INSERT ... SELECT` (D:11419) | `EnsureStatementBoundary` two lines above |
| `MintResolveView` D:14017 - names resolved while a DDL is open | `EnsureStatementBoundary` D:14012 |
| `FreeHeapTombstone` D:12073 | a write scope |
| `CheckWriteConflict` `manager.cpp:215`, callers D:20233 and D:21521 | a write scope |
| `CommitLocal` D:20494 | the end: the LSN waited on, no row read |
| `LocalSnapshotBound` `manager.cpp:804` | bookkeeping: the horizon |

A write scope on an explicit transaction is opened by `BeginWrite` D:20855,
which takes the boundary, or restored from a parked statement that had taken it.
`EnsureStatementBoundary` D:13962 calls `StartStatement` unless the statement
already did. Three places set its latch without calling it:

- the resume of a walked write (D:16551), whose head took it;
- `BEGIN READ ONLY` (D:20410), which has no transaction;
- a build's tail (D:5789). An index build's head took it. A `CREATE ASSERTION`
  or `CREATE TRANSITION` inside a transaction never does: it locks through a
  transaction of its own and reads latest state, so the session's view is not
  read, by its head or, as far as was found, by its tail.

**An autocommit statement's own transaction is outside all this.** `BeginWrite`
begins it and reads its view with no `StartStatement`, and its level can be
`REPEATABLE READ`. It cannot hold an advisory lock (R5), so R13 does not ask.

**One path enters `BeginWrite` with a latch it did not clear** `[source-read]`:
a load chunk (`ExecuteInsert` D:11384) goes past `StampStatement`, so a latch
another statement of the core left set makes it skip its boundary. No load
connection can send `LOCK ADVISORY`, so R13 is not touched; the defect is older
than this order (`docs/inflight/bugs/load-chunk-skips-its-statement-boundary.md`).

**So the fact is set in `StartStatement`, in the branch that returns for
`REPEATABLE READ`** (`manager.cpp:195`) `[design]`: one place, the one that
already tells the levels apart. Its cost is one byte
stored per `REPEATABLE READ` statement and nothing under `READ COMMITTED`; this
is the one thing R11 does not have for free. S3a also asserts it in a debug
build, **in `view()` and in `CheckWriteConflict`, which reads the member
directly, and for a transaction the session adopted only** - an owned one would
fail it on correct code. `CommitLocal` then reads the LSN by a name of its own.
A reader added later that skips the boundary fails a test and not an answer.
`LOCK ADVISORY` itself never takes the boundary.

**What the fact covers more than reads**: a statement that took its boundary and
then failed - a `SELECT` that does not parse - has set it, and the later ask is
refused. That refuses more than H7 needs and answers nothing wrongly.

**What it does not cover, and need not**: a statement handed no view.
`DESCRIBE`, `SHOW TABLES` and the like resolve unfiltered while no DDL is open
(`ViewFor` D:13988); constraint checks, `CREATE CABIN` and a declaration's build
read latest state under `MintCheckView`. Their answers never came from the
transaction's view, today either, so no second view can differ from them.

**Who else holds `BEGIN`'s view**: nobody by address - every hand-out is a copy
(`txn::Snapshot`, `ReadView` by value). The copies (`SelectRun`,
`Session::ParkedWrite`, a suspended portal's run) are made behind the fact. Kept
elsewhere are the core's snapshot bound, recomputed by `PublishCoreBounds`, and
the mint's instant (`view_minted_ns_`, `Session::NoteViewMinted`), both of which
the re-mint rewrites as `StartStatement` does. A later view only raises the
bound, and no copy of the earlier one exists, so nothing the horizon frees is
still owed to anyone.

## 4. H2: what a view minted after a grant can miss `[quiet-wrong]`

### 4.1 The order of a commit `[source-read]`

`FinishCommitBody` (`manager.cpp`) publishes the commit (its window entry, then
`CommitCeiling`), lifts its own marker, leaves the in-flight table and releases
last. The next holder's grant is made under the partition latch that removal
took. So **at the grant, `CommitCeiling()` is at or above the LSN of every
commit an earlier holder of the key made**, shared holders between them
included: each removal is ahead of each later grant in that latch's order.

### 4.2 Why that is not enough

A view takes `SnapshotCeiling()`, which is `CommitCeiling()` capped by every
core's open commit marker (`instance_visibility.hpp`, "the snapshot ceiling").
Under `strict` a marker stands across a sync:

1. T3 on core C sets its marker at 40 and waits for its sync.
2. T1 on core A, the holder, commits at 50, publishes and releases.
3. T2 on core B is granted and mints a view: 40. T1's row is not in it.

T2 holds the lock and reads the state from before T1's work, with no error. It
is the interval BA-R1c closed for a session's own commits and left open, by
name, for another session's. An advisory lock is exactly the case where the
other session's commit is owed.

### 4.3 What closes it `[design]`

The bound is `CommitCeiling()` read after a grant that adds a hold. Once the
ceiling covers it, it stays covered: the ceiling is monotone.

- **`READ COMMITTED`**: raise the session's bound
  (`Session::acknowledged_commit_lsn`) to it where it is not yet covered. The
  next statement of the session already waits for that bound at its head, on
  both dispatch paths (D:1275, D:1982). The lock's own reply waits for nothing.
  - **`ROLLBACK` and `ABORT` must not take that wait.** Today `BEGIN` consumes
    the bound, so a rollback inside a transaction never meets one. The lifetime
    sweep and a closing connection roll back through `DispatchInternal`
    (`tcp_server.cpp:1071`, `:1347`), whose wait spins and does not park: a
    client gone just after its grant would hold a whole core for another core's
    sync. A rollback mints no view, so it skips the wait and leaves the bound.
  - The waiter then holds locks, where BA-R1c's note says it holds nothing
    (`instance_visibility.hpp`). The marker it waits on asks for no lock, so no
    cycle is made; the note is amended in S3.
- **`REPEATABLE READ`**: the grant's view is the transaction's, so the wait
  comes before the mint and before the reply: `commit.ceiling_wait`, as
  `AwaitWriteBlock` waits (D:601), and a cancel ends it.
  - **The mint is made where the wait ends, not by a re-run**: a re-run asks
    again, is answered "already held", and by R13 takes no view.
  - The bound is read once, at the grant. Read again after each wait it could
    be chased by other sessions' commits without end.
- The wait ends: every marker below the bound was set before the bound's commit
  published, and every marker lifts on every exit. Its length is the longest
  commit then in progress: a sync, or two where that core's sync queues behind
  one already running. It has no clock of its own, as BA-R1c's has none.
- **Without a reactor** (`Dispatch()`) the same wait is a loop, and it must
  finish this core's own deferred commits as D:1984 does, or it waits for a
  marker only it can lift.

**`StartStatement` cannot make the mint**: it returns for `REPEATABLE READ`. S3a
adds one function beside it, which refuses a transaction whose fact is set.

A lock taken **shared** needs the same: a reader that takes `SHARED` after a
writer's `EXCLUSIVE` is owed that writer's commit.

## 5. The wait `[source-read]`, and its form `[design]`

### 5.1 Where a cancel is read

`AwaitPageRead` D:926 is the pattern: the predicate loads
`Session::cancel_flag()`, and the exit takes it (`TakeCancel`, as
`CancelPausedWalk` D:1067 does). All three setters are served promptly:

| who asks | wakes the waiter's core |
|---|---|
| `C_CANCEL`, any core | `CancelRegistry::Cancel` kicks every core |
| `statement_ceiling_ms` (`tcp_server.cpp:1107`) | the same core's sweep |
| the connection closing (`CloseClient`, `tcp_server.cpp:1332`) | the same core; the teardown and its rollback follow the statement's end |

### 5.2 Why a wait function of its own

`AwaitRelationLock` differs in what matters: its bound is the fault net and
restarts on a build's progress, its expiry logs a defect and records
`fault_net`, it reads no cancel, and its texts say `oid`. What the new one keeps
from it is the order: the edge, the victim's exit, the row, `WakeHold`, the
drop or carry of the wake, `ClearWaitFor` on every exit, `SettleCarriedWake`
after the re-run (so `lock_wake = first` works unchanged).

- **One deadline**, taken at the first park in the variable
  `AwaitStatementWaits` already threads, `statement_deadline_ns`. **It must be
  that one**: the structural re-run after the waits (`StructuralRerunDue`) reads
  a note that is the thread's, which another statement staged during the park can
  leave set, and it accepts a `TxnConflict`. Only the deadline having passed
  stops it from running a timed-out ask again.
- **A new field on the outcome is a new test in `StatementWaitsPending`**, or
  the wait is never entered.
- **The stated bound for H5**: `n` plus one idle block of the waiter's core
  (`max_idle_block_ms`, 10 ms in a server), plus the re-run, and under
  `REPEATABLE READ` a grant's ceiling wait after it (§4.3). Nothing kicks a core
  at a deadline.
- **`IF AVAILABLE`** passes no wake, and the table then leaves nothing behind.
- **Without a reactor** (`Dispatch()`), a held key is refused at once and the
  transaction fails, as every lock wait answers there.
- The wait event is `app.lock_wait`, its parameter the holder. No new event.

### 5.3 What the graph sees (H6)

A waiter's edge names one holder. For a key held `EXCLUSIVE`, or by two holders
that both upgrade, that is enough: the last edge closes the cycle and its owner
is refused at once. **Where several hold `SHARED`**, the waiter's edge names the
first, and a cycle through another is found when the first lets go and the
waiter asks again, or at the bound. The table has the same limit for rows
(`lock_table.hpp`, "the graph is functional"). It costs a wait and no answer.

### 5.4 What an advisory wait does to others

A transaction that waits on a key while it holds rows makes their waiters wait
as long, and theirs is the 1 s net, which logs a defect; an online
`CREATE INDEX` draining that transaction's `IX` is the same. An open transaction
that sends nothing does this today. Under `REPEATABLE READ` it cannot arise
(R13). For `READ COMMITTED` it is a reason for R12's "the first statement after
`BEGIN`" and for a default no longer than the net (§8). The lifetime sweep skips
a waiting statement, so a transaction can outlive the ceiling by one bound.

## 6. The statement `[source-read]`

### 6.1 The reply and the bind

- With no result set, KWP's tag **is** the reply line and the count is
  `DispatchOutcome::rows_affected` (`kwp_session.cpp:989`). The text port
  answers the same line. So `LOCK ADVISORY` with 1 and `LOCK ADVISORY BUSY` with
  0 need no protocol change; a text client tells them apart by the line.
- An unkept statement binds by substitution, a negative value as its digits
  with its sign (`Substitute`, `kwp_session.cpp:218`). Bound and unbound reach
  the handler as one text. `pattern_id` is 0.
- `readonly` sees a role refusal, a `READ ONLY` transaction the read-only gate's
  (D:2275), and a failed transaction the gate above it, with nothing added.
  `RequiredRole` (D:2092) gains `LOCK ADVISORY` and `UNLOCK ADVISORY` at
  `readwrite`; `LOCK STATISTICS` stays `admin`'s.
- A template's body refuses it by its own allowlist (`KindOf`,
  `src/exec/template_catalog.cpp:51`): Q8 (a) needs no code, only a cell.

Three things S2 must do that the dispatcher's word splitting does not:

- **Read by tokens, not by words**: `1001,42` is one word.
- **Read the id with its sign**: `-9223372036854775808` has no positive half in
  an `int64`.
- **Admit one trailing `;`**, as the parser does. A verb the dispatcher splits
  does not: `COMMIT;` is refused (an unknown command to `admin`, a role refusal
  to anyone else), so the order's §0 example does not run as printed. S4 prints it without them.

### 6.2 What fails a transaction

`Session::Poison` is called by `EndWrite`, by `RefuseParkedWrite` and by named
exits; a statement that only answers an error leaves the transaction open. So
R5's refusals and R13's need nothing, and the bound, the cycle, the cancel and
the cap each call it.

**R13's refusal is judged before the ask**, for `IF AVAILABLE` also: an ask that
would add a hold after a read is refused whether or not the key is free.
"Would add a hold" is `!HoldsCovering(key, mode)`, so `EXCLUSIVE` over a held
`SHARED` counts.

### 6.3 Settings

`advisory_lock_wait_ms` goes the way of `lock_wait_fault_net_ms`
(`expeditor.cpp:517`, `:1555`, `core_runtime.cpp:298`). **The dispatcher does
not know `txn_lifetime_ceiling_ms`**, which is the listener's; Q5's limit needs
it handed over. Two edges the order leaves open, proposed: `WAIT 0 MS` is
refused `OutOfRange` naming `IF AVAILABLE`, because a wait of nothing that fails
the transaction is never what is meant; and the setting is refused at boot
outside `[1, txn_lifetime_ceiling_ms]`.

## 7. Held units (Q11) `[source-read]`

No `sys` view lists one: the catalog's list (`sys_views.cpp:102`) has
`lock_waits` alone, and `LockTable` has no method that enumerates entries. S3
adds one that copies the advisory entries a partition at a time, one latch held
at once, and a view over it: class, id, mode, holder, waiters on
the key. No core: the table keeps one for a waiter only.
It is a reading, not a snapshot: two rows can be from two instants.

## 8. The ground for Q4's 1,000 ms

- `[measured]` C02, the contended scenario, 16 terminals, `KDS-v3.7.6-AA`
  (archive `0c0af0b`, `cases/DBC02-KDS-v3.7.6-AA`, 3 reps): p99 of every type
  at most 18.2 ms, p99.9 at most 41.3 ms. A default of 1,000 ms outlasts about
  24 holders in a row at p99.9. It is a figure for short transactions, and an
  application's work under a lock may be longer; `WAIT` is for that.
- It is not above the net, so a statement that waits the default behind rows it
  holds does not by itself make another's net report a defect (§5.4), though
  one that parked on those rows earlier can.
- S5 reads what the bound does at 2, 8 and 32 sessions on one key.

## 9. What this changes in the order

| | change |
|---|---|
| R13, H2 | the bound of §4.3, and the mint in place |
| H5, R6 | `IF AVAILABLE` never parks **for the key**; any grant under `REPEATABLE READ`, `WAIT n MS`'s too, may then wait for commits in progress |
| S3 | also: a rollback skips the head's wait (§4.3) |
| S3a | also: the load chunk's boundary, mended (§3) |
| H6 | §5.3 |
| R8 | the statement poisons; a failed read does not |
| R11 | one byte stored per `REPEATABLE READ` statement (§3) |
| R1, Q5 | `WAIT 0 MS` refused; the setting's range |
| S1 | also the unit's case in `LockUnitName`, `Overlaps`, `LockWaitsView` |

## 10. Not checked

Nothing was run: H1 to H7 are argued here and tested in S1 to S3a. H4 is S5's.
The interleaving of §4.2 is read from the source and was not reproduced; S3's
rig must fail with the bound left out before it passes with it.

A `critics-developer` review tried to falsify §3 and §4 and could not for a
session that can send `LOCK ADVISORY`. What it corrected is in the text: the
owned transaction, `CheckWriteConflict`'s assert, the load path, the rollback's
wait, the deadline's reason, and the view's core column.
