# KDS Transactions & MVCC

How KDS isolates concurrent statements and what a reader sees. `[PROPOSED]` marks a default to confirm or amend before the affected part is built; `[OPEN]` must not be assumed. Companion specs: `docs/spec/wal.md`, `docs/spec/heap-and-tuple.md` (§3.2, the tuple MVCC header). No transaction touches more than one core.

---

## 1. Isolation levels

### The transaction this engine serves

**A transaction completes within 10 seconds; one that exceeds 60 seconds
may be aborted.** (Operator, 2026-09-06; AN-R14 in
`instructions/v3.0.0/workorder-aw-m1-close.md`.) This is scope, not a
mechanism: it is the shape of transaction the engine is built for, and it
is the input every retention-sized quantity is derived from — undo
retention, the visibility window, the lock-wait fault nets, and later the
WAL-replication ack timeout.

**The 10 seconds are scope, with no constant of their own.**

**The 60 seconds are the mechanism, and it is the listener's sweep**,
`txn_lifetime_ceiling_ms` (default 60,000; `kDefaultTxnLifetimeCeilingNs`,
`tcp_server.hpp`), **provisional**: set by the operator, not measured, and
re-read when AS-E measures the lifetime distribution. `0` is refused at
startup: a ceiling has no off-switch. Built on 2026-10-12
(`worktree-txn-lifetime-ceiling`) as the instance-wide half AW-S3 §11.2
sized:

- **The clock.** Wall-clock from `BEGIN`, read once per transaction: the
  connection is stamped at the first statement completion that finds a
  transaction its stamp does not name, which is the `BEGIN`'s own
  (`TcpServer::Connection::txn_began_at_ns`). Nothing is read per
  statement, and `txn/manager.hpp` still has no clock - the transaction
  is the session's, and the session is the connection's.
- **An autocommit statement, and a statement in flight, are the statement
  ceiling's** (FB-S1, FB-Q1 (a)): `statement_ceiling_ms`, off by default,
  cancels a statement that has run for it, as `C_CANCEL` does, where a
  cancel is taken (`protocol.md` §10). This ceiling does not reach them.
- **The sweep.** Every `TcpServer` listener, on both protocols, walks its
  own connections every quarter of the ceiling - the KWP load listener has
  none (exemption 4 below)
  (`TcpServer::ExpireOverdueTransactions`), so a transaction ends between
  1x and 1.25x its lifetime. Busy or idle, poisoned (`kFailedTxn`) or
  not: a poisoned transaction still holds its undo and its place in the
  horizon until its `ROLLBACK`.
- **The abort.** The connection-close path's own `ROLLBACK`, dispatched on
  the session's core, so the sweep adds no second way to end a
  transaction. A rollback refused before it ends the transaction leaves it
  open, and the next tick tries again.
- **A statement in flight is deferred, never interrupted.** It holds the
  session, and the first tick after it ends reaches the transaction. So a
  statement that runs past the ceiling completes, and its reply is
  followed by the refusal at the next one.
- **What the client sees.** The session is left failed with no
  transaction (`Session::Expire`; `S_READY.txn_state` 2, the same as a
  poisoned one). Every statement but `ROLLBACK`/`ABORT`/`SYNC`/`STOP`/`PING`
  is refused `RESOURCE_EXHAUSTED` with `ResourceDetail::kTxnLifetimeCeiling`,
  naming the transaction and saying its writes are undone - **`COMMIT`
  included**, which must never answer OK over writes the server already
  rolled back. The `ROLLBACK` that follows answers `ROLLBACK trx_id=<id>`
  and returns the session to autocommit. A connection that closes instead
  takes the same `ROLLBACK`. **An ordinary abort**, in that §4.1 stays
  literally true: no reader is ever told its snapshot expired.
- **What it does not bound.** An autocommit statement is its own
  transaction and is not swept, and a KWP load session is exempt
  (exemption 4 below). A statement that never ends - a write does
  not yield (`sched.md` §3) - defers the sweep for as long as it runs.

**What it costs, stated rather than discovered**: a long *busy*
transaction is aborted, where a bound on *idleness* accepted it. That was
the earlier proposal, and the operator's numbers say this engine does not
serve that shape.

**Four exemptions have been raised: one ruled out, one proposed, one gone
with AT-S6, one ruled in:**

