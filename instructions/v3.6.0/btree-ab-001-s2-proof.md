# BTREE-AB-001-S2 - F3 on paper: the unlink of an emptied leaf, its grace and its record, proved over the S0 census

`[design]` throughout unless a line is tagged otherwise. Written on
worktree `wf-btree-ab-001` at `c1940e0df`, workflow mode, auto gate (runner
run 1796464698535). Source lines are `[source-read]` at `c1940e0df`.
**Documents only: nothing was built, run or measured.** Inside this file
`S0`, `R2`, `Q5` are `BTREE-AB-001-S0`, `-R2`, `-Q5`; "the census" is
`btree-ab-001-s0-census.md`; "the order" is
`workorder-btree-ab-001-emptied-leaf-out-of-the-walk.md`.

## 0. What S2 found

1. **F3 is provable, but with two corrections to the order's §0a.**
   - **A descent or a hop that lands on a removed leaf starts over from
     the root, and does not move right** `[quiet-wrong]` (L4). §0a says a
     write descent "moves right (the existing move-right) or is refused".
     Moving right is wrong. The key `k` that reached L sits in
     `[L.min_key, R.min_key)`, and after the unlink that interval belongs
     to the **left** sibling P (L2). A move right lands on R and fails
     `k < R.min_key`, and R's coverage test cannot see the failure
     because `LeafStillCoversKey` asks only the upper end
     (`src/storage/btree/btree.cpp:90-93`). The insert would then be
     refused, or a read lookup's miss would be answered from the wrong
     leaf. A restart re-reads the parent, and the parent no longer routes
     `k` to L.
   - **The grace must outlast every transaction live at the unlink, as
     well as every task** `[quiet-wrong]` (§5, G3). A transaction's undo
     trail names the page where it wrote a row (`TrailEntry::page_id`),
     and a live rollback fetches that page by id with **no owner check**
     before it falls back to the locator (`src/txn/manager.cpp:480-510`).
     L can empty of keyed slots while an open transaction's trail still
     names it: the row was moved right by a divide, and L's remaining
     rows were retired. If L's id is then freed and reused, the rollback
     could compensate a row of another relation that has the same key at
     the same slot. A grace that waits only for tasks (Q5 (a) as written)
     does not cover this, because a transaction spans many tasks, up to
     `txn_lifetime_ceiling_ms`. Q5's proposal is restated as (a') in §5.
2. **A leaf whose parent has no separator for it is never unlinked.**
   This covers its parent's leftmost child as well as the relation's head
   and a root leaf (L1, §2). Unlinking a parent's leftmost child changes
   the low end of the interval that the grandparent routes to that
   parent. Keys below the new leftmost child's `min_key` would then reach
   a leaf that does not cover them, and no check refuses that, because
   coverage is asked only at the upper end. **The cost:** at most one
   emptied leaf per level-1 node stays in the chain, which F1 passes. No
   internal node is removed, and a parent left with only its leftmost
   child is a valid node: a right-split creates exactly that shape
   (`btree.cpp:693`).
3. **Every census reader of the chain reads a removed leaf correctly as
   it is**, as a page of no keyed slot whose right link is valid (L5).
   What F3 changes for a walk is **where a row placed after the unlink
   goes**: into P, which a walk may already have passed. This is the
   moving-phantom class (§4). It is shown harmless for every census
   reader, with one premise marked `[assumed]` for S3 to pin with a test:
   a statement's walk does not see rows the same statement placed.
