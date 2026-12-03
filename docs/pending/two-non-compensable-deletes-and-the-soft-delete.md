# Two non-compensable deletes, and the soft delete held

Status: PENDING
Raised: 2026-11-29, by the operator, closing EI
Read at: `173690e01`
Related: `instructions/v3.5.0/workorder-ei-atomic-commit-across-services.md`
(§7, the N table's two-delete row and the verdict);
`instructions/v3.5.0/raft-marks-2026-11-29.md` §17;
`docs/spec/transition.md`; `docs/spec/foreign-keys.md`;
`docs/spec/client-manual.md` §3 (EL's token recipe).

## What prompted it

`[operator]` EI-S0's verdict was N - no prepared state - with one shape it
does not serve by declaration: two services each hard-deleting a
foreign-key parent whose key is its identity, on a relation a Transition
governs. CLA proposed a soft delete for it (a state column marking the row
deleted, every reader excluding it). The operator's word of 2026-11-29:
*"a PostgreSQL-style dead tuple and vacuum structure is hard to accept;
hold it for now and close the milestone."*

## The tree as read `[source-read]`

- A deleted key is refused `AlreadyExists` until a `PURGE` frees it
  (`docs/spec/heap-and-tuple.md:201`), so a saga cannot undo a hard
  delete by inserting the key again.
- `PURGE` is refused on a relation a Transition governs
  (`docs/spec/transition.md:169`).
- No declaration keeps a child out of a parent that is being deleted: a
  Transition is row-local, an assertion is a count or sum bound over one
  relation (`docs/spec/assertion.md:24-26`), and `FOR UPDATE`'s `U`
  admits a child's share (`docs/spec/txn.md:1195-1200`), so a reserved
  delete can be refused RESTRICT at its confirm.
- A Transition without `ON DELETE FROM` allows every delete
  (`docs/spec/transition.md:18-19`); the engine's CRUD paths do not know a
  soft delete, which is a schema convention.

## The options `[design]`

1. **The soft delete** (held). A state column and a Transition; every
   reader filters it; the rows stay. Costs: RESTRICT's invariant leaves
   the engine for every writer's convention, every read filters, and the
   space is not given back - the dead tuple and vacuum shape the operator
   finds hard to accept.
2. **A foreign key that reads its parent's state**: a reference declared
   to a parent row only in named states, so a child naming a parent in
   `deleting` is refused by the engine. It closes option 1's RESTRICT gap
   inside the engine; the rows still stay, so the space cost remains. A
   change to what a foreign key means, and a work order of its own.
3. **A participant's prepare** (EI's P or B): recovery's fourth outcome
   and a persisted lock state, against `txn.md`'s floor assumption and
   AO-R3 (EI-S0's P table).
4. **The shape left unserved**: the two deletes are ordered by the
   client, the first a saga's single pivot, and the case where the second
   then fails is reconciled by hand.

## What it would decide

Whether EI's N can be taken, and through which of 1, 2 or 4; option 3
reopens EI as a participant.
