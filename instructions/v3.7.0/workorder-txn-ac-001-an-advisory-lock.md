# Work order TXN-AC-001 - an advisory lock: a key an application names, asked for by a statement and held to the transaction's end

Status: **CLOSED 2026-12-31**, opened the same day, under auto gate (§4a); S0 to S5 landed. Written
2026-12-29, amended the same day (`raft-marks-2026-12-29.md` §2): `REPEATABLE READ` is served by this order,
by a view taken again at the grant (R13, Q6 marked). New letters in `TXN`
(`docs/rules/rule-document-ids.md` rule 2.3). It builds on AO
(`instructions/v3.0.0/workorder-ao-m2-lock-family.md`), whose table it adds
one unit to, and reads DC (`instructions/v3.4.0/workorder-dc-select-for-update.md`)
and EQ (`instructions/v3.5.0/workorder-eq-commit-that-wrote-nothing.md`).

Written by CLA on `txn-ac-001-advisory-lock` from `e3908b55` (`origin/dev`),
documents only, on the operator's words of 2026-12-29 (KST), given in Korean
and rendered in `raft-marks-2026-12-29.md` §1 and §2. **Nothing was built for this
order, no suite was run, nothing was measured and no `critics-developer`
review was made of it.** Inside this file `S0`, `R1`, `Q1` are
`TXN-AC-001-S0`, `-R1`, `-Q1`.

Tags: `[source-read]` at `e3908b55`; `[measured]` with its results file;
`[design]` CLA's proposal, unbuilt; `[operator]` the operator's word;
`[quiet-wrong]` where a wrong choice turns a correct answer into a wrong one
with no error.

Related: `docs/spec/txn.md` §1, §5; `docs/spec/protocol.md` §5, §7, §9 to
§11; `docs/spec/parser-v2.md` I11a; `docs/spec/template.md`;
`docs/spec/sys-views.md` §6.3; `docs/spec/wait-events.md`;
`include/kds/txn/lock_table.hpp`.

## 0. What TXN-AC-001 is

The operator's words: an advisory lock is applied to the engine; it is a
protocol **applications** use; its statement is to be designed `[operator]`.

An advisory lock is a lock on a key that names no row. The engine promises
one thing of it: two transactions never hold one key in modes that conflict.
What a key means, which code paths take it and in what order are the
application's. Nothing the engine stores is protected by it, and a write made
without it is not refused.

The form proposed `[design]`:

```sql
BEGIN
LOCK ADVISORY 1001, 42                      -- exclusive, waits the default bound
-- LOCK ADVISORY 1001, 42 SHARED
-- LOCK ADVISORY 1001, 42 WAIT 3000 MS      -- waits 3 s at most
-- LOCK ADVISORY 1001, 42 IF AVAILABLE      -- never waits; answers busy
...
COMMIT
```

1. **A statement, not a function and not a frame.** KWP carries it as any
   other statement, bound or not.
2. **The key is two integers**: a class (`int32`, the kind of work) and an id
   (`int64`, the thing locked).
3. **The holder is the transaction.** The lock goes with the commit or the
   rollback, the server's own included. There is no unlock.
4. **It is one more unit of the existing lock table**: its modes, its wake,
   its deadlock detection and its release are the table's own.
5. **It serves both isolation levels** `[operator]`. Under
   `REPEATABLE READ` a grant takes the transaction's view again, while the
   transaction has read and written nothing, so that what it reads under
   the lock includes the previous holder's commit.

## 1. Survey

### 1.1 The lock table `[source-read]`

- Four units (relation, range, tuple, index key) and five modes (`IS`, `IX`,
  `S`, `U`, `X`), one compatibility table (`include/kds/txn/lock_table.hpp`).
  A key is `(rel_oid u64, unit, lo u64, hi u64)`; the partition hash reads
  `(rel_oid, unit, lo)` (`src/txn/lock_table.cpp:99`), so two units with one
  `rel_oid` and one `lo` are told apart by the unit.
- **`LockKey::IndexKey` masks its value to 63 bits** so that `hi = lo + 1`
  cannot wrap, and `Overlaps` skips it. That is sound for a hash, where a
  collision costs a wait. **An advisory id is the application's value**: the
  same mask would make two ids one lock `[quiet-wrong]`.
- **An ask never queues** (`TryAcquire`): a refusal names one holder and
  leaves a wake registration; the statement parks outside every page latch
  and asks again. A wake is not a grant (`docs/inflight/known-gaps.md`
  KG-065).
- **Every unit a transaction holds is released by its decide**, after its
  visibility is published: `src/txn/manager.cpp:376` (commit) and `:638`
  (abort).
- **The wait-for graph's nodes are transaction ids.** A cycle is found when
  the edge that closes it is added; the waiter is the victim, refused
  `TxnConflict` naming deadlock (`src/server/command_dispatcher.cpp:748`).
- A transaction holds at most `max_locks_per_txn` units (65,536), refused
  `ResourceExhausted` with the wire detail `kLockCap`.
- **A table without latches at one core**; 64 partitions at every core count.

### 1.2 The wait `[source-read]`

