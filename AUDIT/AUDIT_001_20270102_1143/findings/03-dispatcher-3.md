# 03-dispatcher-3 - row insert, heap walks, the write log, locking reads, the query layer's driver

All claims are [source-read] on `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Nothing was built or run.

## Coverage

- `src/server/command_dispatcher.cpp` 13258-19801: read in full, every line. Also read there: 1000-1110, 1500-1560, 1660-1700, 1775-1860, 11566-11985, 12400-13257, 19802-21030, 22600-22800.
- Read in part, to check findings: `src/storage/btree/btree.cpp` (`BtreeVisitLeafPage`, `HopRight`, `LeafStillCoversKey`, `FetchParent`, `BtreeUnlinkLeaf`), `src/exec/step_vm.cpp` (`RunWalkStep`, `AcceptTupleAt`), `src/exec/heap_store.cpp` (`FetchHeapRow`, `LocateRow`, `TakeDeadRuns`), `src/exec/tombstone_retire.cpp`, `src/exec/cabin_expr.cpp`, `src/stats/cabin_store.cpp` (`NoteWrite`), `src/exec/step_compiler.cpp` (key, range and union arms), `src/exec/assertion_check.cpp` (`AdmitAndReserveUpdate`), `src/txn/manager.cpp` (`Compensate`, `Abort`), `include/kds/storage/page_latch.hpp`, `include/kds/storage/device_page_store.hpp` (latch section).
- Not read: the step VM beyond the walk and `AcceptTupleAt`; `HeapSlotRelease`; the KWP session beyond `WireResultSink::Describe`.

## Findings

### 03-1. The emptied-leaf unlink takes two neighbouring leaves exclusive, left then right, while a nested read holds the right one shared and asks for the left one: two cores can wait on each other forever

Lens: risk (an unbreakable hang)
Severity: high
Confidence: medium (every latch step is read in code; the window is narrow and no interleaving was run)
Where: `src/storage/btree/btree.cpp` `BtreeUnlinkLeaf`, the `U2` loop over `order[3] = {left_id, leaf_id, parent_id}`, each `store.Get`; called from `src/server/command_dispatcher.cpp:14360-14364`; on by default, `include/kds/server/expeditor.hpp:474`. The other side: `src/server/command_dispatcher.cpp:18928-18945` (`CollectTargets` evaluates the WHERE's sub-chains inside `BtreeVisitLeafPage`'s visitor, whose `PageRef` lives for the whole leaf) and `src/exec/step_vm.cpp` `RunWalkStep` (`visit_leaf` holds `leaf_ref` while `AcceptTupleAt` runs the sub-chains, `:4186-4199`, and the next join step, `:4228-4236`). Waiting: `include/kds/storage/page_latch.hpp` `Acquire` has no timeout, no queue and no deadlock check.
Scenario: btree `t`, neighbouring leaves L1 then L2, `cores >= 2`.
1. Core 0's retire empties L2. `BtreeUnlinkLeaf` reads L2 as empty (U1) and releases it. It then waits for `X(L1)`, which readers of L1 hold shared. Shared is granted past a waiting `X`, so this wait can be long.
2. Meanwhile an `INSERT` with a key in L2's interval (a named, embedded or hashed-home key) lands in L2 and commits.
3. Core 1 runs `SELECT ... FROM t a JOIN t b ON b.id = a.parent`, or `DELETE FROM t WHERE EXISTS (SELECT 1 FROM t u WHERE u.id = t.parent)`. Its outer walk reaches the new row in L2, holding `S(L2)`, and the inner descent asks for `S(L1)`.
4. Core 0 was granted `X(L1)` just before that, and now asks for `X(L2)`.
Core 0 waits on core 1's `S(L2)`; core 1 waits on core 0's `X(L1)`. Both spin on their reactor threads. No statement ceiling, cancel or lock-table detector runs there. Core 0 also holds the log and the ticks, so the instance stops until it is killed.
Checked:
- U3 (a) re-tests emptiness, but only once all three holds are granted, so it cannot break the wait.
- L2 must gain a row between U1 and U2: an empty leaf qualifies no row, so its reader asks for nothing nested. This is what narrows the window.
- The proof (`instructions/v3.6.0/btree-ab-001-s2-proof.md` P3 and §3.1) rests on "nothing holds a page and asks for the page to its left". That was taken from the tree's own code and does not count the executor's nested reads. `docs/rules/rules.md` §3 limits its sentence to "the tree's own code" and covers only subqueries under a held `X`.
- No other holder of two neighbouring leaves closes the cycle: `HopRight` releases before it asks; `LeafStillCoversKey` asks for a shared hold, which `S(L2)` admits; a split asks only for its new page and its parents.
- Not found in `known-gaps.md`, `bugs/`, `docs/pending/` or the findings files present in this audit when this was written.
Proposal: take U2's second and third holds with a try, and abandon the unlink on a busy answer. An abandoned unlink is already a legal answer that writes nothing. Trade-off: an emptied leaf under constant readers stays in its chain longer.

### 03-2. A nested read keeps the outer leaf's latch for as long as its inner work lasts, so one writer of that leaf stops its whole core

Lens: scaling
Severity: medium
Confidence: high for the hold and the spin; the cost is unmeasured
Where: `src/server/command_dispatcher.cpp:18928-18945`; `src/exec/step_vm.cpp` `RunWalkStep`'s `visit_leaf` with `AcceptTupleAt` `:4186-4199` and `:4228-4236`; `include/kds/storage/page_latch.hpp` `Acquire` (spins 64 turns, then `std::this_thread::yield()` until granted).
Scenario: core 1 runs a walked `UPDATE ... WHERE x > (correlated subquery)` or a join whose inner step walks. The outer leaf stays shared-latched across the inner work of every row in it. Core 2 runs a point `UPDATE` on one row of that leaf. Its `X` request does not park: the reactor thread spins and yields until the leaf is let go, and every other session of core 2 waits with it. The price is paid per outer leaf, and its length is rows per leaf times the inner work.
Checked: `known-gaps.md` KG-087 records both shapes as stalls of the running core only. `device_page_store.hpp`'s latch section says a holder "is in a critical section measured in nanoseconds, or in an append", which these two shapes break; it also states that readers can starve an `X`. A walk whose inner step is a tuple key descent holds the leaf too, for a short time a row.
Proposal: for an outer leaf whose rows lead to nested work, copy the qualifying rows out under the hold, release, then run the nested work. It removes 03-1's reader side as well. Trade-off: one row-image copy per qualifying outer row, limited to steps that have a sub-chain or a following step.

### 03-3. A predicate Cabin gains one entry for every UPDATE that moves an input without moving the key, and for every UPDATE at all where an input is NULL, until the cap drops the set

Lens: perf
Severity: medium
Confidence: high
Where: `src/server/command_dispatcher.cpp:17217-17245` (`changed` is decided on `F`'s inputs, never on `F`'s key); `src/exec/cabin_expr.cpp:726-738` (a predicate's key is the constant `PredicateKey()`); `src/stats/cabin_store.cpp:548-585` (`NoteWrite` appends with no duplicate test and un-observes the value at `max_entries_per_value`, default 4096, `include/kds/stats/cabin_store.hpp:204`).
Scenario:
- Moved input: a Cabin `WHERE status = 1 AND amount > 0`. Each `UPDATE ... SET amount = amount - 1` on a row that still qualifies appends the same tuple key again under the same key. 4,096 such updates, on one row or many, un-observe the set, and the next read walks the relation to record it again.
- NULL input: a Cabin `WHERE closed_at IS NULL`. `CompareValues(NULL, NULL, kEq)` is false, so `changed` is true for an `UPDATE` of any unrelated column, and it appends too.
Until the cap, each read of the set also goes through the duplicates.
Checked: results stay right, since a set is a superset and the read drops duplicate keys (`docs/spec/cabin.md:190`). The column arm in the same function (`:17150-17172`) avoids this growth on purpose and calls it a defect ("Correct and useless is still a defect"). `cabin.md` §4 states the rule as "when an input of `F` moved" and does not state the growth. `tests/cabin_expr_test.cpp:643` covers only a column the predicate never reads. Not in `known-gaps.md`'s AQ section.
Proposal: where `previous` is given, evaluate `F` on the old row too and append only if the old key is absent or differs. Trade-off: a second evaluation of `F`, only for an `UPDATE` that reaches this point. The old row's entry is already in an observed set, so the superset rule holds.

### 03-4. A rollback that must re-find a moved row turns any failed descent into "not found", which stops the log, with no retry and with the cause dropped

Lens: risk
Severity: low
Confidence: medium (the path is read; how often a lookup exhausts its restarts is unknown)
Where: `src/server/command_dispatcher.cpp:15131-15160` (`RowLocatorForRollback` answers `NotFound` for `kScan` as for `kAbsent`), `:15162-15191` (`LocateByTupleKey` maps every status but `NotFound` to `kScan`); `src/txn/manager.cpp:536-556` and `Abort`'s failure arm (`FailStop`).
Scenario: a transaction's row was moved by a leaf divide, and the transaction rolls back. `BtreeLookup` uses up its restarts under heavy splitting and answers the retryable `TxnConflict`, or the leaf's read fails once. The locator reports `NotFound`, `Compensate` fails, and `Abort` stops the instance's log until a restart. The fail-stop reason reads "could not be relocated for rollback"; the real status appears only in an earlier warning that says it is "falling back to a scan", which a rollback does not do.
Checked: `LocateRow` passes the anchor, so a grown root alone does not cause it, and drain mode removes the full-pool refusal. Stopping the log when a compensation truly cannot run is the documented rule (`txn.md` §6) and is not disputed. KG-379 records the assertion-side equivalent only.
Proposal: have the locator return the descent's own status, and retry a `TxnConflict` a bounded number of times before it fails. Trade-off: a longer rollback in the contended case.

## Recorded and still open

- H2 (quiet-wrong, high): a collected target is claimed with no second WHERE test (`:18819-18821`, `:18928-18945`), so a row that matched only in a rolled-back version is written or returned; `docs/spec/txn.md:1251-1260` still calls the residue a retryable refusal, "never a wrong answer".
- H14: `ParkedRows` (`:17534-17546`) keeps every row the top-N sort admitted.
- H9, KG-182, KG-462: the query layer (`:17854-17875`, `:18585-18648`) runs to its end with no yield and no cancel.
- H26: a write's verdict is read from reply text (`:17976`, `:18108`, `:14837`).
- H52, H29: `RecordAccessShapes` reads the clock per `SELECT` (`:17090-17091`).
- H53: `UPDATE` fetches again the leaf it holds (about `:20775`).
- H111: a `std::function` is built per leaf in both walks (`:14136`, `:14684`).
- H47, H49: per-row allocations on the insert path.
- H61: refusals built as bare "ERR ..." text with no `Status` (`:15363`, `:15505`, `:16077`, `:16119`, `:16231`, `:16237`, `:16265`, `:18670`).
- H62, H76: per-statement state kept in dispatcher members. H78, H81: the write arm ladder written three times.
- KG-087, KG-088: the collection pass and key-set descents do not yield; a resumed write parses and compiles again.
- KG-312, KG-332: a write with a subquery walks its relation twice, with no arm or bound.

## Checked and sound

- Slice pauses of `WalkBtreeLeaves` and the key loop: no row skipped or visited twice, and every resume makes progress.
- `RunWalkWrite` restores scope, snapshot, trail mark, context, subquery answers, binding and counts on a resume.
- `InsertOneRow`: witness, index entries, reservation, undo and trail precede `LogInsert`; each failure before the trail entry goes through `take_back`; a failed log write is fail-stop.
- `take_back` on a heap after some index entries were written: `FetchHeapRow` checks the tuple key, so a stale entry never returns the slot's next row.
- A re-run never reserves an assertion twice: `EndWrite` withholds it while a reservation is pending, and the index tree's refusals are not marked for a re-run.
- Key and range arms: no bound wraps, and a union branch drops a literal outside the id space.
- `PurgeDeadHeapKeys` may drop runs on an error; the slot release still takes those entries.
- A discarded miss-refusal run sends nothing twice: `WireResultSink::Describe` only assigns.
- Nested shared holds on one core cannot block themselves: the page latch has no writer preference.
- `TombstoneUnder`, `SnapshotVersionDecides` and `Claim` match `txn.md` §5, H2 aside.
