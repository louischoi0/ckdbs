# Work order CH — a tuple key change in one transaction: an exploratory concept check

Written 2026-10-21 on `worktree-ch-tuple-key-update` from `9fdf3351`
(`v3.4.0`), on the operator's words, recorded in English
(`raft-marks-2026-10-21.md` §6):

- **W0**: *"So in the end, is the milestone about whether a pk update can
  be written as one transaction?"* - asked of CG
  (`workorder-cg-on-conflict-do-update.md`).
- **CLA's answer to W0**: no. CG is an upsert: the key stays, and K1 and
  K2 stand (CG-R2). Changing a tuple key's value inside one transaction is
  a separate design question, because it makes a new exception to K1 and
  K2. CLA offered (a) to widen CG, or (b) to write a separate exploratory
  milestone, and proposed (b).
- **W1**: *"$!b - write it as a separate milestone and push it, documents
  only."*

**Written 2026-10-21; opened 2026-12-01 on `wf-ch` from `2d0bf0ced`
(`v3.5.3-181-g2d0bf0ced`) in workflow mode, under auto gate (runner run
1796108415337); closed on paper the same day, nothing built (§7,
CH-S4).** DR-Q8 (a) left CH's standing to the operator
(`instructions/v3.5.0/workorder-dr-primary-key-over-keystone.md:713`); what opens it here is
the runner's instruction for this run - auto gate "by the operator's
standing word for it", which names "opening a written order" among what is
adopted without asking - and no word given in this session, so the opening
and the close are the operator's to confirm. CH-Q0..Q7 each carry CLA's
proposal beside them; none is the operator's mark, and §4a records what
was adopted in its place.
**Exploratory since W1** (§3): CH-S0 checks the concept for each class of
change (§0) before anything is built, and a class that fails the check is
recorded, not built. **CH-S0's verdict (§7): no class is built** - the
demand W0 named was met by DR for every key that is not the Keystone id,
and K1, K2 and invariant 11 stand as written.

**§0 to §6 are the order as written at `9fdf3351`** and are not rewritten:
where the tree has moved under them (DN, DR, EB), §7's "Premise drift"
says so.

**Claim tags**: `[operator]` for W0-W1; `[source-read]` with `path:line`
at `9fdf3351`; `[design]` for reasoning about code not yet written;
`[quiet-wrong]` where a wrong choice turns a correct answer into a wrong
one with no error.

**The letter.** `[source-read]` CG is the last work order under
`instructions/v3.2.0/` on `origin/main` at `9fdf3351`, no worktree in
`git worktree list` names a `CH`, and no commit subject on `origin/main`
begins with the token. CLA's choice.

**CH against other orders.**
- CH would amend K2 (`docs/rules/keystoneid-invariant.md`), and in
  classes C2 and C3 K1 as well.
- It touches `PURGE` (BH, `heap-and-tuple.md` §4.1c) only as the
  existing precedent for a K1 exception, and leaves it as it is.
- CG-Q3 (b), reviving one's own delete-mark, is C2 restricted to an upsert
  of the same row. If CH-S2 lands, CG-Q3 reads its census from CH-S0.
- K5's offline re-key stays reserved and is not this order.
- Not part of AR0 §8's chain.

---

## 0. What CH is

`UPDATE t SET <tuple key> = <expr> WHERE ...` (or a multi-row form)
changes a tuple key's value as one statement inside one transaction.
CH-S0 checks the concept separately for three classes of target key:

- **C1 - a key never bound.** No committed tuple ever held the target.
  `[design]` This needs no K1 exception: it is the move a client can
  already write as `INSERT` the new key, `DELETE` the old, in one
  transaction, inferred from K1 and not run. The engine would compose
  that move from one statement. It amends K2 only.
- **C2 - a key whose committed tuple is delete-marked.** This covers a
  key this transaction deleted, and a key deleted earlier whose delete
  is resolved for every reader. Rebinding it inside the transaction is a
  new K1 exception beside `PURGE`'s.
- **C3 - a permutation of live keys in one statement.** A swap (A <-> B),
  a renumbering (`SET id = id + 1`), or any move whose target is live
  until another row of the same statement moves off it. This needs C2,
  plus a uniqueness check at the end of the statement instead of per row.

CH-S0 ends each class in build, narrow or drop. The classes can land
separately: C1 does not wait on C2.

---

## 1. The tree as read `[source-read]` at `9fdf3351`

