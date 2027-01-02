# 02-dispatcher-2

All claims are [source-read] on worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Nothing was built, run or measured; every scenario below is derived from the code and none was reproduced. `cd.cpp` abbreviates `src/server/command_dispatcher.cpp`.

## Coverage

- Read in full: `cd.cpp:6601-13257`, the whole slice.
- Read in part, to follow a claim out of the slice: `cd.cpp` 960-1060, 1700-1830, 5835-5960, 13258-13420, 14805-15150 (parts), 18870-18998, 19040-19420, 20225-20300, 22015-22373 (parts), 25440-26330; `src/exec/cabin_ddl.cpp:25-345`; `src/exec/cabin_expr.cpp:380-400, 651-690`; `src/catalog/catalog.cpp` 395-500, 1870-2130, 2285-2369, 2728-2827, 3075-3110, 3339-3369, 4042-4102; `src/txn/manager.cpp:575-600`; `src/txn/recovery_undo.cpp:262-300`.
- Specs: `foreign-keys.md`, `alter.md` and `drop-table.md` read nearly whole; `index.md` read to §4 only; `bulkinsert.md` read to §6 (long table rows cut).
- Not read: the body of `storage::LogBtreeSplit` (`include/kds/storage/log_page_image.hpp:121`) and of `exec::CheckNoChildReferences`. What is said of them is what their callers in the slice rely on.

## Findings

### 02-1. A parent `DELETE` or key `UPDATE` can skip the reverse check of a child relation created while it runs, leaving a committed dangling foreign key

Lens: quiet-wrong
Severity: high
Confidence: high (every link read; not reproduced)
Where: `cd.cpp:10107` (the check iterates the bound `parent.fkeys_in`), `cd.cpp:26049` and `cd.cpp:20267` (the gates `!ta.fkeys_in.empty()`), `cd.cpp:22185` (`first_intention && !catalog_.MemoIsCurrent()`), `cd.cpp:10817-10822` (the creator takes only `IS` on the parent), `cd.cpp:18928-18945` (the unsliced read pass).
Scenario: `p` holds rows 1 and 7 and has no child.
1. Core B: `BEGIN; UPDATE p SET v = 1 WHERE id = 1;`. B now holds the relation `IX`.
2. Core B: `DELETE FROM p WHERE id IN (SELECT ...)`. The head binds `ta` with an empty `fkeys_in`, and `CollectTargets` starts its whole-relation read pass, which has no slice boundary.
3. Core A: `CREATE TABLE c (id int64 PRIMARY KEY, pid int64 REFERENCES p)`. Its `IS` on `p` is compatible with B's `IX`, so it commits.
4. Core C: `INSERT INTO c VALUES (1, 7)`. It takes `S` on parent row 7, finds it live, commits and releases.
5. Core B reaches row 7 and is granted its `X`. The `IX` is not the transaction's first, so the memo is not asked again; `ta.fkeys_in` is still empty, so no reverse check runs. The row is deleted and B commits.

`c` now references a row that does not exist, and no statement reported an error. An autocommit write has a narrower exposure: its first claim is the first intention and is protected, later rows of the same slice are not.
Checked: a slice pause refetches `ta`, and a declared range `X` (`DeclaredWriteBorrow`, a `WHERE` naming a key window or none) blocks step 4; neither applies to a `WHERE` the key fold cannot read. The row's `X` and the check view minted after it (`cd.cpp:10098`) protect against a child row of a *known* child only. The comment at `cd.cpp:22168-22184` argues that the grant fences every later DDL on the relation; that holds for a DDL taking `X`, and `CREATE TABLE ... REFERENCES` takes `IS`. `foreign-keys.md:145-150` states that creating a child stales the parent's `fkeys_in` and relies on global invalidation, which acts at the next statement boundary only. No entry found in `known-gaps.md`, `bugs/` or `docs/pending/`.
Proposal: after the row's `X` is granted and before `fkeys_in` is trusted, ask `MemoIsCurrent()` and, when it moved, re-read the parent's `fkeys_in`, or refuse `TxnConflict` and re-run where nothing was written. Cost: one atomic load a deleted row. Alternative: `CREATE TABLE ... REFERENCES` takes a mode on the parent that conflicts with `IX`; simpler to argue, but the create then waits for every open writer of the parent.

### 02-2. A `RENAME COLUMN` after a precision raise of the same column in one transaction is undone by `ROLLBACK`, and can leave two live columns of one name