1. **DDL inside an explicit transaction is not exempt** (the operator's
   ruling of 2026-10-12, which overrides AN-R14's proposal of "no
   ceiling"). Such a transaction holds its relation `X` (`ddl-transactional.md`),
   so left open it blocks every writer of that relation, which is the case
   the ceiling exists for; it is rolled back like any other. A DDL
   **statement** is never cut short, by the in-flight rule above, and an
   autocommit DDL has no transaction the sweep can reach.
2. **Background read views** (the Cabin build, the checkpoint) — they hold undo like any view, so the ceiling would
   apply, but the response is not abort: the task **re-mints its view and
   resumes** at its next resumable point. A background task that cannot
   resume is a task defect, not a ceiling exemption. `[PROPOSED]` — the
   sweep walks connections and reaches no read view, and no task re-mints
   on a ceiling's account; this is a second mechanism on a different
   object, not this one.
3. **Prepared contexts** — gone at AT-S6 with the protocol that prepared one.
4. **A KWP load session is exempt** (the operator's ruling of 2026-10-12:
   "exclude load sessions from the ceiling too"). A load stream is one
   explicit transaction from `C_LOAD_BEGIN` to its end
   (`KwpLoadServer::HandleLoadBegin`, KW5, BI11), and a bulk load can
   honestly run past 60 s, so it is not swept: the load listener has no
   sweep and its sessions are never expired. **What the exemption costs**:
   a loader that stops mid-stream and keeps its connection open holds the
   instance's read horizon and its undo until the connection closes, whose
   path rolls the load back.

**The sweep has a timer of its own**, independent of
`wal_drain_interval_ns`, and its one key has no off-switch.

### The levels

KDS supports exactly two isolation levels, **by the operator's word on
AR0 D1** (2026-09-28, `raft-marks-2026-09-28.md` §4): `READ COMMITTED` and
`REPEATABLE READ`. `READ UNCOMMITTED` is **not supported** and is refused by
name, `Unsupported` - not as an unknown spelling, because it is a level SQL
defines and this engine declines. Its mechanism would have been cheap (no
`xmax`, the newest version is the one on the page); the level is declined,
not unbuilt.

| Level | Read view | Meaning |
|---|---|---|
| `READ COMMITTED` | taken afresh at the start of **every statement** — see the note below on what "statement" means | a statement sees everything committed before it began — except, for up to one `strict` sync, a commit acknowledged to **another** session while that sync held its marker (§4.1, BA-S1c) |
| `REPEATABLE READ` | taken once at `BEGIN`, held for the transaction — and taken again by an advisory lock's grant, only while no statement has been handed it (§5a) | every statement in the transaction sees the same database state |

**What takes the boundary**: the re-mint happens once per statement,
latched by the dispatcher and taken by whichever reader needs a view
first — so a statement that resolves a relation without reading rows
(`DESCRIBE`, `SHOW TABLES`) resolves under its own view, never the
previous statement's.

**`READ COMMITTED` is the default.** Rationale: under first-updater-wins (§5), `REPEATABLE READ` holds one read view for the whole transaction and
therefore converts more concurrent writes into retryable aborts; `READ COMMITTED`
re-snapshots per statement and conflicts strictly less. This differs from
MySQL/InnoDB, whose undo-chain shape this engine otherwise follows (`wal.md` §2),
and matches PostgreSQL and Oracle. Settable per server (config key `isolation`),
per session (`SET ISOLATION LEVEL`), and per transaction (`BEGIN ISOLATION
LEVEL ...`) — the same three-level precedence chain `durability` already uses.

### The access mode: `READ ONLY` (CS)

**An explicit transaction is one of two kinds, chosen at `BEGIN`**
(`instructions/v3.4.0/workorder-cs-read-only-transaction.md`, built
2026-11-15): `BEGIN [TRANSACTION|WORK] [ISOLATION LEVEL <l>] [DURABILITY
<c>] [READ ONLY | READ WRITE]`, the clauses order-free and each written once
(a second is `InvalidArgument` at its byte), `START TRANSACTION` the same.
Unwritten, the mode is `READ WRITE` - except on a `readonly`
connection, whose `BEGIN` is `READ ONLY` and whose `READ WRITE` is refused
`ERR permission: BEGIN READ WRITE needs readwrite; ...` (CS-Q3 (a)). There
is no session default and no `SET TRANSACTION` spelling (CS-Q2 (a)); KWP's
`C_TXN_BEGIN` carries no access byte, and a KWP client sends
`BEGIN READ ONLY` as a statement (CS-Q4 (a)).

- **`READ WRITE` is the transaction of everything else in this file**,
  unchanged: an id from the carve, `TXN_BEGIN`, an in-flight slot, a
  `live_` entry, `TXN_COMMIT` and the class's wait at `COMMIT`, and the
  reply `BEGIN trx_id=<n> isolation=<l> durability=<c>` (CS-R4) - **but
  one that wrote nothing ends with no commit record and no sync of its
  own** ("The end of a transaction that wrote nothing", below).
- **`READ ONLY` is a read view and a reader lease held across
  statements**, and nothing else: `AutocommitSnapshot`'s two steps - a
  view minted with `own_trx_id = 0`, a lease in the core's registry - kept
  on the session (`Session::ReadOnlyTxn`). No id is drawn, no record
  appended, no in-flight slot taken, no `live_` entry, no borrow held, no
  checkpoint active-list entry, nothing for recovery. The reply is
  `BEGIN trx_id=none isolation=<l> access=read only`; `COMMIT` and
  `ROLLBACK` drop the lease and append nothing, and answer
  `COMMIT trx_id=none` / `ROLLBACK trx_id=none` (KWP's `S_TXN_OK` with no
  `RELAXED` flag, CS-Q6 (a)). **`COMMIT` waits for what the view read**
  (EQ-R2): at a session rung of `group` or `strict` it is answered only
  once the log is durable up to the view's `snapshot_lsn` - usually so
  already, and then there is no wait - and at `relaxed` it waits for
  nothing; `ROLLBACK` never waits. A `DURABILITY` clause is accepted and
  binds nothing: the wait is the session rung's (CS-Q10 (a)). Its one refusal at `BEGIN` is the registry's
  `OutOfSpace` past `kMaxRegisteredReaders` (4,096 since FB-S1) per core, a slot it
  shares with every suspended `SELECT` walk for its whole life, idle time
  included (CS-R6, CS-Q5 (a)).
- **The levels apply unchanged.** Under `REPEATABLE READ` the view taken at
  `BEGIN` is held; under `READ COMMITTED` each statement boundary mints a
  fresh view and **re-points the held lease at it**
  (`TransactionManager::RefreshReader`) - the slot is never released and
  registered again, so there is no instant at which the core announces no
  reader for the session (CS-R3). **The lease is the horizon's whole
  record of the view** (CS-R2, `[quiet-wrong]`): a purge that freed a
  version the view can still reach would answer a wrong row, and the lease
  holds the horizon from the mint to the end exactly as a writer's `live_`
  entry does (`lock_family_test.cpp`'s
  `AnOlderReadOnlyTransactionKeepsItsRowAcrossStatementsAndThePurge`).
- **Every write is refused at the statement head** (CS-R1, `[quiet-wrong]`):
  on `DispatchInner`'s routing token, before the statement is parsed,
  read, borrowed or logged, every verb but the reads (`SELECT`, `WITH`,
  `ANALYZE`, `SHOW`, `DESCRIBE`), `WARM` (`page.md` §12.3), the session statements (`USE`, `SET`,
  `PING`, `SYNC`, `STOP`, `BACKUP`, whose own handler refuses inside a
  transaction) and transaction control is refused
  `READ_ONLY_TRANSACTION retryable=0` (`StatusCode::kReadOnlyTransaction`,
  wire category 19) with the verb's byte - an allowlist, so a statement
  added later is refused by default. The refusal **does not poison** the
  transaction: nothing was written and the view is the one it held
  (CS-Q7 (a)). **One write routes as a read**: `SELECT ... FOR UPDATE`
  passes this gate on its token and is refused after its parse, by the
  same code and count, at the byte of `FOR` (DC-R7, §5 "A locking read"). The ground is that a write reaching a write path under no
  transaction would be stamped `kBootstrapXid`, which every view answers
  as always visible and no rollback undoes. `BeginWrite` refuses a
  read-only session too, a second line for a route that enters below the
  head. **What is not the transaction's write is not refused**: `SYNC`
  (admin's) may write a checkpoint record, and a read records what an
  autocommit read records - its access shapes, a memory add since DA, an
  opted pattern's Waystone trail, a Cabin bank under the bank's own gate
  (CS-Q11 (a)). The `in_flight_at_mint` bit and the `CommitCeiling` test
  decline a bank from a `REPEATABLE READ` view held past a commit.
- **The tests**: `tests/read_only_txn_test.cpp` (no id, record or slot spent;
  `READ WRITE` byte for byte; both levels across another core's commit;
  the lease cap; the role default; every write route refused with no log
  byte and no dirty page; the cross-core purge), the purge cell in
  `lock_family_test.cpp`, the lifetime cell in `expeditor_test.cpp`, and the
  sim, whose shapes draw a quarter of their transactions `READ ONLY`
  (`read_only_txns=` in the verdict).
- **The lifetime ceiling reaches it** as it reaches a writer: the sweep's
  stamp is keyed on `Session::open_txn_seq()`, which moves at every
  `BEGIN` of either kind, and an expired read-only transaction is reported
  `trx_id=none`. A transaction never crosses cores (`sched.md`), and a
  read-only one does not either.
- **Counted** per core in `sys.meta`: `read_only_begins` and
  `read_only_write_refusals` (CS-Q8 (a)). It decides nothing, so it is in
  none of the six counts of how a read-write transaction ended; its life is
  in `sys.txn_histogram` under `read only`, and the view it holds is in the
  read horizon's three fields (`sys-views.md` §6.1c, §7).

### The end of a transaction that wrote nothing (EQ)

**A `READ WRITE` transaction that wrote nothing ends with no commit record
and no sync of its own** (`instructions/v3.5.0/workorder-eq-commit-that-wrote-nothing.md`,
S1). Its `BEGIN` is unchanged - the id, `TXN_BEGIN`, the in-flight slot -
because what it will do is not known there.

- **"Wrote nothing"** (EQ-R1, `[quiet-wrong]`) is `Transaction::wrote_nothing()`
  and the dispatcher's `AssertionEnforcer::HasPending`: no trail entry
  (every row, catalog row, var-heap and index write leaves one, §3.6, and
  a DDL registers its catalog rows on it), no undo record, no catalog
  write mark, no unit but an advisory key held above `S` (every write
  holds `IX`, `U` or `X` to the decide), and no assertion reservation. A `SELECT ... FOR UPDATE`
  holds `U` and so ends as a writer does.
- **It ends as a rollback with nothing to undo** (EQ-Q1 (b), adopted
  revised): `CommitLocal` calls `TransactionManager::Abort`, which appends
  `TXN_ABORT` with no durability wait, retires the in-flight id and
  releases the borrows; no window entry is published, since no version
  carries its id. Recovery is unchanged in meaning (EQ-R3): the begin has
  its end record, and one lost to a crash leaves a loser with nothing to
  undo. The reply is `COMMIT trx_id=<n>` and the end counts in
  `sys.meta`'s `commits`.
- **What it read is durable before the client hears `COMMIT`** (EQ-R2,
  EQ-Q2 (a)): a `group` or `relaxed` commit is published at its append,
  before its sync (`wal.md` §6), so a view can hold a commit a crash would
  lose. The `COMMIT` of a transaction that wrote nothing - and a `READ
  ONLY` one's - parks on the commit's own durability wait until the log is
  durable up to its view's `snapshot_lsn`, the highest commit any of its
  views covered (under `READ COMMITTED` the last statement's view, the
  newest). At `relaxed` nothing is waited for. Where that point is
  durable already, as it is unless a `group` or `relaxed` commit is still
  unsynced, the wait is zero; otherwise the `COMMIT` asks the log for a
  sync at once (`WalManager::RequestSyncNow`, non-blocking where a writer
  runs) and parks on it - nothing is appended, and a `relaxed` commit,
  which is owed no sync, does not leave it waiting out the loss window.
- **An autocommit `SELECT` is not covered**: it answers rows from a view
  that may hold an unsynced `group` or `relaxed` commit and waits for no
  sync (`docs/inflight/known-gaps.md`, Transactions).
- **An answer off a held key waits the same way** (E2; KG-458, adopted
  under the auto gate, not the operator's mark). A statement refused
  `AlreadyExists` - a tuple key, a primary key, a unique index's key - and
  a statement whose `ON CONFLICT DO NOTHING` skipped a row tell the client
  that another commit holds the key. At a session rung of `group` or
  `strict` that reply is held, on the commit's own durability wait, until
  the log is durable up to the instance's published commit ceiling as read
  when the statement's body ended
  (`CommandDispatcher::AwaitObservedCommitDurable`). The ceiling is at or
  above the holder's commit: a holder is found decided only after its
  commit is published. It is not the holder's own LSN, which the refusing
  sites do not carry, so the wait can cover one later commit of another
  session. The wait is taken after the statement's body: an autocommit
  statement has rolled back and released everything, an explicit
  transaction is left failed as any refused write leaves it, and a `CALL`
  is rolled back first. An autocommit statement that placed a row and
  skipped another waits on its own commit record, appended after the
  holder's. Where the ceiling is durable already - every commit `strict`,
  or none since the last sync - nothing is waited for and nothing is
  asked of the log; at `relaxed` nothing is waited for. A log that stops
  during the wait answers its own refusal in place of the duplicate.
  **Not covered**: a KWP load chunk's `AlreadyExists`, which enters past
  the statement's stage (`CommandDispatcher::ExecuteInsert`) and is
  answered at once; and any other refusal or count that rests on a
  published commit (`FK_VIOLATION`, `TRANSITION_VIOLATION`, an assertion's
  refusal, `0` rows from an `UPDATE` or `DELETE`).
- **The tests**: `tests/no_write_commit_test.cpp` (no commit record, sync
  or registered commit; a write and a `FOR UPDATE` keep theirs; the wait
  per rung and per kind; a crash after a no-write `COMMIT` of the log as
  the writer left it, mounted through production's mount, keeps the row
  the client read; a transaction that wrote only catalog rows commits and
  its table survives the same crash).

`SERIALIZABLE` is out of scope and is **not** `[OPEN]`: it needs predicate
locking or SSI read-tracking, and this engine has neither. **It does have a
lock manager** since M2 — the lock family of §5, with units, modes, a
wait-for graph and a deadlock detector — so the reason `SERIALIZABLE` is out
is the *read* side and only that: nothing tracks which rows a reader read.
(§4.1's reader registration is not that: it records which *snapshots* exist,
never which rows they read.)

**What the two levels therefore admit is write skew, and four shapes of
it are pinned** (EK, `instructions/v3.6.0/workorder-ek-write-skew-outside-named-units.md`
§7; `tests/write_skew_census_test.cpp`, each cell at both levels): two
transactions that each read a condition and write different rows both
commit, where the condition is a lower bound on a group, spans two
relations, is the absence of a row over a predicate that bounds no tuple
key, or rests on a row the writer read without the locking clause. What
closes each is a unit of §5 the transactions name - an assertion's upper
bound on the complementary group, a locking read of a row both read or of
a tuple key window, a unique index's key - and none is closed for a writer
that names no such unit. The history checker counts the shape and fails
nothing on it (`tests/bs/history.hpp`, `g2_pivots` and `g2_pairs`). Write
skew is closed by named units, not by gap locks.

**An autocommit read waits for no sync** (EX-S5; KG-063, `[quiet-wrong]`
for a client that acts on what it read). A `group` or `relaxed` commit is
published at its append, before its sync, and an autocommit `SELECT` mints
its view over the published ceiling and replies without asking whether the
log is durable up to its `snapshot_lsn`: its rows can include a commit the
next crash undoes. EQ's wait ("The end of a transaction that wrote
nothing") is the explicit transaction's alone (EQ-R2 names its two forms).
**A client that must act only on what a crash keeps reads inside `BEGIN
READ ONLY ... COMMIT` at `group` or `strict`** and acts on the `COMMIT`'s
answer; at `relaxed` that `COMMIT` waits for nothing and the read is no
safer than an autocommit one. Holding an
autocommit read's reply on the same wait is not built; what it would cost
every autocommit read has not been measured.

## 2. MVCC version identity

**Identity is per logical tuple, not per version.** It is forced by facts
confirmed elsewhere, not chosen freely:

- No write changes the tuple key a stored tuple carries (`CLAUDE.md`
  invariant 11): a key `UPDATE` is a delete-mark at the old key and an insert
  at the new one, each a version of its own slot's chain
  (`heap-and-tuple.md` §4.1f).
- `PageView::OverwriteTuple` is in-place and keeps `(page_id, slot)`, so a
  tuple's physical address survives an update.
- Waystone addresses entries directly by tuple key (`waystone-concpets.md` §4), and a
  tuple key names a row, not a version.
- Old versions live in undo pages (§3), where they have no slot and therefore no
  address.

Consequence: a version is only ever "the state of tuple X as of read view R".
Undo records are not independently addressable rows, nothing outside the undo
chain may hold a reference to one, and `undo_ptr` is meaningful only when reached
from the tuple it belongs to.

## 3. Undo storage

### 3.1 Undo pages are headered

`wal.md` §9 lists **undo** among the pages carrying the common 32-byte page
header, and `docs/spec/page.md` §1 names Waystone entry and directory pages as
the *only* headerless class. Undo pages are allocated with
`PageStore::CreateNew()` and formatted with `FormatPage(page, PageType::kUndo)`
— they need the checksum and, more importantly, the `page_lsn` the
WAL-before-data gate reads, because undo writes are themselves WAL-logged
(`wal.md` §2).

`DevicePageStore::CreateNewHeaderless()` must **not** be used for undo pages.

### 3.2 Page layout

```
byte 0     common page header (32 B)     PageType::kUndo, checksum @4, page_lsn @8
byte 32    UndoPageHeaderFields (24 B)
byte 56    UndoRecord 0, 1, 2, ...       append-only, grows upward to `lower`
byte 8192  end
```

`UndoPageHeaderFields`, all offsets relative to `kPageBodyOffset` (32):

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 2 | `flags` | `kUndoPageFlagInitialized = 0x1` |
| 2 | 2 | `nr_records` | O(1) "is this page empty" |
| 4 | 2 | `lower` | **absolute** page offset of the next free byte |
| 6 | 2 | `reserved0` | 0 |
| 8 | 8 | `first_trx_id` | the transaction whose append created this page — a diagnostic, **not** an owner |
| 16 | 4 | `prev_page_id` | the log's previous undo page, in creation order |
| 20 | 4 | `reserved1` | 0 |

`kUndoPageHeaderSize = 24`; `kUndoRecordsOffset = 56`;
`kUndoPageCapacity = 8192 - 56 = 8136`.

`lower` is absolute for the same reason `HeapPageHeaderFields::lower` is: it is
compared against `kPageSize` and used directly as a `memcpy` destination, and a
body-relative value would invite one missing `+ kPageBodyOffset`.

**One current page, shared by every transaction.** The log appends each
transaction's records to the same page until it fills, then chains a new one
behind it through `prev_page_id`. Nothing relies on a page having one owner:
a reader follows `undo_ptr`, which names a page and an offset directly;
rollback replays the transaction's in-memory trail (§6) and never walks undo
pages; redo names each record's offset explicitly, so interleaved writers
replay onto one page in LSN order. The purge (§4.1) frees by a per-page
bound — its writers' ids, and their commits — rather than by owner, because a page's
records outlive their writer. That bound lives **in memory** beside this
run's chain, not in the header — `reserved1` is 32 bits, less than one
writer id — so `reserved1` stays reserved.

`prev_page_id` chains the log's pages in creation order and does not answer
"which pages are this transaction's". **The purge does not read it**: a
reclaimed page is re-linked without the link that pointed at it being
rewritten, so the on-disk chain is historical once reuse starts, a device
walk can revisit a reused page, and `UndoLog::LivePages()` counts the
in-memory chain instead.

### 3.3 Undo record

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `prior_trx_id` — writer of the version being superseded |
| 8 | 8 | `prior_undo_ptr` — its own predecessor; `kNoUndoPtr` ends the chain |
| 16 | 4 | `target_page_id` — the heap page holding the tuple, or the **kVarHeap** page holding the value, for `kVarHeapAppend` |
| 20 | 2 | `target_slot` |
| 22 | 2 | `image_len` |
| 24 | 1 | `type` — `UndoRecordType` |
| 25 | 1 | `flags` — 0 |
| 26 | 2 | `reserved` — 0 |
| 28 | 8 | `txn_prev_undo_ptr` — the writing transaction's previous undo record; `kNoUndoPtr` for its first |
| 36 | 8 | `tuple_key` — the Keystone id of the row this record is about, zero-extended (invariant 7) |
| 44 | — | before-image bytes begin |

`kUndoRecordHeaderSize = 44`. Records are **unpadded**: every access is a
field-wise `memcpy` (`rules.md` §2), so alignment buys nothing and 8-byte padding
would waste up to 7 bytes on a page holding ~290 records. `lower` advances by
exactly `kUndoRecordHeaderSize + image_len`. `txn_prev_undo_ptr` and `tuple_key` sit
at unaligned offsets: the codec memcpy's each field through its offset
constant and never lays the struct over page bytes.

**How an update's record reaches the log** (WAL-AE-001, `wal.md` §5.2): an
`UPDATE`'s undo record is written on its page unlogged and held
(`TransactionManager::ReserveUndo`), logged inside the update's one
`UPDATE_ROW` record with the row, the page stamped with that record's LSN,
and only then does `last_undo_ptr` advance (`PublishUndo`) - the head moves
past no record the log lacks, as `AppendUndo`'s does. The record's bytes on
the page are this section's, whichever record logged them.

**Three chains, none the same.** `prev_page_id` is page → page in creation
order; `prior_undo_ptr` is record → record over *one tuple's versions*;
`txn_prev_undo_ptr` is record → record over *one transaction's writes*,
walked from the head that `CHECKPOINT_BEGIN`'s active-transaction table
carries per transaction (`last_undo_ptr`). The third is the only durable
answer to "what did this transaction write": the WAL inside the replay range
does not cover a write whose page was written back before a checkpoint, so
recovery's undo phase walks this chain rather than the log.

**`tuple_key` is the identity check.** Compensation proves it is writing the row it
means to before it writes: a btree leaf division moves tuples and renumbers
slots, and a placement mid-leaf shifts every slot after it (BD-R2), so
`(target_page_id, target_slot)` is where the row *was*
(`TransactionManager::Compensate`, `txn::RecoveryUndo`). The live path reads
the tuple key from its in-memory trail and, on a mismatch, re-finds the row by tuple key
with its leaf held. **Recovery undo re-finds a btree row by its key**
(BD-R3 E1, BD-Q8 (a), `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`):
on a `kBtreeLeaf` page it searches the recorded leaf, then rightward along
the chain while a leaf's `min_key` is at or below the tuple key - keys only move
right and leaves never merge - and compensates only a version the loser
wrote, judged by the header's `trx_id`; a version naming another writer was
already compensated and counts as done, as does an insert whose key is in
no leaf on that path. Heap and catalog pages, which never shift, keep the
exact slot-and-tuple key check. Recovery has only this record, and `kDeleteMark`
and `kInsert` carry no image to recover a tuple key from, so every type carries
it.

```
UndoRecordType: kInvalid = 0
                kOverwrite = 1    image = the full prior tuple payload
                kDeleteMark = 2   image empty - a delete-mark changes no bytes
                kInsert = 3       image empty - the chain link of an insert (§3.6)
                kVarHeapAppend = 4  image empty - a spilled value this
                                    transaction wrote; compensated by
                                    releasing its slot
                kInsertOver = 5   image = the payload of the tombstone the
                                  row was placed over (§3.6a);
                                  prior_trx_id is its deleter and
                                  prior_undo_ptr its link
```

**`kVarHeapAppend`'s target is a value, not a row**, and that is the one
thing separating it from its four siblings: `target_page_id` names a
`kVarHeap` page, so the tuple key identity check every other compensation makes
neither applies nor could run — a `heap::PageView` over var-heap bytes reads
a slot directory that is not there. Both compensation paths,
`TransactionManager::Compensate` and `txn::RecoveryUndo`, therefore handle it
**before** the page is opened as a heap page. `tuple_key` is still carried, for the
diagnostic, and is never checked. The record exists because an undo record is
a link in the writing transaction's chain (§3.6): a write that produced none
would orphan everything the transaction did before it. A crash between a
`VARHEAP_APPEND` and its tuple write therefore rolls back like any other
loser write.

**The type list is a whitelist in code, in one place.** `IsWritableUndoRecordType`
(`undo_page.hpp`) is consulted by both the appender and the decoder, so a
type admitted by one cannot be refused by the other.

**Known ceiling.** Undo overhead is 32 + 24 + 44 = 100 bytes against the heap
page's 32 + 16 + 5 + 20 + 4 = 77, so a tuple within 23 bytes of the maximum
heap payload cannot be updated: the undo append fails `OutOfSpace` naming the
*undo* page (`UndoPageTest.TheWidestHeapTupleCannotBeUndone` pins the number).

### 3.4 `undo_ptr` encoding

```
undo_ptr = (uint64(page_id) << 16) | offset
```

The page id occupies bits 16..47, so bits 48..63 are always zero — the same
zero-extension convention invariant 7 imposes on ids and `trx_id`.

**`kNoUndoPtr = 0` means "no predecessor", and it is unambiguous
structurally** rather than by convention: page 0 is the superblock, and offset 0
is inside the common page header, below `kUndoRecordsOffset` (56). Neither can
ever name a real undo record. `UndoPtrIsPlausible()` reports `Corruption` for
page 0, an offset outside `[kUndoRecordsOffset, kPageSize - kUndoRecordHeaderSize]`,
or nonzero upper 16 bits.

### 3.5 WAL mapping — the record's tail, not its image

The payload (`include/kds/wal/payload.hpp`):

```
envelope : {type = kUndoWrite, txn_id = the writing transaction,
            page_id = the UNDO page, not the heap page}
payload.prior_trx_id   = record +0
payload.prior_undo_ptr = record +8
payload.offset         = the record's offset within its undo page
payload.tail_len       = 28 + image_len
payload.tail           = record bytes [+16, +44 + image_len)
```

The two chain-link fields are carried as payload *fields* and not repeated inside
the tail, which is why the payload's comment — "the one exception is
`UNDO_WRITE`'s *prior* writer, which is a different transaction from the one
that wrote the record" — is correct.

**Everything else about the record is inside the tail, and that is the point.**
Bytes `[+16, +44)` are `target_page_id`, `target_slot`, `image_len`, `type`,
`flags`, `reserved`, `txn_prev_undo_ptr` and `tuple_key` — the fields that say
**which tuple** a before-image belongs to and which transaction wrote it.
Without them a chain rebuilt by redo names no row, and the undo phase would
restore the wrong one rather than fail. The writer and redo share the one
`txn::EncodeUndoRecordTail` / `DecodeUndoRecordTail` pair — one shape, two
callers.

`lower` and `nr_records` are derivable by replaying a page's `UNDO_WRITE`s in LSN
order, so no undo-page-header record type is needed. Page creation logs
`PAGE_INIT{min_key = 0, page_type = kUndo}`; `PageInitPayload` provides for
`min_key` 0 on non-heap page types.

**An undo page is imaged like any logged page since DB.** Undo is in the
write fetch's whitelist (`wal.md` §10), and DH-S0 counted 4 to 5 % of an
update workload's images as undo pages
(`bench/v3.4.15/results-dh-s0-premise-v3.4.15-1-gf4138860.md`). An undo page
created and never copied still owes none: it is rebuilt from its `PAGE_INIT`
and its `UNDO_WRITE`s, which is what made it FPI-exempt before DB.

### 3.6 Every write leaves an undo record, the insert included

A tuple with `undo_ptr == kNoUndoPtr` whose writer is invisible means "inserted
by a transaction I cannot see" ⇒ no visible version. That is sound because the
only writer that ever leaves `undo_ptr == 0` is an insert, and every
pre-existing row carries `trx_id == 1`, which is always visible (§4.2). Reading
an insert therefore needs no undo record.

**One is written anyway** — `kInsert`, image empty, carrying the row's `tuple_key` —
because an undo record is a link in the writing transaction's chain.
`txn_prev_undo_ptr` (§3.3) is the only durable answer to "what did this
transaction write", and an insert that wrote no record would break that chain
and orphan everything the transaction did before it: a crash loser's insert
whose page was written back before a checkpoint would survive redo, and §4.1's
predicate would then read it as **committed**. `CHECKPOINT_BEGIN`'s
active-transaction table carries each transaction's `last_undo_ptr` as the
durable head of the chain.

Live rollback of an insert uses the transaction's **in-memory** trail (§6);
recovery's undo phase uses the record.

### 3.6a An insert over a tombstone

The converse of §3.6's first sentence does not hold: **one insert leaves a
link**. An `INSERT` naming a key whose btree slot holds a tombstone is
placed in that slot as its next version (`heap-and-tuple.md` §4.1d;
KEY-AA-001-S2, rules IO-1 to IO-8 of
`instructions/v3.6.0/key-aa-001-s1-proof.md` §3). The record it writes
is `kInsertOver`, and it writes no `kInsert`.

- **IO-1. Only over a decided delete.** Under the leaf's exclusive hold
  the tombstone's deleter is the inserter itself or is not in flight. It
  is judged at latest state, with no write-conflict check against the
  deleter. With a lock table an `INSERT` does not reach the leaf under an
  undecided delete: the key's unit is the deleter's (IO-4).
- **IO-2. The record restores the slot whole.** `prior_trx_id` is the
  deleter, `prior_undo_ptr` the tombstone's link, the image its payload;
  the slot is stamped with the inserter and the record's pointer. A row
  placed with no link would read as "no version" to a reader older than
  the delete, which is owed the deleted row.
- **IO-3. A reader steps through it to a deleted version**
  (`ResolveThroughUndo`, `visibility.cpp`): the version under the record
  is the image, delete-marked, written by the deleter. A view that sees
  the delete reads no row; one that does not goes on along the
  tombstone's link to the row before the delete.
- **IO-4. A tombstone is never a duplicate** (`NamedKeyVerdict`). A
  decided one is free. An undecided delete is waited for, and so is an
  undecided insert over a tombstone, which a `kInsertOver` record on the
  head's chain says; a head in flight is a duplicate at once only over a
  committed live row with updates alone between.
- **IO-5. A write walk judges the tombstone under an insert-over it
  cannot see** (`WriteWalk::Judge`, §5). Where the head's writer is
  invisible to the walk's view and the record under that writer's own
  versions is `kInsertOver`, the row is the tombstone: a view that sees
  the delete passes it over, as it passes an undecided plain insert; one
  that does not matches the deleted row's bytes, and a match is refused
  first-updater-wins as at the bare tombstone, after the inserter's
  decide.
- **IO-6. The slot's two writes, in an order.** Forward:
  `HEAP_DELETE_UNMARK` then `HEAP_OVERWRITE`, after the `UNDO_WRITE`,
  both under the inserter's id and naming the record's pointer. Backward
  (`txn::CompensateInsertOver`, a rollback's and recovery's):
  `HEAP_OVERWRITE` of the image with the tombstone's link, the slot still
  stamped by the loser, then `HEAP_DELETE_MARK` stamping the deleter.
  The loser's id leaves the slot in the last record only, so a cut
  between the two leaves a slot recovery still finds the loser on.
  Stamping the deleter in the first record leaves, after that cut, a slot
  no undo answers for: the deleted row live under a committed writer
  where the image went first, the loser's bytes delete-marked where the
  mark did.
- **IO-7. A key in no leaf is work already done**: recovery's undo of a
  `kInsertOver`, as of a `kInsert`, whose key no leaf holds counts it
  done and the mount goes on. On a page that is not a btree leaf the
  record is `Corruption`.
- **IO-8. The tombstone's spilled values are owed, not released, by the
  write.** The image names them, a reader older than the delete follows
  them, and a rollback puts back the cell that names them; the commit hands
  them to the release of superseded values (`heap-and-tuple.md` §3.4a).

A `DELETE`'s link is written unlogged, so a tombstone redo rebuilt from
the delete's records alone carries the link the row had before; the
record captures whatever the slot holds, and no reader survives a mount
to follow it.

### 3.7 Chain walks

`UndoLog::Walk` and the visibility walk (`ResolveThroughUndo`, §4.3) follow
`prior_undo_ptr` newest→oldest, **bounded by a cycle check, not a length,
since the audit's G21**: a chain that revisits a record is `Corruption`, not
a hang, found by `kds::CycleGuard` (`base/cycle_guard.hpp`, Brent's check),
and a chain of any length that does not is walked to its end. A legal chain
is as long as the row's write history a reader's snapshot keeps - one
transaction updating one row 65,537 times, or a hot row updated under one
long `SELECT` - and a length bound (`2^16` before G21) refused such a read
as `Corruption`. The check is sound because a record's `prior_undo_ptr`
names a record written before it, and no record is rewritten while a
reader can follow a link to it (§4.1) - outside the backfill's
recycled-record window, which `known-gaps.md` records; there a revisit is
answered as a failed read is (`index.md` §10.1, §10.3). **A link a walk
does not follow is never asked of the guard** (EP): a link whose writer
the view sees may be stale, since the purge recycles a page once every
view sees its writers (§4.1), and the first record a growth writes
there lands at the address the page's first record had - its own
`prior_undo_ptr`, when it supersedes that record. `ResolveThroughUndo`
therefore classifies the stepped-back writer first and asks the guard only
of a link it is about to read; `UndoLog::Walk` asks it only after its
visitor returns `kContinue`.

**Every record `ResolveThroughUndo` reads must be about its row** (EX-S1):
it is given the row's Keystone id and compares it with each record's
`tuple_key` (§3.3) before it takes the record's image, and a record about
another row is `Corruption`, never a version. The index backfill's
`UndoLog::Walk` makes the same comparison in its visitor (`index.md`
§10.1); a named key's undecided-insert test follows links without it: it
asks each writer first and holds no page back, so a writer that commits
between can leave it a stranger's record. Read as an insert that is a wait,
and the placement's descent then answers for the key; read as none it is the
`AlreadyExists` itself, right where the writer committed and possibly
spurious where it rolled back in between. A view
registered with the horizon cannot meet such a record of a writer that
committed; one of a writer that rolled back it cannot meet because its
walk runs under the hold on the row's leaf (`AcceptTupleAt`, the write
walk), which that rollback needs - the registration holds the floor below
a commit the view cannot see, not below a rollback. The view found that
can is the foreign key reverse check's (`foreign-keys.md` §4), which
registers nothing and reads a moved row's head after its leaf visit - the
other views minted by `MintCheckView` were not traced into a walk made
after a leaf's release: the row's writer can end
and a growth recycle the head's page in between. A record names no
relation, so the comparison does not tell a record of another relation's
row with the same Keystone id apart, and its refusal names corruption on a
sound volume. **That walk is therefore read as a seqlock reads**
(KG-051, `foreign-keys.md` §4): the undo recycle epoch
(`UndoLog::RecycleEpoch`, raised before a reused page's bytes change) is
loaded before the row's writer is judged undecided and after the walk, and
the view is asked about the writer again; a moved epoch or a writer now
seen discards whatever the walk answered, the comparison's `Corruption`
included, and the check runs again. What that leaves is in
`known-gaps.md` (Foreign keys).
`kMaxUndoChainLength` survives
only as how far a named key's undecided-insert test asks down a chain of
in-flight versions before answering "not an insert".

## 4. Snapshots and visibility

### 4.1 `ReadView`

```
snapshot_lsn       every commit whose record is at or below this LSN was
                   published when the view was minted; nothing above it had
                   committed, whatever its id
own_trx_id         0 for a read-only view
visibility         the instance read view the floor and the window are read
                   through (txn/instance_visibility.hpp)
sees_everything    Everything()'s mechanism: every writer visible, nothing consulted
in_flight_at_mint  another transaction was live, on any core of the instance (cabin.md §6a)
```

A copyable POD with no heap allocation — the reactor body allocates nothing in
steady state (`sched.md`). The view carries no in-flight array and bounds no
transaction count (AN-S2).

```
Visible(t):  t == kAlwaysVisibleTrxId  -> true      (§4.2, unconditional and permanent)
             t == own_trx_id           -> true
             t <  floor                -> true      (resolved, and still on the page: a winner)
             otherwise                 -> window holds t, and commit_lsn(t) <= snapshot_lsn
```

**A commit-LSN snapshot, not a bound on transaction ids.** Ground: each
core issues from its own disjoint block of `kTrxIdBlockSize` (§4.2), so id
order is not issue order across cores and a trx-id bound reads a commit as
not started (H1) or a later transaction as committed (H2). One stream gives
every commit one LSN in one order (`wal.md` §3), and the **instance read
view** carries it: a window `trx_id → commit_lsn` for every transaction
committed and not yet reclaimed, a **floor**, a slot per core, and the
ceiling a mint reads. `instance_visibility.hpp` owns the mechanism.
Background: AN-S2 replaced the trx-id high-water view
(`instructions/v3.0.0/workorder-an-read-view.md` AN-3 E, AN-8).

**Why no commit table older than the window is needed, and the condition on
that.** Above the floor the window answers; below it the answer is
"committed" with no lookup — *only* because an aborted transaction's page
changes are physically undone, synchronously, in-process (§6) and, across a
crash, by recovery's undo phase (`wal.md` §12), which rolls back every loser
before the database is served. That is the load-bearing assumption of the
whole design. The floor is a trx id below which every transaction is
resolved **and no id will ever be issued again**: the second bound is what
per-core blocks require, because a core holding an unspent range below the
floor could otherwise issue into it. It is at most the **candidate**, the
minimum over attached cores of each core's issue cursor and its oldest
unresolved id, and a pass raises it to the candidate only as far as the
readers allow: a window entry below the candidate whose commit is above
the oldest live or future snapshot pins the floor at its own id. **A floor
lower than it could be is always sound** - every id below a lower floor is
below a higher one, and the window still holds every entry the floor has
not passed - so a pass that does not run costs window lookups and kept undo
pages, never an answer. **The floor is read live and never copied into the view**:
reclamation drops a window entry *because* the floor rose past it, so a view
holding a stale lower floor would miss the entry, decline the floor, and
answer "not committed" for a row committed long ago. Branch 4 reads the
window and the floor together under one hold, so a reclamation pass is seen
whole or not at all.

**When a commit becomes visible.** The committing core publishes its window
entry where the transaction leaves the in-flight set — after
`WalManager::Commit` returns, never under the append latch — so a reader
sees a commit as soon as the record is appended, which under `group` is
before the platter has it, exactly as before (`wal.md` §3). **Under `group`
the commit's borrows are released there too, before the batch's sync**:
`FinishCommitBody` publishes, retires and releases, and only the
acknowledgement waits, so a writer of a row just committed does not wait for
that commit's sync and a row's lock is never held across the group `fsync`
(`tests/lock_release_before_sync_rig_test.cpp`). **A `strict`
commit above one core publishes once its record is durable** (BA-S7 part 2,
BA-Q3 (b)): it stages the record, keeps its marker and its borrows, and
parks; the publish, the marker's lift, the retire and the release run when
the writer's sync covers it (`TransactionManager::CommitDeferred`,
`FinishDeferredCommit`), and a failed sync aborts it instead. A core can
therefore hold several markers at once, and its slot carries the lowest. A
checkpoint taken meanwhile does not list the parked transaction as active:
its commit record lies below the checkpoint's begin, and the anchor is
published only once that end record is durable, so every mount from it
finds the commit. **Its window is new to a synchronous caller on the same
core**: `Dispatch` (the KWP load stream, a connection-close `ROLLBACK`)
cannot park, so one that meets a row or a relation a parked commit still
holds is refused `TxnConflict` for up to one sync, where before no
same-core statement could meet an unfinished `strict` commit. The ceiling a
mint takes is the highest published commit LSN **capped by every core's
pending-commit marker**, set before that core's append: no view ever covers
a commit whose entry it cannot yet see, so a **held** view's answer for any
transaction never changes for its life. An unregistered check view holds no
slot, so reclamation can move its answer for a committed writer to
"committed" a moment earlier — the exemption below, and the only direction
it moves. An unlogged instance has no LSN and the window assigns the next
position in commit order.

**A marker caps commits already acknowledged, and a session's own is
waited for** (BA-S1c, `workorder-ba-parallelism.md` BA-R1c). A marker is
held from before its commit's append until after its publish, and under
`strict` that span includes the `fdatasync`; a commit on another core can
publish and be acknowledged inside it and stay above every new snapshot's
ceiling until the marker lifts. So a session records its last commit's LSN,
and a statement whose bound sits above `SnapshotCeiling()` waits at the
statement boundary - before anything is minted or held - until the markers
below it lift: `DispatchAsync` parks and the last lift kicks its core, the
synchronous `Dispatch` yields as its group commit blocks - and, when the
marker is a `strict` commit parked on its own core, whose statement cannot
run until `Dispatch` returns, it makes that record durable and publishes
the commit itself (BA-S7 part 2). The wait is at
most the longest commit in flight when the bound's commit was published -
one `strict` commit's sync, which on a peer can queue behind the one the
writer is already running - and it happens only in that race; minting at
the bound instead would cover a commit whose entry is not in. The ceiling
is monotone, so a covered bound is consumed and only the first statement
after a commit can wait - a `BEGIN` or an autocommit statement, holding
nothing. **An advisory lock's grant sets the same bound** for the commits of
the key's earlier holders (§5a), and the statement that waits on that one
holds its transaction's locks; the commit it waits for asks for none.
**What it does not close**: any other
commit another session was acknowledged before this statement began stays
invisible to it for up to one sync, against the level table's "sees
everything committed before it began" - the remainder
`docs/inflight/bugs/a-strict-commits-marker-caps-every-cores-snapshot-across-its-sync.md` (closed, retrieve with `git show d83bd502^:<path>`)
keeps, which BA-Q3 (c) would close with snapshots that carry their
in-flight set.

**Who is in flight is the instance's answer** (AX-S1,
`instructions/v3.0.0/workorder-ax-inflight-publication.md`). The window
tells a committed writer apart and nothing more: a loser is invisible by
absence, so "no entry" is both "aborted" and "still running".
`TransactionManager::IsInFlight` therefore reads a second structure beside
it - one in-flight table per core in `InstanceVisibility`,
`kInFlightSlotsPerCore` (1,024) ids, written only by the issuing core (its
protocol is `rules.md` §3's row; a stale answer errs only toward "in
flight"). An id is in its core's table from before `Begin` returns until its
decide retires it, and nothing else is published. Past the cap `Begin` is
refused `ResourceExhausted` naming the cap before it issues an id or
appends: a transaction running unpublished would read as decided on every
other core. **A statement that refusal reaches waits for a slot instead**
(DJ-S3): a `BEGIN`, and an autocommit write whose own transaction it was,
having written nothing, park under `res.txn_slot` until their core has a
slot - one of its transactions decides - and run again whole; at the lock
family's fault net (`lock_wait_fault_net_ms`, 1 s) the refusal is answered
as before, `RESOURCE_EXHAUSTED` with `retryable = 0`. The session is not
moved to a core with room: the statement is past its transaction's head.
**One core reaches the cap while others have room** wherever placement
confines sessions to it (FD-S1, measured): `analytic` sessions run on the
batch cores (`sched.md`), so at four cores 1,100 of them each holding a
write filled core 0's table to 1,024 while cores 1 to 3 held none, and the
76 past it waited the fault net and were refused. Under spread load each
core's peak is a session's one transaction; `inflight_high_water` and
`inflight_high_water_max` with its core are in `SHOW META`.
A declaration's lock-holder transaction and a KWP load chunk are refused
at once, as before, and so is a structural re-run or a horizon wait's
(`heap-and-tuple.md` §4.1c) that meets the cap. A dispatcher with no clock (a socket-free test) answers the
refusal.
 `Commit` retires after its window entry is in, so no instant
finds it in neither record, and after its pending-commit marker is cleared,
so a peer that finds it gone mints a view that sees the commit; and before
the schema word moves and its borrows are released, so a waiter woken by
either finds it decided. `Abort` retires after its compensations, before the
same two. A caller that meets ids over
time - a catalog scan meeting delete-marks - takes `FloorCandidate()` once
as its short-circuit, the minimum of every attached core's oldest running id
and issue cursor (`ddl-transactional.md` §5b); a core's own oldest running
id is its floor term and is not that bound.

**Readers are registered.** Two records together name every reader on a
core: live transactions in the manager's `live_`, and every other snapshot
that can read a superseded version across a park — an autocommit
statement's — through a move-only `ReaderLease`
that `txn::AutocommitSnapshot` returns beside the snapshot, so registering
is structural rather than disciplinary. Each core publishes the oldest
`snapshot_lsn` over both into its slot, and a held mint lowers that slot
*before* it reads the ceiling, so a pass on another core can never outrun a
view in the gap between its mint and its registration. No snapshot is
adopted from another transaction; every view is minted.
`TransactionManager::ReadHorizon()` is the minimum over cores: **the
instance's oldest live snapshot**, not this core's. A version superseded by
a transaction below the floor, or committed at or below every live and
future snapshot, is invisible to every view, so a purge may retire it. Views
exempt by proof: latest-state check views (`MintCheckView`: they touch no
slot and read no superseded version, but for the foreign key reverse
check's moved row, whose walk is bracketed by the undo recycle epoch and a
second ask about the row's writer, §3.7) and views that never outlive
one synchronous span on the core's single thread — an exemption to re-check
whenever the executor gains a suspension point. **The horizon is
instance-wide since AN-S2**: a reader on core 3 holding a snapshot from
before core 0's commit keeps that commit's entry, and the undo it
superseded, wherever the undo lives.

**A dropped relation's reclaim is not a consumer of it** (`drop-table.md`
DT1; `instructions/v3.0.0/workorder-bf-drop-table-page-reclaim.md` BF-R9).
The horizon misses a statement that binds a dropped relation from a stale
memo, because that statement's snapshot is minted after the drop. It also
misses the unregistered check views, and one idle `BEGIN` would stop every
reclaim for the life of the process. So the reclaim reads two other bounds:
the durable redo start, for replay, and the statement epoch each core
publishes at its statement head, for readers.

Three purges and one release consume it. The release of superseded values
(`heap-and-tuple.md` §3.4a) asks `ResolvedForEveryReader` of the writer that
superseded each. `PURGE INDEX` (`index.md` §2.2) removes a
secondary-index entry once the version it is owed for is superseded by a
writer `ResolvedForEveryReader` answers for, or its row's delete is. The catalog delete-mark purge (`ddl-transactional.md`
§5d) judges each mark's deleter by the two branches
(`TransactionManager::ResolvedForEveryReader`). The **undo purge** settles a
page by its newest writer's id against the **floor**, and, where that leaves
a growth nothing to reuse, by asking the second branch of every writer of
its oldest pages, up to 64 a growth (`TransactionManager::UndoWritersSettled`;
the log keeps each page's writers in memory). The floor alone is late: it stands at the
lowest id any core may still issue, so an idle or slower core holds it
under commits every snapshot sees. Two cases keep the floor's rule: a page
a rolled-back writer wrote, set aside so that it holds no page behind it,
and every page while a DDL is open, whose build reads undo that only its id
holds. A settled page recycles into the log's own next growth, triggered by
growth, so this run's chain plateaus instead of growing without bound. **The purge asks for the
floor at every undo tail growth, and the ask runs a reclamation pass first**
(`InstanceVisibility::HorizonReclaim`), **unless `reclaim_skip_ids` is a G
above 0 and the candidate stands fewer than G ids above the floor**: then
it answers the floor as it stands, without the window latch (TXN-AA-003;
64 by default; 0 runs every pass). Only this ask skips: a commit's pass
(once the window reaches what the last pass left, doubled, at least 1,024
entries), an attach's (which raises the floor from 0 at mount) and the
idle burn's (which is what ends a burn, `TransactionManager::MaybeBurnIdleBlock`)
always run. A skipped pass leaves the floor up to G - 1 ids lower, so the
pages whose newest writer lies in that range wait for their writers'
commits to be asked, or for a later pass. While a
live snapshot pins the floor G or more ids below the candidate, no ask
skips, so every ask takes the window latch as it does at 0.
`sys.meta`'s `contention_horizon_reclaims`, `contention_horizon_reclaims_skipped`
and `contention_horizon_reclaims_pinned` (a pass that left the floor more
than G ids below the candidate) count the asks. Retention is
**horizon-only**: nothing a live view can reach is ever freed, so
`SnapshotTooOld` is never raised, and the price is that one long-running
transaction holds reclamation for its lifetime — the instance's. A byte-cap
retention that would make the error reachable is declined.

**What bounds that price is the transaction, not the snapshot** (AN-R10,
AN-R14; §1). The lifetime ceiling ends a transaction that has held the
horizon too long, and the reader learns of it at its next statement as an
**ordinary abort** — this paragraph stays literally true, since no reader
is ever told its snapshot expired. That is the whole of the difference
between the ruling taken and the `SnapshotTooOld` one declined: the same
reclamation, reached by ending the holder rather than by failing the read.

**Whose undo the price is paid in is the instance's** (AN-S2). Each core
still owns its own `UndoLog` (`CoreRuntime`/`Expeditor` each hold one), but
the horizon folds every core's readers, so an idle `BEGIN` on core 3 holds
*every* core's undo above its snapshot, and the commit window with it. That
is the exposure AN-R10 was marked to bound and the reason the bound is a
wall-clock lifetime rather than a byte cap. A previous run's undo pages are
not reclaimed at mount: each run starts a fresh chain and the old pages
leak.

### 4.2 The always-visible transaction id

`trx_id == 1` (`catalog::kBootstrapXid`) is visible to **every** read view,
unconditionally and permanently — `Visible`'s first branch, ahead of the
floor and the window, so a catalog row never reaches either. This is not a
migration shim that ages out:

- Every row written before the transaction manager existed carries it.
- Bootstrap catalog rows keep it (`ddl-transactional.md`); a DDL statement's
  catalog rows carry the real transaction id.
- It is the tail of every undo chain built over a pre-existing row.

`SuperBlock::CreateFresh` seeds `next_trx_id = kFirstUserTrxId = 2`, so 1 is
never reissued to a real transaction. The field was added in superblock
format version **9** and lives past the WAL anchor table
(`kNextTrxIdOffset`); ids are handed out a block at a time
(`txn::TrxIdSequence`, `kTrxIdBlockSize = 4096` `[PROPOSED]`), so a crash
burns what is left of each core's block - ids are unique and monotonic per
core, never gapless. Exhaustion of the 48-bit space is reported `OutOfRange`
and never wrapped, exactly as the row-id sequence does. This mirrors
PostgreSQL's `FrozenTransactionId`, which is what `kBootstrapXid`'s own
comment says.

**Every core cuts its window from the one ceiling in the instance's
superblock** (`txn/trx_id.hpp`): a core whose window is spent reads and
raises the ceiling by `kTrxIdBlockSize` in one step under the superblock
latch, so two cores cutting at once get disjoint windows. **The raise is in
memory: no write and no sync is made for an id.** A window is not larger than
that because the commit-order floor is the minimum of the cores' cursors
(§4.1), and a core holding a larger block would hold every other core's
commits in the commit window until its cursor left it. The row-id sequence
keeps no per-core block (`heap-and-tuple.md` §4.1a).

**No id a durable byte carries is issued again after a crash.** The mount
raises the ceiling above every id the log names, and makes the raise durable,
before it builds a sequence and before its completion checkpoint publishes an
anchor (`wal::ComputeHighWaterRepair`,
`Expeditor::Open`; a standby's replay does the same at its restart point).
That covers every id together with the ceiling page 0 holds:

- an anchor's encode takes the ceiling and the redo start in one hold of the
  superblock latch, so an id at or above the encoded ceiling was carved after
  it, and every record of it is above the redo start the mount scans from. A
  backup's start is a durable anchor's redo start and its page 0 is copied
  after it, so a restore is the same case;
- an id whose records never reached the disk is in no data page either (WAL
  before data). It left no trace, and a later transaction may carry it.

It rests on the mount scanning the log to its durable end.
`tests/trx_id_ceiling_crash_rig_test.cpp` pins it at the mount, and every
crash the simulator makes runs it.

**An idle core burns its window** (AN-R13): `TransactionManager::MaybeBurnIdleBlock`,
on each core's periodic tick (core 0's rides `Expeditor`'s, a peer's its
drain tick), takes a fresh window when the core has issued nothing
since its last tick, the instance's floor is waiting on its issue cursor,
and the window has grown past `kBurnWindowThreshold`, so an idle core stops
holding the floor. **What it costs, measured** (FD-S1, `bench/v3.5.3/results-fd-s1-v3.5.3-99-gedbfd3066.md`): under
eight cores of update load a busy core installs 38 to 97 windows of 4,096
ids in 50 s, and a core the placer leaves idle burns its window each tick
it pins the floor - 39 to 56 burns, about 4,500 ids a second, some 2,000
years of the 48-bit id space at that rate. `SHOW META`'s `txn_windows`,
`txn_window_burns`, `txn_window_burned_ids` and `txn_window_remaining` are
each core's (`sys-views.md`).

### 4.3 The predicate

Given a read view and a `(PageView, slot)`:

1. `ReadTuple(slot)` — `NotFound` (out of range, or `kSlotFlagDead`) ⇒ no version.
2. If the candidate's `trx_id` is visible: the version exists iff it is not
   delete-marked. Done.
3. Else if `undo_ptr == kNoUndoPtr`: an insert by an invisible writer ⇒ no
   version. Done.
4. Else step back one undo record and repeat from 2:
   - `kOverwrite` → payload becomes the record's image; not deleted
   - `kDeleteMark` → **keep the current payload** (a delete-mark changes no tuple
     bytes; if a later overwrite changed them, the newer undo record already
     restored them on the way down); not deleted
   - `kInsert` → the version did not exist ⇒ no version
   
   In every case `trx_id = prior_trx_id`, `undo_ptr = prior_undo_ptr`.

Every chain terminates definitively: at an always-visible `trx_id == 1` version,
at `undo_ptr == 0`, or at a `kInsert` record.

The predicate is the only consumer of `Tuple::deleted`.

### 4.4 Where it is applied

Every SELECT-class read goes through a compiled step chain, so the choke
point is **`ChainRunner::AcceptTupleAt()`** (`src/exec/step_vm.cpp`) — one
call site, reached by the chain walk, the btree descent, the probe memo,
Waystone replay and the Cabin resolve alike. That makes
`waystone-concpets.md` §2 (the replay contract), step 3 — "MVCC visibility is applied exactly as
it would be on the authoritative path" — true **by construction** rather than
by discipline.

`HandleUpdate` and `HandleDelete` keep a call of their own, because neither
compiles to a chain. Both reach the same `txn::Classify`, never a second
predicate.

**The predicate is split in two, and the split is not a style choice.**
Stepping back an undo record is a page fetch, and `parser-v2.md` I15's R1
forbids one while a page-frame span is live — which is exactly the state
`AcceptTupleAt` decodes in. So `Classify()` answers with no fetch (safe
under the span), and `ResolveThroughUndo()` walks after the span is
released, over a copy of the tuple taken while it was still held. The copy
is a fixed number of bytes because invariant 13 makes a row's size a schema
constant, and it is taken **only** when the writer is invisible — a visible
writer costs no copy at all: a bootstrap row or the view's own writer one
comparison, a writer below the floor one atomic load, and a writer above it
one latched window lookup. `Classify()` is not `constexpr` for that last
reason; it fetches no page, which is the property the span rule needs.

**A chain runner asks the window once per writer, not once per row**
(CA, `instructions/v3.4.0/workorder-ca-background-advisory-optimizer.md`
§7). `AcceptTupleAt` classifies through a `txn::VisibilityMemo`, four
writers' answers held per runner for its one `snapshot_`. That is sound
because a view's answer for a writer never changes in the direction a
memo could get wrong: a commit after the mint lands above the snapshot,
an aborted writer has no entry, and the floor passes an entry above a
registered snapshot only once no view needs it. For an unregistered view
the live answer can move from false to true, and the frozen first answer
is then the one the snapshot is entitled to. Both `Classify` forms share
one body (`ClassifyFor`), so the memoized walk and the live
`HandleUpdate`/`HandleDelete` call cannot drift apart. Before the memo, a
walk over rows of writers above a pinned floor asked the instance's window
once a row.

**A lookup takes no latch** (`txn/commit_window.hpp`). Commits and reclaim
passes write the window one at a time, under its latch; a commit fills an
empty slot, its id stored last, and a pass fills another table and names it
together with the floor it raises, between two steps of a version a reader
checks before and after. So a reader sees the window and the floor of one
state, and a commit it is owed - one at or below its snapshot, or one whose
writer it saw retire - was entered before what told the reader of it. A
lookup that changes ran across sixteen times over asks under the latch.

`heap::ChainVisit` remains a purely physical walk. Visibility belongs to its
callback: that keeps `storage/` free of a dependency on `txn/`, and keeps
`ChainVisit` usable by the catalog, which must not filter; no user relation is
a chain (`heap-and-tuple.md` §3.1b).

## 5. Write conflicts — first-updater-wins

A conflict is detected from the tuple header alone, and the Keystone lock byte
stays unused — **the lock family holds no bit on the page** (AO-R3: no
persisted lock bit, no page bit, no superblock field; a crash releases every
lock because the loser is rolled back at mount). **The lock table is a
second source** (AO-S6c-b): a transaction may hold a *unit* rather than a
row - a range declared by a predicate-covering write (AO-0 item 14) - and a
row's header inside it names its last writer, not the holder. **A fourth
unit, `kIndexKey`, names one value of one unique index** (BX,
`index.md` §10.2): taken `X` by a writer of that value from its check to
its append, outside the relation-range-tuple nesting, and overlapping
no fence and no tuple. **The slice unit is deleted since CP-S2a** (CP-Q3
(a), `raft-marks-2026-11-08.md` §1): its one consumer was a positioned
reader's `IS` for a mover to wait on, and no mover exists; the units are
relation, range, tuple, index key and advisory. **`kAdvisory` is a key an
application names**, a class (`int32`) and an id (`int64`), every bit of both
its identity: under no relation, met by no fence, and no write whatever its
mode (`TXN-AC-001`); `LOCK ADVISORY` asks for one (§5a). A borrow the
lock table refuses is a conflict of its own, reported in the same shape and
naming the **holder**. Where a dispatcher has no lock table the header is
all there is. **Detection is followed by a wait, not a refusal** (M2,
AO-S3): a writer meeting an undecided holder waits for its decide, on
whichever core the holder runs since AX-S1 made the in-flight
test the instance's - where the refused ask handed back a slot the wait
is on that slot, flipped at the holder's release and kicked across
(AX-S2b). A refusal on the ask's own key is registered there, and one the
lock table's verify finds in another unit - a declared range met by a
row's `U` or `X`, a row under a range fence - is registered on the unit that
refused it (AY-S2). A holder that slot names is waited for **even once it
has decided and not yet released** (AY-S3, B6): a decide retires before it
releases, and a first encounter inside that window parks until the release
rather than being refused (a repeatable-read waiter on the row's own writer
still is, by the guard that refuses it in flight). Where no slot comes back - a dispatcher with no lock
table, a holder only the header names, an assertion's group - it is woken
by a poll rather than a kick (`docs/inflight/known-gaps.md`, Locks). A
transaction holding rows may wait because a wait-for graph in
the instance's lock table refuses the waiter whose registration would close
a cycle, naming deadlock (AO-S4a on one core, AO-S4b across cores), and a wait
that reaches the fault net is logged as the defect it is (AO-R8). **Behind a
relation-`X` build the net measures the holder's silence, not the wait's
length**: `CREATE INDEX`, `REINDEX INDEX`, `CREATE ASSERTION` and
`CREATE TRANSITION` register their transaction in the lock table's
`HolderProgress` (`txn/holder_progress.hpp`) before they ask for the `X`,
and advance it per leaf and per row of their walk; a relation waiter whose
net expires restarts the statement's one bound when its holder advanced
since it last looked. **A yielding build advances only while its core
runs it** (A1 stage 2, `sched.md` §3): all four give their core back
every `exec::SlicePolicy::pages_per_slice` relation leaves where the
statement can park, and between two slices the holder is silent while the
other statements of its core run. It advances again at each resume
(`BuildRun::Execute`), so only a gap longer than the net - a co-located
statement that does not yield, or a long run queue - counts against its
waiters as silence does. Several builds on one core may each hold a
registration at once, one per relation. The registration is the statement's: in autocommit
it is withdrawn after the decide releases the `X`, and a `CREATE INDEX`
inside an explicit transaction withdraws it at the statement's end, so the
open transaction after it is a silent holder like any other. A build longer
than the net therefore keeps its waiters until its decide, as
`assertion.md` §8.1a and `index.md` §10 promise them, and a build that
stops advancing - or any holder that registered nothing - ends them at the
net as before. The build's tail after its last row (the catalog write and
the decide) reports nothing and must fit inside one net. **`ALTER TABLE
... RENAME TO` and `RENAME COLUMN` register and never advance** (`alter.md`
AL4a): they take the build's holder (`DdlBuildLock`) and walk nothing, so
their waiters' net is the plain 1 s one, and a rename's whole hold - AL4's
check, the catalog write and `AwaitDdlDurability` before the reply - must
fit inside one net.
For writer `T`
with read view `V` over the *current* header `trx_id` (`cur`):

| `cur` | Verdict |
|---|---|
| `kAlwaysVisibleTrxId` | proceed — pre-existing or bootstrap-stamped row |
| `T` itself | proceed — my own earlier write; the new undo record links to the old one, so rollback unwinds both and lands on the original |
| visible to `V` | proceed — `cur` committed before my read view, so I am the first updater since it |
| otherwise | **conflict** — `cur` is either still in flight, or committed after my read view |

Under `REPEATABLE READ` this is exactly first-updater-wins. Under `READ
COMMITTED` the last arm can still fire in the narrow window between a statement's
snapshot and its claim. **In autocommit a session's first
`kClaimFirstAfterLosses` (4) such losses in a row are refused, retryably,
and the next, if the statement has written nothing, is run again once,
claiming the row first; inside an explicit `READ COMMITTED` transaction a
statement that has written nothing is run again at its first such loss**,
the transaction holding the row's claim already and not failed by it
(EN-S2 and EN-S4's remedy,
`instructions/v3.5.0/workorder-en-two-core-cells.md` §2.2, §7): a loser
that retries at once barges into the row, which at eight writers on one row
outran a lock-table handoff by more than a quarter, so the re-run is kept
for a session that is starving; the count is zeroed by a write that ends
well and by a re-run that claimed first. At the re-run its claim on the
row was granted and the row's writer has decided, so no lock is waited for;
**the re-run waits only for the snapshot ceiling to cover that writer's
commit** (CR-S1, `instructions/v3.6.0/workorder-cr-read-committed-rerun.md`):
another core's open commit marker can cap every mint below a commit already
acknowledged (BA-R1c, `instance_visibility.hpp`), and a view minted under it
could not see the commit the statement lost to, so the re-run would be
refused on the same row. The wait is under `commit_ceiling_wait`, counted in
`ceiling_waits`, ended by the marker's lift, and bounded by the statement's
fault net, past which the refusal is answered; it holds what the refused
attempt borrowed and asks no lock, so it draws no wait-for edge. Each re-run
is counted in `SHOW META`'s `contention_claim_first_reruns`. Then the re-run's scope takes that row's claim and only then mints the view it
runs under (`CommandDispatcher::BeginWrite`; an explicit transaction still
holds the claim and re-mints at its statement boundary), so the view sees
the newest committed version, no writer can commit a newer one before the
walk claims it again, and the WHERE and every `SET` are judged on that
version. One re-run that claimed first, not a loop: a second
committed-after-view refusal of the same statement - on a row it did not
claim first - is the answer, retryable; a re-run whose claim was refused,
the row held, did not claim first and gives the statement's one back, the
statement's fault net bounding them; and the refusal of a statement that
had written a row, and the synchronous path's, which cannot re-run, stand.
Before EN the refusal was every answer, and two cores bumping one row could
leave one of them losing 200 retries running (`SetExprTwoCoreRigTest`). A locking read's claim meets
the same arm ("A locking read", below).

**Which version selects a row** (F4, the operator's ruling `$!a` of
2026-11-15, `instructions/v3.4.0/raft-marks-2026-11-15.md` §1;
`WriteWalk::Qualify`). The table above decides a row an `UPDATE` or a
`DELETE` wants, and the WHERE decides which rows it wants. A row whose
writer the statement's view can see is judged on the page's version, which
is the snapshot's. A row whose current writer it cannot see is judged on
the page's version first: a match goes to the table, which waits on or
refuses that writer. A miss goes on as this table says:

| The current writer, `cur` | The page's version fails the WHERE |
|---|---|
| undecided, at either level | the snapshot's version is resolved through the undo chain and tested; a match goes to the table above - so the statement waits for `cur`'s decide - and a miss or no visible version skips the row |
| committed after the view, `REPEATABLE READ` | the same: a snapshot match is refused first-updater-wins - the row the statement's state says matches has a newer version |
| committed after the view, `READ COMMITTED` | skipped - the page's version is the newest committed state and fails the WHERE, which is the answer PostgreSQL's re-check of the newest version gives |
| this transaction | skipped - the statement's own write, which an autocommit view (owned by nobody) cannot see as its own |

Before the ruling every such miss was skipped, so a holder's rollback left a
committed write that had missed a row matching in every committed state.
The undo chain is read under the walk's leaf hold: the bytes are already
copied out, and the undo page is taken shared after the leaf, the order
the walk's own `AppendUndo` takes it in. A version reached through undo is
never written - `Claim` refuses one the conflict check would admit,
`Corruption`, a state no view allows.

**The collection pass** (a WHERE holding a subquery: an `UPDATE`, a
`DELETE` and a locking read alike) judges a row by this table, and the walk
that claims does not evaluate the WHERE again - its subquery would read the
statement's own writes. So the pass also answers for the version the claim
can be granted over `[quiet-wrong]`: where the page's version matched and
its writer is one the view cannot see, the snapshot's version is resolved
and tested too, and the row is collected with that answer
(`WalkCursor::targets`). The claiming walk skips a row whose snapshot
version did not match once the page's version is one the view sees: the
writer rolled back, and what it uncovered is that version. Without it such
a row, matching in no committed state, was written, deleted or returned.

Two residues, each a retryable refusal where a skip was owed, never a
wrong answer. First, a writer `IsInFlight` reads as undecided that commits
before `Claim` asks is refused as committed-after-the-view. Second, since
the claiming walk does not test the WHERE of a collected row again, if
the holder commits between the collection pass and the write walk's claim -
a wait for it included - `READ COMMITTED` refuses the row instead of
skipping it. That is the usual outcome for a statement that has written
rows and parks on the holder, which then commits. A statement that has
written nothing is re-run whole and skips the row.

**Five modes since CP-S2b** (CP-Q2 (a), `raft-marks-2026-11-08.md` §1;
`instructions/v3.4.0/workorder-cp-lock-model-exploration.md` §8.3): `IS`,
`IX`, `S`, `U`, `X`. **`U` is a version claim**: its holder may write a
new version of the row - or of every row of its window - under the same
key and nothing else; the row keeps its existence and its key whichever
way the holder decides. **`X` is an existence claim**: a placement, a
delete-mark, a retire. `UPDATE` asks `U` on its tuple or its declared
window, and so do `ON CONFLICT ... DO UPDATE`'s update arm on the row a
unique arbiter found and a locking read on each row it returns (below); `DELETE` asks `X` on its tuple and its window; every
`INSERT` asks `X` on its key, `ON CONFLICT DO UPDATE` on the tuple key
included, whose up-front unit covers an insert. `U` admits a foreign key's
share `S` and refuses `U` and `X`; `U` covers `S` and `IS`, `X` covers
`U`; `S` does not cover `U`, so a child writer that then updates its parent
holds two records, and one that then deletes it three - one cap slot more
than before `U`. **The rule for a verb not yet written** `[quiet-wrong]`: a
write that may end a row's existence or re-bind its key asks `X`, whatever
the verb is called; placed under `U` it would pass every key share.
**The class of deadlocks `U` adds** (CP-Q10 (a), accepted `[loud]`): a
parent updater granted `U` over a child writer's share, that then waits on
that child writer for any reason - a `DELETE` of the same row, a write of
another row the child wrote, a per-row statement parking mid-walk -
deadlocks with it if the child writer then writes the parent row; one of
the two is refused retryably naming deadlock, where before CP-S2b the updater
waited at the parent row first, holding nothing there, and the child's
write proceeded. It replaces the commoner pair it removes, two child
writers that each update their parent (`foreign-keys.md` §2c), and is
PostgreSQL's shape too (`FOR NO KEY UPDATE` over `FOR KEY SHARE`).

**A key-window write waits before it walks** (AO-S6c-c, the operator's mark
of 2026-09-08). A write whose predicate covers a key window declares that
window and borrows it **before it walks** (AO-0 item 14). If the unit is
held, the statement waits having written nothing, and an autocommit re-run
mints a fresh read view and proceeds - for that shape closer to
PostgreSQL's `READ COMMITTED` than to the verdict table above.

**The widest case is a write with no `WHERE` at all**, and it is worth
naming because it is the commonest bulk shape: it declares **the whole id
space** and borrows it in `U` for an `UPDATE`, `X` for a `DELETE`
(CP-S2b). So `UPDATE t SET v = 1` waits for any transaction holding a key
of `t` in `U` or `X` - a foreign key's share on a row of `t` it passes -
and once granted blocks every other writer of `t` for the length of its
walk while admitting a key share on any row. That is a table-level
serialization point where the per-row path had none, and such a statement
can join a deadlock cycle where before it could not. It is the price of the
guarantee the declaration buys — the statement's whole walk sees one state —
and it is paid only by writes that name no key window.

**The unit it declares is a range, `[0, kIdSpaceEnd)`, not the relation**
(AO-S6e-b). The relation unit is the relation as an **object** - what DDL
claims and a positioned reader's `IS` names; a write's claim is over
**keys**, so it does not meet a reader's `IS`. Against writers the overlap
scan finds every key of `t`, and a concurrent DDL still meets the `IX`
taken above the range. Consequences: a transaction holding a bare `IX` and
no key does not conflict with it; and the relation's fence counter is
raised for the write's length, for a `U` window as for an `X` one, so every writer of the relation - the
declaring transaction's own later single-row writes included - pays the
all-partition probe AO-R3's counter gates.

Three things bound it, and none of them is a re-read loop. An **explicit
transaction** keeps its read view across the re-run, so `REPEATABLE READ`
reaches the verdict above exactly as before. A predicate that names **no tuple key
window** — `WHERE name = 'x'` — declares nothing, takes the per-row path,
and can still park mid-walk with rows already written, where the table
above is what decides. **A list of tuple keys names no window either**
(`parser-v2.md` I10): `WHERE id IN (1, 7, 42)` declares nothing and takes
a row unit per row it writes, in key order, whether its rows are found by
the walk or - since CU-S3 - by one descent per value, and it parks at a
held value with the values below it written, as the walk parks at a held
row. A bound on the tuple key beside
the list (`id IN (1, 7, 42) AND id < 100`) declares its window as it does
beside anything else, and the descents write under it (CU-S3b). **A
unique key named whole names no window either** (DR-S3a, `parser-v2.md`
I10): `WHERE a = 1 AND b = 2` over a unique index on `(a, b)` - a primary
key's or any other - declares nothing and takes a row unit per row it
writes, the rows found by one descent per tuple key the key's run names,
in ascending tuple key order, and it parks at a held row as the list
does. A bound on the tuple key beside it declares its window, as beside
the list. **An index the `WHERE` enters names no window either** (DU,
`index.md` §9a): `WHERE owner = 7` over an index on `owner` declares
nothing and takes a row unit per row it writes, in ascending tuple key
order, the rows found by one descent per tuple key the index names. The
units are the walk's - the same row function asks them, of a row that has
qualified - and a row the index named and the `WHERE` declined takes none.
An `OR` read by its branches' structures (PLAN-AD-001) is the same.
**A window bounds what its statement reads as well as what it declares**,
unless a plan's pin leaves its arm out (`parser-v2.md` I12): a btree's
walk visits the window's leaves and no others, and a heap's rows in the
window are read through its Keystone index, under the same declaration
and with no row unit. **One wait differs**: a version whose
writer the statement's view cannot see, put on the page after the
statement's collection passed its entry, is not met, where a walk that
reached it would wait on that writer or be refused - a wait forgone, and
under `READ COMMITTED` the row a re-run after it would have written. Both
are answers the level allows: under the statement's own view the row does
not match. **On a heap the keyed arms ask their units in key order** and
the walk in page order (DU-Q7). And the wait is the ordinary one: it ends
at the
holder's decide, it is an edge in the wait-for graph, and it is refused
rather than entered where it would close a cycle.

**A walk and a key loop also stop where no row is held** (DT, `sched.md`
§3): every slice of leaves or descents the statement gives its core back
through the same park - its transaction, its snapshot and its place kept
on the session - and is resumed after one yield, whether or not it has
written. It waits for nobody there and is no edge in the wait-for graph.
**Before each such pause the transaction asks the relation's `IX`**, by
the ask a row's claim makes: a write that declared a unit or claimed a
row holds it already, and one that has claimed nothing takes it there
and holds it to its decide, so no relation-`X` DDL runs while the
statement is away and the resume, which binds the relation again by
name, binds the one it stopped in.

**What `REPEATABLE READ` waits for** (AO-S6d, AO-0 item 17, the operator's
ruling of 2026-09-09). The question is asked per wait rather than per
level: **can the re-run answer differently once this holder decides?**

- **No, where the blocker wrote the row's current version.** A commit makes
  that version invisible to a view minted at `BEGIN` for the rest of the
  transaction, so the re-run is refused on the ground it was refused on the
  first time and the wait could only ever pay off on the abort arm. The
  level stays excluded, which is what it always was.
- **Yes, where the blocker holds a coarser unit over the key and has
  written no version of it** - the fence of the paragraphs above. Its
  commit changes what this view admits only for rows it wrote, and the row
  in hand was written by somebody the view has already judged.
- **Yes, for an `INSERT`,** whatever the blocker is. An insert's verdict is
  not a function of the waiter's read view at all: a caller-named key's
  uniqueness is proved by a physical descent onto the one page that may
  hold it, and an issued key comes from the relation's own sequence. So the
  wait ends in a row written or in `AlreadyExists` for a key the holder
  committed - a named key waits on an undecided insert of the
  same key and is placed if it rolls back (BD-R5, BD-Q9 (a)), and on an
  undecided delete of it and is placed if that commits (§3.6a IO-4) - and
  `AlreadyExists` is not retryable, which is the honest answer.
- **Yes, for the foreign-key forward check.** Its `check_view` is minted
  at the check rather than at `BEGIN` — a constraint reads latest state
  (`foreign-keys.md` §4, which is where that rule lives; §4.4 below is
  where a view is *applied*, not where this one is minted) — so the level
  does not enter: the holder's commit makes the
  parent visible to the re-run, and its abort makes the answer a terminal
  `FkViolation` instead of a retryable conflict. **One wait, whichever
  core the holder is on**: the check asks the instance's
  lock table for the parent row and parks on the slot, which the holder's
  release flips and kicks across - a wake the `IsInFlight` poll does not
  have (AX-S2b's row wait is the same shape). The wait is a `DELETE`'s or
  an `INSERT`'s `X` to give; a parent `UPDATE`'s `U` admits the share, and
  the check reads a parent under an open `UPDATE` as present (CP-S2b,
  `foreign-keys.md` §2a).
- **No, where the site cannot tell.** A statement that declared a coarse
  unit and had it refused knows *who* refused it and not *what* they hold,
  so a holder that already wrote a row the walk will reach is
  indistinguishable from a fence that wrote nothing. The exclusion stands
  there rather than guessing.

A holder is free to write the row while the waiter is parked. The re-run
then meets a header naming a transaction that committed after the waiter's
view was minted and is refused first-updater-wins - the correct
`REPEATABLE READ` answer, reached after a wait rather than instead of one.
That is PostgreSQL's shape, and it is the intended one: what the wait buys
is the case where the holder never touches the row, which is every fence
declared over a window wider than what it wrote.

**A locking read** (DC, `instructions/v3.4.0/workorder-dc-select-for-update.md`;
the grammar and its refusals are `parser-v2.md` I11a). `SELECT ... FOR
UPDATE`, inside an explicit `READ WRITE` transaction, returns the rows an
`UPDATE` with the same `WHERE` would write, each under the claim that
`UPDATE` would take, held until the transaction decides. It writes nothing
and logs nothing; until the decide another transaction's `UPDATE`, `DELETE`
or locking read of a returned row waits.

- **It is the write's row walk with no `SET` list** (`WriteWalk`; one copy
  of how a row is judged and claimed, DC-R3). The relation's `IX`, then
  `U` on each row's tuple unit - or, where the `WHERE` bounds the tuple
  key, the window declared in `U` before the walk, and with no `WHERE` the
  whole id space - exactly as the paragraphs above state for an `UPDATE`.
  It reaches rows as an `UPDATE` does: an equality or a list on the tuple
  key descends, a unique key named whole descends by its run (DR-S3a), a
  bound on the tuple key bounds the walk, an index the `WHERE` enters is
  read for its rows (DU), an `OR` whose every branch has a structure is read
  by each (PLAN-AD-001), and every other predicate walks the whole relation
  without yielding its core (`known-gaps.md`, Locks).
- **A window's first rows** (TMPL-AA-001-S1; `parser-v2.md` I11a). `ORDER
  BY <tuple key> LIMIT <n>` takes the point key where the `WHERE` pins one,
  else meets the tuple key's bound ascending and stops at its `n`th claim:
  a btree by its walk, a heap by its Keystone index, whose entries are read
  16 at first and then a run twice as long, each key offered by its descent
  once no index leaf is held (`WriteWalk::OfferWindowAscending`; `indexes =
  off` does not take it away, as it does not a key's descent) - but for an
  entry whose own slot holds no row for the statement's view, passed over at
  its page without one, unless it is the last a full run read, whose key may
  have entries past the run that only the descent answers for. It takes no
  other index arm. **It declares no window**: each row it claims is under its own row
  unit in `U`, so a row of the window past them, and an insert into the
  window, are not held off. A row it meets under an undecided writer's
  version parks it, and its re-run at the writer's decide judges that row
  again - gone after a committed delete, so it claims the next. A row an
  earlier run of the statement claimed before a park stays held to the
  decide, returned or not: the lock family releases nothing mid-transaction.
- **`U` under the spelling `FOR UPDATE`** (DC-Q1 (a), `[quiet-wrong]`). A
  foreign key child's share passes the claim, so a child `INSERT` naming a
  locked parent proceeds and commits, and the holder's later `DELETE` of
  that row asks `X` then and can be refused RESTRICT. **This is
  PostgreSQL's `FOR NO KEY UPDATE`, not its `FOR UPDATE`**: it serves the
  read-modify-write of a row, and does not keep children out of a parent.
- **Which version is returned** (DC-R1, `[quiet-wrong]`; DC-Q3 (a)). A row
  is returned only under a held claim and only as the version the claim
  admitted: the page's newest, written by this transaction or by one the
  statement's view sees - the verdict table above, unchanged - and never a
  version reached through undo. A row whose newest version matches the
  `WHERE` and is newer than the view is waited on or refused, never
  skipped. A held row is waited for as an `UPDATE` waits, and the statement
  - which wrote nothing - is run again whole: under a fresh view at `READ
  COMMITTED`, and at `REPEATABLE READ` only behind a holder that wrote no
  version of the row. **A version committed after the view is
  `TxnConflict`**: first-updater-wins at `REPEATABLE READ`, and at `READ
  COMMITTED` the window between the view and the claim once the
  statement's one claim-first re-run (§5, the conflict table) is spent.
  That refusal fails the transaction, as an `UPDATE`'s does,
  and the row's unit - borrowed before the verdict - stays held until the
  `ROLLBACK`; the client retries the transaction.
- **No row leaves before every row is claimed** (DC-R4): the claim pass
  ends, then each claimed key is read again by a shared descent, in key
  order, and rendered as a `SELECT`'s row is. So a re-run sends no row
  twice and every row of a reply was judged under one view. The re-read
  asks DC-R1 of the bytes about to leave - the row present, not
  delete-marked, its writer this transaction or one the view sees - and a
  row that fails it is `Corruption`, never a row.
- **Rows are claimed that are not returned**: every key of a declared
  window; a row an earlier run claimed that the re-run no longer matches; a
  row refused after its unit was granted. Nothing releases one before the
  decide; there is no unlock statement.
- **It dirties no page** (DC-Q9 (a)). The pass fetches its leaves for
  read: a shared pin is the page latch held shared, which excludes every
  writer of a tuple header, and the pass carries no suspension, so the
  writer `Qualify` read cannot change before `Claim`'s grant - `Claim`'s
  no-re-read argument, for a shared hold.
- **Which refusals fail the transaction** (DC-Q11 (a)). Once the claim
  pass begins, as the write whose claim it takes: a conflict, the lock cap
  (`ResourceExhausted`, `kLockCap`, at 65,536 units) and an error of a
  walk - the collection pass of a `WHERE` holding a subquery included - or
  of the emit. Before it nothing is held and nothing fails: the parse, the
  gates, the relation's resolve and the compile are refused as a
  `SELECT`'s are.
- **The gates**: `READ_ONLY_TRANSACTION` inside a `READ ONLY` transaction,
  unpoisoned and counted (§1); `NotImplemented` in autocommit, where the
  claim would end with the statement (DC-Q7 (a)); the `readwrite` role.
- **Afterwards** the transaction holds the relation's `IX` and its units or
  its window until it commits, rolls back or meets the lifetime ceiling
  (§1); nothing of a claim is persisted. Its own `UPDATE` of a claimed row
  asks nothing new, `U` covering `U`; its `DELETE` asks `X`.

**What a read borrows, and what that borrow is for** (AO-S6e-b; AR2 §3's
`SELECT` row, AO-R12; **at the bind since AT-S1**, AT-R1). A statement
declares **every relation it binds** — `IS` on the relation, asked by the
compiler between the name and the schema, for the `FROM`, every `JOIN`,
every subquery block, and a write's own relation — **and nothing finer**
(CP-S2a, CP-Q3 (a)). No read declares a position: nothing in this engine
moves a key between units (`heap-and-tuple.md` §7.1), and the one operation
that waits for a reader, DDL's relation `X`, meets it at the relation entry
by the intention rule. Until CP-S2a the outermost walk also declared `IS`
on the slice it had reached, moved at every page boundary (AR2-R14, E12),
a position for a mover to wait on, read by nothing; a mover re-adds a
position unit when one exists. E12's unit was un-ratified on that ground on 2026-11-08, and
E12's reason - a move must wait for a positioned reader - was not. The
scope is **the statement**, not the transaction, so two `SELECT`s in one
transaction declare twice and hold nothing between them. Every step of a
statement runs under the session's borrow. **A locking read is not this
read**: it claims as a write does (above), so what follows - never refused,
never waiting, always a sink - is said of a `SELECT` without the clause.

- **It is a declaration, never a permission.** Visibility is the snapshot's
  and nothing here changes it. A borrow the table refuses leaves the reader
  holding nothing and reading on: a read is never refused and never waits
  for a borrow, because it needs none to be correct - no page of a
  dropped relation is freed while a statement that could have bound it
  runs (the statement epoch, `drop-table.md` DT1) and its oid is never
  reissued (DT2),
  every catalog row is an MVCC version the reader's view filters, and no
  DDL moves data a reader can bind (`alter.md`) - `PURGE DROPPED COLUMNS`
  rewrites only a dropped column's bytes, and only once no statement whose
  schema word predates the drop still runs (the statement epoch, AL11) -
  so a plan compiled while a DDL's `X` stood reads a snapshot-consistent
  past. **What the bind-time ask therefore
  gives is one-directional**: a reader that was *granted* the `IS` is not
  overtaken - no DDL takes the `X` until the statement ends - and a reader
  *refused* it is right for the three reasons above, not for the lock's
  (`read_borrow.hpp`; `workorder-at-m3-uniformity.md` AT-7 item 10). It is
  also what keeps a reader out of the wait-for graph: a reader never waits,
  so it is always a sink, and a chain that reaches one ends there.
- **Its consumers are DDL's relation `X`** — `DROP TABLE` (`drop-table.md`
  DT7) in M2, since AT-S5e `CREATE INDEX`, `DROP INDEX` and a `CREATE
  ASSERTION`'s build (`ddl-transactional.md` §5e, §5f), and since the
  operator's ruling of 2026-10-21 `ALTER TABLE`'s two renames (`alter.md`
  AL4a), which wait for a positioned reader for its statement's length and
  for an open writer of the relation for its transaction's. A writer's relation
  `IX` refused by one of them parks on the table's own slot rather than on
  the holder's decide (`BorrowChain`), because the release flips it and
  kicks the waiter's core wherever the holder runs, and nothing kicks a
  poll of `IsInFlight`; an `INSERT` asks for that `IX` ahead
  of its assertion admission (`InsertParsed`, AT-0 item 13), so a build
  cannot slip between a writer's check and its row. AO-R12 meant the
  position for a *mover*; none exists (`heap-and-tuple.md` §7.1).
  **That `X` is refused by a writer's `IX` too**, so the drop waits for an
  open writer of the relation as well - transaction-length, since a write's
  borrow is the transaction's. A drop **inside a transaction that holds
  rows** is therefore a waiter that holds something, which is the one waiter
  here that can close a cycle: it registers a `waiter -> holder` edge and is
  refused naming deadlock where the registration would close one. An
  autocommit drop registers none - its transaction is unwound before the
  park, so it holds nothing - and a reader never waits, so a chain that
  reaches one ends there. The wait itself is on the table's **slot** rather
  than on the holder's decide, because a read borrow's holder is no
  transaction - its id is a read holder's (`read_borrow.hpp`), which no
  in-flight table publishes - and the slot is flipped by whichever core
  releases and carried across by AU-S2's kick.
- **The fence rule: an interval unit held in any non-intention mode - `S`,
  `U` or `X` - is a fence, and an intention mode on an interval unit
  neither fences nor is fenced** (AO-0 item 27; one predicate,
  `IsIntention`, at the counter's raise and lower and at both scans' skips
  since CP-S2b). The relation's fence counter counts the fences, the tuple
  probe reads them, and the compatibility table says what each admits: a
  tuple `S` under an `UPDATE`'s window is admitted, a tuple `U` or `X`
  under a `U` or `X` window refused. A `DELETE FROM t WHERE id < 50` changes no
  key's assignment - it writes row versions, which MVCC already answers a
  concurrent reader from its snapshot - so no read's declaration stops it,
  and since CP-S2a no read declares anything finer than the relation, so
  the intention half of the rule has no live instance and stands as a
  table property (`lock_table.hpp`, `ConflictingOverlap`). What stops a
  write inside a fence is every unit that is not an intention: a tuple `U`
  or `X`, another fence.
- **The holder is not a transaction.** An autocommit `SELECT` has no
  transaction, so a read borrow holds under an id from a space of its own
  (bit 63, which no 48-bit trx id reaches, `read_borrow.hpp`'s
  `ReadHolderId`). The dispatcher is the one minter; bit 62 is set by
  nothing.
  A refusal naming one says "a positioned reader".
- **Every bound relation holds `IS`, and nothing declares a position**
  (CP-S2a): a nested step's walk, a point, index or Cabin read, a write and
  the outermost walk alike hold the relation `IS` their bind declared and
  nothing finer. **The foreign-key checks are helpers beside
  the executor, not steps** (`fk_check.hpp`: "`exec::Compile()` is
  SELECT-only"), so neither passes the compiler seam AT-S1 threaded: the
  forward check takes the parent relation's `IS` and the parent row's `S`
  itself, before it descends (D9(a), AY-S5, `foreign-keys.md`); a
  `DELETE`'s reverse walk over the children takes no borrow, under the
  parent row's `X`, and its wait on a child row's undecided writer is a
  probe in `U` on that row (CP-S2b), refused by the writer's `U` or `X`
  and parked on its wake.

**The table itself, and what serializes it** — the declared-shared row
`rules.md` §3 points here for (moved at AO-S8):

> The **lock table** is the lock family's partitioned table, **one for the
> instance** — built by the `Expeditor` for every core count, borrowed by
> every core's transaction manager, and taken by every dispatcher. It is
> 64 partitions at every core count (BP-S6, BP-Q15 (a)) keyed by
> `(rel_oid, unit kind, lo)`, so a
> relation's entry and its tuples hash apart. Each partition carries a
> `base/latch.hpp` latch, **null at `cores = 1`**. One thing is read
> *without* that latch and it is not a field of the entry: a **striped
> fence counter per relation** - interval units held in any non-intention
> mode, `S`, `U` or `X` - an atomic array beside the
> partitions, which is what lets a writer ask "is any fence over this
> relation" without scanning. An entry's holders and waiters are vectors
> and are read under the latch. A partition finds an entry by its key's
> bucket, so a bulk transaction's thousands of units lengthen no other
> session's ask or release; only a fence's scan reads every entry.
>
> **The order.** A partition latch is taken with **no park under a page
> latch** — AR2-R2's intent, *"so a lock wait, which may park, can never
> park a latched page"*, as BB-R4 amended it on 2026-10-06 from "with no
> page latch held" (`instructions/v3.0.0/workorder-bb-issue-under-the-leaf.md`).
> A partition latch *is* taken under a page latch: `UPDATE`'s and
> `DELETE`'s per-row tuple borrows run inside the walk's write hold of the
> page; an insert borrows before its descent, holding no page (BD-R6). What holds
> is that nothing parks there: a refused borrow comes back as a refusal
> and the park is `DispatchAsync`'s, once every hold is released. In
> BB-R4's order - **a user relation page, a `sys.tables` chain page, a
> partition latch, the WAL stream latch** (`page.md` §6) - nothing holding
> a partition latch asks for any page latch; BB-S1's census (the work
> order's §6) is the proof. Also: with no other partition latch held (one
> partition per operation), never under the WAL latch or the window latch,
> and **released before any park** — a statement parks on a decide, and a
> partition held across that park would be held against the very core
> that would end it.
>
> **Stated, not enforced** (`rules.md` §3: "a stated order that nothing
> checks is a comment"): `lock_table.hpp` says only the second of the four
> is structurally true; no suspend audit checks the fourth. It holds
> because every guard in `src/txn/lock_table.cpp` is function-scoped and
> the file contains no `co_await`.
>
> **Whom a release wakes** (`lock_wake`, TXN-AA-001-S2, Q2 (a);
> `lock_table.hpp`'s `LockWakePolicy`). A registration is a wake, never
> a queue position, and a wake is never a grant: a woken waiter asks
> again, and an ask that meets a holder is refused whoever waited first.
> Under **`every`** a release flips every registration on
> the unit. Under **`first`**, the default, it flips, in registration order, each
> waiter the unit could admit - compatible with every holder but its own
> transaction and with every waiter already woken whose re-run has not
> yet asked - so of `n` writers parked on one row one re-runs, not `n`.
> A woken waiter keeps its registration while its statement runs again
> (the dispatcher's `CarryWake`): refused again on the same unit, it is
> re-armed in place under the latch that saw the refusing holder; ended
> any other way - granted, refused on another unit, the fault net, a
> deadlock victim, a cancel - its registration is dropped, and the drop
> selects again, so the wake passes on. A frame destroyed mid-wait (a
> closed session) gives its registration back (`WakeHold`), and a
> registration whose slot only the table still holds is erased at the
> next selection rather than keeping a claim. A waiter left unflipped is
> held off by a holder, whose release selects again, or by a woken
> waiter's claim, whose end selects again: no wake is lost, and no waiter
> is held behind one it does not conflict with. **A waiter left unflipped
> keeps its wait-for edge on the transaction it waits behind now**: a grant
> or a release names that holder in the waiter's slot, and the waiter draws
> its edge again at its next poll (`FollowBlocker`), so a cycle a handover
> closes is refused by whichever waiter draws last, not left to the fault
> net. A holder that gives the unit back before its decide is named no
> longer, so a waiter held off by a claim alone keeps no edge to it. The
> setting is read at
> mount; whether its default moves is the operator's, on a C02 reading
> (TXN-AA-001-Q5).
>
> Nothing of it is persisted (AO-R3): no WAL record type, no page bit, no
> superblock field. A crash releases every lock because the loser is rolled
> back at mount.

The engine reports `StatusCode::kTxnConflict`, which maps to the
wire contract `wire::ErrorCategory::kTxnConflict` with **`retryable = 1`**
(`protocol.md` §11: "financial client libraries build retry loops on this bit, so
it is part of the compatibility surface"). On the text surface the spelling
is machine-parsable and keeps the `ERR ` prefix that drives the dispatcher's
Warn-vs-Debug logging:

```
ERR TXN_CONFLICT retryable=1 row id=42 was written by transaction 118
ERR TXN_CONFLICT retryable=1 row id=42 is held by transaction 118
ERR TXN_CONFLICT retryable=1 rows id=[42, 51) are held by transaction 118
```

The second and third are the lock's (AO-S6c-b, AO-S6c-c) and name the
holder; the third is a declared unit, and it says a window rather than a row
because the key that conflicted may be any of them.

**One refusal in this family is not retryable and is not a conflict**: a
transaction that reaches `max_locks_per_txn` is refused `ResourceExhausted`
carrying `wire::ResourceDetail::kLockCap` (AO-R10, AO-S6c-c). The cap is
65,536 per transaction across cores - one `Transaction` per transaction. A retry meets
the same cap, so the bit is 0 and the client's fix is a shorter transaction
rather than a later one.

A conflict inside an explicit transaction puts the session in `failed-txn`; in
autocommit it aborts immediately.

## 5a. An advisory lock

`LOCK ADVISORY <class>, <id> [SHARED | EXCLUSIVE] [WAIT <n> MS | IF AVAILABLE]`
takes a key an application names (`kAdvisory`, §5), `EXCLUSIVE` by default, for
the session's transaction. **Nothing the engine stores is protected by it**: a write made
without the lock is not refused. The engine keeps one promise, that two
transactions never hold one key in modes that conflict (`SHARED` is the table's
`S`, `EXCLUSIVE` its `X`).

- `<class>` is an `int32` and `<id>` an `int64`, each a literal with its sign or a
  bound `?`; a value outside its type is `OutOfRange` at its byte.
- **It is held to the transaction's decide** and is given back by nothing else: a
  failed transaction keeps it until its `ROLLBACK`, or the server's own at the
  lifetime ceiling (§1), and `UNLOCK ADVISORY` is refused `NotImplemented`. An
  ask the transaction already covers is granted and holds nothing more.
- **Answers**: `LOCK ADVISORY`, one row affected, for a grant;
  `LOCK ADVISORY BUSY`, none, where `IF AVAILABLE` meets a holder, which fails
  nothing and never parks for the key. `max_locks_per_txn` reached is
  `ResourceExhausted` (`kLockCap`) and fails the transaction.
- **Any other ask waits for the holder**, and four things end the wait
  (`CommandDispatcher::AwaitAdvisoryLock`): the holder's release, after which the
  statement asks again; **its own bound** - `WAIT <n> MS`, `n` in
  `[1, txn_lifetime_ceiling_ms]` and refused at its byte outside it, else the
  setting `advisory_lock_wait_ms` (1,000) - one deadline for every ask of the
  statement, `TxnConflict` naming the key and the bound; a cycle, refused at once,
  `TxnConflict` naming deadlock; and a cancel, `CANCELLED`, the statement
  ceiling's and a closed connection's included. The last three fail the
  transaction. **The bound is not the fault net**: reaching it is an outcome, a
  `timeout` row in `sys.lock_waits`, and logs no defect. Nothing kicks a core at a
  deadline, so a wait can end up to one idle block (10 ms) past it. A synchronous
  `Dispatch` cannot park and answers a held key at once, naming the holder. A
  cycle through the second of several `SHARED` holders is seen when the first lets
  go, or at the bound: a waiter's edge names one holder.
- **The statement after a grant sees every commit an earlier holder made under
  the key** `[quiet-wrong]`. A holder publishes before it releases, so
  `CommitCeiling()` read after the grant is at or above each of those commits; a
  grant that adds a hold leaves it as the session's bound (§4), and the session's
  next statement waits until a snapshot covers it - for the longest commit then in
  progress, a sync or two. The grant's own reply waits for none, and neither does
  a further `LOCK ADVISORY` nor a `ROLLBACK`, which take no snapshot and leave
  the bound standing.
- **Under `REPEATABLE READ` the grant takes the transaction's view again**
  (`TransactionManager::RetakeView`) `[quiet-wrong]`: no later statement would,
  and `BEGIN`'s is older than the lock. A grant that adds a hold waits, before it
  is answered, until a snapshot covers the same bound, then takes the view in
  place; a cancel ends that wait and fails the transaction, the key held to its
  `ROLLBACK`, and neither `WAIT` nor `IF AVAILABLE` bounds it. The view is then the
  last such grant's, for the transaction's life. **An ask that would add a hold
  once a statement was handed the view is refused** `InvalidArgument`, judged
  before the ask and failing nothing: the transaction would read under two views.
  Handed the view is `Transaction::view_used`, set in `StartStatement`, which every
  read and write passes - one that then failed included - and in a Debug build
  each reader of the view asserts it. A statement that is handed no view
  (`DESCRIBE` while no DDL is open, `SET`, a covered or busy ask, a
  declaration or a rename, which runs outside the transaction over latest state)
  sets nothing.
- `sys.advisory_locks` shows who holds a key now and how many wait on it.
- **Refused with the transaction as it was**: a malformed statement; outside a
  transaction (`NotImplemented`); in a `READ ONLY` one (`READ_ONLY_TRANSACTION`);
  below `readwrite`; and under `REPEATABLE READ` after a read or write, above. A
  template's body does not admit it.
- It writes nothing: no log record, no page, and a transaction that only locked
  and read ends as one that wrote nothing (§1).

## 6. Rollback

`Abort` walks the transaction's trail **in reverse** and emits each compensation
as an ordinary logged page mutation — the shape `wal.md` §12-3 asks for, so that
recovery-driven rollback reuses this code path:

| Trail entry | Compensation | Record |
|---|---|---|
| insert | `RetireSlot` - the slot keyless; the key is free again (BD-R4, W12) | `SLOT_RETIRE` |
| overwrite | `OverwriteTuple(slot, image, prior_trx_id, prior_undo_ptr)` | `HEAP_OVERWRITE` |
| delete-mark | `ClearDeleteMark(slot, prior_trx_id, prior_undo_ptr)` | `HEAP_DELETE_UNMARK` |
| var-heap append | `varheap::PageRelease(slot)` — the value dies with the version that wrote it | `VARHEAP_RELEASE` |

On a btree each slot is the trail's, checked against the tuple key and re-found by
tuple key under the leaf's hold on a mismatch (§3.3's identity check). No rollback
clears a Waystone entry: a trail entry naming the retired slot is a miss at
its next replay, which verifies the Keystone id (`heap-and-tuple.md` §8 invariant 9). A rollback
leaves the insert's secondary index entries, which a reader verifies
against the base row (`index.md`). It hands on no value: what the transaction
superseded is a live version's again, and the values it owed
(`heap-and-tuple.md` §3.4a) go with it. A slot its compensation released is
noted for the next value of its length (§3.4c there).

Then `TXN_ABORT`, with no durability wait — a transaction whose abort record did
not survive is a transaction with no commit record, which recovery rolls back
anyway. Undo pages are not freed by rollback; §4.1's purge recycles them once
settled.

**A rollback whose compensation fails does not end its transaction.** The
walk goes on past the failure, so every row it can reach is compensated, and
then, with at least one row still carrying the writer's id:

1. **No `TXN_ABORT` is appended.** The next mount's analysis finds the id with
   no end record and takes it for a loser; its undo phase walks the
   transaction's chain whole, and each compensation is a no-op where the live
   walk already applied it (`recovery_undo.hpp`, "Crash-restartable, with no
   CLR"). **The exception is the unwind of a commit whose record was appended
   and whose sync failed**: where that record reached the device the mount
   finds a winner and keeps the rows, which is what `UNKNOWN_OUTCOME` says.
2. **The log is stopped**, as a failed log write stops it (`wal.md` §5.2): no
   later end record and no anchor becomes durable, so no committed transaction
   can stand on a slot or a key the partial walk gave back, and the mount's
   undo meets the pages as this walk left them. Every later write is refused
   until the instance is mounted again.
3. **The id stays active and in flight for the life of the process.** Every
   view reads its rows as an undecided writer's, the floor stays below it, and
   the transaction never commits. Its borrows are released.

The answer carries the failed compensation's code and says so: `rollback of
transaction <id> did not complete: its rows stay undecided and invisible to
every reader, the log is stopped, and the next mount settles them`. A
`ROLLBACK`, a statement's own abort in autocommit, a `CALL`'s and a failed
commit's all end this way; where the statement already had a failure to
report, that failure keeps its code and the unwind's is appended to its
message.

**`SLOT_RETIRE` and `VARHEAP_RELEASE` split their envelope's `txn_id` the
same way**: a rollback compensation carries the aborting transaction's id,
because analysis must see the rollback; a purge drain carries `kNoTxnId`,
because no transaction owns it.

**Failure atomicity is per transaction, not per statement.** An `UPDATE` that
fails on row 7 of 10 inside an explicit transaction leaves rows 1-6 written and
the session in `failed-txn`; the client must `ROLLBACK`, which undoes all six. In
autocommit the abort is automatic, so behaviour is statement-atomic there. This
deviates from SQL's statement atomicity, which needs savepoints or a
statement-level trail high-water mark — a non-goal that the trail's shape
supports additively.

**A commit that fails aborts, on both paths** (AO-S6d, AO-0 item 15). The
commit of an autocommit statement and the `COMMIT` of an explicit
transaction can both fail — the assertion entries could not be cleared, or
the commit record could not be written — and `TransactionManager::Commit`
fails only *before* it publishes, so the transaction is still active and
its trail intact. `Abort` is the operation defined for that state and both
paths now take it: the compensations run, the borrows and the transaction
are released, and the client's answer is the commit's own failure rather
than the unwind's. Reporting the failure without unwinding leaves a
transaction that is active for the life of the process — counted in flight
by every later snapshot, and, since every writer takes a borrow, holding
tenancies that make every later writer of its rows wait out the lock-wait
fault net.

A commit record that reached the platter under a failed sync is followed in
the log by the compensations and by `TXN_ABORT`, and analysis reads that as
aborted rather than as a winner (`wal.md` §12) — `kAborted` overwrites
`kWinner`, which `kLoser` may not do. **What that does not
cover is a crash inside the unwind**: `TXN_ABORT` is appended without a
durability wait, so a stream whose `TXN_COMMIT` bytes reached the device
while the compensations and the abort record did not replays the
transaction as a winner and redoes writes its client was told had failed.
**So such a commit is answered `UNKNOWN_OUTCOME retryable=0`, not the
device's error** (EL-S1, `instructions/v3.5.0/workorder-el-commit-outcome-and-at-most-once.md`):
every commit whose record was appended and whose durability the log then
refused - a `strict` commit synced on its own stack (`WalManager::Commit`),
a `strict` commit deferred to the writer's sync and a `group` commit parked
on it (`CommandDispatcher::CommitDurabilityRefusal`), autocommit or
explicit, DDL included. A `strict` one is still unwound for the run, its id
left undecided where the stopped log refused a compensation's record; a
`group` one was published at its append and stands for the run, where
another session may already have read it. What a restart makes of either
is unknown, which the code says. A `COMMIT` that
wrote nothing (§1, EQ) and whose wait is refused keeps the device's error:
its outcome is known. The engine does not record whether a failed flush
reached the device, so a record that never left the ring is answered
unknown too.

## 7. Catalog and DDL

DDL is transactional and durable, specified in
`docs/spec/ddl-transactional.md`:

- Every DDL statement — autocommit included — runs under a real transaction.
- Catalog rows a DDL statement writes carry the real transaction id, and
  catalog reads that serve a session's schema view are filtered through the
  same visibility predicate user reads use (which reads filter, and which
  deliberately do not, is `ddl-transactional.md`'s). Live rollback therefore
  needs no undo record: the rows are registered on the transaction's trail
  and retired by `Abort`'s ordinary compensation.
- Catalog writes log the ordinary record types (`wal.md` §11a). A crash
  loser's catalog writes carry undo records, appended inside the write
  points so they precede the row records in the log, and recovery's undo
  phase rolls them back. `SHOW META` prints `ddl_durable=1
  catalog_recovered=1`.
- `CREATE TABLE` is atomic, isolated and consistent; `DROP TABLE` is atomic
  and deliberately **not** isolated (`ddl-transactional.md` §5a).

What stays unlogged is named in `wal.md` §11a.

## 8. Recovery precedes service

Recovery runs at mount, once for the instance's one log (`wal.md` §12):
analysis, redo, high-water and undo, then a completion checkpoint, so a
crash loser's rows are rolled back before the database is served rather
than read as committed under §4.1's predicate. A stream that analysis found
losers in, recovered with no undo phase installed, refuses the mount: do
not attempt a partial recovery - half a recovery publishes uncommitted
writes, which is worse than none.

## 9. Open Decisions — do not assume

The open decisions of this subsystem are unrecorded here. Explicitly **not**
open, and out of scope: `SERIALIZABLE` (§1), savepoints and statement-level
rollback (§6). Lock-based waiting is built (§5).

**Write skew** is §1's. Not built, and not open here: a lower bound on an
assertion's group, a share-strength locking read (the lock table's `S`
would not serve one: it admits an `UPDATE`'s `U`), and a level
(`instructions/v3.6.0/workorder-ek-write-skew-outside-named-units.md` §7).

**A transaction commits or rolls back whole, and every other spelling is
refused** (operator, 2026-10-13). `COMMIT`, `ROLLBACK` and `ABORT` take one
optional `TRANSACTION` or `WORK` and nothing after it; `SAVEPOINT`,
`RELEASE`, `ROLLBACK TO ...` and `COMMIT AND CHAIN` are `Unsupported` with
the offending word's byte (`RefuseTxnEndTail`) - the standard's synonyms
`COMMIT AND NO CHAIN` and `ROLLBACK AND NO CHAIN` included, since the rule
admits no word after the noise word. **A refused rollback form
poisons an open transaction**: the client asked to undo part of its work,
and left open, a following `COMMIT` would make that work durable. A refused
`COMMIT` form leaves the transaction open with nothing committed.

## 10. Testing Requirements

All deterministic — injected clock, `MemoryPageDevice`, `MemoryLogDevice`, no
sockets (`rules.md` §4).

1. **Undo codec & addressing:** record round-trips; `undo_ptr` packing over the
   whole page-id range with upper-16-bits-zero asserted; `kNoUndoPtr` unreachable
   from any legal `(page, offset)`; append until `OutOfSpace`; a
   `kMaxUndoImageLen` image fits and `+1` does not; a self-referential link is
   `Corruption`, not a hang; and the `UNDO_WRITE` mapping round-trips through
   `EncodeUndoWrite`/`DecodeUndoWrite` byte-for-byte.
2. **Txn ids:** monotonic, never 1, never reissued across a simulated restart;
   a crash burns the block remainder; past `kMaxTxnId` is `OutOfRange`.
3. **Visibility (satisfies `wal.md` §16-5):** `kBootstrapXid` always visible; own
   writes visible; a commit above the snapshot LSN invisible; a live writer
   invisible whatever its id; below the floor visible whatever the window
   says; `undo_ptr == 0` with an invisible writer ⇒ no version; delete-mark by a
   visible deleter ⇒ no version; by an invisible deleter ⇒ prior version visible;
   a 3-version chain read from three read views yields three payloads; and
   garbage written into the tuple header's two free bytes changes nothing — the
   mechanized form of "no `xmax` anywhere".
4. **§16-5 end to end:** a delete-mark by a winner survives its commit; by a
   loser is cleared by undo; and the `UNDO_WRITE` records read **off the device**
   are decoded, an undo page image rebuilt from those records alone, and the
   reader fixture run over the rebuilt chain, asserted identical to the live page.
5. **RC vs RR:** two sessions on one dispatcher. RR — S1 snapshots, S2 commits an
   update, S1's second `SELECT` still sees the old value, and sees the new one
   only after `COMMIT`. RC — the same script, where the second `SELECT` sees the
   new value. Same pair for `DELETE`.
6. **Conflicts:** S1 and S2 both update one row ⇒ S2 gets `TXN_CONFLICT
   retryable=1` and enters `failed-txn`; after S1 rolls back, S2's retry
   succeeds. Same-transaction double update ⇒ no conflict, and `ROLLBACK`
   restores the *original*.
7. **Rollback:** restores bytes for `UPDATE`, clears the mark for `DELETE`,
   retires the slot for `INSERT`; a multi-row multi-statement transaction unwinds
   in reverse; the compensation records plus `TXN_ABORT` are read back off the
   device.
8. **Session state machine:** `failed-txn` admits only `ROLLBACK`/`ABORT`/`SYNC`/
   `STOP`/`PING`; two sessions over one dispatcher do not interfere; closing a
   connection with an open transaction rolls it back.
9. **Waystone equivalence:** the probe path and the scan path return identical
   bytes for the same tuple key under the same read view, across an unmodified row, an
   updated row read with an old view, a delete-marked row read with an old view,
   an entry cleared by `OnDelete`, and an entry corrupted to a wrong location.