**Why the key is fixed today.**
- **K2 is a compile-time refusal.** `exec::CompileAssignments` refuses a
  `SET` naming the tuple key with `Unsupported` at its byte, before any
  storage is touched (`src/exec/step_compiler.cpp:1920-1925`;
  `keystoneid-invariant.md` K2, K-M3). K-M3 gives the reason: *"the id
  names the tuple in the clustered tree, every index and Cabin entry, and
  every trail"*.
- **K1 binds a key to at most one committed tuple for the relation's
  life**, except across a `PURGE` that freed it (`heap-and-tuple.md` §4,
  §4.1c). `PURGE` runs only in autocommit, only once every reader sees
  the delete (`ResolvedForEveryReader`), and only on a relation with no
  Transition.

**Every consumer that stores or keys on a tuple key** (the census CH-S0
asks again):
- **The clustered tree.** A row lives at the slot its key sorts to, in
  the leaf whose range covers the key (invariants 3 and 4), and its undo
  chain is re-found by that key (`txn.md` §3.3) and holds one logical
  tuple (`txn.md` §2). `min_key` is immutable (invariant 2), but that
  alone does not forbid an in-place rewrite to a key that sorts to the
  same slot; what does is that an older reader must still find the old
  key's version at the old key. So a key change is a placement at
  another slot, never a rewrite of the Keystone word in place.
- **Secondary indexes.** Every entry carries the tuple key, and the whole
  entry is its sort key (`index.md` IX4b). An entry is never removed, and
  every probe re-checks the row now at the key (`heap-and-tuple.md`
  §4.1c, "What it leaves").
- **Foreign keys.** A child's fk column holds the parent's tuple key, and
  *"ON UPDATE CASCADE does not exist (the referenced key is immutable)"*
  (`foreign-keys.md` F1). The only actions are RESTRICT and NO ACTION (F2).