Lens: quiet-wrong
Severity: medium
Confidence: high (not reproduced)
Where: `cd.cpp:8243-8253` (a session holding the `X` may rename), `cd.cpp:8790-8794` (the raise puts the row on the rollback trail), `src/catalog/catalog.cpp:419-453` (the prior image is the whole row), `src/catalog/catalog.cpp:1992-2090` (`RenameColumn` rewrites the row and keeps its stamp; undecided writers are asked about only for dropped or deleted rows), `src/txn/manager.cpp:583-585` (the abort puts the whole image back).
Scenario: `BEGIN; ALTER TABLE t ALTER COLUMN a TYPE decimal(12,2); ALTER TABLE t RENAME COLUMN a TO b; ALTER TABLE t RENAME COLUMN c TO a; ROLLBACK;`. Both renames were acknowledged as durable. The rollback restores the first row with the name `a`, so `b` is gone and the former `c` is also named `a`. Every statement naming `a` is then refused as ambiguous, and the rename that would repair it resolves the same ambiguous name (`catalog.cpp:2049-2053`). Without the second rename, the first is silently lost.
Checked: `alter.md` §6 (AL6) says a rename "stands whichever way that transaction ends", so this contradicts the contract. The rename keeps `tuple.trx_id` and `tuple.undo_ptr`, and mount undo puts back the same whole image (`src/txn/recovery_undo.cpp:270-276`), so a crash before the decide ends the same way. A `DROP COLUMN` is safe, since a dropped row is not renameable. No recorded entry found.
Proposal: refuse the rename (`TxnConflict`) when the live row's stamp is an in-flight transaction, using the `settled` lambda already in `RenameColumn`. Trade-off: a raise and a rename of one column need two transactions.

### 02-3. `DROP TABLE` does not ask the name again under its `X`, so it can drop a relation that was renamed away in between

Lens: quiet-wrong
Severity: medium
Confidence: high on the missing re-check; medium on how often the window is met
Where: `cd.cpp:8910-8916` (the only resolution), `cd.cpp:9013-9033` (the `X`, the second RESTRICT, the drop, all on the first `oid`). Compare the siblings: `cd.cpp:8258-8272`, `8549-8555`, `9289-9309`, `9378-9414`.
Scenario: core B runs `DROP TABLE t`, resolves `t` to oid 5 and is inside the first `restricted()` pass, which reads views, templates, foreign keys, assertions and plans. Core A, already holding oid 5's `X`, finishes `ALTER TABLE t RENAME TO t_old`, syncs and releases. B's `X` on oid 5 is granted without waiting, the second RESTRICT finds nothing, and B drops `t_old`. Both statements are acknowledged; the rows the operator renamed to keep are gone.
Checked: if B has to wait for the `X` it parks and re-runs whole, resolving again, so only an uncontended grant is exposed. The rename holds its `X` across its sync (`cd.cpp:8387`), so B's window must span that. The same defect in `ADD`/`DROP COLUMN` was accepted and fixed at `c6caa100` (`docs/pending/whole-engine-audit-unverified-findings.md`, F6); `DROP TABLE` is not named there. `Catalog::DropTable` matches by oid only (`catalog.cpp:2757`).
Proposal: `Revalidate()` and a second resolution after the grant, refusing `TxnConflict` when the oid moved, as the siblings do. Cost: one name resolution a drop.

### 02-4. An expression or predicate `CREATE CABIN` compiles its key against a memo it does not refresh under the `X`, and a key naming a dropped column makes the relation unopenable