4. **The record (Q6):** a new kind, `BTREE_UNLINK` (44). It carries the
   images of the three pages it writes and is replayed whole, as
   `BTREE_SPLIT` is. **The crash rule stands as Q6 (a) wrote it** ("freed
   at the end of mount recovery"), made precise: freed after undo and
   after the completion checkpoint, because no task and no transaction
   outlives a mount (`TXN_PREPARE` is retired, BP-R4,
   `include/kds/wal/record.hpp:164-167`). What Q6 (a) left unsaid is how
   the mount finds the pending pages. `CHECKPOINT_BEGIN` carries the
   pending set, and analysis adds every `BTREE_UNLINK` it scans (§6).
5. **The free has a third condition that §0a did not name:** BF-R4
   (`page.md` §5, "no record that names the page can be replayed again").
   The page is freed only once the durable redo start is past L's
   `page_lsn`, read after the task and transaction gates pass. That is
   not the unlink record's LSN: a write fetch can log an image of L after
   the unlink (L3, §5 G4). With
   `checkpoint_interval_ms` = 15 s, a pending page waits at least one
   cadence. Estimate: about 6 leaves a second at C02's 616,281 deletes in
   600 s and about 168 rows a leaf, so a few hundred pending pages at
   most (basis: record §3.2, census §4; confidence: medium).
6. **DK-R5 restated** (§3): a leaf's interval now changes in two ways.
   It shrinks on the right when a page is spliced in (a split), and it
   grows on the right when its right neighbour is unlinked. The low end
   never moves for a leaf that is not removed. D1 and D2 stand, given
   L4's restart.

## 1. Terms and premises

- **Linked**: a leaf that its parent routes to (a child pointer naming
  it) and that is in the chain (some linked leaf's `next_page_id` names
  it, or it is the relation's leftmost leaf). **Removed**: a leaf that
  carries the removed mark, `kHeaderFlagRemoved` (`0x4`, beside
  `kHeaderFlagGrownOver` `0x2`, `include/kds/storage/heap/heap_page.hpp:95`;
  `[design]`). **Pending**: removed and not yet freed.
- **P1** `[source-read]`: a separator equals the `min_key` of the leaf it
  routes to when it is promoted. A divide creates the new leaf at
  `split_key` and promotes `split_key` (`btree.cpp:974-981`, `:1051`). An
  append split promotes `id`, the new leaf's low key (`btree.cpp:1322`). A
  divided internal node promotes one of its existing separators. So
  `ChildFor(k) == X` implies `k >= X.min_key`. **By induction on level**,
  a separator at any level equals the `min_key` of its subtree's leftmost
  leaf. At level 1 this is the promotion above. Above level 1, a node's
  separator was promoted from below with the `min_key` of the subtree it
  routes to. That subtree's leftmost leaf is the leftmost child of a
  level-1 node, which U1 never removes. So the bound holds after every
  unlink, and L1's case "Q's last entry" rests on it.
- **P2** `[source-read]` (census §2): a dead slot of a btree leaf is never
  made keyed again, and a leaf goes from no keyed slot to one only by the
  placement doors of census §2. Each door acts under the leaf's exclusive
  hold, which a write descent takes (`DescendTo`, `btree.cpp:261-318`).
- **P3** `[source-read]`: an internal node is released before its child is
  asked for (`btree.cpp:253-335`). A splitter holds its leaf across its
  separator promotion, and holds every parent it writes before it writes
  (`SecureParents`, `:594-620`). Nothing holds a page and asks for the
  page to its left (`:100-105`). Multi-page holds are leaf then right
  neighbour, or leaf then parents (bottom-up).
- **P4** `[source-read]`: a retired slot is past every reader's horizon
  (RT1, `heap-and-tuple.md` §4.1e). That rule is `[quiet-wrong]` in its
  own right (KG-522), and F3 inherits it without adding to it.
- **P5** `[source-read]`: a statement is one coroutine task on its
  session's core, alive across its yields and parks (`step_vm.cpp`'s park
  at `kNotResident`; `sched.md` §3). A suspended portal holds memory, not
  page ids or pins (`include/kds/server/kwp_session.hpp:58-69`).
- **P6** `[source-read]`: every location carried past its hold (a
  Waystone trail entry, a Cabin entry, the step runner's probe memo
  (`step_vm.cpp:770`), a statement build's bucketed btree entry
  (`step_vm.cpp:1449-1508`), the FK memo) is read only through
  `VerifyTupleAt`. A secondary index entry carries no location
  (`index.md` §2 item 1, `include/kds/storage/index/index_tree.hpp:36-38`). It checks the page
  type, the owner oid, the page epoch and the Keystone id at the slot
  (`include/kds/exec/tuple_verify.hpp:60-118`,
  `src/exec/tuple_verify.cpp`). The retire driver's notes hold keys, not
  page ids (`src/exec/tombstone_retire.cpp`, `RetireQueue`). The write
  walk resumes by a fresh descent, not a remembered leaf
  (`src/server/command_dispatcher.cpp:12114-12131`).

## 2. The unlink (U), as the S3 build is to do it

The driver's visit (`RetireLeafTombstones`) ends holding nothing. If its
exclusive pass left the leaf L with no keyed slot, the driver then runs
the unlink in the same step, under the relation's `IX` that the step
already holds:

- **U1. Find the parent.** Re-descend for `L.min_key` with internal
  nodes read shared and released, recording the path. The level-1 node Q
  reached is the candidate parent. If `ChildFor(L.min_key) != L`, or L is
  `Q.leftmost_child`, stop with nothing written: L1, and a stale path.
  Otherwise P is Q's child to the left of L's entry.
- **U2. Take P, then L, then Q, each exclusive** (P3's order: left to
  right along the chain, then upward; §3.1).
- **U3. Verify under the three holds, and abandon with nothing written on
  any miss:**
  - (a) L has no keyed slot (`AllSlotsRetired(n)`, or `n == 0`);
  - (b) a debug assertion only: neither L nor P is removed, and L is not
    the named root. Both follow from (c): Q names no removed leaf (U4
    removes the entry with the mark), and a leaf with a parent is not
    the root;
  - (c) Q is an internal node of level 1 whose entry for `L.min_key`
    names L, with P the child immediately to its left;
  - (d) `P.next_page_id == L`.
- **U4. Write**, with every page held:
  - remove L's entry from Q;
  - set `P.next_page_id = L.next_page_id` (call it R; R may be invalid);
  - set L's removed mark, keeping `L.next_page_id = R`;
  - append one `BTREE_UNLINK` record carrying all three images (§6),
    under the holds (`wal.md` §8-1, AT-S21's rule).
- **U5. Pend L:** `{L, unlink stamp s_L}` goes on the pending list
  (§5), with `s_L` read from the instance-wide counter under U4's holds.
  Then release the holds.

An abandoned unlink costs space, never an answer. L stays in the chain as
today, KG-520's state, and F1 passes it. The driver does not keep a note
for a retry: a later visit of L's key range, or an insert into L, decides
again.

## 3. Lemmas: placement and descent

**L1 (the parent's interval does not move).** The unlink removes the entry
`(L.min_key, L)` from Q, and only where L is not `Q.leftmost_child` (U1,
U3 c). Q's leftmost child and every remaining entry are unchanged, so the
interval Q covers, as its own parent routes keys to it, is unchanged. Keys
in `[L.min_key, next separator of Q)` now route to P. If L was Q's last
entry, they are the keys up to Q's upper bound at the grandparent. That
bound is the `min_key` of the first leaf of the next subtree (P1), which
is R, since L's right neighbour in the chain is the first leaf to its
right. So, by P1, the keys `ChildFor` now sends to P are exactly
`[P.min_key, R.min_key)`. The same holds when R is invalid: P becomes the
rightmost leaf and covers every key above its own low key.

**L2 (the chain and the router agree after U4).** After U4,
`P.next_page_id == R`, so P's coverage `[P.min_key, R.min_key)` (AT-S5c)
equals the set of keys that L1 routes to P. Invariants 2 and 3 hold. No
`min_key` changed, P's rows are all below `L.min_key`, and a key placed
in P later is at least `L.min_key`, which is above `P.min_key`.
Invariant 4 holds. Placement keeps a leaf sorted (`SearchLeaf`), and the
chain stays ascending by `min_key` because a page left it and none moved.

**L3 (no row is ever placed in a removed leaf).** Every placement door
(census §2) runs under a write descent's exclusive leaf. S3 adds to
`DescendTo`, on every leaf it lands on (before the read descent's return
at `btree.cpp:271-273`, and before the write descent's coverage test),
under the hold it has: **a removed leaf ends the attempt** (the existing
`break` to a restart, `btree.cpp:316`). The mark is set under L's exclusive hold (U4) and never
cleared, so a descent that holds L either sees it or holds L before U2 and
blocks the unlink. In the second case, U3 (a) then fails, because the
descent's door placed a keyed slot in L (P2), or U3 passes and L is still
empty, because the descent wrote nothing. Redo: no record **changes** L
after `BTREE_UNLINK`, since nothing writes a removed leaf. **A record may
still name L after it**: an exclusive fetch of a frame that owes an image
logs that image at the fetch and stamps the page (`wal.md` §10;
`src/storage/device_page_store.cpp:2870-2908`), and a stale write descent
(`DescendTo`'s `Get` at level 1, `HopRight` in `kWrite`) or a live
rollback's `Compensate` (`manager.cpp:482`) fetches L exclusive before it
reads the mark. Such an image is of L unchanged, so its replay is
harmless before the free; G4 gates the free on L's `page_lsn` for it.
The records before the unlink are page-LSN gated (`wal.md` §9), and
`RedoWriteTuple` refuses a retired slot (census §2). After the free, L's
id is a new creation (invariant 2), whose first record is the creator's
`PAGE_INIT` or split image.

**L4 (a descent never answers from a removed leaf).** Each census §3
consumer reaches a leaf by `DescendTo`, by a hop (`HopRight`, or
`BtreeFetchLeafAtOrBelow`'s rightward step) or by a seek:

- *Routed to L by a parent read before U4.* With S3's check in
  `DescendTo`, every descent restarts on reading the mark: read descents
  (`BtreeLookup`, `BtreeSeekLeaf`, the reverse walk's
  `BtreeFetchLeafAtOrBelow`) as well as write descents. The restart
  re-reads Q, or Q's successor after a divide, under a fresh shared hold
  taken after U4's write. Q no longer names L (U4), so the attempt goes
  to P or further right, and P covers `k` (L2). A restart is bounded by
  `kMaxDescentRestarts`, and runs out only as `TxnConflict`, which is
  retryable and which the engine re-runs for a statement that wrote
  nothing (BA-S14). A walk's head seek that fails falls back to the
  leftmost leaf (`step_vm.cpp:2712-2720`;
  `command_dispatcher.cpp:12137-12140`). That costs pages, not rows.
- *Reached by a hop from P that read `P.next == L` before U4.* The
  failed coverage test proved `k >= L.min_key`. If `k < R.min_key`, the
  key now belongs to P (L2), so moving right onto R is wrong; this is
  §0 item 1. The hop's caller therefore treats a removed leaf as a failed
  attempt and restarts. `BtreeLookup`'s hop loop (`btree.cpp:1378-1402`),
  `DescendTo`'s hop loop (`:306-315`) and `BtreeFetchLeafAtOrBelow`
  (`:1484-1493`) each read the mark after the fetch.
- *A coverage test from P while L is linked.* It reads `L.min_key` under
  P's hold. U2 takes P exclusive first, so L cannot become removed under
  that test. A leaf is never asked for coverage by anyone holding a
  removed leaf, because they restart first.
- *The seek's directional argument* (`btree.cpp:1417-1422`: "a split
  moves keys only to the right") **no longer holds alone**. An unlink
  moves an interval to the left. It is restored by the restart: a seek
  never returns a removed leaf. A seek that returns P is to the left of
  where the key goes, which the forward walk tolerates as before.

**L4a (the existing `TxnConflict` stays the only new refusal).** A
restart's progress argument (`btree.cpp:142-150`) extends to an unlink:
the unlinker holds L and Q from before U4 until after it, so a re-descent
that blocks on Q reads it after U4, and one that read Q before U4 lands
on L and sees the mark. Every attempt after the first that meets L
therefore sees Q without L.

## 3.1 The unlink against concurrent structure changes

- **Deadlock.** U2 takes P, then L (left to right, the scan's order),
  then Q (upward, the split's order). Every holder of a leaf asks only
  for its right neighbour or its parents (P3), and no holder of an
  internal node asks for a leaf (P3, `FetchParent`'s re-descent reads
  only internal nodes, `:559-583`). So no cycle closes through U's three
  holds. The driver releases L after its retire pass and before U2,
  because it may not hold L and ask for P (P3).
- **A split of P** (append or divide) holds P exclusive across its
  promotion (P3). U2 waits for P. Afterwards `P.next` names the new leaf
  N, and Q either holds N's entry between P's and L's, or was divided. U3
  (c) or (d) fails, and the unlink is abandoned. If U already holds P,
  the split waits for P. When it runs, it reads `P.next == R` and splices
  between P and R, which is correct by L2.
- **A split of L** cannot run while L is empty and held. Before U2 it
  places a keyed slot, and U3 (a) fails. After U5 its descent restarts
  (L3).
- **A split of R** holds R, then Q exclusive (when R's parent is Q). If
  it holds Q first, U waits at Q; after the split, Q may be divided, and
  U3 (c) re-reads it. If U holds Q first, the split waits at Q; when it
  runs, its `FetchParent` check `ChildFor(key) == R` is unaffected,
  because L's entry was to R's left.
- **A divide of Q** by any split under it holds Q exclusive. U3 (c) is
  asked of the Q that U holds, so a divided Q either still has L's entry
  with P to its left, or the unlink is abandoned. L could now be the
  leftmost child of Q's new right half: U reads Q's entry list, not the
  path it recorded, so L1 holds.
- **A growth over Q** (a root growth) marks Q grown over, under Q's hold.
  U's write to Q removes one entry and leaves the mark alone. The new
  root routes to Q as before.
- **Two unlinks.** The driver is one task on core 0, and it unlinks one
  leaf at a time. Two adjacent unlinks are therefore serial. The second
  re-derives P from Q's current entries: if L was removed and its right
  neighbour R empties, R's left sibling is P, not L.

## 4. Chain readers: the census §1, each

**L5 (a removed leaf reads as an emptied leaf).** A reader that reaches L
by a link (`next_page_id` read before U4) or by a remembered id in its own
task finds no keyed slot. So it reads nothing from L and continues at
`L.next_page_id == R`. That link is valid: it was a linked leaf when U4
wrote it, and the grace keeps R from being freed while this reader lives
(G1 to G3, §5). F1 passes L whole (S1). The remaining question is
whether a reader that passed P before U4 misses a row it should see. That
row would be one placed in P, after U4, at a key in `[L.min_key,
R.min_key)`: **the moving-phantom class**. Without F3 the same row would
go to L, ahead of the reader.

**L6 (no reader of the census misses a row it must see).** For a reader
that visited P before U4, the row was placed after U4, and so after the
reader began. Each census §1 reader:

- **Snapshot readers**: the forward and reverse `SELECT` walks, a
  subquery's, a statement build, the plan statistics' sampling,
  `BtreeLeafCount` and `sys` views. The row's writer commits after U4,
  and U4 comes after the reader's visit of P, which comes after the
  reader's snapshot. So the row is invisible (`txn.md` §1: a commit-LSN
  snapshot). The reader's own transaction places nothing while the
  statement runs, except through the statement itself: a transaction is
  one core's, and its statements run one at a time (`crosscore.md`).
  `[assumed]`: a statement's walk does not return a row the same
  statement placed (INSERT ... SELECT over its own relation). S3 pins it
  with a cell on F3 against the key off.
- **The write walk** (`WalkBtreeLeaves`) and `VisitKeyedSlotsFrom` read
  under the statement's snapshot and lock what they write. A row inserted
  after the walk began is not a version of any row the walk could write.
  Today it is a phantom whichever leaf holds it, and the lock family's
  range unit, not a leaf, is what isolates a range (`txn.md` §5).
- **The foreign-key child scan** (`fk_check.cpp:348`). A parent's
  `DELETE` holds `X` on the parent row (D9(a)), and a child's forward
  check holds `S` on it before it descends. So a child row placed during
  the scan comes from a writer that took `S` after the `DELETE`'s `X` was
  released, which means after the scan ended.
- **The index backfill and its high water** (`index_ddl.cpp:500-591`).
  The `X` build excludes writers. The online build indexes every row
  placed after the drain through the writers that maintain the index,
  wherever the row is placed (`:513-519`), so position does not decide
  what it covers. `HighWaterKey` walks from the rightmost leaf and takes
  `max(high, page.min_key())` of every page it meets (`:576-583`), so a
  removed L met by a link raises the high water to `L.min_key`. That is
  harmless: an empty last leaf raises it the same way today, and a high
  water above the highest row only widens what the backfill reads.
- **Assertion, transition and check builds** (`assertion_build.cpp`,
  `assertion_recover.cpp`, `transition.cpp`): under their relation `X`
  (RT4), so no row is placed during them.
- **Loser undo at mount** (`RecoveryUndo::CompensateOnLeaf`,
  `src/txn/recovery_undo.cpp:187-238`). It is single-threaded and walks
  right from the recorded leaf. Before the free: a removed L is a leaf
  with no keyed slot and a valid right link, and `min_key` stops the walk
  as before. The row cannot be to L's left: the loser's row was in L when
  recorded, splits move rows right, and no row moves left except by a
  placement after an unlink, which a loser's own row never is. After the
  free: G3 keeps the page unfreed while any transaction that could be a
  loser holds a trail naming it (§5), and a pending page found at mount
  is freed only after undo (§6).
- **Volume census and page reclaim** (`volume_census.cpp:266`,
  `page_reclaim.cpp:350-365`). A pending L is allocated and unreachable
  from the root, so the census counts it among the unreachable pages
  until the free. That is a count, not a sweep (DV-Q7). A `DROP TABLE`'s
  reclaim walks from the roots and does not reach a pending L. S4 must
  free the relation's pending pages with the drop, or leave them to the
  gate: a pending page whose owner oid is dropped is still freed by the
  gate, which checks type and the removed mark, not the owner.
- **The leftmost-leaf walks** (`leaf_cursor.hpp:24`,
  `cabin_optimizer_exec.cpp:169`, `plan_stats.cpp:1014-1037`): these are
  snapshot readers. The head is never removed (U1).

## 5. The grace (Q5) and the free

**What can hold L's id after U4**, by P5 and P6:

- (i) a task that read it: by a parent pointer, by a link, or as a
  remembered id in its own frame (a parked walk's `cur`, a `WalkPrefix`
  mark, which is statement-local, `step_vm.cpp:2464-2479`);
- (ii) a hint read through `VerifyTupleAt`;
- (iii) a transaction's undo trail, live (`TransactionManager`'s trail)
  or on disk for a loser or a prepared transaction;
- (iv) a log record below the redo start (BF-R4).

**G1 (a task learns a removed leaf's id only while that leaf is linked,
or from an earlier removed leaf).** A task reads L's id from Q under Q's
hold, so before U4 removes it. It reads L's id from `X.next` under X's
hold. If X is linked, `X.next == L` holds only before U4 rewrites it, and
the linked leaf naming L is unique: it is L's left sibling. If X is
removed, X's link was frozen at X's unlink at `s_X`, and at that instant
X's link named a linked leaf (U4's write). So L was linked at `s_X`, and
`s_X < s_L`. By induction on the order in which a task read its ids:
**a task that holds L's id began before `s_L`**. Here a task's start
stamp and `s_L` are read from one instance-wide counter, and U4's holds
order the read of `s_L` after every read that went before.

**G2 (hints).** A hint naming L is read only through `VerifyTupleAt`
(P6). Before the free, L has no keyed slot, so the answer is a miss
(`kEpochMismatch` or `kSlotGone`; the epoch is asked first) and the
reader falls back to a descent. After the free and before a reuse, the
fetch is refused (`DevicePageStore::Resolve`'s `NotAllocated`,
`device_page_store.cpp:1179`) and the answer is `kPageGone`. After a reuse
by another relation, the answer is `kNotThisRelation`. After a reuse by the
same relation, the slot carries key `k` only if it is the relation's one
keyed slot for `k` (invariant 11), which is the right row's chain. So a hint is safe at any time. **Under F3 this
defence becomes load-bearing** for a hint that outlives a free.
`tuple_verify.hpp:60-63` calls it "defence, not the authority", and S4
restates that line. No grace is needed for (ii).

**G3 (trails).** A live rollback fetches `entry.page_id` exclusive and
compares only the Keystone id at `entry.slot` before compensating
(`src/txn/manager.cpp:480-510`). A reuse of L by another relation, with
the same key at that slot, would be written as this transaction's row,
which is `[quiet-wrong]` data loss. A transaction began before `s_L`
whenever its trail names L, since it wrote L while L was linked (L3).
**So the free waits until every transaction begun before the unlink has
ended**, judged by gate 2's start stamps (§5), not by transaction ids.
**Ids do not order transactions across cores**: they are issued from
per-core windows carved in blocks (`include/kds/txn/trx_id.hpp`,
`TrxIdSequence`), so a live transaction on another core can hold an id
above core 0's counter. An id bound would have to be the carve ceiling
(`include/kds/txn/instance_visibility.hpp:616-631`), and the floor it is
compared with can stall (§5, Liveness). A start stamp from the counter
`s_L` is read from orders a transaction's `Begin` against U4 directly.
No transaction outlives a
mount: a loser is rolled back by mount undo, and `TXN_PREPARE` is
retired (BP-R4). The alternative, an owner check in the live rollback, was
rejected for this order: it would close (iii) for the live path only, and
a loser's on-disk trail at mount (`CompensateOnLeaf`) checks only the
page type, so the free would still have to wait for losers.

**G4 (the log).** BF-R4: the durable redo start (`wal.md` §11 step 4,
`D`) is above **L's `page_lsn`, read at the free** after gates 1 and 2
pass. Not the `BTREE_UNLINK` record's LSN: that record is the last one to
change L, but a write fetch can log an image of L after it (L3), and only
a task or a rollback that gates 1 and 2 have already waited out can make
that fetch. So once those gates pass, L's `page_lsn` is the LSN of the
last record that names L, and redo after a crash never writes L's id as a
leaf of this relation once the id has a new owner.

**The gate (Q5 (a'), CLA's proposal).** A pending L is handed to
`PageStore::FreePage` (`page.md` §5) when all of these hold:

1. every core's oldest live **reader unit** started after `s_L` (G1). A
   reader unit is what can carry a leaf id across a park: a statement's
   execution, from its dispatch to its reply, parked or not (P5), and one
   step of a maintenance or system driver that reads a leaf by an id it
   read (the retire driver's step). A task that hosts these in a loop
   and holds no leaf id between them is not one; its units are. The
   checkpoint's dirty-page ids are frame ids, and `FreePage` already
   defers on a frame claimed by a writeback (`page.md` §5). Each core
   keeps the minimum start stamp of its live units, parked ones
   included, and publishes it as one atomic word that core 0's tick
   reads without waiting (`rules.md` §3a). The stamps come from one
   instance-wide counter, the counter `s_L` is read from. **S4's
   obligation:** list every coroutine submitted to loop, by `Submit` and
   its kind, and classify each as a unit or as a host whose units are
   stamped. An unclassified task is a unit, which holds the gate and
   costs only space;
2. every core's oldest unresolved transaction began after `s_L` (G3): a
   start stamp from the same counter, taken at the transaction's
   `Begin`, and published per core beside gate 1's word. **This replaces
   `NoneInFlightBelow()`**, which an idle core's unspent id window can
   hold indefinitely (Liveness below). G3 needs only "began before
   `s_L`", because a trail names L only if its transaction wrote L while
   L was linked;
3. the durable redo start `D` is above L's `page_lsn`, read after 1 and 2
   hold (G4);
4. the page still reads as a removed btree leaf (a re-check: §6's mount
   path can name an id that has since been freed and reused).

The page is then freed by the one primitive, which defers on a pinned,
latched or written-back frame as it does today. Core 0's tick runs the
gate, beside the retire driver, and both run on the same core.

**Why not Q5 (b)** (every core has passed a task boundary): a walk parked
on a disk read of L (`step_vm.cpp:2780-2807`) spans many other tasks'
boundaries on its core. Under (b) L could be freed and reused while the
walk is parked. The walk's refetch then reads the next owner. That owner
passes `BtreeFetchLeaf`'s type test if it is any btree leaf or heap page
(`btree.cpp:1495-1505`), and the walk would answer from it. (b) also says
nothing about trails (G3).

**Liveness.** Gate 1 is held by a long statement and gate 2 by a long
transaction. `txn_lifetime_ceiling_ms` (60 s) bounds an explicit
transaction. **Gate 2 is stamp-based, not id-based, for liveness.** An
id form (`NoneInFlightBelow()`, review item 2's high-water form) would be
held by an idle core's unspent id window. `FloorCandidate` is the minimum
over cores of each core's cursor as well as its oldest unresolved
transaction, and an idle core that pins it burns its window only once
the commit window has grown past `kBurnWindowThreshold`: "an instance can
sit here indefinitely" (`src/txn/manager.cpp:626-651`). The stamp form
has an idle core publish "no unit, no transaction", which never holds
the gate. While either gate
is held, pending pages accumulate, and
nothing is answered wrongly. S4's `sys` counters
show the pending count and the oldest pending age (`rules.md` §3a: read
when asked, nothing waits).

## 6. The record and the crash cases (Q6)

**`BTREE_UNLINK` (kind 44), Q6 (a), CLA's proposal.** The envelope names
L. The payload is `BTREE_SPLIT`'s page list (`wal.md` §5.2): P, L and Q as
images, packed where they pack (FY's form), each gated by its own
`page_lsn` at redo. The record's CRC makes the unlink whole or absent
(`wal.md` §4.2), so no state with L half-unlinked is ever replayed. A
kind of its own, and not a reused `BTREE_SPLIT`, because analysis reads it
to rebuild the pending set, and because an older build refuses an
unknown kind at redo instead of replaying an unlink it cannot pend. **One
kind, packed form only**: the payload is FY's packed page list (a page
that does not pack is carried whole inside it), so no unpacked twin is
added, unlike splits' 30 and 37. **Whether `kSuperBlockVersion` moves is
S3's to decide** by `include/kds/server/superblock.hpp`'s bump rule. The
precedent is that a new kind an older build refuses at redo moved no
version (kind 35, `wal.md` §10, DH-R3; kinds 38 to 41). If it moves, the
close raises `y` (CLAUDE.md, Version Management).

**The pending set across a crash.** `CHECKPOINT_BEGIN` carries the
pending list: `{L, the record's LSN}` for each entry, in what fits, as
the active-transaction table does (`wal.md` §11 step 1). A checkpoint is
run per core, the cores in turn (`wal.md` §11), and the pending list is
core 0's, so only core 0's begin record carries it. Analysis therefore
seeds the set from **every** `CHECKPOINT_BEGIN` in range, as it seeds the
dirty-page table (`wal.md` §12 step 2), not from the last one, and adds
every `BTREE_UNLINK` it scans. An entry whose unlink record and whose
last listing core-0 begin are both below the scan start is lost: a leak
of the truncation class below. After undo and recovery's completion checkpoint (`wal.md` §12
step 4), each entry that still reads as a removed btree leaf (gate 4) is
**freed before any peer opens**. Gate 1 holds, since no task outlives a
mount, and gate 2 holds, since undo has ended every transaction. Gate 3
is met by the completion checkpoint once its anchor is durable
(`[assumed]`: that the completion
checkpoint publishes a redo start above every scanned record; S4 reads
`recovery` and pins it with a crash case). A checkpoint whose list was
truncated by a full record loses those entries: their pages stay
allocated, the volume census counts them, and no answer changes. This
is the same leak class as the note queue's (`heap-and-tuple.md` §4.1e).

**R3's crash cases**, each with its expected state:

| crash | log | after mount |
|---|---|---|
| before the record is durable | no `BTREE_UNLINK` | L linked, empty: today's KG-520 state, which F1 passes. U's writes are page-held and logged under the holds, so no page carries them without the record (WAL rule, §8-1) |
| after the record, before the free | the record at or above the checkpoint, or listed by it | L removed, and freed at the mount's end, after undo and the completion checkpoint. P links to R, and Q has no entry for L |
| after the free, id not reused | the record below `D` | the free map's bit may be clear or set (the map is unlogged). Set: the page reads removed and is freed again. Clear: the id is not read (a fetch of a clear id is refused `NotFound`, `device_page_store.cpp:1179`, so gate 4 asks `IsAllocated` first), and `FreePage` answers `NotFound` "already free" (`device_page_store.cpp:1823-1826`), which S4 reads as done |
| after the free, id reused | the new owner's `PAGE_INIT` or split image | gate 4 reads a page that is not removed, and the entry is dropped |

## 7. Spec drafts (R3; applied by the stage that builds each, never before)

`docs/spec/` states what is built, so these drafts stay here until S3 or
S4 builds them.

- **`heap-and-tuple.md` §4.1e** (S3), replacing "a leaf every slot of
  which is retired stays in its chain (KG-520)":
  > **Where `unlink_emptied_leaves` is on** (a boot key, off by default;
  > BTREE-AB-001 F3), the driver's visit that leaves a leaf with no keyed
  > slot unlinks it in the same step: the left sibling, the leaf and its
  > parent are held exclusive in that order and verified, the parent's
  > entry for the leaf is removed, the left sibling linked to the leaf's
  > right neighbour, and the leaf marked removed, all in one
  > `BTREE_UNLINK` record. A parent's leftmost child, the relation's head
  > and a root leaf are never unlinked. The page is freed after the
  > grace (§5).
- **`heap-and-tuple.md` §5** (S3), the coverage bullet's last sentences:
  > A leaf's interval changes two ways: a page spliced in on the right
  > shrinks it, and an unlink of its right neighbour grows it. Its low
  > end never moves. **A removed leaf is never a descent's answer**: a
  > descent, a read lookup's hop and the reverse walk's step that land on
  > one start over from the root, since its interval is its left
  > sibling's now; a forward walk passes it by its kept right link. DK-R5
  > as restated by BTREE-AB-001-S2.

  and the seek bullet ("a split moves keys only to the right") gains:
  "a seek never returns a removed leaf".
- **`page.md` §5** (S4), the free primitive's callers gain:
  > a removed btree leaf, freed by core 0's tick once every core's
  > oldest live reader unit (a statement, a driver's step) started
  > after its unlink, every core's oldest unresolved transaction began
  > after it, and the durable redo start is past the page's `page_lsn`
  > (BTREE-AB-001 Q5 (a')). A free asks `IsAllocated` first, and an id
  > already clear is done.
- **`wal.md` §5.2** (S3): `BTREE_UNLINK` (44), with the record's
  replay-whole and image-gating sentences as `BTREE_SPLIT`'s; §11 step 1:
  the begin record carries the pending list; §12: analysis rebuilds it,
  and the mount frees what it names after undo and the completion
  checkpoint.
- **`tuple_verify.hpp`'s header** (S4): "defence, not the authority"
  becomes "the authority for a hint that outlives a freed removed leaf".
- **`known-gaps.md` KG-520** (S5): restated to what F3 leaves. The
  leftmost child of each level-1 node, a leaf whose unlink was abandoned,
  and the pending pages that a checkpoint list truncated.

## 8. What S3 must carry, from this proof

- `DescendTo`, `BtreeLookup`'s hops, `BtreeFetchLeafAtOrBelow`: the
  removed check, with a restart (L3, L4). `HopRight` stays, and its
  callers read the mark. `BtreeFetchLeafAtOrBelow` has no restart loop
  and no hop bound today (`btree.cpp:1475-1493`): S3 adds one around its
  seek, bounded by `kMaxDescentRestarts`.
- The forward walk, `BtreeVisitLeafPage` and the write walk need no
  check: a removed leaf has no keyed slot (L5). S3 asserts that in a
  debug build rather than branching on it.
- Cells: R3's crash cases (§6); a multi-core cell with a walk parked on
  L across its unlink, and with L's id offered for reuse in S4; a
  stale-descent cell, an insert routed to L before the unlink and placed
  after it, that is answered by P; the `[assumed]` cell of L6; an unlink
  abandoned at each of U3's four checks.