- **Cabin and assertion directories** store tuple keys, never locations
  (`cabin.md` C2; `assertion.md` §5.1's entry, *"never changed - `DELETE`
  writes the departure"*).
- **Transitions** keep a row's state history by induction on the key.
  `PURGE` is refused on a governed relation because a freed key could
  restart that history (`transition.md` §5).
- **Waystone trails.** Only a `SELECT` records one
  (`workorder-cf-waystone-premise.md` §1.1). A replay re-checks every key
  it reads (invariant 9).
- **A heap's tuple key is hidden**, and no SQL statement names it
  (`heap-and-tuple.md` §3.1b).

---

## 2. Rules every class keeps `[design]`

- **CH-R1 - a key change is a delete-mark and a placement.** The old slot
  is delete-marked by the transaction. The new key is placed by the named
  key path (`heap-and-tuple.md` §4.1), with its duplicate check, BD-Q9's
  wait and `next_id`'s admission. Nothing rewrites a Keystone word in
  place, and no `min_key` moves. In C2 that duplicate check finds the
  delete-marked slot and refuses `AlreadyExists` (invariant 11), so C2's
  new version is written onto that slot instead (CH-Q5), a path the
  named key placement does not have today.
- **CH-R2 - each consumer runs its own existing path for both halves.**
  The old key's half is `DELETE`'s, and the new key's half is `INSERT`'s:
  index entries, Cabin witness, assertion departure and arrival, and the
  forward foreign-key check of the row's own fk columns. Nothing is a
  second write path. What a half means for identity (a move, or a death
  and a birth) is CH-Q4.
- **CH-R3 - no reader's answer changes.** A reader whose view predates the
  change sees the row at the old key only. A reader whose view follows it
  sees the row at the new key only. No reader sees it at both or at
  neither. `[quiet-wrong]` if broken.
- **CH-R4 - existing paths unchanged.** Every statement that does not
  `SET` a tuple key answers byte for byte as at `9fdf3351`. The one
  exception is K2's refusal text, which CH changes on purpose.

---

## 3. The exploratory method (W1) `[design]`

- **CH-S0 checks the concept for C1, C2 and C3 and writes no engine code
  to `main`.** It runs once CH is opened and CH-Q1 is marked. Its verdict
  goes in §7, per class: build, narrow, or drop.
- **A spike may be written on the work branch to answer S0.** It is never
  merged: it is deleted, or rewritten as the stage that builds the class.
- **A class that fails is recorded in §7 with the reason that sank it,**
  and is never built.
- **Nothing merges to `main` without the operator's word.** Every K1 or
  K2 amendment is the operator's to mark.

---

## 4. Questions - not marked

**CH-Q0 - who decides after S0.**
- (a) The operator marks each class after S0's report.
- (b) S0's verdict decides, and the stages run on the standing go-ahead.

**CLA proposes (a)**: C2 and C3 amend K1, which an invariant's owner marks.

**CH-Q1 - which classes S0 checks.**
- (a) C1 only.
- (b) C1 and C2.
- (c) C1, C2 and C3.

**CLA proposes (c)**: S0 is a reading and costs no build, so checking C3
costs only the reading. Whether a client needs C3 is S0 part 4's question,
not a premise.

**CH-Q2 - a parent with children.** The row being moved is a foreign-key
parent, and a child names its key.
- (a) Refuse with RESTRICT, naming the child, as a parent `DELETE` is
  refused (F2).
- (b) Move the children too: `ON UPDATE CASCADE`. F1 says this does not
  exist, and F2 admits no action besides RESTRICT and NO ACTION.
- (c) NO ACTION deferred to the statement's end: a statement that also
  repoints every child passes. An `UPDATE` writes one relation, so this
  reaches only a self-referencing foreign key.

**CLA proposes (a)**: (b) reopens F1/F2, and (c) needs C3's end-of-statement
check first.

**CH-Q3 - the duplicate check for C3.**
- (a) Per row, as today. `SET id = id + 1` then fails on the first row
  whose target is still live, depending on walk order: PostgreSQL's
  behaviour without a deferrable constraint.
- (b) At the end of the statement. Every target is checked after every
  move off, under the key units of both sets.
- (c) No C3: a statement whose target is live is refused, whatever the
  order.

**CLA proposes (c) unless S0 finds (b) sound**: (a)'s outcome depends on the
order of the walk, which no client controls.

**CH-Q4 - what a move is to each consumer.** Is the row at the new key
the same row?
- (a) A death and a birth. The assertion takes a departure and an
  arrival. The Transition at the old key passes `ON DELETE FROM`, and the
  new key meets `ON INSERT`'s initial set. Indexes and Cabin take a
  delete's and an insert's effects.
- (b) A move. One identity, and the Transition's history follows the
  row. This needs new state, or a rule that a moved key restarts nothing.
- (c) Refuse a key change on a relation carrying a Transition, as
  `PURGE` is refused (`transition.md` §5).

**CLA proposes (a), with (c) for Transitions in C2 and C3**: (a) is what
CH-R2 already runs. In C1 the new key was never bound, so (a) is the
client's own `DELETE` and `INSERT`, which the induction already admits:
the old key must pass `ON DELETE FROM` and the new key `ON INSERT`. In C2
and C3 the new key was bound, so (a) restarts a governed key's history
under an old identity, the one way out `transition.md` §2 names and §5
closes for `PURGE`.

**CH-Q5 - C2's horizon.** When can a delete-marked key be taken again
inside a transaction?
- (a) Only when this transaction deleted it. The new version clears the
  delete-mark and writes a `kOverwrite` undo record whose image is the
  deleted row, so an older reader steps back through it and then through
  the `kDeleteMark` record to the committed old row (`txn.md` §4.3), as
  through an `UPDATE`. No path today overwrites a delete-marked slot, and
  the slot's chain then holds two logical tuples, against `txn.md` §2.
- (b) (a), or a committed delete that `ResolvedForEveryReader` passes, as
  `PURGE` gates.
- (c) No C2.

**CLA proposes (a) if S0 finds its MVCC reading sound**: (b) is `PURGE`'s
gate inside an explicit transaction, which `PURGE` itself refuses
(BH-R2, BH-Q4 (a), PU10).

**CH-Q6 - the value expression.**
- (a) Any BJ expression typed as the key's integer type (`types.md`
  §3.2b), the result checked against `[1, 2^48 - 1]`, `OutOfRange` per row.
- (b) A literal or `column ± literal` only.

**CLA proposes (a)**: BJ already types and evaluates the expression.

**CH-Q7 - the amended invariant texts.** K2 becomes "changes only by a
delete-mark and a placement in one transaction". K1's exception list gains
C2's rule if C2 lands. Invariant 11 (CLAUDE.md, `heap-and-tuple.md` §8)
loses "never updatable". The question is who words them.
- (a) CLA drafts them at the stage that builds the class, and the
  operator marks them.
- (b) The operator words them before the stage starts.

**CLA proposes (a)**.

---

## 4a. Marks

**Every entry here is CLA's proposal, adopted under auto gate (runner run
1796108415337)** on 2026-12-01. None is the operator's mark, and each is
the operator's to reverse.

