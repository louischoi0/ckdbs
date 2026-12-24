# A loser's undo record can name a page reused for another class, and the mount refuses it

**What is wrong.** Read from source, not reproduced. A page is freed, taken
again and formatted by a record that the crash cuts off the log, while the
`UNDO_WRITE` that names it is durable. The device can still hold the page as
its former owner left it. Undo then finds a page of another class or
relation at the address, and the heap arm's identity checks in
`src/txn/recovery_undo.cpp` (`RecoveryUndo::Compensate`) answer `Corruption`: the
volume does not open. The row was never redone, so there is nothing to
undo; the outcome is a refusal, not a wrong answer.

**What is fixed beside it.** The btree arm of the same shape, which the
multi-core harness reproduced at `4cf42311c` (`ckdbs-sim-mc --seed 22
--cores 6 --sessions 12 --txns 6 --holder-think 0 --churn --mount-cores 0`,
with the harness of goal run G1798075849017 over the unchanged engine):
`undo: leaf 237: page id 237 not found`. For an insert, a chain that breaks
at a free page or a page that is no leaf now reads as "never redone"
(`CompensateOnLeaf`).

**What a fix needs.** An argument, for each arm, that a redone placement
cannot read as another class, as `CompensateOnLeaf` states for the leaves:
no page a placement could be on is freed before its transaction's end is
durable. For a dropped relation's pages that argument is not written.

**Verified at** `4cf42311c` (source-read).