- **Every lock wait is bounded by the fault net**, `lock_wait_fault_net_ms`
  (1 s). It is not the ordinary end of a wait: reaching it is logged as a
  defect, a missed cycle or a stuck holder (`lock_table.hpp`, "The fault
  net"). Only a relation-`X` build restarts it, by reporting progress
  (`include/kds/txn/holder_progress.hpp`). An advisory lock is held for as
  long as the application's work takes, so its wait needs a bound of its own.
- **Neither lock-wait predicate reads the session's cancel flag**
  (`command_dispatcher.cpp:681`, `:1163`); the page-miss wait does (`:945`).
  Under a 1 s net that costs a cancel one second. Under a longer bound it is
  a statement nothing stops.
- **The transaction lifetime sweep skips a connection with a statement in
  flight** (`src/server/tcp_server.cpp:805`). The ceiling is 60 s by default
  (`include/kds/server/tcp_server.hpp:69`). So a statement that waits is not
  ended by the ceiling, and a transaction that holds a lock and sends
  nothing is.

### 1.3 The statement surface `[source-read]`

- The dispatcher routes on a statement's first word. `LOCK` and `UNLOCK`
  followed by `STATISTICS` are the statistics statements'
  (`command_dispatcher.cpp:2515` to `:2531`); any other `LOCK` is an unknown
  command. A dispatcher verb needs no grammar production, reserves no word
  and moves no fingerprint.
- **A command `RequiredRole` does not classify is `admin`'s**
  (`command_dispatcher.cpp:2089` to `:2139`).
- **A bind substitutes a literal into the text** for every statement whose
  parse is not kept, and only a `SELECT`, `INSERT`, `UPDATE` or `DELETE` is
  kept (`protocol.md` §5). `LOCK ADVISORY ?, ?` therefore binds with no new
  code; `C_PARSE` answers `pattern_id = 0` for it.
- A statement with no result set answers `S_COMPLETE {tag, rows_affected}`
  alone (`protocol.md` §7; `DispatchOutcome::rows_affected`).
- **After an error inside a transaction only `ROLLBACK` is admitted**
  (`include/kds/server/session.hpp:647`, `protocol.md` §9).
- **`retryable` is `IsRetryable`, and only `TxnConflict` is**
  (`include/kds/base/status.hpp:206`). The wire has details for `Protocol`
  and `ResourceExhausted` and none for `TxnConflict`
  (`include/kds/wire/error_registry.hpp`): a deadlock and a net are told
  apart by the message and by `sys.lock_waits`' `outcome`.
- A locking read refuses `NOWAIT` and `SKIP LOCKED` by name, is refused
  `NotImplemented` in autocommit, needs `readwrite`, and is refused
  `READ_ONLY_TRANSACTION` in a `READ ONLY` transaction (`parser-v2.md` I11a).
- A template's body admits `INSERT`, `UPDATE`, `DELETE`, `SELECT` and
  `CHECK` and refuses every other statement (`template.md`, "The body").

### 1.4 The transaction `[source-read]`

- **`BEGIN` draws the transaction's id at once**
  (`command_dispatcher.cpp:19527`). A `READ ONLY` transaction draws none
  (`BeginReadOnly`), so it has nothing to hold a unit under.
- **A `REPEATABLE READ` view is taken once, at `BEGIN`** (`txn.md` §1). A
  lock asked for by a later statement is granted under a view that may be
  older than the previous holder's commit, whether or not the ask waited
  `[quiet-wrong]`: the transaction holds the lock and reads the state from
  before the work the lock was meant to follow. A write of a row committed
  after the view is refused first-updater-wins (`txn.md` §5); what is
  wrong silently is a read, and what is decided from it. `READ COMMITTED`
  takes a view per statement.
- **Taking a view again is three lines the engine already runs**: a
  `READ COMMITTED` statement's `StartStatement` mints a view under the
  transaction's id, stamps its time and publishes the core's bounds
  (`src/txn/manager.cpp:197` to `:203`); under `REPEATABLE READ` the same
  function returns before them (`:195`). A later view only raises the bound
  the earlier one held.
- **Nothing records that a transaction has read.** `wrote_nothing` (below)
  knows its writes. A statement reaches the transaction's view through the
  statement boundary (`EnsureStatementBoundary`,
  `command_dispatcher.cpp:13398`) from a read's snapshot, a write's begin
  and a name resolved under a view while a DDL is open (`MintResolveView`);
  the full list of readers is S0's.
- **"Wrote nothing" includes "no unit held above `S`"**
  (`Transaction::wrote_nothing`, `include/kds/txn/manager.hpp:177`, EQ-R1).
  An advisory `X` would make a transaction that only locked and read end as
  a writer: a commit record, and a wait for its sync.
- A woken writer can meet a snapshot ceiling below the commit it waited for,
  and waits for the ceiling's lift (`command_dispatcher.cpp`, the
  `claim_first` arm; KG-065). Whether a statement run after an advisory
  grant can mint a view under such a ceiling is not read here: H2.

### 1.5 What a wait leaves `[source-read]`

- `sys.lock_waits`' row is 64 bytes: `rel_oid`, `key` (the unit's low
  bound), `unit`, `mode`, both transactions, `outcome` (`granted`,
  `deadlock`, `fault net`, `cancelled`)
  (`include/kds/stats/lock_wait_log.hpp`).