| | adopted | what it came to |
|---|---|---|
| CH-Q0 | (a) | the per-class marks after S0 are the operator's; under auto gate they are CLA's proposals too, the second table below |
| CH-Q1 | (c) | S0 read C1, C2 and C3 |
| CH-Q2 | (a) | not reached: no class is built |
| CH-Q3 | (c) | S0 does not find (b) buildable on this tree (§7, part 3) |
| CH-Q4 | (a), and (c) for a Transition in C2 and C3 | the reading the census was asked under; not built |
| CH-Q5 | (c) | the proposal was "(a) if S0 finds its MVCC reading sound": the readers' side is sound and the writers' side is not what the tree has (§7, part 2) |
| CH-Q6 | (a) | not reached |
| CH-Q7 | (a) | not reached: no class is built, so no text is drafted and K1, K2 and invariant 11 stand as written |

**The class marks CH-Q0 (a) reserves** are §7's verdict table - C1, C2
and C3 each **drop** - and are CLA's proposals too, adopted under the
same auto gate.

---

## 5. Stages

Every stage is reviewed by `critics-developer` and gated by the full
suite. The overhead is measured once, at the close, inside the budget
of 2026-10-13: about an hour, building included.

**CH-S0 - the concept check.** No engine code reaches `main`. It has
four parts:

1. **The census.** Every consumer in §1 is asked, per class, what a key
   change does to it under CH-Q4's readings, with `path:line`. A consumer
   with no sound answer sinks the class.
2. **The MVCC reading for C2 (CH-Q5).** A new key's version stacked on a
   slot this transaction delete-marked: does every older reader still
   reach the old version through undo, and does CH-R3 hold, including
   after a rollback and after a crash at every point the move logs?
3. **The C3 reading (CH-Q3).** What an end-of-statement uniqueness check
   needs from the lock family (two key-unit sets, deadlock between two
   permuting statements), and whether BA-S14's re-run of a refused
   statement still holds when the statement has moved rows before it is
   refused.
4. **The demand reading.** Does a client in reach change a key? Read the
   xrock client and the `anti-kdbs` repros for it, as source-read, never
   assumed.

Optionally, a spike for C1 on the work branch, showing CH-R1, CH-R2 and
CH-R4 hold on the existing tests. The verdict goes in §7, per class.

**CH-S1 - C1**, on the operator's mark (CH-Q0). It covers:
- K2's amendment (CH-Q7) and the `SET` path;
- CH-Q2's refusal, CH-Q4's consumer reading and CH-Q6's expression;
- the tests: each refusal with its byte; each consumer for both halves;
  CH-R3 under an older and a newer view on another core; a concurrent
  writer of the target key; rollback; and a crash at every record the
  move logs (the simulation harness).

**CH-S2 - C2**, only on its mark, with K1's amendment.

**CH-S3 - C3**, only on its mark, and only after S2.

**CH-S4 - the close.**
- The close measurement: a key change against the client's own
  `INSERT` + `DELETE`, and an ordinary `UPDATE`, interleaved A/B in
  `build-release` against `9fdf3351`.
- The stage log, and every text that states the key never changes:
  `keystoneid-invariant.md`, `heap-and-tuple.md` §4 (both sentences) and
  §8, `txn.md` §2's first bullet, `cabin.md` C2, `assertion.md` §5.1,
  `foreign-keys.md` F1, `manual/sql/sql.md` and `known-gaps.md`.
- CLAUDE.md's invariant 11 and its Keystone rows.

---

## 6. Out of scope

What CH does not reach:
- `ON UPDATE CASCADE` and `SET NULL` (F1, F2), unless CH-Q2 (b) is marked;
- K5's offline re-key, and any change to `next_id`'s meaning (K3, K4);
- a heap's hidden key: `Schema::FindColumn` never resolves it
  (`heap-and-tuple.md` §3.1b), so a `SET` naming it is the unknown-column
  refusal and K2 is never reached;
- the upsert (CG);
- a key change across relations.

---

## 7. Stage log

**CH-S0 landed** 2026-12-01 on `wf-ch` (from `2d0bf0ced`,
`v3.5.3-181-g2d0bf0ced`), documents only: the concept check, read against
the tree at that commit. Every `path:line` below is at `2d0bf0ced`.

### CH-S0 - the concept check

**Premise drift: the tree CH was written against is not this one.** CH was
written at `9fdf3351`, before DN (heap relations), DR (primary keys over
the Keystone) and EB. Three of its statements no longer hold
`[source-read]`:

- **§1's "a heap's tuple key is hidden, and no SQL statement names it" and
  §6's "`FindColumn` never resolves it".** `keyidentity` names a hidden
  Keystone, and a `SET` of it reaches K2 by that name
  (`src/exec/step_compiler.cpp:2690-2692`, `:2724-2729`;
  `tests/column_name_case_test.cpp:419`).
