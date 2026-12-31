# A load chunk can run without its statement boundary, under the view of an earlier chunk

**What is wrong.** A read view under `READ COMMITTED` is taken once a statement,
and `CommandDispatcher::statement_boundary_taken_` records that it was.
`StampStatement` clears it at each statement's head. `ExecuteInsert`
(`src/server/command_dispatcher.cpp:11384`), which the KWP load stream enters
for each chunk, goes past `StampStatement` and clears nothing. The member is the
core's, not the session's, so where the last statement of the core left it set -
any statement of an explicit transaction that took its boundary -
`EnsureStatementBoundary` (`:13962`) answers at once and the chunk's transaction
keeps the view it had. `effective_durability_`, which `StampStatement` also
resolves, is stale there in the same way.

**What it can cost.** The load session is `READ COMMITTED`. A chunk judged under
the older view can be refused a retryable `TxnConflict` for a row committed
since, and a name can resolve under that view while a DDL is open. No wrong
stored row was found: uniqueness and foreign keys are checked at latest state.

**Verified at** `93590eb3e` (`v3.7.11-66-g93590eb3e`), on `wf-txn-ac-001`, by
reading only; not reproduced. Found by the `critics-developer` review of
TXN-AC-001-S0.

**The proposed fix**, not built: `StampStatement(session)` at the head of
`ExecuteInsert`, with a cell that runs another session's explicit-transaction
statement between two chunks. TXN-AC-001-S3a takes it, the stage that rests a
rule on the boundary.
