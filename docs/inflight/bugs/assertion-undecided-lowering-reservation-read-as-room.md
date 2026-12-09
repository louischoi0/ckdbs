# An undecided reservation that lowers a group is read as room, and its rollback takes the room back unasked

**What is wrong.** `[quiet-wrong]` A Bound Cabin reservation is applied to
its group's header at its `ASSERT_RESERVE` record, whichever way it moves
the aggregate (`AssertionEnforcer::ReserveOne`,
`src/exec/assertion_check.cpp`), and an admission reads the header plus the
positive holds (`AdmitLocked`, `BoundCabin::Admit`). So a reservation that
**lowers** the group - a `DELETE`'s departure of a counted row or of a
positive summed value, a group-moving `UPDATE`'s departure, an `INSERT` of
a negative summed value, an `UPDATE` lowering a summed value - reads as
room to every other transaction from its record, while its transaction is
still undecided. Another transaction's arrival is admitted into that room
and commits; the first transaction's `ROLLBACK` then gives its reservation
back (`UnapplyDeparture` / `Unapply`), which asks no bound. The group ends
above its declared ceiling with no refusal, against `assertion.md` §4.1
and §4.3 ("it can never produce a false admission").

A hold is not affected: a negative contribution is held as zero
(`assertion.md` §6.2). The defect is the logged reservation of an open
transaction, which the header counts at its full signed value.

**Verified at** `25a50e4cc`, on worktree `agent-a5c5da189a99e8f56`, by
`FuAdmittedAnswerTest.PinsAnUndecidedDeleteReadAsRoomAndItsRollbackPastTheBound`
(`tests/fu_admitted_answers_test.cpp`), which pins the wrong answer and is
green while the defect stands. Found while goal run G1796830201026 cured
KG-378; the cure's departure admission goes through the same `AdmitLocked`
and inherits this, as every arrival's admission does. Only the `DELETE`
shape under `COUNT` was run; the other three shapes above are read from
the code, unverified.

**Smallest reproduction** (two sessions, one core):

```sql
CREATE TABLE t (id int64, grp int64) BTREE;
CREATE ASSERTION one ON t GROUP BY (grp) CHECK COUNT(*) <= 1;
INSERT INTO t VALUES (1, 1);
-- session A
BEGIN;
DELETE FROM t WHERE id = 1;      -- undecided; the header reads 0
-- session B
INSERT INTO t VALUES (2, 1);     -- INSERTED: admitted into A's room
-- session A
ROLLBACK;                        -- the header reads 2
SELECT id FROM t WHERE grp = 1;  -- 1 and 2, under COUNT(*) <= 1
```

**It bounds KG-378's cure** (`assertion.md` AS11; found by the cure's
review at `51ab2e3ec`, by reading, not run): under `SUM(x) <= 100` with a
group at 90, T1's undecided `DELETE` of a `+60` row lowers the header to
30, T2's `DELETE` of a `-50` row is then asked as an arrival of 50, reads
80 and commits, and T1's `ROLLBACK` leaves the group at 140. The departure
admission is right for decided reservations only, as every arrival's is.

**What it costs.** A quiet wrong answer: a declared invariant broken with
no refusal, on any relation under an assertion where a transaction that
lowered a group rolls back after another's arrival took the room.

**The fix** is not built and no work order names it. A proposal, CLA's and
unratified: an admission adds back, for every *other* undecided
transaction, the amount by which its reservations on the group net below
zero (`pending_` and `aborting_`, the walk `ReserverOnLocked` already
makes), so a group is checked at the highest it can reach under any decide
of the transactions in flight; a transaction's own lowering stays room for
itself, since both decide together. Trade-off: a seat freed by a `DELETE`
is not free until the `DELETE` commits - a refusal, or a wait where the
statement can park, for what is admitted today. It narrows what
`assertion.md` §4.3 admits and is the operator's to mark.