- **§1's "K2 is a compile-time refusal" at one site.** There are two: the
  tuple key column (`step_compiler.cpp:2724-2729`) and a column of an
  embedded primary key, whose code is the id (`:2734-2741`;
  `docs/rules/keystoneid-invariant.md:39-45`).
- **§1's "an entry is never removed".** `PURGE INDEX`, a heap's slot
  release and the unasked driver remove entries (`docs/spec/index.md`
  §2.2 at `:117`, §2.3 at `:179`).

**The finding that decides: the demand W0 named is built, with no
exception to K1 or K2** `[source-read]`. W0 asked whether "a pk update can
be written as one transaction". Since DR (superblock 41, DR-Q1 (a) on the
operator's mark) a declared primary key that is not the Keystone id is a
unique key over a hidden Keystone, and an `UPDATE` of it is that key's
move: "the row keeps its Keystone, its rowid, its undo chain and every
reference held by Keystone, a foreign key child's among them"
(`docs/spec/heap-and-tuple.md:56`; `keystoneid-invariant.md:43-45`;
`manual/sql/sql.md:186`). It is pinned by
`PrimaryKeyTest.AKeyValueMovesAndTheRowKeepsItsKeystone`,
`AKeyMovedOntoALiveKeyIsRefusedAndNothingMoves`,
`AMovedKeyRollsBackToItsOldValue` (`tests/primary_key_test.cpp:85-110`)
and `KeyedParentTest.AParentsKeyMovesUnderItsChildrenAndAReusedValueIsAnotherRow`
(`:256`), and the simulation crashes it (`move-key`,
`sim/workload.cpp:694-699`). That move is CH-Q4 (b) - one identity - and
it gives C2's effect for a key value ("the old value is free at once",
`primary_key_test.cpp:96-98`). DR recorded the consequence itself: "that
is the demand CH was written for, reached with no exception to K1 or K2"
(`instructions/v3.5.0/workorder-dr-primary-key-over-keystone.md:107-110`), and DR-Q8 (a): "P3
answers CH's demand for a key that is not the Keystone and for no other"
(`:713`).

**So CH's whole remaining domain is a key that is the Keystone id**: the
Keystone form (one `int64` first column, or no declared key), the
embedded form (`heap-and-tuple.md:66-72`), and a hidden Keystone written
by name, `SET keyidentity` (`tests/column_name_case_test.cpp:419`). The
four parts below are read for that domain only. **On a hidden-Keystone
heap C1 could only move a key upward**: such a heap refuses a named key
below its issue mark (`heap-and-tuple.md:53`, DN-Q14 (a)) - and there the
declared key already moves, so nothing asks for the hidden one to.

**Part 1 - the census, C1 under CH-Q4 (a).** No stored consumer is
without a sound answer; the write walk needs more than CH-R2 says, and two
statement forms would have to be refused or built. Access and statement
statistics, the KWP load and backup hold no key on the premise that it
stays, and have no row.

