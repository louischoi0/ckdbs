# Work order KEY-AA-001 - a tuple key rebound and updated: K1 and K2 lifted, the delete-marked row retired by the engine, and `PURGE` removed

Status: **WRITTEN 2026-12-04, not opened** (`raft-marks-2026-12-04.md` §19).

Written 2026-12-04 by CLA in a claude.ai session on
`key-aa-001-key-rebound-and-updated`, a branch of the session's clone, from
`393f95fb` (`origin/dev`), documents only, on the operator's words of
2026-12-04, given in Korean and rendered here (`raft-marks-2026-12-04.md`
§19):

- *"The delete mark was made because the tuple key was once given an
  immutable property; now I will lift that."*
- *"Proceed. First, the PURGE statement is deleted, the PK's immutability is
  removed too, and the PK's fixation to an integer must be removed."*
- *"For now, for the btree only, keep the PK's integer fixation."*
- *"The PURGE statement is deleted."* *"K1 is lifted."*
- *"A key update should work, I think."*

`001`: it follows no order (`rule-document-ids.md` §2.3). It takes one
candidate over from TXN-AA-002 (C4, rows retired unasked), which that
order's S2 did not propose and left to the operator's own mark (its R6);
§8 says what that order still owns.

**Nothing was built, run or measured for this file.** Every figure is
quoted from the record named beside it; every source statement was read in
the tree at `393f95fb`.

Tags: `[operator]` the operator's word; `[source-read]` (`path:line` at
`393f95fb`); `[measured]` quoted from a record; `[derived]`; `[design]`
CLA's proposal; `[assumed]`; `[quiet-wrong]` a wrong choice turns a
refusal or a wait into a wrong answer with no error.

Inside this file `S0`, `R1`, `Q1` are `KEY-AA-001-S0`, `-R1`, `-Q1`.

## 0. What KEY-AA-001 is

Four changes to what a tuple key is, in the order they can be built:

1. **K1 lifted** `[operator]`. A committed key that was deleted is free to
   be named again with no statement of the operator's. Today it stays bound
   until `PURGE` (`docs/rules/keystoneid-invariant.md` K1, hard invariant
   11).
2. **The delete-marked row retired by the engine** `[design]`, which is
   what K1's lifting needs to mean anything for space: with `PURGE` gone
   nothing else retires a user relation's delete-mark (§1.2).
3. **`PURGE FROM` removed** `[operator]`, once 2 stands.
4. **K2 lifted** `[operator]`: `UPDATE` may assign the tuple key.

What stays `[operator]`: **on a btree the primary key's forms are as they
are** - the Keystone, embedded and hashed forms of
`docs/spec/heap-and-tuple.md` §3.1c, and the Keystone a 48-bit integer
(hard invariants 5, 7). This order changes no key form.

