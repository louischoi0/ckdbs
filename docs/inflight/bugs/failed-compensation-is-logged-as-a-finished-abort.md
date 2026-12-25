# A rollback that could not undo a row still logs its abort, so no mount undoes the row

**What is wrong.** `TransactionManager::Abort` (`src/txn/manager.cpp`)
unwinds the trail in reverse and goes on past a compensation that fails.
It then appends `TXN_ABORT`, retires the id from the in-flight set and
releases the borrows, whatever the compensations answered. The row that was
not compensated keeps the aborted writer's id. Recovery reads the
`TXN_ABORT` and does not take the transaction for a loser, so its undo pass
leaves the row too, and the id is below every bound a mount publishes: the
row reads as committed. `CommandDispatcher::AbortOwnedScope`'s comment says
the opposite, that what the unwind could not finish is the mount's undo
phase to complete. A statement's or a `CALL`'s own abort is the quieter
case: `AbortOwnedScope` answers the statement's failure and only logs the
unwind's.

**Verified at** `14ffd4231` by reading, and by one served `kill -9` round
under `87e293e8a`'s binary (2026-12-25,
`~/bench-runs/g1798165042035/kill/k3.txt`, round 0): `ROLLBACK` answered
`row id 403 of relation oid 4000 could not be relocated for rollback`, and
key 403 was in the table after the next mount.

**The cause of that round is fixed** (goal run G1798165042035): a rollback's
lookup did not re-read a root another core had grown over, where an
`INSERT`'s descent does. What is left is the handling of any other failed
compensation: an unreadable page, a full log, a descent that split churn
outruns five times. None has been seen.

**Smallest reproduction known.** None by itself for what is left. A page
store that fails one read during a `ROLLBACK`, then a mount, should show it.

**Cost.** A **quiet wrong answer**: a client's `ROLLBACK` is answered with an
error that does not say the row stays, and a statement's or a `CALL`'s abort
says nothing of it at all. `[quiet-wrong]`.

**The fix is not decided.** Withholding the `TXN_ABORT` makes recovery take
the transaction for a loser and undo the whole trail again, over
compensations already logged, and until that mount the id must stay in
flight or its rows are read as committed. Stopping the log, as a failed log
write does and as `AssertionEnforcer::AbortTxn` does (CL-Q7 (b)), is the
other form: one bad page then stops every write. Which one is the operator's.