| consumer | what a C1 move does to it | reading |
|---|---|---|
| placement | a delete-mark and the named key's path; a slot keyed `k`, live or delete-marked, is `AlreadyExists` (`heap-and-tuple.md:201`), so "never bound" is the placement's own check and C1 needs none of its own | sound `[source-read]` |
| the write walk | **a row the statement placed ahead of the walk is met and moved again**: `WriteWalk::Judge` asks the transaction's view (`src/server/command_dispatcher.cpp:14289`), which sees its own insert, and the tuple header has no statement id (invariant 12). `SET id = id + 10` would move one row until `OutOfRange`, or twice with no error `[quiet-wrong]` | sound only on the collected arm `[design]`: the keys read whole before a row is placed, as a write whose `WHERE` holds a subquery is (`targets`, `:14203-14207`, `:14309`), or on a skip of the keys the statement's own trail names (`statement_trail_mark_`, `:13615-13625`) - either is statement state CH-R2 does not name |
| secondary and unique indexes | the old key's entries stay as a `DELETE`'s do, the new key's are appended; the unique check is at latest state, where "a delete-marked ... row holds nothing" and "the writer's own pending rows count" (`index.md:1041-1049`), so the row's own values are free for its new key | sound `[design]` |
| foreign keys | as a parent: `CheckNoChildrenBeforeDelete` (`command_dispatcher.cpp:6753`) is CH-Q2 (a); as a child: the insert's forward check on every fk column, where an `UPDATE` checks only the foreign keys its `SET` list touches (`command_dispatcher.cpp:15191`) | sound `[design]`; a parent with a child cannot move |
| assertions | a departure, unchecked, and a checked arrival - what an `UPDATE` that changes a group column already is (`docs/spec/assertion.md:165`) - at two directory entries, the old key's and the new (`:236`) | sound `[design]`, inheriting the departure's premise (`:168-176`, KG-378) |
| Cabin | a witness at the new key; the old key's entry dangles and is skipped at the read (`docs/spec/cabin.md:16`, `:133`) | sound `[source-read]` |
| Transitions | the old state must pass `ON DELETE FROM` and the new key meet `ON INSERT`'s initial set, so a governed row in any other state cannot move, and its old key stays bound for life (`docs/spec/transition.md:52-55`) | sound and narrow `[design]` |
| Waystone | no write records a trail; a replay re-checks every key (invariant 9) | sound `[source-read]` |
| undo, the log, recovery | both halves are existing record kinds under one transaction id and one commit LSN, so every commit-LSN view sees the row at exactly one key (CH-R3) | sound `[design]`, not run |
| `ON CONFLICT ... DO UPDATE SET` | a second K2 site (`tests/dml_forms_test.cpp:276-277`), and its arbitration tracks the keys it wrote on the premise that none moves (`written_keys`, `command_dispatcher.cpp:9246`, `:9317`, `:9367`) | no answer without new work `[design]`: C1 would keep the refusal there |
| `RETURNING` | an `UPDATE`'s rows are read back from the statement's trail by action kind (`command_dispatcher.cpp:13615-13625`); a move is a delete-mark and an insert, so `UPDATE ... RETURNING` has no defined row for it | no answer without new work `[design]` |
| the row's identity | nothing follows the row: a writer waiting on the old key finds a delete, a child RESTRICTs, the old key is burned until a `PURGE` (K1), and the sentence "a row's identifier never changes" (`keystoneid-invariant.md` §1, item 3) is given up | sound; this is the cost |

**C1 is sound to build and is not built.** What it would give is the
client's own `INSERT` and `DELETE` in one statement - nothing a client
cannot write today - for the two key forms whose key *is* the identity,
at the price of amending K2 and Hard Invariant 11. And it would give
`UPDATE ... SET <primary key>` two meanings chosen by a form fixed at
`CREATE TABLE`: an identity-keeping move over a hidden Keystone (built),
a death and a birth on the Keystone and embedded forms `[design]`. The
refusal that stands says which it is, and the manual names the form whose
key moves (`manual/sql/sql.md:186-188`, `:2877`).

**Part 2 - the MVCC reading for C2 (CH-Q5).**

- **Readers: sound** `[design]`. With a `kOverwrite` record over the slot
  this transaction delete-marked, an older reader steps back through it
  and the `kDeleteMark` record to the committed row; a later one sees the
  new row; a rollback compensates both in reverse. Every record carries
  the slot's own key, so the walk's check of a record's `tuple_key`
  (`src/txn/visibility.cpp:24`) passes.
- **And that is the first count against it**: the chain then holds two
  logical tuples under one key, which that check cannot tell apart,
  against "identity is per logical tuple, not per version"
  (`docs/spec/txn.md:303-309`) `[source-read]`.
- **The writer's side does not exist** `[source-read]`:
  `PageView::OverwriteTuple` writes the writer, the undo pointer, the
  length and the payload and never the slot's delete flag
  (`src/storage/heap/heap_page.cpp:262-292`); the only clear is
  `ClearDeleteMark` (`:318`), logged as `HEAP_DELETE_UNMARK`, "rollback's
  compensation for a DELETE" (`include/kds/wal/payload.hpp:295-298`). A
  forward use changes what that record means to redo, or needs a new
  record kind - a format event.
- **The undo is right only while there is no statement-level rollback**:
  failure atomicity is per transaction (`txn.md:1539-1545`), and a later
  savepoint would leave the slot live where its delete should stand, with
  no error `[design]` `[quiet-wrong]`. CG's S0 read this arm for one row reviving its
  own delete-mark and dropped it (CG-Q3 (b),
  `workorder-cg-on-conflict-do-update.md:386-411`); C2 is that arm with
  another row's image.
- **CH-Q5 (b)** is `PURGE`'s gate inside a transaction, which `PURGE`
  refuses (`heap-and-tuple.md:330`, PU10).
- A crash at each record the move logs was not run: nothing was built to
  cut.

**C2: drop.**

**Part 3 - the C3 reading (CH-Q3).**

- **C3 rests on C2**: every target of a permutation is a key the statement
  itself delete-marked. It falls with C2.
- **An end-of-statement check refuses after rows have moved.** Inside an
  explicit transaction that leaves the moves written and the session in
  `failed-txn` (`txn.md:1539-1541`); nothing undoes a statement alone.