- **Every row is also counted into its `rel_oid`'s relation statistics**
  (`src/stats/lock_wait_log.cpp:22`). A class stored in `rel_oid` would be
  counted as the relation of that oid.
- No view of **held** units was found by a search for one; S0 confirms.

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 `[quiet-wrong]` | One key is one lock and two keys are two: no two transactions hold a key in conflicting modes, on any core count and any interleaving, the upgrade from `S` included; and no two different keys ever conflict | a rig grants both, or a wait is seen between two keys - ids that differ in bit 63 alone, 0, -1, the `int64` and `int32` edges, a class equal to a live relation's oid against that relation's own units |
| H2 `[quiet-wrong]` | At both levels, the first statement after a grant sees every commit a previous holder made while it held the key | a two-core rig reads a row as it was before the previous holder's commit |
| H3 | Every end releases: commit, rollback, a failed transaction's rollback, the lifetime sweep, a connection closed while holding and while waiting, a cancel | the table's entry count or the wait-for graph's edge count is not zero after any of them |
| H4 | A statement that is not `LOCK ADVISORY` costs what it did, and a transaction that only locked and read ends with no commit record and no sync of its own | throughput, p50 or p99 of C01 or C02 leaves the spread; or the transaction waits for a sync |
| H5 | A wait ends where the statement says: `IF AVAILABLE` never parks, `WAIT n MS` ends within a bound S0 states past `n`, a cancel ends it, and none is logged as a fault | a park under `IF AVAILABLE`; a wait past the stated bound; a defect warning for a bound reached |
| H6 | A cycle through a row and an advisory key is ended at once by one victim | either waiter ends at its bound |
| H7 `[quiet-wrong]` | A `REPEATABLE READ` transaction never reads under two views: its view is taken again only while no statement of it has read or written under the first | one transaction answers two reads from different views; or a reader of the view is found that the test does not see |

## 3. Rules `[design]`

- **R1 - the statement.**
  `LOCK ADVISORY <class>, <id> [SHARED | EXCLUSIVE] [WAIT <n> MS | IF AVAILABLE]`.
  A dispatcher verb beside `LOCK STATISTICS`: no word reserved, no
  fingerprint moved. `<class>` is an `int32` and `<id>` an `int64`, each an
  integer literal with its sign or a `?`; a value outside its type is
  `OutOfRange` at its byte. `EXCLUSIVE` is the default. **`MS` is written**:
  a bare number would be read as seconds by a reader of another engine.
- **R2 - the unit** `[quiet-wrong]`. `LockUnit::kAdvisory`. Its identity is
  the class and all 64 bits of the id, never hashed, masked or folded. It is
  outside the nesting: no intention above it, no fence over it, `Overlaps`
  never matches it, and no relation's unit is the same key whatever the
  class.
- **R3 - the modes** are the table's `S` and `X`. An ask the transaction
  already covers is granted and adds nothing. `X` asked while it holds `S`
  is a second entry, by the table's rule of no silent upgrade; two
  transactions that both do it are a cycle, and one is the victim.
- **R4 - the holder is the transaction.** Released by the decide's own
  `Release` and by nothing else. A failed transaction keeps its locks until
  its `ROLLBACK`. `UNLOCK ADVISORY` is refused `NotImplemented` at its byte.
- **R5 - where it is refused**, as a locking read is (DC): in autocommit,
  `NotImplemented` (the lock would end with the statement); in a
  `READ ONLY` transaction, `READ_ONLY_TRANSACTION`; below `readwrite`, by
  role. `RequiredRole` names it, so that it is not `admin`'s by default.
  None of these refusals fails a transaction.
- **R6 - the wait has its own bound, and reaching it is an outcome.** The
  default is the setting `advisory_lock_wait_ms`; `WAIT <n> MS` replaces it
  for one statement; `IF AVAILABLE` is an ask with no park. One deadline
  covers every re-ask of the statement. It is **not** the fault net: no
  defect is logged, and `lock_wait_fault_net_ms` keeps its one meaning. The
  edge is drawn as for every lock wait, so a cycle is refused at once.
- **R7 - a wait can be cancelled.** The wait's predicate reads the session's
  cancel flag; a cancel, and the statement ceiling's, ends the statement
  `CANCELLED` and fails the transaction.
- **R8 - the answers.**

  | case | answer | the transaction |
  |---|---|---|
  | granted, or already held | `S_COMPLETE`, tag `LOCK ADVISORY`, `rows_affected = 1` | open |
  | `IF AVAILABLE`, held by another | `S_COMPLETE`, tag `LOCK ADVISORY BUSY`, `rows_affected = 0` | open |
  | the bound reached | `TxnConflict`, `retryable = 1`, the message naming the key and the bound | failed |
  | a cycle | `TxnConflict`, `retryable = 1`, naming deadlock, as today | failed |
  | cancelled | `CANCELLED` | failed |
  | the transaction's lock cap | `ResourceExhausted`, `kLockCap` | failed |
  | R5's cases, a malformed statement | its code, at its byte | unchanged |

  **Busy is an answer, not an error**: an error would fail the transaction,
  and the caller of `IF AVAILABLE` wants to go on without the lock (Q3).
