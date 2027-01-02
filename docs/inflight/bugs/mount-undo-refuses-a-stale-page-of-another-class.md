# A loser's undo record can name a page reused for another class, and the mount refuses it

**What is wrong.** A page is freed, taken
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

The var-heap arm, for the same reason: a spill's undo record that names a
page still of another class counts as an append never redone (AUDIT_001 32-1;
`RecoveryUndo::Compensate`, a catalog chain's page excepted, which is never
freed). A page of another relation's var-heap is not told apart, since an undo
record names no relation: such a page belonged to a relation dropped and
already reclaimed, so the release writes a page nothing reads, and the
`PAGE_INIT` of its next use replaces it. The heap arm stays open.

**What the btree arm still does not check.** The owner of the leaf it
reaches: a stale right link can lead into another relation's leaf. If the
same loser inserted the same key there and then updated it, the first
relation's record retires the second's row, and the second's own record then
finds none and answers `Corruption`: the same refusal.

**A volume a build before this gate wrote.** Such a build freed an unlinked
leaf without asking whether the transactions it waited for had ended durably
(`heap-and-tuple.md`, the leaf's grace, gate 5). A crash there that kept the
cleared map bit and lost a terminal record can leave that loser's row in a
leaf its record no longer leads to, and undo counts it as never redone: a
rolled-back row reads as committed. Where the record names the freed page
itself, the build before did the same; where the chain breaks further on, it
refused the mount. Not reproduced; a volume first stopped cleanly is outside
it.

**What a fix needs.** An argument, for each arm, that a redone placement
cannot read as another class, as `CompensateOnLeaf` states for the leaves:
no page a placement could be on is freed before its transaction's end is
durable. For a dropped relation's pages that argument is not written.

**A run that refuses so**, deterministically, by the harness's `--heap` corpus:

```
ckdbs-sim-mc --heap --seed 347 --cores 8 --sessions 8 --txns 6 --churn --tear --mount-cores 0
mount: recovery of core 0: undo: undo: row id 567 is no longer at page 209 slot 0 (found 8)
```

One seed of 2,880 over 48 configurations. The refusal is this file's; that the
page went the way described above is not read off it: the run reclaims eight
dropped relations before its cut, and the page's former owner was not looked at.

**Verified at** `4cf42311c` (source-read), and run over the engine of
`cc95f5729` (`v3.7.8-22-gcc95f5729`) with two cures of `PURGE DROPPED COLUMNS`, which touch
neither recovery nor a page's free.