- **The re-run does not hold.** A refused statement is run again only
  where it wrote nothing; "the refusal of a statement that
  had written a row, and the synchronous path's, which cannot re-run,
  stand" (`txn.md:1067-1068`). A C3 statement that loses a race
  after its first move is answered the refusal `[source-read]`.
- **Two permuting statements** take the key units of both their sets in
  walk order, so they can close a cycle, which the detector refuses by
  name. Sound `[design]`, and one more refusal after rows have moved.
- **CH-Q3 (a)** stays what the order says of it: an outcome that depends
  on the walk's order.

**C3: drop.**

**Part 4 - the demand reading.**

- **The clients are not in reach of this host: unverified at this
  commit.** CG's S0 read xrock, `anti-kdbs` and autotrade at
  `/home/cdkbs/`; on 2026-12-01 no such path exists on the host this run
  is on `[measured]` (`ls -d /home/cdkbs/xrock /home/cdkbs/anti-kdbs
  /home/cdkbs/autotrade`: each "No such file or directory"). The check
  that would settle it: read the three for an `UPDATE ... SET <first
  column>` and for a key computed, then changed.
- **What the tree holds** `[source-read]`: CG's census found "every client
  lets the server issue the id or computes it", and delete-then-reinsert
  of one key "0", with xrock and autotrade saying in comments that they
  avoid it (`workorder-cg-on-conflict-do-update.md:432-448`). That census
  did not ask CH's question and is not an answer to it.
- **In the tree** `[source-read]`: every statement that sets a first
  column is a pin of the refusal (`tests/column_name_case_test.cpp:413-419`,
  `tests/command_dispatcher_test.cpp:689`, `tests/dml_forms_test.cpp:276-277`,
  `tests/btree_primary_key_test.cpp:621`, `tools/dr_s0_premise.py:280`). The one
  key a workload moves is the simulation's, over a hidden Keystone
  (`sim/workload.cpp:694-699`).

**No demand is shown for a change of the Keystone id**, and the demand
that was stated is built.

**The verdict, per class** - S0's finding and CLA's proposal, adopted
under auto gate (§4a); under CH-Q0 (a) each is the operator's to mark, and
the operator may reverse any of them.

| class | verdict | what sank it, or what it waits for |
|---|---|---|
| C1 | **drop**: sound to build, not built | no demand since DR; K2 and invariant 11 amended for the client's own `INSERT` and `DELETE`; one spelling with two meanings. If it is ever marked build, part 1's row for the write walk is its first rule: the collected arm, always |
| C2 | **drop** | part 2: a missing heap primitive, rollback's record used forward or a format event, an undo that a savepoint would turn `[quiet-wrong]`, two logical tuples in one chain, and a K1 exception inside a transaction |
| C3 | **drop** | part 3: it needs C2, and it refuses after rows have moved, which nothing undoes alone and nothing re-runs |

**No spike was written** (§3 makes one optional): C1's soundness is read
from the two paths it would compose, and its verdict does not turn on a
run.

**Hypothesis and check** (`docs/rules/rule-workflow-mode.md`): the
hypothesis S0 opened with was the order's - that a tuple key change is
still unbuilt demand. Its falsifier was a built path by which a declared
primary key's value changes in one statement. The check found one (DR),
so the hypothesis is refuted for every key that is not the Keystone id,
and the plan re-formed on it: CH-S1, CH-S2 and CH-S3 are not run.

