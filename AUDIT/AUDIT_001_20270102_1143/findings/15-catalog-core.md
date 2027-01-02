# 15-catalog-core

All claims are of worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`), by reading and grep
only. Nothing was built, run or measured; no scenario below was reproduced.

## Coverage

Every line of `slices/15-catalog-core.txt` was read: `include/kds/catalog/catalog.hpp:1-1782` and
`src/catalog/catalog.cpp:1-5118`. `docs/spec/catalog.md`, `ddl-transactional.md` and `namespace.md`
in full. Not read: nothing of the slice.

Outside the slice, whole: `catalog_cache.{hpp,cpp}`, `instance_words.hpp`, `storage/page_latch.hpp`,
`txn/row_compensation.cpp`. In part: `txn/manager.cpp`, `txn/recovery_undo.cpp`, `heap_chain.cpp`,
`heap_page.cpp`, `exec/cabin_ddl.cpp`, `exec/cabin_optimizer_exec.cpp`, `stats/cabin_optimizer.cpp`,
`device_page_store.cpp`, `server/command_dispatcher.cpp` (the Cabin, ALTER, DROP TABLE, CREATE
TABLE and DDL-scope routes), `docs/spec/alter.md`.

## Findings

### 15-1. `DROP CABIN` retires a row that another open transaction's rollback still has to compensate: `BEGIN; CREATE TABLE ... CABIN; DROP CABIN; ROLLBACK` stops the instance's log

Lens: risk
Severity: high
Confidence: high for the mechanism (every link read); not run
Where: `src/catalog/catalog.cpp:3996-4024` (`DropCabin`: matches on `cabin_id` alone, ignores the tuple, retires at `kBootstrapXid`); `src/server/command_dispatcher.cpp:8092` (a column Cabin goes straight to `RunCabinDdl`, no scope and no lock), `:10963-10968` (the create's Cabin row on the trail); `src/exec/cabin_ddl.cpp:274` (resolved with a null view); `src/txn/manager.cpp:521-548` and `:674-679`; `src/wal/stream.cpp:103`
Scenario (one session, no concurrency):
- `BEGIN; CREATE TABLE t (id int64, v varchar CABIN);` inserts a `sys.cabins` row and notes it on the rollback trail as an insert.
- `DROP CABIN ON t(v);` resolves `t` unfiltered, so the session's own uncommitted table is found. The row is retired outside the transaction; the trail entry stays.
- `ROLLBACK;` `Compensate` reads the trail's slot, which is dead, so the identity check does not match. The row locator is asked and cannot find a row that is gone. The compensation fails.
- `Abort` answers any failed compensation with `wal_->stream()->FailStop(...)`. The log is stopped for the whole instance: no core can commit a write until a restart. The transaction's own locks are released, its id stays in flight.
- The end need not be a typed `ROLLBACK`: the lifetime ceiling and a closed connection go through the same `Abort`.
- Because the drop resolves with a null view, a second session can issue the `DROP CABIN` against the first session's uncommitted table, with the same result at the first session's rollback.
- The next mount recovers: `recovery_undo.cpp:148-151` tolerates a dead slot for a `kInsert` record.
Checked:
- No `in_explicit_txn` test on the column-shape route; only the expression and predicate shapes enter `InDdlStatement` and take the relation `X`.
- `ddl-transactional.md:204` says `DROP CABIN` is not transactional; nothing says it may not meet a row on a trail.
- `tests/sim_loop_test.cpp:838` covers the rollback of a `CREATE TABLE` with a Cabin, without a `DROP CABIN` between. No test found with one.
- `known-gaps.md` KG-164 and KG-166 record that a column Cabin's DDL takes no relation lock, and name only a Cabin that outlives its column. Neither names this.
Proposal: in `Catalog::DropCabin`, read the tuple's stamp under the hold it already has. If the row's writer is in flight, or the row is delete-marked, retire nothing and answer `TxnConflict` (another transaction's) or `Unsupported` (the session's own). `DropIndex` already tests for a marked row (`catalog.cpp:4947-4957`). Trade-off: a user must end the transaction before dropping such a Cabin.

### 15-2. The Cabin controller's drop can retire a row an open `DROP TABLE` has delete-marked; its rollback then stops the log, and the next mount is refused

Lens: risk
Severity: high
Confidence: medium-high (every link read; needs `cabin_optimizer` on, which defaults to off, and a drop decision while the transaction is open)
Where: `src/catalog/catalog.cpp:3996-4024`, `:2813-2822`; `src/exec/cabin_optimizer_exec.cpp:467-476`; `src/stats/cabin_optimizer.cpp:418-431`, `:493-501`; `src/server/expeditor.cpp:2815`; `src/txn/recovery_undo.cpp:148-165`
Scenario:
- The controller is on and owns an automatic Cabin on `t.c`, in DECAYING. Session A runs `BEGIN; DROP TABLE t;`, which delete-marks the `sys.cabins` row with a delete-mark undo record.
- Before A ends, a controller tick finds the cooldown over and calls `DropCabin(cabin_id)`. It takes no lock and does not look at the mark, so the slot is retired.
- A rolls back, or the process crashes with A open. Live, the delete-mark compensation finds no row and the log stops as in 15-1.
- At the next mount the same record is undone. A dead slot is tolerated only for `kInsert`; for `kDeleteMark` the undo returns `Corruption "undo: row id ... is no longer at page ..."`. Each later mount meets the same record, so the volume does not open without a restore.
Checked:
- `DROP TABLE` tells the Cabin store to forget the sets (`command_dispatcher.cpp:9056`) but does not tell the controller; the only `NoteDropped` caller is the controller's own `ApplyDrop`.
- A budget-swap drop does not need the cooldown, so traffic on another table can trigger it.
- A user's `DROP CABIN` from another session mostly does not reach this: the table's name resolves as gone once retyped. A window remains between its name resolution and the retire, on two cores, since no lock is held.
- Not recorded in `known-gaps.md`, `bugs/`, `docs/pending/` or `docs/spec/`.
Proposal: 15-1's check closes both. For the controller, `TxnConflict` leaves the entry DECAYING and the next tick tries again. Trade-off: none found beyond one comparison per drop.

### 15-3. A refused duplicate name can deadlock two cores on page latches: `CheckNameFree` rescans `sys.objects` from its root while it holds a later page of the same chain

Lens: risk
Severity: high
Confidence: medium-high (the lock order is read in full; the interleaving was not run)
Where: `src/catalog/catalog.cpp:1852-1857` (the refusal calls `NamespaceSpelling` inside the walk's callback), `:2445-2457` (which scans from page 6), `:1546` (the unheld early call), `:1677-1691` (a create holding page 6 exclusive); `src/storage/heap/heap_chain.cpp:155-178` (the callback runs with its page held); `include/kds/storage/page_latch.hpp:157-160` (waits without end, no detector)
Scenario:
- `cores` is 2 or more and `sys.objects` has grown past its root page 6. A view `ns.v` exists, in a user namespace, its row on page P, not the root.
- Core 1 runs `CREATE TABLE ns.v (...)`. The dispatcher's early `EXISTS` test sees tables only (`FindTableOidByName`, `catalog.cpp:1759`), so the statement reaches `CreateTable`. Its early `CheckNameFree` holds no root latch. The walk stops on the view's row holding P shared, and builds its message: `NamespaceSpelling` asks for page 6 shared.
- Core 2, between those two steps, runs any DDL that holds page 6 exclusive across its check and write (`CREATE TABLE`, `CREATE VIEW`, `CREATE NAMESPACE`, `RENAME TO`), and asks for P exclusive to place or change a row.
- Each waits for the other's page. Both are reactor threads spinning in `Acquire`, so every session on both cores hangs, and any core that next needs page 6 follows. Only a kill ends it.
Checked:
- `public` and `sys` answer from constants (`:2448-2449`), so a user namespace is needed. On the root page the nested ask is a second shared hold and is harmless. The held calls already own page 6 exclusive, and a re-entrant ask is granted.
- A table created in the race after the `EXISTS` test triggers the same path without a view.
- The window is the length of one catalog scan, so it is rare; the outcome is a hang of the instance.
- No record found in `known-gaps.md`, `bugs/` or `docs/pending/`.
Proposal: have the callback return only the verdict and the matched row's kind, and spell the namespace after the walk has released its page. Trade-off: none; the message is unchanged.

### 15-4. A rename acknowledged as durable is undone by `ROLLBACK` when the same transaction had already rewritten that column's row, and the table can be left with two live columns of one name

Lens: quiet-wrong
Severity: medium
Confidence: high for the mechanism; not run
Where: `src/catalog/catalog.cpp:2072-2092` (`RenameColumn` overwrites with no trail entry and keeps the stamp), `:419-451` (`OverwriteForDdl` keeps the whole prior row), `:2294-2312` (`RaiseDecimalPrecision`); `src/server/command_dispatcher.cpp:8244-8252` (the rename is admitted when the session's own transaction holds the `X`); `docs/spec/alter.md:177-188`
Scenario:
- `BEGIN; ALTER TABLE t ALTER COLUMN d TYPE decimal(12,2);` rewrites `d`'s row and keeps its prior image, name included. The transaction now holds `t`'s `X`.
- `ALTER TABLE t RENAME COLUMN d TO e;` is admitted, written outside the transaction and answered `RENAMED COLUMN` after a sync.
- `ROLLBACK;` restores the prior image, so the column is `d` again. The spec says the rename "stands whichever way that transaction ends". No error is raised.
- With one more statement before the rollback, `ALTER TABLE t RENAME COLUMN x TO d;`, the name `d` is free and is taken. The rollback then leaves two live columns named `d`. Every statement naming `d` is refused as ambiguous, and `RENAME COLUMN d` is refused for the same reason (`:2055-2059`), so the table cannot be repaired by SQL that names either column.
- A crash in place of the `ROLLBACK` does the same at mount, from the same prior image in the undo log.
Checked:
- `RenameColumn` guards the sibling case, a name held by an undecided drop (`:2024-2034`), and does not test an undecided overwrite of a live row.
- `ADD COLUMN` reusing a dropped position in the same transaction rewrites a row the same way: a later rename of the added column is lost with it, which is harmless, since the column goes too.
- Searched `known-gaps.md`, `bugs/`, `docs/pending/` and `docs/spec/` for a rename beside a rollback; not recorded.
Proposal: refuse the rename (`Unsupported`, at the old name's byte) when the column's row carries the session's own undecided id. Trade-off: one more refusal inside a transaction. Making the rename transactional is the larger alternative and changes AL6.

### 15-5. Every `INSERT` that names its key takes page 7 exclusive and dirties it even when it writes nothing there

Lens: scaling
Severity: medium
Confidence: high for the code path; the gain is unmeasured
Where: `src/catalog/catalog.cpp:3275-3321` (`AdmitExplicitRowId`; the `id < row.next_id` arm returns with nothing written), its walk `ForRowOfOid` at the default write access (`:164-217`); called per row at `src/server/command_dispatcher.cpp:13639`
Scenario: a relation whose keys are named below its mark (a reload, keys drawn by the client in random order). Each row fetches `sys.tables`' root, and every chain page up to the relation's row, exclusive. That is instance-wide: inserts into unrelated relations on other cores wait on the same page. An exclusive fetch also marks the frame dirty, so checkpoints write back pages that did not change.
Checked: the mark only moves forward, so a shared read that finds `id < next_id` stays true after the latch is released. KG-133 prices the latches a hot page costs in general, and KG-196 records the chain walk inside the no-refuse window; neither records this arm.
Proposal: probe shared first, and take the page exclusive only when the mark has to move, re-reading it there. Trade-off: a row that does move the mark pays one extra shared fetch. Measure before building.

### 15-6. `CREATE TABLE` moves the instance schema word once per catalog row, and each move can empty every other core's catalog memo

Lens: scaling
Severity: low
Confidence: high for the count; the cost on a live load is unmeasured
Where: `src/catalog/catalog.cpp:1304`, `:1463`, `:1484` (a `BumpVersion` in each of `InsertObjectRow`, `InsertRelationRow`, `InsertColumnRow`), called from `:1677-1713`; the refill is `InitTableAccess` (`:2979-3198`)
Scenario: a table of K columns moves the word K + 2 times, plus once at the decide. A core that reaches a statement head between two moves drops its whole memo and refills each relation it names by scanning `sys.tables`, `sys.columns`, `sys.cabins`, `sys.fkeys` and `sys.indexes` from their roots, possibly several times for one create. Paid per DDL, by every core.
Checked: KG-137 records the whole-memo drop for a root that moved, not the count per create. Correctness does not need the moves between rows: the object row is unresolvable as a whole relation until its columns are in, and the decide moves the word again.
Proposal: one bump after the last row, and one on any failure exit that wrote a row. Trade-off: the failure exits must all be covered, or a stale memo survives.

### 15-7. Catalog DDL walks each chain from its root with exclusive fetches, once per row written

Lens: perf
Severity: low
Confidence: high for the code path
Where: `src/catalog/catalog.cpp:517-615` (`InsertRow`), `:2660-2726` (`MarkOwnedRows`)
Scenario: `InsertRow` fetches every full page of the chain exclusive before it reaches the tail, so a create of K columns makes K passes over `sys.columns`. `MarkOwnedRows` restarts at the root for each row it marks, so a `DROP TABLE` of K columns reads the chain K + 1 times. Each pass dirties every page it crosses. Catalog slots are never reclaimed (`ddl-transactional.md` §5d), so the chain grows with every DDL ever run. Paid per DDL row.
Checked: `InsertRow` already has a `from` parameter for a caller that knows the earlier pages are full; the create path does not pass it.
Proposal: start at the page the previous row landed on, and mark owned rows in one pass as `RetireDeleteMarks` does. Trade-off: small; DDL is rare, so this matters only for schema-heavy loads.

### 15-8. `GetSysTableRow` decodes the whole of `sys.tables` to return one row, and is called once per relation

Lens: perf
Severity: low
Confidence: high for the code path
Where: `src/catalog/catalog.cpp:1730-1738`; callers in a per-relation loop: the `sys.tables` view (`src/server/sys_views.cpp`, after `ListTables`), `src/server/mount_recovery.cpp:147`, `src/server/volume_census.cpp:222`
Scenario: with N relations, a `SELECT` from `sys.tables` and a mount each decode N × N rows and build N vectors of N rows. Paid per view read and per mount, not per user statement.
Checked: `ForRowOfOid` with read access does the same lookup and stops at the row.
Proposal: use it, or read `sys.tables` once into a map in the three loops. Trade-off: none found.

### 15-9. An oid burned by a rolled-back `CREATE` is issued again after a restart, which the spec says never happens

Lens: risk
Severity: low
Confidence: high for the mechanism; no wrong result found from it
Where: `src/catalog/catalog.cpp:958-986` (`HighestIssuedUserOid` scans the rows still present); `docs/spec/ddl-transactional.md:74-77` ("permanently")
Scenario: `BEGIN; CREATE TABLE a (...); ROLLBACK;` retires the rows that carried the highest oids. After a restart the counter is seeded below them, and the next `CREATE TABLE` gets the same oid.
Checked: `server/page_reclaim.cpp:34` already knows an undone create's oid can be issued again and walks by links for that reason, so the code and the spec disagree. Dropped tables keep their tombstone, so their oid is not reissued. What was looked for and not found: a Cabin, assertion or foreign key that survives under the old oid. A Waystone opt-in or managed statistics recorded under it could attach to the new relation; both are advisory.
Proposal: correct the spec to "not reissued while the instance runs; a rolled-back create's oid may be reissued after a mount", or persist the counter. Trade-off: the first costs nothing and keeps a rule every later consumer must know.

### 15-10. `DiscardUnloggedChain`'s refusal arm is unreachable

Lens: dead
Severity: low
Confidence: high
Where: `src/catalog/catalog.cpp:4572-4575`; both callers pass `heal_head` true (`:4612-4613`, `:4656-4657`)
Scenario: not applicable. The parameter and the "head page is unreadable" refusal serve no caller.
Checked: test-only or simulator-only members of the class were also found (`SysObjectRegistry::GetByOid`, `cache_stats()`, `RecountOptedPatterns`, the retire arms at the bootstrap id). They are seams or stated choices and carry no real weight.
Proposal: remove the parameter and the arm.

## Recorded and still open

- KG-133: page latches on a hot page; `sys.tables`' root is one, taken exclusive by every `INSERT` that issues an id (`catalog.cpp:3210`).
- KG-137: the whole memo drops when a root moves.
- KG-164, KG-166: a column Cabin's `CREATE` and `DROP` take no relation lock. One consequence not named there: a Cabin created while a `DROP TABLE` is open can outlive the table as a row nothing serves.
- KG-196: the `sys.tables` walk inside an `INSERT`'s no-refuse window.
- KG-197, KG-198, KG-199: `sys.patterns` scans under an exclusive root, every mount dirtying that chain, the delete-mark purge with no yield.
- `ddl-transactional.md` §5d: retired catalog slots are never reclaimed.

## Checked and sound

- Schema word: moved after the page write; `Revalidate` adopts it only in an order that cannot keep an older memo.
- `CatalogCache` pins: a `TableAccess` in use survives a clear in its retired generation.
- `GenerateUserOid`: the seed is one CAS, so two cores cannot seed twice.
- Id high-water across a crash: `next_id` is logged before the row that uses it, and no rollback image restores an older value.
- CT7 name holds: check and write are under one exclusive hold of the root in every create, rename and drop read.
- Latch order between an anchor page and `sys.indexes` is the same in create and drop.
- `ScanAll`'s two visibility rules for uncommitted and delete-marked rows match DT9.
- `AnyView`'s cached answer against a concurrent `CREATE VIEW`.