**What this order does not buy by itself**: a queue relation's
oldest-row walk costs about 2 µs a leaf whether the leaf's slots are
delete-marked or retired (`txn-aa-002-s2-decision.md` §0.2, `[derived]`
there from S1's figures), so retiring
rows does not bound that walk; removing or skipping emptied leaves does.
That is Q7.

**The delete-mark itself stays** `[source-read]`, `[design]`. It does two
jobs, and K1 owns one of them (§1.1). A `DELETE` that removed the slot at
once would hide the row from a reader entitled to it. So the shape that
remains is a deferred retire, as every MVCC engine has one; what this
order decides is who runs it and when a key is free.

## 1. What was read

### 1.1 A delete-mark does two jobs `[source-read]`

- **A `DELETE` is a delete-mark**: the slot's `DELETED` flag and the
  deleter's `trx_id`, the tuple bytes left in place for snapshots that
  predate it (`docs/spec/heap-and-tuple.md:109`).
- **Job one, K1's tombstone.** A `DELETED` slot keeps its key, so a deleted
  key named again is refused `AlreadyExists` (`heap-and-tuple.md:222`,
  BD-R4).
- **Job two, the version a reader before the delete still reads.** A
  delete-mark by a writer the view cannot see leaves the prior version
  visible (`include/kds/txn/visibility.hpp:64`, `ClassifyFor`;
  `docs/spec/txn.md` §4.3). The delete's undo record carries no image
  (`txn.md:444`, `kDeleteMark = 2`, "image empty - a delete-mark changes
  no bytes"), and its rollback clears the flag
  (`txn.md:1527`, `ClearDeleteMark`). **So the deleted row's bytes exist in
  the leaf slot and nowhere else.**
- **An insert writes an undo record and leaves the slot's `undo_ptr` 0**
  (`txn.md` §3.6, `:535-546`): a `kInsert` record, image empty, is a link
  in its transaction's chain, and "the only writer that ever leaves
  `undo_ptr == 0` is an insert". The comment at `visibility.hpp:70-73`
  ("an INSERT writes no undo record") is stale against it; S2 corrects it.
- `[derived]` Lifting K1 removes job one. Job two is K1's neighbour, not
  K1.

### 1.2 Nothing retires a user relation's delete-mark but `PURGE` `[source-read]`

- `heap-and-tuple.md:371`: "a delete-marked user row is retired only by
  `PURGE` (§4.1c), and nothing compacts a relation for space".
  `docs/inflight/known-gaps.md:1421` (KG-059): an engine-internal purge
  "still owes a keyed, never-visible tombstone in the row's key position",
  and none is built. That debt is K1's: with K1 lifted the retired slot
  owes no key.
- **Two unasked retires exist, and neither is a user btree's.**
  `Catalog::RetireDeleteMarks` walks catalog chains
  (`src/catalog/catalog.cpp:1170`). `exec::HeapSlotRelease`
  (`include/kds/exec/heap_release.hpp:80`), stepped by core 0's `system`
  task every 50 ms, retires on a hidden-Keystone heap "each tombstone whose
  deleter every reader has passed, as `PURGE` does", purges every index,
  verifies and frees the slot (`heap-and-tuple.md:51`). A declared-Keystone
  heap keeps its tombstones until a `PURGE` (same line).
- **Index entries are a separate debt.** Nothing on the write path
  reclaims an entry (`docs/spec/index.md:97`); `PURGE INDEX` and the opt-in
  `index_purge_driver` (off by default) do. A row `PURGE` removes no index
  entry (`heap-and-tuple.md` §4.1c, "What it leaves").

### 1.3 `PURGE`'s rule, which the retire inherits `[source-read]`

`heap-and-tuple.md` §4.1c (BH, PU1 to PU12):

- **PU2, PU3**: a slot is a target when it is delete-marked, its deleter
  is not in flight, and `TransactionManager::ResolvedForEveryReader(deleter)`
  holds.
- **PU12**: under the leaf's exclusive hold the slot is skipped unless it
  is still the tombstone the judged deleter stamped.
- **PU6**: retire first (`SLOT_RETIRE` at `kNoTxnId`), the version's spills
  released second (`VARHEAP_RELEASE`).
- **The horizon's obligation**: every view that can read a superseded
  version of a user row is registered with the horizon, or reads only
  latest state, or is excluded by a relation `X` (BH-S1's Census A). A new
  kind of view must be shown to be one of those. `[quiet-wrong]`.
- **A retired slot keeps its directory entry and bytes**; a full leaf with
  a retired slot is compacted before it is split
  (`btree::CompactLeafAndInsert`), and a leaf below its relation's insert
  point is never filled again.

### 1.4 What rests on K1 `[source-read]`

`docs/rules/keystoneid-invariant.md` §1 names four things K1 buys:

1. **Snapshot-safe resolution**: a key freed and placed again while an old
   snapshot still sees the prior tuple makes a lookup resolve to the wrong
   incarnation. `PURGE` is the horizon rule "built for one statement".
2. **`(oid, tuple key)` unique for life up to a `PURGE`**: every structure
   that keeps the pair past a write verifies it against the row now there
   (BH-S1's Census B), so "dangling => skip" is sound.
3. **Audit posture**: "never reissued except by an explicit, logged
   `PURGE`".
4. **No incarnation checks on ids.**

Also resting on it:

- `docs/spec/transition.md:167` (§5): `PURGE` is refused on a relation
  carrying a Transition, because a freed key could restart a governed
  row's state history.
- `docs/spec/foreign-keys.md:14-19` (F1): a child's column holds the
  parent's Keystone id, and "bought outright by K1/K2": `ON UPDATE
  CASCADE` does not exist because the referenced key is immutable, and a
  stored reference names a different committed parent only after a
  `PURGE`. `[derived]` With K1 and K2 lifted both sentences are open: Q3,
  and S0 reads what keeps a child from naming a parent placed at a freed
  key.
- `CLAUDE.md`, "What This Project Is" item 1 names "a tuple identity that
  is never rebound (Keystone)" among the declared invariants, a purpose
  settled as CF-Q6 (b). `README.md:56` carries the same promise as
  "Issue-once identity". **Contradiction with the operator's word of
  2026-12-04, reported, not resolved here**: Q9.

### 1.5 K2 as built `[source-read]`

- An `UPDATE` that targets the tuple key column is refused `Unsupported`
  at compile (`src/exec/step_compiler.cpp:2725`;
  `keystoneid-invariant.md:39`), and so is one that targets a column of an
  embedded primary key, where the columns are the id spelled out.
- A primary key that is a unique index over a hidden Keystone (the hashed
  form, a heap's key) is not the id, and its value may change already
  (`heap-and-tuple.md` §3.1b, §3.1c).
- The operator's earlier consideration, 2026-10-31 (not marked then): give
  up a key `UPDATE` and let a user write delete, purge and insert in one
  transaction. `[operator]` Today's word replaces it: the key updates.

### 1.6 What TXN-AA-002 read

- `[measured]` With no `PURGE` (arm M), the C02 oldest-order read's client
  mean rose from 0.230 to 0.680 ms between the window's first and last
  30 s, and the relation held 305,929 delete-marked rows at the window's
  end. With a `PURGE` every 10 s (arm P): 8,703 rows, Delivery's p90
  3.34 s against 24.0 s, and the read still rose 0.208 to 0.476 ms
  (`txn-aa-002-s1-switches.md` §0, §1.2; one rep an arm).
- `[derived]` there from S1's figures: the walk is paid in leaves, 2.04 µs
  a page over delete-marked slots and 1.88 µs over mostly retired ones
  (`txn-aa-002-s2-decision.md` §1.2).
- That order's S2 called C4 "dominated" **under K1**: it "widens K1 and
  buys what P already buys on a schedule" (its §0 item 3). `[derived]` With K1
  lifted by the operator's word the first clause no longer weighs; the
  second stands, and is why Q7 exists.
- An unlink of an emptied leaf reopens the write descent's coverage check
  and move-right (DK-R5, `heap-and-tuple.md` §5), `BtreeSeekLeaf`'s
  argument and a parked walk's resume, and needs a logged record
  (`txn-aa-002-s2-decision.md` §3.2). Every one is `[quiet-wrong]`.

### 1.7 `PURGE`'s surface `[source-read]`

- The head: `src/parser/parser.cpp:4077`,
  `src/server/command_dispatcher.cpp:2112`, `:2421`; the row purge's run
  around `command_dispatcher.cpp:21065` to `:21258`; the horizon wait
  `:1310` to `:1318`; `exec::PurgeKey` (`src/exec/purge_key.cpp:44`,
  `include/kds/exec/purge_key.hpp`).
- `stats::RelationWrite::kPurge` counts its rows
  (`command_dispatcher.cpp:21258`).
- The refusal text of a deleted key named again ends "PURGE frees its key"
  (`heap-and-tuple.md` §4.1, refusal 2).
- **`PURGE` is three statements, and the operator's word is read as the
  first**: `PURGE FROM` (rows), `PURGE INDEX` (`index.md` §2.2), and
  `ALTER TABLE ... PURGE DROPPED COLUMNS` (`docs/spec/alter.md` AL11).
  Q5.
- At least twelve suites under `tests/` run `PURGE FROM` (`grep -rl
  "PURGE FROM" tests`), among them `purge_key_rig_test.cpp`,
  `btree_primary_key_test.cpp`, `transition_test.cpp`,
  `lock_family_test.cpp`, `varheap_carry_crash_test.cpp`.

### 1.8 What is not verified

1. That BH-S1's Census A and Census B still hold at `393f95fb`. Views and
   key-keeping structures added since BH closed (the hashed and embedded
   forms, a template's kept chains, a kept compiled `SELECT` of tuple key
   descents, plans) were not re-read. S0.
2. What a delete's undo record lets a later pass find: it carries the
   tuple key (`txn.md:438`, "every type carries it"); whether the undo
   recycle can name the leaf without a descent was not read. S0.
3. Every walker of an undo chain other than the visibility predicate:
   `ResolveThroughUndo`, recovery's and a loser's undo, and what judges an
   index entry owed (`index.md` IX2a). C1b puts a deleted version in the
   middle of a chain, and each must be shown to read it. S0.
4. Whether any reader takes a slot's bytes without `Classify` and so would
   read a version placed over a tombstone (Q1 (b)) as the old row. S0, S1.
5. What a key `UPDATE` owes a heap row, whose rowid is kept for life and
   whose Keystone index entry names it. S0.
6. Whether anything in this order moves `kSuperBlockVersion` (a new undo
   or log record kind for Q1 (b), `sys.tables` fields). S0.
7. The cost of any of it. Nothing here is measured.

## 2. The candidates `[design]`

### 2.1 When a deleted key is free (Q1)

A named `INSERT` descends to the one leaf that may hold its key and meets
a delete-marked slot keyed `k`.

- **The deleter is in flight**: the insert waits for its decide, as a
  named key meeting an undecided insert of it does today.
- **The deleter is resolved for every reader**: the insert retires the
  tombstone and takes the slot, under the one exclusive hold it has.
  PU12's order, without the statement.
- **The deleter is committed and some reader cannot see it yet.** Two
  shapes:
  - **C1a - wait for the horizon.** The insert polls as `PURGE` does and
    is refused `TxnConflict retryable=1` at a bound. Simple, and K1's
    hazard 1 is closed by the same rule `PURGE` used. One idle older
    snapshot refuses every reuse of every key deleted after it (KG-060's
    first clause, moved from an admin statement onto ordinary inserts).
  - **C1b - the new row is the slot's next version.** The insert writes
    over the tombstone as an `UPDATE` writes over a row: its undo record
    carries the tombstone's image and its deleted flag, and the slot's
    `undo_ptr` chains to it. A reader before the delete walks to the old
    row; one between the delete and the insert finds a deleted version
    and no row; a later one reads the new row. No wait, and no
    incarnation: one key, one chain. It needs an undo record that
    restores "deleted", which the delete's own record does not carry
    (§1.1), a slot whose `undo_ptr` is not 0 after an insert (§1.1's
    "only writer" sentence), a proof that every reader of the slot
    classifies before it reads (§1.8 item 4) and that every other walker
    of the chain reads a deleted version in its middle (§1.8 item 3).
    The tombstone is then never retired as a slot, so the deleted
    version's spills need their own release. `[quiet-wrong]`.

**On a heap whose Keystone is declared** a deleted key is refused through
its Keystone index entry, not a leaf slot (`heap-and-tuple.md:51`), and
the slot release retires its tombstones only on a `PURGE`. The same three
cases are judged at that entry, and Q2's retire covers this heap: its
release retires a resolved tombstone as it does on a hidden-Keystone heap.

### 2.2 Who retires a tombstone nobody names again (Q2)

- **C2a - a driver, the heap's shape.** A `DELETE` queues its relation;
  core 0's `system` task steps a per-relation pass on `analytic`'s slice
  that judges by PU2 and writes by PU12 and PU6. Cost follows the
  relation's leaves, not its deletes.
- **C2b - C2a and the write path.** A write that holds a leaf exclusive
  retires the resolved tombstones on it. Leaves that still take writes
  clean themselves; the driver is left the leaves no write returns to,
  which on a queue relation is every leaf below the insert point.
- **C2c - from the undo recycle.** A delete's undo record is recycled
  when no reader needs it, which is the retire's own condition; the
  recycler retires the slot it names. Cost follows deletes. Whether the
  record can find its leaf cheaply is §1.8 item 2.

### 2.3 A key `UPDATE` (K2)

`UPDATE t SET <tuple key> = <expr> ...` on a btree is the old key's
delete-mark and the new key's insert, in one statement of one transaction:

- the new key is judged as a named `INSERT`'s is (§2.1, range, duplicate);
- the row's other cells are copied, and **a spilled value is appended
  again for the new row, never shared across the two keys**: the var-heap
  releases a value when the newest version naming it is reclaimed, and
  the retire releases a tombstone's own cells (`heap-and-tuple.md:137`,
  PU6), so a value shared with the old key's tombstone would be freed
  under the live row. `[quiet-wrong]`, H7;
- a new key at or above `sys.tables.next_id` raises the mark, as a named
  `INSERT` does;
- every index gets the new version's entry, as an `UPDATE` of an indexed
  column appends one;
- the statement takes `X` on both keys;
- a row a child references is refused as a parent `DELETE` is (Q3): the
  statement takes the parent `DELETE`'s reverse check, which a parent
  `UPDATE` skips today because the key cannot change;
- **a statement that reaches its rows by a walk** can meet the rows it
  just placed (`SET id = id + 1`), and a duplicate judged row by row
  refuses a swap that is unique at the statement's end. Q11;
- an embedded key's columns update the same way, since they are the id;
- `RETURNING` reads the new row.

A heap row keeps its rowid; what its Keystone and Keystone index owe is
§1.8 item 5.

### 2.4 `PURGE FROM` removed

The head, its run, its horizon wait and its refusals go; `exec::PurgeKey`
stays if the retire is built on it. The duplicate refusal's text no longer
names `PURGE`. `transition.md` §5 is rewritten by Q4.
`RelationWrite::kPurge` is re-scoped to the engine's retires, not given a
second name. A client that sends `PURGE FROM` meets the refusal an unknown
statement meets, at byte 0.

## 3. The hypotheses `[design]`, and what would refute each

| | hypothesis | read by | refuted if |
|---|---|---|---|
| H1 | Every structure that keeps `(oid, tuple key)` past a write verifies it against the row now there, at `393f95fb` | S0: Census B re-run over the tree, each consumer with its `path:line` | one consumer acts on a stored key unverified |
| H2 | Every view that can read a superseded user row is registered with the horizon, reads latest state only, or is excluded by a relation `X` | S0: Census A re-run | one view is none of the three |
| H3 | Under C1b no reader takes a slot's bytes before classifying them, so a version placed over a tombstone is never read as the row it replaced | S1: the proof, then S2's cells (a reader parked across the delete and the insert, at both isolation levels, across a crash; a rollback of the insert, which must restore the deleted flag, the deleter's `trx_id` and the `undo_ptr`) | one path, or one failing cell |
| H4 | The retire costs a relation that deletes nothing nothing, and a mixed workload nothing it can read | S3 and the close: interleaved A/B, throughput, p50 and p99 by type, waits through ASH | any type's p50 or p99 above the base's spread, or throughput below it |
| H5 | With the retire on and no `PURGE`, C02's delete-marked rows stay bounded and Delivery keeps up as arm P did | the close: TXN-AA-002-S1's arm M re-run on this build | completed / queued below 0.98, or the delete-marked count rising through the window |
| H6 | A key `UPDATE` costs no more than its `DELETE` and its `INSERT` in one transaction | S5: A/B against the two statements | above their sum's spread |
| H7 | No spilled value is released while a live row names it, across a key `UPDATE` and the old key's retire | S1: the release rule restated for two keys; S5: a cell that updates a key, retires the tombstone and reads the row's spilled cells, across a crash | one read of a released value |

## 4. Rules

- **R1. Read and prove before building.** S0 and S1 land no build input.
  No stage after them opens on a `[quiet-wrong]` item the operator has not
  marked in his own word; auto gate adopts none (Q1, Q2, Q4).
- **R2. No reader loses a row it is entitled to.** A tombstone is retired
  only when `ResolvedForEveryReader(deleter)` holds, re-verified under the
  leaf's exclusive hold as the tombstone the judged deleter stamped;
  retire first, release second. PU2, PU6 and PU12 carried over word for
  word, with a failing cell for each before the code that satisfies it.
- **R3. A `DELETE` writes what it writes today.** The retire is never on
  the deleting statement's own path.
- **R4. The retire queues no write and no read**, takes no relation lock a
  statement waits behind, and yields on slices (`docs/rules/rules.md`
  §3a's rule, applied to it).
- **R5. `PURGE FROM` is removed only after the retire is on by default and
  its suite green.** No commit on `dev` has neither.
- **R6. No key form changes.** The Keystone, embedded and hashed forms and
  the Keystone word are as they are (`[operator]`, for a btree).
- **R7. An issued id is still never issued twice** (K3, the mark): lifting
  K1 frees a key for a row that names it, and gives the cursor nothing
  back. Q10.
- **R8. `PURGE INDEX` and `PURGE DROPPED COLUMNS` are not touched** unless
  Q5 says so.
- **R9. A measuring stage asks the operator its method when it opens**
  (Q8), and holds the budgets: 25 minutes a stage, 80 the close.
- **R10. A contract sentence changes in the stage that builds it**: the
  spec, the rule file, `CLAUDE.md`'s row and invariant 11, `README.md` and
  the manual move together, never ahead of the code.
- **R11. A format event is named when S0 finds one**, and the stage that
  makes it says what an older build does with the volume.
- **R12. A key `UPDATE` keeps no `(oid, tuple key)` it read before its own
  write**: what it resolved by the old key is resolved again by the new.

## 5. Items for the operator (KEY-AA-001-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 and S1, the census and the proof; (b) through the close | (a): Q1, Q2 and Q4 are marked on S1's proof | open |
| Q1 `[quiet-wrong]` | A named `INSERT` meeting a committed tombstone some reader cannot see yet | (a) C1a, it waits for the horizon and is refused retryable at a bound; (b) C1b, it is placed as the slot's next version | (b) if S1 proves H3; (a) otherwise | open, the operator's own |
| Q2 `[quiet-wrong]` | Who retires a tombstone nobody names again | (a) C2a, a driver; (b) C2b, the driver and the write path; (c) C2c, the undo recycle | (b); (c) read in S0 and taken instead if the record finds its leaf | open, the operator's own |
| Q3 | A key `UPDATE` of a row a child references | (a) refused as a parent `DELETE` is; (b) the children follow | (a): CASCADE is refused today (`foreign-keys.md`) | open |
| Q4 `[quiet-wrong]` | A relation carrying a Transition | (a) a deleted key is free and a key updates: a row placed at a freed key is a new row and must start at an initial state, as every insert must; (b) a deleted key is free, a key `UPDATE` is refused; (c) neither: its tombstones are kept | (a): an insert is already held to an initial state, and (c) keeps every tombstone for the relation's life | open, the operator's own |
| Q5 | What "the PURGE statement" covers | (a) `PURGE FROM` alone; (b) `PURGE INDEX` too, its driver on by default | (a); the index's unasked purge is `index_purge_driver`'s own question | open |
| Q6 | "The PK's fixation to an integer", outside a btree | (a) nothing is built: a heap already declares a key of any indexable type over a hidden Keystone (DN, `heap-and-tuple.md` §3.1b); (b) something the operator names | (a), as CLA's reading of the second word; asked | open |
| Q7 | A leaf every slot of which is retired | (a) its removal is a `BTREE` order of its own, written when S0 lands; (b) a stage of this order | (a): it reopens DK-R5 by name and is larger than any stage here | open |
| Q8 | The method of S3's, S5's and the close's cells | `DEV-GATED`, `DEV-FIXED` at a level, `DEV-ASIS` | asked when each opens (R9) | open |
| Q9 | "A tuple identity that is never rebound" in `CLAUDE.md`'s purpose and `README.md`'s "Issue-once identity" | (a) reworded: a key names at most one live row at any instant, and a rebind is in the log; (b) the operator's own wording. Whether a rebind is to be audited beyond its log records is asked with it | (b): the purpose was settled by the operator (CF-Q6) | open, the operator's own |
| Q10 | The issue cursor after K1 | (a) unchanged, never reissues (R7); (b) may reissue freed ids | (a) | open |
| Q11 `[quiet-wrong]` | A key `UPDATE` that reaches its rows by a walk | (a) refused `NotImplemented`: a key `UPDATE` names its rows by key; (b) built: targets collected before any write, duplicates judged at the statement's end | (a) first; (b) its own stage if asked | open |

## 5a. Marks

- `[operator]` K1 lifted; `PURGE` removed; a key `UPDATE` supported; a
  btree's integer primary key kept (`raft-marks-2026-12-04.md` §19).
- Nothing else is marked.

## 6. Stages

| stage | what | gate |
|---|---|---|
| **S0** | The census, documents only: Census A and B re-run at the opening commit (H1, H2), B naming each consumer - Cabin value sets, Waystone trails, a kept compiled `SELECT`, `sys.plans`, a template's kept chains, the unique index's `kIndexKey` check, the foreign key's D9(a) check and its stored references; every walker of an undo chain (§1.8 item 3); every reader of a slot's bytes and whether it classifies first; the delete's undo record and what a recycle can find from it; `PURGE FROM`'s surface in source, tests, manual and bench; K2's refusal sites and what a heap row owes; what moves the superblock | review |
| **S1** | The proof, documents only: Q1's two shapes, Q2's three, the key `UPDATE`, each against R2 and the horizon's obligation; the cells that would fail without each rule, named. The operator marks Q1, Q2, Q4 | review; the operator's marks |
| **S2** | K1 in the engine: a named `INSERT` over a tombstone as Q1 is marked; the duplicate refusal's text; contract cells and sim crash cells | review, full suite |
| **S3** | The retire as Q2 is marked, on by default, counted in `sys` views; H4's A/B | review, full suite, the A/B |
| **S4** | `PURGE FROM` removed (R5): parser, dispatcher, the suites ported to the retire or deleted with their reason, the manual, `transition.md` §5 per Q4 | review, full suite |
| **S5** | K2: the key `UPDATE` (§2.3), Q3, Q4; H6 | review, full suite, the A/B |
| **S6** | The close: `heap-and-tuple.md` §3.1b, §3.1c, §4.1, §4.1c, §8 item 11; `keystoneid-invariant.md`; `index.md`; `txn.md`; `transition.md`; `CLAUDE.md`; `README.md` (Q9); the manual; KG-059 and KG-060 struck or restated; the overhead A/B; H5's arm | the close's suite, the A/B |

Tag groups, fixed here (seven stages): **S0 to S1**, **S2 to S4**, then
the close tags S5 and S6. A superblock move replaces the close's `z` tag
with a `y` tag.

## 7. What KEY-AA-001 does not do

- It removes no leaf from a chain and skips none (Q7). A queue relation's
  walk is not bounded by this order.
- It changes no primary key form and no width of the Keystone (R6).
- It reclaims no index entry: `PURGE INDEX` and `index_purge_driver` are
  as they are (R8, Q5).
- It builds no CASCADE (Q3 (a)).
- It does not remove the delete-mark, and builds no `DELETE` that frees a
  slot in its own statement (§0).
- It does not touch a hidden-Keystone heap's slot release, which already
  retires unasked.

## 8. What must be met first, and what waits for it

- **TXN-AA-002 is open, S3 landed.** Its Q3 (c), rows retired unasked,
  was left to the operator's own mark; today's word is that mark and is
  carried here. Its S4's manual sentence on `PURGE` is true until this
  order's S4 and is to say so.
- **Q7's order** waits for S0.
- **`index_purge_driver`'s default** is read beside S3 and decided by no
  stage here.
- CN-3 (supersede and chain, `docs/conceptnotes/`) rests on a retired
  tuple's id; it is a concept note, licenses no code, and is re-read when
  it opens.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-04, not opened

- [implemented] The order, on `key-aa-001-key-rebound-and-updated` from
  `393f95fb` (`origin/dev`), documents only: this file, its rows in
  `index.md` and `milestones.md`, `raft-marks-2026-12-04.md` §19, and the
  `KEY` row of `rule-document-ids.md` §4.
- [verified] No build input moved. No suite was run and none is reported
  as a pass.
- [verified] `critics-developer` review of the draft. Applied: §1.6's
  figures re-attributed (arm M 0.230 to 0.680 ms; the per-leaf cost
  `[derived]`); `txn.md` §3.6 read as fact and `visibility.hpp:70-73`'s
  comment named stale; a key `UPDATE` appends its spilled values again
  (H7); the walked key `UPDATE` (Q11); the undo walkers C1b reaches and
  its unreleased spills; the declared-Keystone heap; Census B's consumers
  named in S0; the mark raised by a key `UPDATE`; R12; the rollback cell
  in H3; §8 cut. Not applied: cutting §1.4 to a pointer at H1 and H2 (it
  is the reading the hypotheses rest on).
