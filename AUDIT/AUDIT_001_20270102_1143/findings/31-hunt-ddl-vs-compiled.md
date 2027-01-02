# 31 - Hunt: compiled, bound or kept before a DDL, run after it

Read on `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). `cd.cpp` is
`src/server/command_dispatcher.cpp`. Nothing was built or run.

## Coverage

Read whole: `include/kds/exec/kept_chain.hpp`, `src/exec/kept_chain.cpp`,
`include/kds/exec/kept_write.hpp`, `src/exec/kept_write.cpp`,
`include/kds/exec/template_table.hpp`, `include/kds/server/read_borrow.hpp`,
`include/kds/server/statement_epoch.hpp`, `plan_memo.hpp`, `plan_memo.cpp`;
`docs/spec/alter.md` 1-559, `docs/spec/catalog.md`.

Read in part: `cd.cpp` 1014-1106, 1640-1950, 2318-2420, 4030-4150, 4546-4600,
5254-5616, 7940-8010, 8083-8426, 9280-9372, 10084-10180, 11325-11360,
11905-12036, 12177-12420, 14755-14950, 15988-16480, 17094-17552, 18650-18990,
19802-20560, 21825-21945, 22060-22345, 22611-22766, 25400-25735, 25800-25830;
`src/server/kwp_session.cpp` 404-510, 560-1062; `src/catalog/catalog.cpp`
1115-1168, 1740-1832, 2459-2528, 2850-3198, 3876-4025; `src/txn/manager.cpp`
325-405, 655-790; `src/exec/step_vm.cpp` 340-420, 3060-3160;
`src/exec/step_compiler.cpp` 4255-4330, 4680-4800; `src/exec/cabin_ddl.cpp`
1-345; `src/exec/cabin_optimizer_exec.cpp` 30-385; `src/exec/cabin_expr.cpp`
355-440; `src/exec/extension_catalog.cpp` 50-215;
`include/kds/parser/kept_parse.hpp` 1-330; `include/kds/exec/captured_plans.hpp`
1-200; `catalog_cache.cpp` 1-200; `docs/spec/index.md` §10.1-10.3, §12;
`docs/spec/ddl-transactional.md` 1-420; parts of `template.md`, `cabin.md`,
`known-gaps.md`.

Not read: the administrator-plan install and drop paths, `ALTER TEMPLATE ...
REPLAN`'s body, `HandleView`'s body, `InsertOnConflict` whole, the query
layer's derived tables, `RunLockingRead` past its head. Pairs over those are
not claimed sound.

## Findings

### 31-1. A templated `CALL` runs its whole body on the catalog memo of the call's head while each body statement reads under a fresh snapshot, so a `REINDEX` or a child table committed mid-call gives silently missing rows or a dangling foreign key

Lens: quiet-wrong
Severity: high
Confidence: high on the mechanism (every link read; not reproduced)
Where: the body loop `cd.cpp:5431-5560`, its dispatches `cd.cpp:5514-5518`; the only statement-head `Revalidate`, `cd.cpp:1719-1745`, entered by `StageStatement`, which the loop does not use; the fresh view per body statement, `cd.cpp:2325` and `cd.cpp:14857-14881`; the memo served whatever the word says, `src/catalog/catalog.cpp:2979-2982`; the one later memo check, `cd.cpp:22185`.
Scenario: the session is at READ COMMITTED, the default (`include/kds/server/session.hpp:157-159`). Template `t` has a first statement on relation `a` and a second on relation `r`, which has a non-unique index `ix` on `k`.

*A. Rows missed after a `REINDEX`.*
1. Core A: `CALL t(5)`. The head revalidates at word W0; the memo's entry for `r` names `ix`'s old tree. The first statement runs on `a`. The call holds nothing on `r`.
2. Core B: `REINDEX INDEX ix`. It gets `X` on `r`, builds the new tree, commits, moves the word and releases. A template's hold does not refuse `REINDEX` (`docs/spec/template.md` §3, "keeps the name and the hold").
3. Core C: `INSERT INTO r` with `k = 5`. Its memo is current, so it writes an entry in the new tree only. It commits.
4. Core A: the second statement, `SELECT ... FROM r WHERE k = 5`. `StampStatement` clears the boundary, so a new view is minted and it covers C's row. `ViewFor` sees the moved word and resolves the *name* under a view, but `InitTableAccess(oid)` still returns the W0 entry. The chain descends the old tree, whose pages A's own statement epoch keeps readable, and the row is not found.

The statement answers without the committed row and without an error. An `INTO`, an `OPTIONAL` or a `CHECK` then decides on that answer and the call commits. An `UPDATE` or `DELETE ... WHERE k = 5` in step 4 answers 0 rows: it declares no range (`DeclaredWriteBorrow`, `cd.cpp:22298`) and asks the relation `IX` only at its first qualifying row (`cd.cpp:20425-20437`), so the check at `cd.cpp:22185` is never reached.

*B. A dangling foreign key.*
1. Core A: a call's first statement updates row 1 of `p`, which has no child. The transaction holds `IX` on `p`.
2. Core B: `CREATE TABLE c (id int64 PRIMARY KEY, pid int64 REFERENCES p)`. It asks only `IS` on `p`, so it commits.
3. Core C: `INSERT INTO c VALUES (1, 7)`. Row 7 is live; it commits.
4. Core A: the body's `DELETE FROM p WHERE id = 7`. The `IX` is not the transaction's first on `p`, so the memo is not asked; `fkeys_in` in the W0 entry is empty, so the gate at `cd.cpp:26049` skips the reverse check. The row is deleted and the call commits.

B is 02-1's root with a wider window: 02-1 needs the child created inside one statement's read pass, this needs it anywhere between the call's last head and the delete. The same two statements sent by a client are safe, because each passes a head.

Checked: a body statement that waits, pauses or yields to a durable commit dispatches the `CALL` again through a head, which closes the window up to there; a body that does none keeps one head throughout, and a body `SELECT` is run to its end with no yield (`RunToEnd`, `cd.cpp:5515`), so the window is as long as that walk. At REPEATABLE READ, A does not occur (the view is as old as the memo), B does. A body write that finds a row and holds no earlier `IX` on the relation is protected. `DROP COLUMN`, a type change, renames and `DROP TABLE` are refused while a template names the relation (`cd.cpp:8313`, `8418`, `8786`, `8942`), and so is `DROP INDEX` of an index the template holds; an index it does not hold behaves as in A when the compile chose it. `DROP CABIN` mid-call has the same root and could read an orphan set (KG-082); that path was not traced to an outcome. `template.md` says what a call holds between statements (§4) and that its *definition* is never stale (FQ-R4); neither it nor `known-gaps.md` mentions the relation memo. The comment at `cd.cpp:22168-22184` reasons about a statement's own resolution only.
Proposal: at the top of each body statement, when `!catalog_.MemoIsCurrent()`, give the turn up with `walk_pause` as the durable-commit yield already does (`cd.cpp:5438-5450`), so the call re-enters through a head; where the dispatch cannot park, revalidate and republish the epoch in place. No body statement is open at that point. Cost: one atomic load a body statement, and a dropped memo in calls that overlap a DDL. Trade-off: it narrows the window to 31-2's, and B inside one statement stays until 02-1 is fixed (asking the memo at the reverse check closes both).

### 31-2. A plain READ COMMITTED statement mints its snapshot after the memo is validated and never compares the two, so a `REINDEX` or `DROP INDEX` and a write that both commit in between hide a visible row

Lens: quiet-wrong
Severity: low
Confidence: medium (each link read; the window is a few instructions wide and needs the thread descheduled in it)
Where: `cd.cpp:1737` (`Revalidate`), `cd.cpp:15988-16016` (`HandleSelect` mints the snapshot), `src/exec/step_vm.cpp:350-360` (`Bind` takes the memo's entry).
Scenario: core A's head revalidates at W0 and its thread is descheduled before `SnapshotFor`. Core B's `REINDEX INDEX ix` (or `DROP INDEX ix`) on `r` commits and releases. Core C inserts a row with `k = 5`, maintaining only the indexes its current memo lists, and commits. Core A resumes, mints a snapshot that covers the row, compiles on the W0 entry and descends the old tree: the row is missing from `SELECT ... WHERE k = 5`. A zero-row `UPDATE`/`DELETE` misses it the same way.
Checked: the reader's `IS` does not compare the word, and `ViewFor`'s `MemoIsCurrent` filters the name only. A kept chain does compare it, after its `IS`. An index created in the window is harmless (the old entry only lacks it). `catalog.md:101` states "Stale, never wrong"; this is the order in which it is not.
Proposal: where the snapshot was minted by this statement, ask `MemoIsCurrent()` once after it and run the statement again through its head if the word moved, before any row leaves. Cost: one atomic load a statement. Trade-off: a statement that overlaps any DDL anywhere compiles twice.

## Recorded and still open

- KG-467: `DROP EXTENSION` racing a declaration that names it. By the code, `CREATE CABIN` with an extension key is a third such declaration, and neither `CREATE` nor `DROP EXTENSION` moves the schema word (`cd.cpp:4091`, `4114`), so a memo that recorded `blocked_by` keeps refusing the relation's writes after the extension is created again, until some other DDL.
- KG-082: a dropped Cabin's set left by a statement with an older memo.
- KG-164, KG-166: a column Cabin's DDL takes no relation lock.
- KG-294, KG-295, KG-430: a plan's pins after a rename or through a view.
- KG-465: a long statement's epoch holds `PURGE DROPPED COLUMNS`.
- KG-497: a template's derived plan is never derived again.
- KG-543: a conversion's rollback seen from another core.

## Checked and sound

- KWP named statements and portals: a `C_PARSE` keeps only a parse, names resolve at `C_EXECUTE` (so `USE` and DDL between are seen), a portal runs once, and its rows and description are fixed by that one run.
- Kept chains: word, catalog version, namespace and settings are compared after the `IS`. Kept writes: keyed by the memo entry's unique `fill`.
- Plan memo (word, version, statistics, limits in the key), captured orders (by oid, compiled again each time), template definitions (stamped with the word read before the row).
- A suspended `SELECT`: one snapshot, `IS`, pinned memo entries, statement epoch. A parked write walk: `IX` from its first pause, resumed through a head.
- A statement that waited for a relation lock: dispatched again through a head. The DDLs re-resolve the name and revalidate under their `X` (rename, type change, assertion, index, transition); 02-3 and 02-4 are the exceptions.
- First write of a transaction to a relation against `CREATE INDEX` (online included), `ASSERTION`, `TRANSITION`: `IX` against `X` or the drain, then the memo check.
- `CREATE`/`DROP ASSERTION` move no word, and need none: every write asks the live registry after its `IX` (`cd.cpp:20462`, `13421`, `25822`).
- REPEATABLE READ over `CREATE INDEX`/`REINDEX` (the backfill walks the undo chain), type conversion and `SPARE` slot reuse (row writers must be resolved for every reader).
- `CREATE CABIN` against writers with an older memo: the banking gate and the seeded build decline while one is in flight. KWP load: oid and column digest compared behind the `IX`.
- View redefinition: a body never changes under its oid, and dependants refuse the drop.