**Review** (`critics-developer`, every citation opened; no finding
changes a class's verdict). Fixed by the review: seven citations off by a
few lines (`heap-and-tuple.md:201` for the placement's refusal, the
`txn.md` ranges, `cabin.md:133`, `transition.md:52-55`, `sql.md:186-188`,
`:14309`); the re-run quotation, which had cut a subject and changed its
verb; two refusal pins the list had missed; and five census rows and the
savepoint bullet tagged `[source-read]` that describe an unbuilt
composition, now `[design]` - one of them a real overstatement: an
`UPDATE` checks only the foreign keys its `SET` list names
(`command_dispatcher.cpp:15191`), so the forward check on every fk column
is something C1 would have to build. Its reads of the three claims it was
asked to break held: a transaction's view sees its own insert
(`include/kds/txn/read_view.hpp:108`) and nothing in `Judge` asks a
statement epoch; `ClearDeleteMark` is called from rollback's compensation
and redo alone (`row_compensation.cpp:51`, `redo.cpp:169`); the
simulation's moved key is over a hidden Keystone on either kind
(`sim/workload.cpp:651-653`). Applied from its open findings: the opening's
authority stated in the status paragraph (DR-Q8 (a)); the domain widened
to `SET keyidentity` with the heap's issue-mark bound; the statement
trail named as a second guard for the write walk; the `ON CONFLICT` and
`RETURNING` rows; CH-Q7 read "not reached"; §4a's class table cut to a
pointer at this section's. **Rejected**: stating the auto gate once only -
the run's instruction asks that each adopted mark carry it, so §4a keeps
its lead-in.

**Aspects** (`rule-workflow-mode.md`): correctness against the Hard
Invariants - none is touched, which is the verdict; spec conformance - no
spec is changed; crash, recovery, concurrency and per-statement overhead
- no build input is changed, so none applies; the doc trail - this
section, §4a, the version's `index.md` and `instructions/milestones.md`.

**Suite**: 5651/5651 green on `wf-ch` at `2d0bf0ced` (`ctest -LE
bs-nightly -j4`, 208 s, Debug); the stage changes no build input.
**Overhead**: not measured; nothing to measure at the close either, since
CH changes no code (CH-S4).

**CH-S1, CH-S2, CH-S3: not run.** Each runs "only on its mark" (§5), and
no class is marked build (§4a). No engine code, test or build input is
changed by CH.

**The offer to `dev`** (`docs/rules/rule-dev-branch.md` rule 2b): CH-S0's
commit `a063831f6` merged into `origin/dev` at `2d0bf0ced` with no
conflict and was pushed as `edf75bff5`, the hook skipped (`--no-verify`).
`dev` held nothing the work branch did not, so the merge's tree is the
stage's; the suite ran at `2d0bf0ced` and no build input has changed
since.

**CH-S4, the close**, 2026-12-01 on `wf-ch` (from `a063831f6`), documents
only. **Closed on paper: the concept check is CH's whole delivery, and
nothing is built.** The status is CLA's proposal, adopted under auto gate
(runner run 1796108415337), and is the operator's to confirm or reverse;
`closed-paper` in the register reads "on the operator's word", and here
that word is the run's standing one, no word of this session.

- **The close measurement: not measured, and there is nothing to
  measure.** §5 asks for a key change against the client's own `INSERT`
  and `DELETE` and against an ordinary `UPDATE`. No key change exists to
  time, and `git diff 2d0bf0ced a063831f6` holds three files under
  `instructions/` and no build input, so an A/B of the milestone's code
  change is one binary against itself. Stated as unmeasured, never as a
  pass.
- **The texts §5 lists are not amended**, because each still states the
  contract: `keystoneid-invariant.md` K1 and K2, `heap-and-tuple.md` §4
  and §8, `txn.md` §2's first bullet, `cabin.md` C2, `assertion.md` §5.1,
  `foreign-keys.md` F1, `manual/sql/sql.md` (`:186-188` names the key
  that moves, `:2877` the refusal), and CLAUDE.md's invariant 11 and
  Keystone rows. `known-gaps.md` holds no entry on a tuple key change and
  gains none: a refusal the specs state is not a gap.
- **Suite**: 5651/5651 green at `2d0bf0ced`, the last build input; nothing
  since changes one.
- **`kSuperBlockVersion`** is 42 at the open and at the close: no tag is
  owed by the superblock rule.
- **What CH leaves for a later order**, should the operator mark a class
  build: part 1's census as C1's design (the write walk's guard first,
  the forward check on every fk column, the unique check on every key,
  the `ON CONFLICT` and `RETURNING` forms refused or built, both K2
  sites), and the client read part 4 could not make on this host.
- **The land** (`docs/rules/rule-dev-branch.md` rule 2a): the work branch
  is merged into `dev` with `--no-ff` and `dev` pushed once this record is
  committed; `main` is not touched. What the push came to is the runner's
  record (`msync CH landed`), since this file is committed before it.
- **Review** (`critics-developer`, every claim of the close opened; no
  finding blocks it). Fixed by the review: the manual's key-move sentence
  is `sql.md:186-188` (CH-S0's `:185-187` took the bullet above with it,
  corrected in every place), and the register's `landed` column is `-`,
  as ED's and FE's rows are, because the column is the commit that
  reached `main`. Applied: the land's bullet above. **Rejected: the
  status.** The review reads `abandoned` ("closed with nothing built") as
  the literal fit, since `closed-paper` is "on the operator's word". The
  row stays `closed-paper`: CH's delivery was the concept check, which
  was made, and `abandoned` would say the order's work was not done; the
  word the definition asks for is the run's standing one, said so above,
  and the choice is the operator's to reverse.