- **R9 - a transaction that only locked wrote nothing.** `wrote_nothing`
  leaves advisory units out **by unit, never by mode** `[quiet-wrong]`: an
  `X` on a tuple stays a write.
- **R10 - what a wait leaves.** `sys.lock_waits` shows unit `advisory`, the
  class and the id, and a bound reached as `timeout`, not `fault net`. An
  advisory wait is counted into no relation's statistics.
- **R11 - nothing is added to a statement that is not this one**: no
  branch, no load, no latch. Nothing is logged, nothing is written to a
  page, the superblock does not move, and a restart holds no advisory lock.
- **R12 - the manual states the application's contract**: every code path
  for one piece of work takes the same key; the lock is the first statement
  after `BEGIN` (under `REPEATABLE READ` the engine holds it to that, R13);
  several keys are taken in one order; a `retryable` answer
  is answered by `ROLLBACK` and the whole transaction again, with a pause;
  a transaction that holds a lock past the lifetime ceiling is rolled back
  and loses it; and **a transaction id is not a fencing token** - ids are
  cut from a window per core (`include/kds/txn/trx_id.hpp`), so their order
  is not the order of grants.
- **R13 - under `REPEATABLE READ`, a grant takes the view again**
  `[operator]` `[quiet-wrong]`. An ask that adds a hold, granted while no
  statement of the transaction has read or written under its view, mints
  the transaction's view as a `READ COMMITTED` statement's boundary does,
  **after** the grant. The transaction's view is then the one from its last
  such grant, and stays for its life.
  - **An ask that would add a hold after the transaction has read or
    written is refused**, `InvalidArgument` at the statement's byte, saying
    that under `REPEATABLE READ` an advisory lock is taken before the first
    read. It fails nothing: the transaction is as it was.
  - An ask the transaction already covers adds no hold and is granted
    wherever it stands. A busy `IF AVAILABLE` grants nothing and takes no
    view.
  - "Has read or written" is one fact kept on the transaction, set by
    every path that reaches its view. **A path that is missed is two views
    in one transaction** (H7), so the fact is set where the view is handed
    out, not at each kind of statement.
  - `READ COMMITTED` is untouched: its next statement takes its own view.

## 4. Items (TXN-AC-001-Q), CLA's proposals

That an advisory lock is added, that applications are its users and that its
statement is designed here are the operator's. **Q6 is marked; every other
item is unmarked.**

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether and when it is opened | (a) now; (b) after the TPC-C work in hand | the operator's. No archive scenario uses it |
| Q1 | The scope | (a) the transaction only; (b) the session too | (a). A session's lock needs a holder the wait-for graph can tie to that session's transactions (§1.1: without it a cycle through both is not seen), a release at disconnect, `RESET SESSION` and the idle timeout, and a count per re-ask. A follow-up order if a use needs a lock past one transaction |
| Q2 | The key | (a) `int32` class and `int64` id; (b) one `int64`; (c) a text name | (a): two kinds of work that number their rows alike do not meet. (c) would be a hash, and a collision a wait between unrelated work |
| Q3 `[quiet-wrong]` | The ask that does not wait | (a) `IF AVAILABLE`, busy an answer with `rows_affected = 0`; (b) `NOWAIT`, busy an error that fails the transaction; (c) both | (a). **Its risk**: a client that does not read the count goes on without the lock. (b) cannot be ignored, and costs a `ROLLBACK` and a `BEGIN` for every busy key; `NOWAIT` is the word other engines answer with an error, so it is not used for (a) |
| Q4 | The bound of a bare statement | (a) a setting, `advisory_lock_wait_ms`, 1,000 `[provisional]`; (b) none, the statement waits until cancelled; (c) `WAIT` or `IF AVAILABLE` required | (a). 1,000 is the net's value and is no measurement; S5 reads it |
| Q5 | The most a statement may wait | (a) `txn_lifetime_ceiling_ms`, a larger `n` refused at its byte; (b) no limit | (a): the sweep does not reach a waiting statement (§1.2), so the bound is the only limit there is |
| Q6 `[quiet-wrong]` | `REPEATABLE READ` (§1.4) | (a) refused `NotImplemented`, naming the view; (b) accepted, the manual warning; (c) a `BEGIN` clause that takes the lock before the view; (d) the view taken again at a grant, while the transaction has read and written nothing | **(d), marked `[operator]` 2026-12-29** (`raft-marks-2026-12-29.md` §2): the level is served by this order (R13). CLA first proposed (a). **If S0 finds a reader of the view it cannot place under R13's fact, the order stops there and the item returns to the operator**; (c) is then the form left |
| Q7 | Role and access mode | (a) as a locking read (R5); (b) `readonly` too, with a holder identity for a `READ ONLY` transaction | (a) |
| Q8 | In a template's body | (a) refused, as every statement but the five; (b) admitted | (a) for this order |
| Q9 | A wire detail for `TxnConflict` | (a) none, as today; (b) `lock timeout` and `deadlock` added | (a): both are answered by the same retry. (b) is an addition to the compatibility surface and can follow |
| Q10 | The reply's form | (a) R8's tags and count; (b) one row, `granted bool` | (a) |
| Q11 | A view of held advisory locks | (a) in this order, if S0 finds none shows a held unit; (b) later | (a): "who holds it" has no other answer, `sys.lock_waits` shows waits only |