Lens: risk
Severity: medium
Confidence: high on the code path; medium on how often the window is met
Where: `cd.cpp:8102-8117` (the `X` with no `Revalidate` after it), `src/exec/cabin_ddl.cpp` `CreateExprCabin` (compiles against the cached schema), `src/exec/cabin_expr.cpp:389-393` and `673-676` (a dropped position reads as `Corruption`), `src/exec/cabin_ddl.cpp:297-325` (that status fails the relation's fill), `src/exec/cabin_ddl.cpp` `DropCabin` (opens the relation first).
Scenario: core B starts `CREATE CABIN` on a key over column `c` and its memo is settled at the head. Core A's `DROP COLUMN c`, already holding the `X`, finds no Cabin reading `c`, commits and releases. B's `X` is granted without waiting; B compiles against the stale schema, where `c` is live, and stores the text. Every later fill of the relation fails with `Corruption`. `DROP CABIN` opens the relation the same way and so cannot remove it. `DROP TABLE` is the way out the code leaves, at the cost of the data.
Checked: the comment at `cd.cpp:8096-8101` names this outcome as what the `X` prevents; the `X` prevents it only when it is waited for. The soft path (`blocked_by`) covers an unavailable extension only. KG-164 is the column Cabin's gap and says it is harmless; this is the expression Cabin, and it is not.
Proposal: `Revalidate()` and re-resolve after the grant. Separately, let a fill whose key names a dropped column mark the Cabin blocked, as an absent extension does, so `DROP CABIN` can reach it. Trade-off of the second: a real corruption of the text is then reported per Cabin and not per relation.

### 02-5. `CREATE TABLE ... REFERENCES` can succeed against a parent that was dropped before its `IS` was granted

Lens: risk
Severity: low
Confidence: high (the code's own comment admits the window)
Where: `cd.cpp:10809-10826`.
Scenario: the parent resolves, another core commits `DROP TABLE p`, then the `IS` is granted without waiting. `InitTableAccess` may answer from the memo settled at the head, and the child is created with a foreign key to a tombstoned oid. The comment says a later bind of the parent is refused, so the child accepts no non-NULL reference and has to be dropped and created again.
Checked: no wrong row can result by the comment's BF-R9/BF-R10 argument, which was not re-derived here. Not found in `known-gaps.md`.
Proposal: `Revalidate()` and re-resolve after the `IS`, the same two lines as 02-3 and 02-4. One helper, "borrow for DDL, then revalidate and re-resolve", would serve 02-3, 02-4 and 02-5 and make the omission hard to repeat.

### 02-6. An insert into a child relation copies every row's values once more, only to drop the key column

Lens: perf
Severity: low
Confidence: high on the copy; its cost is not measured
Where: `cd.cpp:9844-9855` (`InsertBodyOf` returns a `std::vector<AstValue>` by value), called at `cd.cpp:12418`, `12885` and `13002`.
Scenario: an `INSERT` of N rows into a relation with a foreign key makes N vector copies, each copying the strings in the row, before the first write. `InsertOneRow` reads the same body as a `std::span` suffix with no copy (`cd.cpp:13307-13316`).
Checked: an earlier audit suggested the same span (`docs/pending/v3-4-and-architecture-audit.md:948`); the copy is still there.
Proposal: return `std::span<const AstValue>`. The call at 13002 stores the body past the row and needs its lifetime checked first. No other trade-off.

### 02-7. Test seams and a test-only write path in the dispatcher

Lens: dead
Severity: low
Confidence: high for the callers (grep over `src`, `include`, `tools`, `tests`, `sim`, `fuzz`)
Where: `include/kds/server/command_dispatcher.hpp`; `cd.cpp:11113-11127`, `11208`, `12200`.
Scenario: none; this is weight, not a defect.
- Called from tests only: `borrow_cap_stops`, `counts_key_updates`, `kept_chains_served`, `kept_writes_served`, `last_heap_release`, `read_borrows`, `template_parses_served`, `warm_rate`, `write_walk_pauses`, `set_cabin_optimizer_view`, `set_template_parses_kept`, `SetRetireOnInsert`. They are seams for pinned tests, not dead features.
- `LogInsert`'s `own_txn` arm and `next_txn_id_` serve a dispatcher with no transaction manager. `core_runtime.cpp:279-289` always passes one and the comment at `cd.cpp:12193-12199` says production always builds it, so the arm runs only in fixtures.
Checked: the `*ForTest` setters in the mechanical list are seams by name and were not pursued.
Proposal: give the fixtures a transaction manager and delete the `own_txn` arm. Trade-off: fixture churn, for one commit path fewer to keep correct.

## Recorded and still open

- KG-051: the reverse check reads a moved row's undo head after the leaf visit.
- KG-154: a crash between a `DROP TABLE`'s commit and its transitions' retirement leaves an inert row.
- KG-159: a bare literal refused by the encoder names no byte.
- KG-164: a column `CREATE CABIN` takes no relation lock.
- KG-165: a `DROP TABLE` in an explicit transaction leaves its expression Cabins' texts.
- KG-543, KG-545: a type conversion's rollback seen from another core, and its effect on readers of its own core.
- `known-gaps.md:2551-2562`: the unsliced `CollectTargets` pass, and a reverse check walking a whole child under the parent's leaf. The first is what widens 02-1.

## Checked and sound

- The forward check takes the parent row's `S` before the descent and mints its view after the grant (`cd.cpp:9923-9935`).
- The reverse check's view is minted after the parent row's `X` (`cd.cpp:10098`), so a child of a known relation is not missed.
- `INSERT ... ON CONFLICT` reads the key's `int_val` without testing its type (`cd.cpp:12878`); refuted as a defect, because literals lex to integer or string, expressions are typed to the column, and a `SELECT` source must match the column's type.
- `ON CONFLICT DO UPDATE` trusting `out.status.ok()` (`cd.cpp:13156`): none of the file's bare `{"ERR` replies falls inside `UpdateParsed`.
- `INSERT ... SELECT` reads its source whole before the first write and range-checks decimals (`cd.cpp:12114-12127`); the query layer caps the rows it holds at `sort_max_rows`.
- An index split is logged as one split record with the root in it and no separate insert record (`cd.cpp:11003-11028`, `11232-11275`), by the caller's side.
- `HandleIndex` revalidates under its borrow and builds on the borrowed oid (`cd.cpp:7945`).
- A type conversion refuses a value that does not convert, names its key, and swaps the column only after every row is written (`cd.cpp:25490-25700`).