## 4a. Marks

Q6 is the operator's. None of the rest is: each is **CLA's proposal, adopted
under auto gate (runner run 1798727988289)**, 2026-12-31, and is the operator's
to change. "Census" is `txn-ac-001-s0-census.md`.

| what | adopted in S0 |
|---|---|
| Q0 | (a): opened. The operator's standing word opened the run |
| Q1, Q2 | (a), (a) |
| Q3 `[quiet-wrong]` | (a): `IF AVAILABLE`, busy an answer. Its risk stands as the item states it and is the manual's to say (R12) |
| Q4 | (a), 1,000 ms, `[provisional]` until S5: about 24 times C02's slowest p99.9 (census §8) |
| Q5 | (a). `WAIT 0 MS` is refused `OutOfRange` naming `IF AVAILABLE`; the setting is held to `[1, txn_lifetime_ceiling_ms]` at boot |
| Q6 `[operator]` | **its condition is met**: no reader of the view is left outside R13's fact, so the item does not return (census §3) |
| Q7 to Q10 | (a) each |
| Q11 | (a): no view shows a held unit (census §7) |
| **H2's bound** `[quiet-wrong]` | a grant that adds a hold carries the published commit ceiling: the session's next statement waits for it under `READ COMMITTED`, the grant itself under `REPEATABLE READ`, which then mints in place (census §4) |
| H5 and R6, amended | `IF AVAILABLE` never parks **for the key**; a grant under `REPEATABLE READ` may wait for commits in progress (census §4.3) |
| H6, narrowed | a cycle through one of several `SHARED` holders is found when the holder first named lets go, or at the bound (census §5.3) |
| R11, one exception | R13's fact is a byte stored per `REPEATABLE READ` statement (census §3) |

Adopted in S5, **CLA's proposals under auto gate (runner run 1798737023713)**:

| what | adopted in S5 |
|---|---|
| The close's method | `DEV-TMPFS`: what the milestone adds to a statement that asks for no advisory lock is CPU, and a sync's cost is not in question |
| Q4 | 1,000 ms, no longer `[provisional]`: the bound moves no throughput, and a wait longer than it is `WAIT`'s to ask for. The manual states how long |
| C01 and C02 with templates off | added to H4: there each statement passes the dispatcher by itself |

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census and the arguments, no build: every reader of a `LockKey`'s `rel_oid`, every switch over `LockUnit` and every walk of a transaction's holdings, and what each does with a unit that names no relation; H2 argued from the source, or the grant made to wait for the ceiling; **every reader of a transaction's view and where R13's fact is set so that none is missed (H7), and whether anything holds the view `BEGIN` took by address or by value**; where a cancel can be read in a lock wait; the reply on both protocols, bound and unbound; whether a view shows held units (Q11); the ground for Q4's number | `txn-ac-001-s0-census.md` |
| S1 | The unit: `kAdvisory`, its key, R2, R3, R9, R10's exclusion from relation statistics | code; table cells for H1 and H3; `lock_table.hpp` |
| S2 | The statement: R1, R5, R8's first two rows, the bind, `RequiredRole`, every refusal at its byte, `IF AVAILABLE` | code; dispatcher and KWP cells |
| S3 | The wait: R6, R7, the setting, `WAIT <n> MS`, the edge, `timeout`, Q11's view if marked | code; two-core rig cells for H2 under `READ COMMITTED`, H5, H6 and H3's closed connection |
| S3a | `REPEATABLE READ`: R13 - the fact, the view taken again at a grant, the refusal after a read | code; cells for H7 over every reader S0 listed; H2's rig under `REPEATABLE READ`, with and without a wait |
| S4 | The texts: `txn.md` §1 (the level's view, R13) and §5, `protocol.md` §9 and §11, `sys-views.md`, `wait-events.md`, `client-manual.md`, `manual/sql/sql.md`, R12 in `manual/client/`, `kds.conf.sample` | documents |
| S5 | The close: H4 on C01 and C02 by the method the operator names; one key contended by 2, 8 and 32 sessions, its waits and what the bound costs | `bench/<version>/results-txn-ac-001-close-<describe>.md`, `known-gaps.md` |

The full suite and a `critics-developer` review stand at each stage that
lands code. Tag groups: S0 to S2, S3 to S4; S5 is the close.

## 6. What TXN-AC-001 does not do

- No lock held past a transaction, and no unlock.
- No lease, no expiry by clock, and no fencing token.
- No function form (`pg_advisory_lock(...)`): a function is evaluated per
  row, and which keys it locks would depend on the plan.
- No text key.
- No lock a standby or another instance sees: it is memory of one instance.
- No check that a write was made under a lock.
- No view taken again for anything but an advisory grant: a
  `REPEATABLE READ` transaction that takes no advisory lock keeps `BEGIN`'s
  view, as today.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-29

Documents only, from `e3908b55`. Nothing built or measured; the suite not
executed; no review. §1 is from reading the files it names. Three things are
stated as not read: whether a view of held units exists (§1.5), whether a
view minted after a grant can sit under a snapshot ceiling (H2), and every
reader of a lock key's `rel_oid` (S0).

### Amended 2026-12-29

On the operator's word (`raft-marks-2026-12-29.md` §2): `REPEATABLE READ`
is served. Added §0 item 5, two entries of §1.4, H7, R13 and S3a; H2 now
reads both levels; Q6 marked (d). Read for it: `StartStatement`
(`src/txn/manager.cpp:186`) and `EnsureStatementBoundary`. **Not read**:
every reader of a transaction's view, and whether any structure keeps the
view `BEGIN` took - both S0's, and R13 stands on them.

### S0 - the census, 2026-12-31

On `wf-txn-ac-001` from `93590eb3e`: `txn-ac-001-s0-census.md`. No code changed.

- [verified] R13 can be kept: every reader of an explicit transaction's view
  stands behind `StartStatement`, and nobody else holds the view `BEGIN` took.
  Q6 does not return to the operator.
- [refuted] H2 of a bare grant, by reading, at both levels: another core's commit
  marker can hold the snapshot ceiling below the previous holder's commit. The
  bound that closes it is marked in §4a; S3's rig must fail without it first.
- [hypothesis] H6 holds for a key held `EXCLUSIVE` or upgraded by two; a cycle
  through a second `SHARED` holder waits for the first, or for the bound.
- [error] §1.3's "after an error inside a transaction only `ROLLBACK` is
  admitted" is true of a write's failure and not of a read's: R8's `failed` rows
  are this statement's own act.
- [error] An older defect found by the review: a load chunk can skip its statement
  boundary (`docs/inflight/bugs/load-chunk-skips-its-statement-boundary.md`).
  S3a mends it.
- Reviewed by `critics-developer`: ten findings, all applied to the census. It
  tried to falsify R13 and the commit order and could not.
- **Suite: not executed**: no build input changed. Overhead not measured;
  measured at the milestone's close. No measurement budget spent.

### S1 - the unit, 2026-12-31

On `wf-txn-ac-001` from `4ac1c75d2`. No statement asks for the unit yet.

- [implemented] `LockUnit::kAdvisory` and `LockKey::Advisory(class, id)`: the
  class widened with zeros, all 64 bits of the id, no interval (R2). R9 is
  `LockHoldings::HoldsNoWriteUnit`, which leaves the unit out by name.
  `sys.lock_waits` gains `advisory_class`, last; an advisory row's `rel_oid` is
  NULL and it is counted into no relation (R10).
- [verified] H1 at the table: 54 keys over both types' edges are held exclusive
  at once at one core and at eight, each refused to a stranger by its own holder;
  none meets a relation's own units with the class equal to its oid; eight
  threads over two keys that differ in bit 63 never held one in conflicting
  modes, upgrades included.
- [verified] H3 at the table: a commit, an abort and a manager torn down leave no
  entry and no edge. The session's ends are S2's and S3's.
- [error] Found by the review and fixed: the view showed signed values under
  `uint64` columns, so one negative id refused `ORDER BY key` for the whole view.
  **`key` is now `int64`** for every unit, which changes its type on KWP; no
  other unit's bound reaches bit 63.
- Reviewed by `critics-developer`: the defect above, two cells sharpened, a
  false comment, and spec text brought forward from S4 (`txn.md` §1 and §5,
  `sys-views.md`, `sql.md`) - applied. Rejected: resting `Overlaps` on the empty
  interval alone (census §1.1 has the name written beside it), and dropping the
  cell's count assertion through the view.
- Suite (`ctest -LE bs-nightly -j4`, Debug): 6738 passed, 2 skipped, 2 disabled,
  0 failed. Overhead not measured; measured at the milestone's close.

### S2 - the statement, 2026-12-31

On `wf-txn-ac-001` from `001a1d53e`. The contract as built is `txn.md` §5a.

- [implemented] `LOCK ADVISORY <class>, <id> [SHARED | EXCLUSIVE] [IF AVAILABLE]`
  (R1, R3, R4, R8's first two rows), read by the lexer's tokens
  (`exec/advisory_lock.hpp`); `readwrite` by `RequiredRole`; `UNLOCK ADVISORY`
  refused `NotImplemented`. A malformed statement and R5's cases fail nothing; the
  lock cap and a bare ask on a held key fail the transaction.
- [verified] Bound and unbound KWP give the same tags and counts, the id's sign kept
  to `INT64_MIN`; a template's body refuses the statement with no code added (Q8); a
  busy or refused ask leaves no hold, no waiter and no edge.
- **Refused until its stage**, CLA's proposal, adopted under auto gate (runner run
  1798729554746): `WAIT <n> MS` is read and answered `NotImplemented` (S3), and so
  is `REPEATABLE READ` (S3a), whose grant under `BEGIN`'s view is the wrong answer
  R13 is for. Under `READ COMMITTED` H2's bound is S3's: **until then a grant does
  not promise the previous holder's commit is seen**, and `txn.md` §5a says so.
- Reviewed by `critics-developer`: no correctness bug. Applied: the routing and role
  tests moved behind every other verb (R11), `LOCK` and `UNLOCK` a kind of their
  own in `sys.statement_stats`, a wrong citation, two incomplete lists and two
  sharpened cells. Left to S3: the range printed for a `WAIT` past `int64`.
  Rejected: one home for two file-local token helpers, the tree's habit.
- Suite (`ctest -LE bs-nightly -j4`, Debug): 6747 passed, 2 skipped, 2 disabled,
  0 failed, 495 s. Overhead not measured; measured at the milestone's close.
- **The group's tag (S0 to S2) is not made.** The runner's gate holds the tag
  command, and KEY-AB-001's `v3.8.0`, due before it, is not made either; this
  group's number follows that one. Both are the operator's to make.

### S3 - the wait, 2026-12-31

On `wf-txn-ac-001` from `1a2e64f4e`. The contract as built is `txn.md` §5a.

- [implemented] A held key is waited for under the ask's own bound (R6): `WAIT <n>
  MS`, else `advisory_lock_wait_ms` (1,000; `[1, txn_lifetime_ceiling_ms]` at boot,
  the ceiling where unset and that is lower). The bound, a cycle and a cancel (R7)
  each fail the transaction; the bound is a `timeout` row and logs no defect (R10).
  `sys.advisory_locks` shows who holds a key and how many wait (Q11).
- [verified] H2 under `READ COMMITTED`, at two cores: with the grant's bound left out
  a read under the key answers 0 where the previous holder committed 5, on the
  holder's core and on the marker's, waited or not, `SHARED` too; with it, 5. A
  counter bumped 400 times under the key by four sessions on two cores, half
  `strict` and half `relaxed`, lost no step.
- [verified] H5, H6 for a key held `EXCLUSIVE` or upgraded by two, and H3's closed
  connection, holding and waiting, and its cancel. Leaving out the cancel, the
  edge or the rollback's skip each turns a cell red.
- **CLA's proposals, adopted under auto gate (runner run 1798730919073)**: a further
  `LOCK ADVISORY` in the transaction skips the head's wait as a `ROLLBACK` does,
  since it takes no snapshot and would else wait outside the bound it names; a
  `COMMIT` does not skip it; and the default gives way to a lower lifetime ceiling
  rather than refusing the boot of a file that never named it.
- [error] Found by the review and fixed: under `lock_wake = first`, a release landing
  as the bound was reached left the next waiter unwoken. The window is between two
  adjacent reads, and **no cell covers it**.
- Reviewed by `critics-developer`: the defect above; two rig cells whose wait could
  run out on a loaded host; the ceiling's default moved beside its neighbour -
  applied. It could not falsify H2 on any entry path. Nothing rejected.
- Suite (`ctest -LE bs-nightly -j4`, Debug): 6766 passed, 2 skipped, 2 disabled,
  0 failed, 502 s. Overhead not measured; measured at the milestone's close.

### S3a - REPEATABLE READ, 2026-12-31

On `wf-txn-ac-001` from `0d6c9d075`. The contract as built is `txn.md` §5a.

- [implemented] R13. The fact is `Transaction::view_used`, set in `StartStatement`'s
  `REPEATABLE READ` branch; a grant that adds a hold waits for the snapshot ceiling
  (`AwaitGrantView`; `Dispatch` spins, and publishes its own core's parked commits)
  and then takes the view in place (`TransactionManager::RetakeView`), which refuses
  a used one. An ask that would add a hold after a read or write is `InvalidArgument`
  at byte 0, judged before the ask, and fails nothing.
- [verified] H7: fifteen reads and writes, three DDL statements and a name resolved
  while a DDL is open each close the transaction to a new lock; statements handed no
  view do not. In a Debug build each reader of the view asserts the fact for a
  transaction the session adopted, and no cell of the suite trips it.
- [verified] H2 under `REPEATABLE READ`, two cores, with and without a wait, `SHARED`,
  `IF AVAILABLE` and through `Dispatch`: the grant waits for another core's marker and
  the read answers 5. Minted without the wait, or not minted, five cells go red. The
  400-step counter runs with both levels on its one key and loses none.
- [implemented] A load chunk takes its own statement boundary (`ExecuteInsert` stamps
  its statement); its cell fails without it, on the view and not on an answer - the
  `TxnConflict` the entry named as possible did not appear in the one shape tried. The
  `bugs/` file is deleted; it reads at `0d6c9d075`.
- [verified] A rename inside the transaction, as a declaration in the census's §3,
  runs over latest state and reads no session view, so a lock may follow either.
  `txn.md` names both.
- Reviewed by `critics-developer`: no correctness bug, H2 and H7 not falsified.
  Applied: five more statement kinds in the H7 cells, two wordings, one helper for two
  refusal exits. **It also ran many suites in one process and met two failures**,
  `IndexUnionModelTest.ItAnswersAsTheModel` and
  `IndexWriteHoldTest.AWriteCountsTheRowsItsWalkJudged`; each passes in a process of its
  own, which is how the suite runs them. Whether they predate this order is
  **unverified**; S5 builds the opening commit and can ask it.
- Suite (`ctest -LE bs-nightly -j4`, Debug): 6778 passed, 2 skipped, 2 disabled,
  0 failed, 494 s. Overhead not measured; measured at the milestone's close.

### S4 - the texts, 2026-12-31

On `wf-txn-ac-001` from `495acbb24`. Documents, and one comment of `kds.conf.sample`.

- [implemented] The statement in `manual/sql/sql.md` §5 with its errors in §8, and
  R12 in `manual/client/client.md` §5, Q3's risk included; `protocol.md` §9 and §11,
  `client-manual.md`, `sched.md`, `wait-events.md`, the milestone row of `CLAUDE.md`.
  `txn.md`, `sys-views.md` and the settings' texts landed with S1 to S3a and were read
  against the code again: nothing false found.
- [verified] Every form run over KWP on a two-core server: grant, busy, the bound at
  300 ms and at the default, each malformed form's byte, the wait to a holder's commit
  read under `REPEATABLE READ`, bound parameters, and a holder past the lifetime
  ceiling, whose next `LOCK ADVISORY` is refused while `PING` still answers.
- [error] The SQL manual said a trailing `;` is ignored. `BEGIN;`, `COMMIT;`, `PING;`,
  `SHOW ...;` and `SET ...;` are refused, and so is `COMMIT -- note`: the manual now
  names them, and §0's example is written without either.
- Reviewed by `critics-developer`: no false sentence about the engine's lock, and three
  passages of the draft that led an application wrong, all rewritten: a fencing token
  a holder could draw after losing the lock (it now asks for the key again before it
  uses the token), "closes all four write skews" without `EXCLUSIVE`, and a contract that
  left out `SHARED` and the work's own connection. Its other findings - ten false or
  incomplete sentences and five lists - applied; nothing rejected.
- **Not run**: the four write-skew shapes under an advisory lock. The manual says so;
  the claim rests on H2 and S3a's counter.
- Suite (`ctest -LE bs-nightly -j4`, Debug): 6778 passed, 2 skipped, 2 disabled,
  0 failed, 489 s. Overhead not measured; measured at the milestone's close.
- **The group's tag (S3 to S4) is not made**, as S0 to S2's was not: the runner's gate
  holds the tag command, and KEY-AB-001's `v3.8.0`, due before both, is not on
  `origin` (highest there: `v3.7.11`). The operator's to make.

### S5 - the close, 2026-12-31

On `wf-txn-ac-001`, code at `9243e9461` (`v3.7.11-75-g9243e9461`) against `93590eb3e`:
`bench/v3.7.11/results-txn-ac-001-close-v3.7.11-75-g9243e9461.md`, `DEV-TMPFS`.

- [verified] H4. C01 +0.98 % and C02 +1.74 % in throughput with templates, +0.53 % and
  +1.21 % without; none of 36 figures outside the opening commit's spread on the losing
  side. A transaction that locks and reads logs the 64 B one that only reads does,
  with no group commit in 2,000.
- [measured] One key: no update lost in 96 cells. The ask is one round trip, 17 µs at p50.
  With no work under the key, 8 sessions move 14,892 tps against 20,610 by `FOR UPDATE`,
  which locks and reads in one trip.
- [measured] Q4's bound costs no throughput and some sessions their turn: 32 sessions of
  50 ms each under 1,000 ms leave at least 6 with nothing done in 10 s; under 10,000 ms
  each finishes 7 or 8 (KG-555). The manual now says how long a `WAIT` should be.
- [hypothesis] 32 sessions with no work swing between 2,877 and 9,213 tps, 18 to 59 % of
  `FOR UPDATE`'s. The slow spells are in round trips that wait for no lock, and at equal
  round trips `FOR UPDATE` was the slower in three pairs of three: the host's idle CPUs
  are suspected, unproven (KG-555).
- [verified] S3a's two failures in a shared process are the fixtures' and older than this
  order: `IndexUnionModelTest`'s reproduces after `TemplateCarriageRigTest` alone (KG-549),
  and PLAN-AG-001's log names both. The opening commit's tests were not built.
- [error] `manual/client/client.md` said a `BEGIN` that writes nothing logs a commit record
  and, under `strict`, syncs. It has not since EQ, but where it took a `FOR UPDATE`; corrected.
- Reviewed by `critics-developer` twice. The driver, before its contended part ran: it left
  out transactions still refused at a cell's end and lost rows of `sys.lock_waits`. The close:
  the measurements stand; two manual rules were wrong (a long `WAIT` promises no turn; a
  `COMMIT` that wrote nothing) and three conclusions stronger than the data (32 sessions,
  C02's weight in H4, `FOR UPDATE`'s starvation). All applied; the corrected texts had no
  third review.
- **Suite: not run again**: no build input changed after S4's run, 6778 passed, 2 skipped,
  2 disabled, 0 failed.
- **Budget**: about 50 minutes of the close's 80.
- **No tag is made.** The close's `z` tag, and the two groups' before it, wait on
  KEY-AB-001's `v3.8.0`; the runner's gate holds the tag command. The operator's to make.
