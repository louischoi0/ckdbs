# Work order DK - a btree descent that leans on the immutable low key: one fetch fewer for a write, a leaf that moves right instead of restarting, and the internal levels read optimistically only under CW's protocol

Status: **CLOSED NARROW 2026-11-21, and landed on `main` the same day at
`46ee8a6e`** (a `--no-ff` merge of the work branch, synced with
`origin/main` at `4ea36488`), untagged - D1
and D2 built (DK-S1 `7622d619`, DK-S2 `9a551ddd`), D3 closed with nothing
built (CW's), the close measured level with the opening commit in every
cell (`bench/v3.5.0/results-dk-close-v3.5.0-15-g9a551ddd.md`), and **D2's
aim not met by its measure**: the stale-descent refusals did not fall (§7,
DK-S4). Opened 2026-11-21 on the operator's standing go-ahead of
2026-11-21 (go-ahead-achieving-milestone), on worktree
`dk-descent-low-key` from `2c2639df` (`v3.5.0-12-g2c2639df`). DK was taken
as the highest-priority written order: DN, then the one opened order not closed,
waited at its own gate for the operator's mark (`raft-marks-2026-11-21.md`
§2). **DK-S0 done**: D1 go, D2 go, D3 handed to CW (§7). Written in the
main checkout on `main` at `1c7bb774` (`v3.4.15-4-g1c7bb774`) on the
operator's words of 2026-11-20 (`instructions/v3.4.0/raft-marks-2026-11-20.md` §7).
**Exploratory is the operator's word** (DK-Q0). The letter DK and every
candidate are CLA's proposals. **DK-Q1..Q9 are adopted as CLA proposed, on
the operator's standing go-ahead of 2026-11-21
(go-ahead-achieving-milestone)** - none is the operator's own per-item
mark (§4). Every `[source-read]` claim in §1 was read at `1c7bb774`.

**Exploratory, and the measurement comes first.** DK-S0 can close the
order with nothing built, and that is a result, not a failure.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with the results file; `[design]` CLA's,
unbuilt and unmeasured; `[quiet-wrong]` where a wrong choice turns a
correct answer into a wrong one with no error.

Related: `instructions/v3.4.0/workorder-cw-optimistic-page-read.md` (the
page-read protocol DK's D3 depends on, its C3a, its rules CW-R1 to CW-R9);
`instructions/v3.5.0/workorder-dd-index-entry-purge.md` (the one order
that would remove what the secondary tree's bound rests on);
`docs/spec/heap-and-tuple.md` §5 (the descent and its coverage check);
`docs/spec/index.md`; `docs/spec/page.md` §3, §6; `docs/rules/rules.md` §3;
`include/kds/storage/btree/btree.hpp` (the concurrency account).

## 0. What DK is

`[operator]` *"Is there room to optimize, using the property that a
page's `min_key` is immutable, so that a btree descent goes down without
holding a latch or a lock? When the page has been split it would have to
retry."* and, after CLA's reading of the tree, *"For now, put it as an
exploratory milestone and write the work order."* (given in Korean;
recorded in English.)

`[design]` What CLA told the operator, and what DK takes from it:

1. **The immutable low key is already the descent's arbiter.** There is
   no latch coupling: an internal node is read under a shared hold and
   released before its child is asked for, and what makes the leaf right
   is the coverage check `[min_key, right sibling's min_key)` asked of the
   chain as it stands (§1). So the internal levels' holds protect the
   *bytes being read*, not the route. That is the premise an optimistic
   read of the internal levels needs.
2. **The low key alone does not make a latch-free read sound.** A node
   being divided can be read torn; an id read from it can name any page;
   a plain read beside a writer is a data race by the language's rule.
   A version that validates the read is still owed. CW is the order that
   owns that protocol, and its C3a is exactly "a descent's internal nodes
   read with no pin and no latch". **DK does not write a second
   protocol** (DK-Q1).
3. **The holds are not where the descent's cost is likely to be.** A
   fetch takes the instance's one structure latch, and a page's latch
   word is touched by compare-and-swap; CW §1.2 counted three structure
   latch holds and two compare-and-swaps a page. Taking the page latch
   away and keeping the rest returns little; that is CW's C1 against C2
   and C3, and its S0 and S1 price them.
4. **What the immutable low key gives that CW does not use**:
   - a split moves keys only to the right and never rewrites a low key,
     so a descent that reaches a leaf too far left can **move right along
     the chain** instead of descending again from the root, and needs no
     coupling to do it - the lower bound it proved at the left page stays
     proved after the left page is released (D2);
   - with D2, an optimistic descent whose validation fails can **restart
     at the node that failed** rather than at the root, since any
     resulting stray to the left is caught and corrected at the leaf (D3's
     restart granularity, DK-Q6).
5. **One saving needs no optimism at all**: a write descent fetches its
   leaf shared, releases it and fetches it again exclusive, because it
   learns the page is a leaf only by reading it. The parent's stored
   `level` already says so (D1).

What DK is not: a B-link tree. No internal node gains a right link or a
low key, nothing on disk moves, and no structure change becomes visible
across levels (§6).

## 1. The tree as read `[source-read]` at `1c7bb774`

- **The concurrency account.** *"There is still no latch coupling and no
  B-link right-link protocol: a descent never holds two pages at once,
  and an internal node is read and let go before its child is asked
  for"* (`include/kds/storage/btree/btree.hpp:94-100`). A merge or
  rebalance would need the coupling the file does not have, *"and none
  exists"* (`:104-110`).
- **The descent.** `DescendTo` (`src/storage/btree/btree.cpp:155-234`)
  fetches every level by `GetForRead` (`:170`), and the internal node's
  `ChildFor(key)` picks the child (`:210`). At a leaf, a read descent
  returns the shared hold (`:173-176`); a write descent **releases it and
  fetches the same page again exclusive** (`:177-185`) - the latch is
  never upgraded - then asks coverage under the exclusive hold
  (`:196-201`). On a failed check it starts again **from the root**, at
  most `kMaxDescentRestarts + 1` times
  (`include/kds/storage/insert_placement.hpp:66`, `= 4`), then refuses
  `TxnConflict` (`btree.cpp:225-233`, tally `kRefusalBtreeDescend`).
- **The coverage check** (`btree.cpp:73-113`). A leaf covers
  `[min_key, right sibling's min_key)`; both ends are immutable, so the
  interval changes in one way only - a page spliced in on the right.
  Only the upper end is asked; a key below `min_key` is a caller whose
  id sequence went backwards, reported `OutOfRange`, not a race
  (`:82-85`). The rightmost leaf costs nothing (`:107`); a mid-chain
  leaf pays one resident-page read of its right sibling, taken shared
  and released in the order leaf-then-right (`:91-97`).
- **The read lookup.** `BtreeLookup` (`btree.cpp:1195-1233`): a hit is
  authoritative whatever the chain did since (the row is there); a miss
  asks coverage, and a failed one descends again from the root, with its
  own bound and tally (`kRefusalBtreeLookup`). `BtreeSeekLeaf` asks no
  coverage on purpose: a seek outrun by a split lands to the left of the
  key and the forward scan reaches the right page next (`:1258-1268`).
- **The stale root.** The refusal's own text names it as the everyday
  second cause: a descent from a root read before the tree grew a level
  lands in what is now the leftmost subtree every time, so a key outside
  that subtree exhausts the bound with nothing racing (`btree.cpp:217-224`).
  A restart from the same root cannot cure it; only a task boundary's
  `Revalidate()` does.
- **The low key never moves.** A division moves the upper part out and
  leaves the old page's `min_key` untouched; the new leaf's `min_key` is
  the split key (`btree.cpp:742-746`, `:841-843`). A compaction before a
  split keeps `min_key`, the sibling link and `grown_over` (`:656-702`).
  A separator is the low key of the subtree it points at, literally the
  leaf's `min_key` copied up (`include/kds/storage/btree/btree_page.hpp:28-36`).
- **Nothing removes a leaf.** Nothing turns a leaf into an internal node,
  and a freed id is reused only once its relation is dropped and no
  statement can reach it (BF; `btree.cpp:186-191`).
- **An internal node has no low key and no right link.** Its header is
  `flags`, `nr_entries`, `level`, `leftmost_child` (`btree_page.hpp:54-70`).
  So a move right exists at the leaf level only.
- **`level` is stored so that a descent need not read the child to know
  it is a leaf** - *"reading the child's header byte to find out costs
  the page fetch this field avoids being wrong about"*
  (`btree_page.hpp:57-63`). `DescendTo` does not use it: it reads the
  fetched page's type (`btree.cpp:42-44`, `:170`).
- **The secondary tree** has its own `DescendTo`
  (`src/storage/index/index_tree.cpp:130-199`, tally
  `kRefusalIndexDescend`) with the same release-and-refetch and the same
  restart. **Its leaf stores no low key**: coverage compares against the
  right sibling's first entry (`index_tree.cpp:75-95`), and that is
  sound *"because nothing removes an index entry today"*
  (`index_tree.cpp:60-64`). Its internal header also stores `level`
  (`include/kds/storage/index/index_page.hpp:172-177`). DD's proposal
  keeps a leaf's first entry (`workorder-dd-index-entry-purge.md` §0).
- **A fetch's cost.** `FetchAndPin` holds the structure latch for the
  frame lookup and the pin (`src/storage/device_page_store.cpp:2595`
  onward), the page latch is waited for after it (`AcquirePageLatch`,
  `:2896`), and `UnpinFrame` gives both back (`:2971`). CW §1.2 counted
  three structure latch holds and two compare-and-swaps a resident page
  at `7aa75760`; DK-S0 re-reads that count at its own commit.
- **Reach.** 24 lines outside `src/storage/btree/` name `DescendTo`,
  `BtreeLookup` or `BtreeSeekLeaf`; the secondary tree's descent has its
  own callers in `index_tree.cpp` (`:372`, `:585`). DK-S0 lists both.

**Not measured, and it is the premise:** how often a descent restarts at
all (only the refusals are tallied, not the restarts below the bound);
how often a stale root is the cause; what share of a `point` and an
`insert1` statement the descent's fetches are; whether a restart's
second descent costs anything a statement can feel.

## 2. The candidates `[design]`

Priced by DK-S0; none is chosen here.

- **D0 - nothing.**
- **D1 - the write descent fetches its leaf exclusive at once.** At an
  internal node whose `level` is 1, the child is a leaf, so a write
  descent asks for it with `Get` directly and never takes it shared. The
  self-deadlock the release exists to avoid (`btree.cpp:178-183`) cannot
  arise, since no share is held. The coverage check is unchanged. The
  type check stays, now as a check that `level` did not lie. Both trees.
  Removes one fetch and one release from every write descent. **No
  optimism, nothing validated late, and it applies at every core count.**
- **D2 - a leaf that moves right instead of restarting.** When the
  coverage check fails at a leaf - a write descent under its exclusive
  hold, or a read lookup's miss - the descent releases the leaf and takes
  its right sibling in the same mode, and asks coverage again, up to a
  hop budget (DK-Q4); past it, today's restart from the root.
  - *Why no coupling is needed.* The descent reached the right sibling
    because `key >= right.min_key`, and `right.min_key` cannot move, so
    the lower bound is still proved after the left page is released. The
    upper bound is asked under the hold on the page it ends at. So the
    leaf returned satisfies `min_key <= key < right.min_key` under its
    own hold, which is what `DescendTo` promises today.
  - *Progress.* Each hop strictly raises `min_key` and nothing removes a
    leaf, so a walk right ends at the rightmost leaf at the latest.
  - *Order.* A hop holds nothing while it asks for the next page, and
    never asks for a page to the left or below; the coverage read keeps
    its leaf-then-right order. DK-S2 writes the latch-order argument
    against `page.md` §6 and against `SecureParents`' bottom-up holds
    before any code.
  - *The stale root.* A descent from a pre-growth root lands in the
    leftmost subtree and today exhausts its bound; under D2 it walks
    right, and the budget decides how far (DK-Q4). Within the budget the
    statement is answered where today it is refused.
  - *The secondary tree.* Its bound is the sibling's first entry, which
    is fixed only while no entry is removed (DK-Q5).
  - *What does not change.* A read hit stays authoritative; a seek still
    asks no coverage; a split's write side and its `SecureParents` are
    untouched.
- **D3 - the internal levels read optimistically: CW's C3a, with the
  restart moved down.** The protocol - the version word, the sites that
  move it, the pin-less slot lookup, the copy routine, the `tsan`
  treatment, the fallback - is CW's (CW-S2) and is not restated here.
  DK adds two things:
  - *The leaf remains the arbiter.* A validated read of an internal node
    is exact only at the instant it was validated; a split after it can
    still leave the descent one page to the left. That case exists today
    under the latched descent and is closed the same way: by the leaf's
    coverage check under its hold, or by D2's move.
  - *Where a failed validation restarts.* A node that failed can be
    re-read in place, in either case: re-read after a division of its
    own, it routes the key at worst to a child left of the right one, and
    the leaf's check catches that. Without D2 the catch is a restart from
    the root, so re-reading in place saves nothing over CW's restart from
    the root; with D2 the leaf level walks right instead (DK-Q6).
  D3 is built only through CW: if CW does not open, or its V0 or V1 is
  not met, D3 closes with it (DK-Q1).
- **D5 and D6 - the leaf's upper bound, DM's.** Added 2026-11-20 on the
  operator's word (`instructions/v3.4.0/raft-marks-2026-11-20.md` §12). The coverage check
  fetches the right sibling to read the bound; **D5** remembers the
  sibling's low key in a core-local memo checked against the link, and
  **D6** keeps the bound on the page, a format event. Both are candidates
  of `instructions/v3.4.0/workorder-dm-leaf-upper-bound.md` (its U1 and U2), an exploratory
  order of its own, and are priced and ruled there: DK changes no format
  (§6). DK-S0's M1 and DM-S0's M1 are one run. They touch DK in two
  places: D2's hop pays the sibling fetch once a hop, which D5 or D6
  removes; and D6 on both trees would retire DK-R5's premise for the
  secondary tree.
- **D4 - rejected on paper: the low key as the only validation.** Read
  the internal levels with no latch and no version, and trust the leaf's
  coverage check to catch whatever a torn read produced. Recorded so it
  is not proposed again. It breaks CW-R1 (an id read from an unvalidated
  node is fetched) and CW-R2; it reads beside a writer with no
  synchronisation, which is undefined behaviour whatever is checked
  after; a torn `ChildFor` can name an unallocated page (a device read on
  the statement's reactor) or another relation's page, and the type,
  owner and level checks that would reject those turn a race into a
  `Corruption` that cannot be told from a real one. The coverage check
  proves a leaf right; it does not make a wrong fetch harmless.

## 3. Rules

Binding from DK-S1 on, if the order reaches it.

- **DK-R1 `[quiet-wrong]` - the leaf a descent returns covers the key,
  asked under that leaf's own hold.** `min_key <= key < right.min_key`
  for a write descent and for a read lookup's miss; a read hit stays
  authoritative as today. No candidate weakens this to "covered when it
  was routed".
- **DK-R2 `[quiet-wrong]` - no bound and no child id is used from a page
  that is neither held nor validated.** CW-R1 for the descent, stated
  for D2's hops as well: a hop reads `next_page_id` and `min_key` only
  under a hold.
- **DK-R3 - a move goes right only.** No candidate asks for a page to the
  left or below while it holds one, and a hop holds nothing while it asks
  for the next page.
- **DK-R4 - a key below the low key stays a caller's error.** Under
  latched or validated routing, a descent cannot arrive at a leaf whose
  `min_key` is above the key, so `OutOfRange` keeps its meaning and is
  not made retryable.
- **DK-R5 - the premise is written where a later order will meet it.**
  D2 and D3 hold only while no leaf is removed, no `min_key` is
  rewritten, and - for the secondary tree - no leaf's first entry is
  removed. `heap-and-tuple.md` §5 and `index.md` say so, so that a merge,
  a rebalance or DD reopens DK's parts by name.
- **DK-R6 - the latched descent stays and is the fallback** (CW-R4). D2's
  budget spent, the restart; D3's failures spent, the latched read.
- **DK-R7 - D3 is armed only above one core** (CW-R5). D1 and D2 run at
  every core count; D2 fires only on a failed coverage check.

## 4. Items for the operator (DK-Q)

(a) is CLA's proposal in each; only DK-Q0 is the operator's mark. **DK-Q1..Q9 (a) are adopted on the operator's standing go-ahead of 2026-11-21 (go-ahead-achieving-milestone)**, each at the stage that reached it (§7); the record says who decided and how, and none is the operator's own per-item mark.

| | item | (a) | other |
|---|---|---|---|
| DK-Q0 | Is DK exploratory - may DK-S0 close it with nothing built? | **yes - marked, the operator's word** (`instructions/v3.4.0/raft-marks-2026-11-20.md` §7) | |
| DK-Q1 | DK and CW. | DK stands apart; D3 *is* CW's C3a and is built only under CW's protocol, its gates and its stages; DK-S0's descent cells are the ones CW-S0's M1 and M4 need, and either order's run may serve both | (b) fold DK into CW as an amendment; (c) DK takes C3a out of CW |
| DK-Q2 | D1's bar. | built if DK-S0 confirms the second fetch on every write descent; no speed bar, since it removes work; the close must show no cell slower | (b) the same bar as D2 |
| DK-Q3 | D2's bar. | built if DK-S0 finds restarts at or above 0.1 % of descents in any multi-core cell, or any `kRefusalBtreeDescend`, `kRefusalBtreeLookup` or `kRefusalIndexDescend` refusal in the standard cells; else D2 closes with its numbers | (b) built on the stale-root argument alone; (c) the operator's numbers |
| DK-Q4 | D2's hop budget. | 8 hops, then today's restart from the root, then today's refusal | (b) another number; (c) bounded by `base/cycle_guard.hpp` alone |
| DK-Q5 | D2 on the secondary tree. | yes, in the same stage, while DD stays unbuilt or keeps a leaf's first entry; DK-R5 names it | (b) the clustered tree only |
| DK-Q6 | D3's restart granularity. | the node that failed validation, when D2 is built; the root otherwise | (b) the root always, as CW proposes |
| DK-Q7 | D4. | rejected on paper, recorded in §2 | (b) spiked as an upper bound only, never landed (CW-S1 already prices that ceiling) |
| DK-Q8 | `BtreeSeekLeaf`. | unchanged: it asks no coverage and needs none | (b) given D2's move for symmetry |
| DK-Q9 | The measurement budget. | the standing one: 20 minutes a stage, about an hour at the close, cuts named in the results file | (b) lifted for DK-S0 |
| DK-Q10 `[quiet-wrong]` | A write hop from the named root (added at DK-S2). | none: a write descent hops only from a leaf below `path[0]`; a read lookup hops at any depth. `SecureParents` reads "no parent" as "the leaf is the root", and `PromoteSeparator` grows the new root over `path[0]`, so a write that hopped from a root leaf would grow a level over a non-root leaf | (b) a write hop at the root too |
| DK-Q11 | A counter for hops (added at DK-S2). | `descent_hops`, a `Contention` tally counted once per hop on the failed-check path only | (b) none |

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **DK-S0 - census and premise** | No engine code on `main`; counters for the cells live on a branch that is not landed. **Census**: every caller of both descents, classed read lookup / write descent / seek; every site that writes `min_key`, `next_page_id`, a right sibling or a leaf's first entry; whether `level` is written at every root growth and division (both trees). **Measurement**: M1-M4 below, `build-release`, inside the budget. | D1 go or not (DK-Q2); D2 go or close (DK-Q3); D3 handed to CW with M1 and M4 |
| **DK-S1 - D1** | Both trees. Review and the full suite; the armed two-core rigs beside it. | a branch at the push gate |
| **DK-S2 - D2, on paper then built** | Paper first: the hop, the budget, the latch-order argument against `page.md` §6 and `SecureParents`, the amendments owed (`btree.hpp`'s concurrency account, `heap-and-tuple.md` §5, `index.md`, DK-R5's sentence). Items back to the operator before any code. Then the build, with `btree_race_test.cpp` and its index counterpart extended: a split between a parent's read and the leaf's arrival, a split while a hop is between pages, a stale root after a growth. | a branch at the push gate |
| **DK-S3 - D3** | Only as CW-S3's C3a stage; DK records DK-Q6's choice there and adds the restart-at-node case to CW's contract suite. | CW's close |
| **DK-S4 - the close** | Interleaved A/B over what was built: `cores = 1` (nil is the claim for D2; D1's one fetch fewer is measured), `point`, `insert1`, named-key inserts mid-chain, a secondary-index insert, at the clean multi-core cell; restarts and refusals before and after; the specs amended, the row flipped. | closed, or closed narrow |

**DK-S0's cells.**

- **M1** - fetches a descent, counted, not inferred: `point`, `insert1`,
  a named-key insert mid-chain, a secondary-index probe and insert; the
  write descent's second fetch shown apart.
- **M2** - restarts a million descents, by tree and by caller, at
  `cores` 1, 2 and the largest clean cell, for `insert1` on one relation
  from every session and on a relation each; with the refusal tallies.
- **M3** - the stale root: restarts and refusals in the window after a
  root grows a level, on a relation grown from one leaf under load.
- **M4** - where the descent's cycles are: a sampled profile of a
  `point` and an `insert1` statement at the clean cell, attributed to
  `FetchAndPin`, `AcquirePageLatch` and `UnpinFrame` under `DescendTo`,
  apart from the leaf's own work.

## 6. What DK does not do

- No B-link: no right link or low key on an internal node, no move right
  above the leaf level.
- No merge, no rebalance, no leaf removal, and no change to a split's
  write side or to `SecureParents`.
- No page format, record kind or superblock change.
- No optimistic leaf read (CW's C3b) and no optimistic writer.
- No version protocol of its own (DK-Q1; CW's).
- No change to scans, walks, `BtreeSeekLeaf` (DK-Q8), visibility or the
  lock family.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-11-20

Written in the main checkout on `main` at `1c7bb774`
(`v3.4.15-4-g1c7bb774`), documents only. The letter DK is CLA's proposal;
the exploratory standing is the operator's word (DK-Q0). No review was
run and no suite was executed: the commit changes no build input.

### Amended 2026-11-20: D5, D6 and a correction

In the main checkout on `main` at `b0a824db` (`v3.4.16-2-gb0a824db`),
documents only.

- **D5 and D6 added to §2 as pointers** to
  `instructions/v3.4.0/workorder-dm-leaf-upper-bound.md`, on the operator's word
  (`instructions/v3.4.0/raft-marks-2026-11-20.md` §12).
- **A correction to §1, which was read at `1c7bb774`.** CV, merged at
  `fda024cf` after that reading, built a seek that already walks right:
  `BtreeFetchLeafAtOrBelow` (`src/storage/btree/btree.cpp:1316-1334`) and
  `IndexFetchLeafAtOrBelow` (`src/storage/index/index_tree.cpp:604-630`)
  ask coverage under each leaf's hold and step to `next_page_id` /
  `right_sibling` until a leaf covers the key, bounded by a
  `PageChainGuard`; the index's takes the right neighbour before it lets
  the leaf go. So D2's hop is not new to the tree: it exists for an
  ordered walk's read seek, and D2 is that shape given to a write descent
  and to a lookup's miss. §1's line citations before `btree.cpp:1316`
  and `index_tree.cpp:590` still hold; DK-S0's census starts from these
  two functions. DK was rebased over CV without this re-reading.


### DK-S0 - census and premise, 2026-11-21

On worktree `dk-descent-low-key`; the counters on the spike branch
`worktree-dk-s0-spike` at `187ff9b1` (`v3.5.0-13-g187ff9b1`), never landed.
Results: `bench/v3.5.0/dk-s0-premise-v3.5.0-13-g187ff9b1.md`; driver
`tools/dk_s0_premise.py`.

- **Census, callers.** The clustered `DescendTo` is reached by
  `BtreeInsert` (write), `BtreeLookup` (read, or write under
  `PageAccess::kWrite`: `CommandDispatcher::LocateByTupleKey`
  (`command_dispatcher.cpp:9491`, `kWrite` by default,
  `command_dispatcher.hpp:2675` - a point `UPDATE`/`DELETE` and rollback's
  relocation), `clean_dropped.cpp:47`, `BtreeHoldTombstone`) and
  `BtreeSeekLeaf` (read, no coverage; `BtreeFetchLeafAtOrBelow` walks right
  from it). `BtreeLookup` has 17 callers in `src/` outside `src/storage/btree/`
  (`step_vm.cpp` 6, `command_dispatcher.cpp` 5, `fk_check.cpp` 2,
  `index_ddl.cpp`, `index_maintain.cpp`, `cabin_optimizer_exec.cpp`,
  `clean_dropped.cpp` 1 each), `BtreeSeekLeaf` 4
  (`step_vm.cpp:2484`, `index_ddl.cpp:539`, `command_dispatcher.cpp:8969`,
  `:14364`). The secondary `DescendTo` is reached by `IndexInsert` (write,
  `index_tree.cpp:365`), DD's `IndexRemoveEntries` (write, `:642`),
  `IndexSeekLeaf` (read, `:578`) and `IndexFetchLeafAtOrBelow` (read,
  `:604`) - line numbers at `424c8d0d`.
- **Census, writers of what D1 and D2 lean on.** `min_key`: written only at
  a page's creation (`heap_page.cpp`'s init, a split's new leaf); never by
  a division of the old page or a compaction. `next_page_id`: a split's
  splice (`btree.cpp`'s two split paths and the append split), the
  compaction's rebuild that copies it, the catalog chain and the heap chain
  (no btree leaf). `right_sibling`: only the index divide's splice
  (`index_tree.cpp:463-464` at `424c8d0d`). A leaf's first entry: never
  removed - DD's `PURGE INDEX` keeps it, enforced at
  `src/storage/index/index_page.cpp:180`. **`level`**:
  every internal node is created through `CreateEmpty(level)` - a divide
  and a right-split copy the node's own level, a root growth writes the old
  root's plus one; the index checks it is in `[1, kMaxBtreeDepth)` on every
  load (`IndexInternalView::CheckAgainst`, `index_page.cpp:523`), the
  clustered descent reads it unchecked (only `BtreeHeight` checks it). A
  leaf is level 0, an internal node over leaves level 1, in both trees.
  So `level == 1` at a node names a leaf child for the life of the page,
  which is D1's premise.
- **M1.** Every write descent fetched its leaf twice, in every insert
  shape and both trees: 1.00 second fetches a write descent. No update or
  delete shape was run; `LocateByTupleKey`'s write lookup is the same
  descent by the code, and DK-S4 measures one.
- **M2, M3.** No restart at `cores = 1` or on a relation of its own. On a
  shared relation 0.005-0.039 % of clustered descents restarted, and in
  five of twelve multi-core cells over two runs one descent exhausted the
  bound (`refused_btree_descend` 4, `refused_index_descend` 1), four in the
  cell's first second, when the relation's root grows a level, and one
  later, when a larger cell grows a third. That is the stale root's shape;
  the run does not attribute each refusal to a cause. The index refusal
  was answered by `index_maintain.cpp`'s retry, which inserts again only if
  the root slot moved, so for that one the root had moved.
- **M4 not taken**: no sampling profiler on this host. D1's price is
  measured at the close instead. **Also not done**: §1's re-reading of
  CW §1.2's fetch-cost count (three structure-latch holds and two
  compare-and-swaps a resident page) at this stage's commit; it is CW's
  input, and CW is not open.

Adopted on the operator's standing go-ahead of 2026-11-21
(go-ahead-achieving-milestone): **DK-Q1 (a)** (D3 is CW's C3a; CW is not
open, so D3 does not build in DK and DK-S3 closes with nothing built),
**DK-Q2 (a)** (D1 built: the second fetch is on every write descent),
**DK-Q3 (a)** (D2 built: its second clause, a refusal in the standard
cells, is met; its first, 0.1 % restarts, is not), **DK-Q7 (a)** (D4 stays
rejected), **DK-Q9 (a)** (the standing budget: about 8 minutes of 20 spent).

**DK-S0's review** (`critics-developer`, 2026-11-21, on `424c8d0d`): seven
findings, every one applied to the record above and to the results file -
the census missed `LocateByTupleKey`'s write lookup (so D1 also reaches a
point `UPDATE`/`DELETE`, measured at DK-S4); a refusal is four restarts, not
five; one of the five refusals fell outside its cell's first second; the
stale-root cause was stated as fact where the run cannot attribute it; an
unsupported "later restarts are single"; the clustered tree does not check
`level` on every load; and five citation and labelling errors, with the
re-reading of CW §1.2 not done and now listed as a cut. None rejected.

### DK-S1 - D1, 2026-11-21

On worktree `dk-descent-low-key` over `424c8d0d`. **A write descent takes
its leaf exclusive at once**, in both trees (`btree.cpp` and
`index_tree.cpp` `DescendTo`): at an internal node whose stored `level` is
1 the child is fetched with `Get`, never shared first; a child that is not
a leaf where `level` named one is `Corruption`; a root that is itself a
leaf keeps the shared read, the release and the exclusive re-fetch. Reach:
`BtreeInsert`, every `kWrite` `BtreeLookup` (`LocateByTupleKey`'s point
`UPDATE`/`DELETE` and rollback relocation, `clean_dropped.cpp`,
`BtreeHoldTombstone`), `IndexInsert`, `IndexRemoveEntries`. Amended:
`btree.hpp`'s concurrency account, both `DescendTo` window comments,
`heap-and-tuple.md` §5, `index.md` IX14, `page.md` §6.

- **Tests.** `BtreeTest.AWriteDescentTakesItsLeafExclusiveInOneFetch` and
  `IndexTreeTest.AWriteDescentTakesItsLeafExclusiveInOneFetch` (the
  index cell replaces the one that drove the re-fetch window D1 removes)
  pin the leaf's fetches as exactly one exclusive one, through a mode log
  added to `tests/act_on_fetch_store.hpp`;
  `BtreeTest.AWriteDescentRefusesAChildThatIsNotTheLeafItsParentsLevelNamed`
  pins the `Corruption` branch; and
  `BtreeTest.ALeafDividedBeforeTheWriteDescentReadsItIsNotWrittenPast` is
  the clustered outrun cell the index tree already had.
- **The armed rigs under D1** (the stage's "armed two-core rigs beside
  it"). The coverage arm dropped from the clustered `DescendTo`: killed 10
  runs in 10 by `btree_race_test.cpp`'s
  `TwoCoresPromotingIntoOneParentLeaveEverySeparatorOverItsSubtree` alone -
  the three cells that killed it before D1 no longer do, because their
  interleaving (one writer's share, another queued exclusive) is gone - and
  by no single-thread cell until the outrun cell above was added, which
  kills it. The arm dropped from the index `DescendTo`: killed 10 in 10 by
  `index_race_test.cpp`'s first cell, and by two `index_tree_test.cpp`
  cells. Both rigs' headers now say so.
- **Review** (`critics-developer`): no correctness defect in D1 (latch
  order, `level`'s writers in both trees, the dirty flag, the owed page
  image, the miss-refusal arm and the heat all checked equivalent). Applied:
  the tests now pin *exclusive*, not only one fetch; the `Corruption`
  branch got its cell; a dead action and an inlined helper in the index
  cell; the race rigs' mutants re-run; the stale comments and spec lines
  rewritten; the root leaf's type check moved inside the re-fetch branch,
  where it is the only one; history removed from test comments.
  **Rejected**: extracting one helper for the two trees' D1 blocks - the
  reviewer advised against it too; the trees keep parallel descents on
  purpose.
- Overhead not measured; measured at the milestone's close.

### DK-S2 - D2 on paper, 2026-11-21

Written before any D2 code, on worktree `dk-descent-low-key` over DK-S1.

**The hop.** Where a coverage check fails at a leaf L held in mode M, the
descent reads `right = L.next_page_id()` (the secondary tree:
`right_sibling()`) **under L's hold** (DK-R2), releases L, fetches `right`
in mode M, checks its type, and asks coverage again under the new hold. A
failed check proved `key >= right.min_key` (the secondary tree: `key >=`
the right leaf's first entry); that bound is immutable, so it still holds
once L is released and the new leaf satisfies `min_key <= key` without
asking. The upper end is asked under the new leaf's own hold, so the leaf
returned satisfies DK-R1 exactly as a leaf reached from the root does.
`right` is never `kInvalidPageId` at a failed check: the rightmost leaf
covers every key above its low key.

- **Where it runs.** A write descent's leaf, in both trees (`DescendTo`,
  `leaf_for_write`), and a read lookup's miss in the clustered tree
  (`BtreeLookup`'s `!covered` branch), which then searches the new leaf for
  the row. The secondary tree's read descent asks no coverage (its probe
  walks forward), and neither does `BtreeSeekLeaf` (DK-Q8 (a)).
- **The budget** (DK-Q4 (a)): 8 hops a descent attempt. Past it the
  descent restarts from the root as today, and past `kMaxDescentRestarts`
  is refused as today. A walk right cannot loop: each hop strictly raises
  the low key and nothing removes a leaf.
- **Not from the named root** (DK-Q10 (a), `[quiet-wrong]`, below). A
  write descent whose leaf *is* `path[0]` - a root that is a leaf, which
  is the stale-root case when the root has since been grown over - does
  not hop; it restarts as today. A read lookup hops at any depth.
- **The path.** A hop rewrites `path[depth]` to the leaf it ends at and
  leaves `path[0..depth-1]` as routed. That is a stale parent where the
  hop crossed into another parent's subtree, and `SecureParents` already
  treats a recorded parent as a guess: `FetchParent` asks it whether it
  still routes the key to `path[depth]` and re-descends from `path[0]` if
  not. Under a stale root that re-descent cannot reach the new leaf's
  parent, so **a split from a hopped-to leaf under a stale root is still
  refused `TxnConflict` with nothing written** (`kRefusalBtreeParent`,
  `kRefusalIndexParent`); an insert that needs no split is answered.

**The latch order** against `page.md` §6 and `SecureParents`.

- A hop holds nothing while it asks for the next page (DK-R3): L is
  released before `right` is fetched, so no two leaves are held by the
  hop. The coverage read inside each check keeps its leaf-then-right order.
- `SecureParents` takes parents bottom-up while it holds the leaf, and
  re-descends reading only above what it holds; it runs after the hop,
  with the hop's one leaf held, so it meets the same state as after a
  descent that reached that leaf from the root.
- A splitter holds the old leaf exclusive across its `PromoteSeparator`;
  a hop that waits on a leaf being split is granted it once the split has
  spliced the new right page in, and then reads the new link. So a hop
  never reads a link a split is still writing.
- No page is asked for to the left or below while one is held: a hop goes
  right only.

**Amendments owed with the code**: `btree.hpp`'s concurrency account
(a descent moves right along the leaf chain before it restarts);
`heap-and-tuple.md` §5 (the descent and its coverage check, D1 and D2,
DK-R5's sentence); `index.md` (the secondary tree's descent, DK-R5's
sentence for the first entry); the refusal texts, whose "each leaf it
reached had already given the key away" stays true.

**Items added, adopted on the operator's standing go-ahead of 2026-11-21
(go-ahead-achieving-milestone)**:

- **DK-Q10 `[quiet-wrong]` - a write hop from the named root.** (a) none:
  a write descent hops only from a leaf below `path[0]`, and a read lookup
  hops at any depth; (b) a write hop at the root too. **(a) adopted.** Why:
  `SecureParents` reads "no parent" as "the leaf is the root" - its
  `count == 0` branch asks the leaf's own `grown_over` mark - and
  `PromoteSeparator` grows the new root over `path[0]`
  (`btree.cpp:590`, `index_tree.cpp:549`). A write that hopped from a root
  leaf would hold an unmarked non-root leaf as `path[0]`, and its split
  would grow a level over it: a second root, rows no descent from the
  real one reaches, and no error. Premise re-read against the tree at
  DK-S1 before it was adopted.
- **DK-Q11 - a counter for hops.** (a) `descent_hops`, a `Contention`
  tally counted once per hop on the failed-check path only, in
  `sys.meta`'s contention block beside the refusal tallies; (b) none.
  **(a) adopted**: DK-S4 compares restarts and refusals before and after,
  and without it the close cannot say how often D2 answered.

### DK-S2 - D2 built, 2026-11-21

On worktree `dk-descent-low-key` over `7622d619`, as the paper above says
it. **A descent whose leaf no longer covers its key moves right** along
the leaf chain, up to `storage::kMaxLeafHops` (8) hops an attempt, then
restarts from the root as before: the clustered write descent and read
lookup's miss (`btree.cpp`, `HopRight`), the index write descent
(`index_tree.cpp`, its own `HopRight`). A write never hops from the named
root (DK-Q10). A new tally, `contention_descent_hops` (DK-Q11), in
`sys.meta`'s contention block. Amended: `btree.hpp`, `index_tree.hpp`,
`insert_placement.hpp` (the restart bound's account), both descents'
stale-root accounts, `heap-and-tuple.md` §5, `index.md` IX14 and its stale
root bullet, `client-manual.md`'s contention fields.

Adopted on the operator's standing go-ahead of 2026-11-21
(go-ahead-achieving-milestone): **DK-Q4 (a)** (8 hops), **DK-Q5 (a)** (both
trees; DD keeps a leaf's first entry, `IndexRemoveEntries` removes only at
`at > 0`), **DK-Q8 (a)** (`BtreeSeekLeaf` unchanged), **DK-Q10
`[quiet-wrong]` (a)** (no write hop from the named root; premise re-read
against the tree before adoption - `SecureParents`' `count == 0` branch
and `PromoteSeparator`'s growth over `path[0]`, both trees), **DK-Q11
(a)** (the tally).

- **Tests** (`tests/btree_test.cpp`'s D2 block): a stale internal root's
  write and read answered by one hop each; a split while a hop is between
  pages walked past by a second hop; a hop out of the stale root's subtree
  that must split refused with nothing written; a walk past the budget
  refused after exactly `kMaxLeafHops x (kMaxDescentRestarts + 1)` hops; a
  write from a stale root leaf refused with no hop, and a read from it
  answered by one; the outrun cells of both trees now answered by one hop.
  **Mutants**: a write hop from depth 0 is killed by the root-leaf cell in
  each tree; a budget of 0 by the stale internal root cell; a hop that
  skips the coverage re-check by the between-pages cell.
- **Review** (`critics-developer`): no correctness defect - DK-R1, DK-R2,
  DK-R3 and DK-Q10 traced in both trees, the lower bound (immutable
  `min_key`; the index's first entry equal to its separator and never
  removed), the path's consumers, growth over a non-root, latch order, DE's
  miss refusal, the messages. Applied: the between-pages cell armed on the
  hop's own fetch (it fired on the coverage read before, so its name
  overstated it), with the fetch modes pinned; the crossing-then-split,
  budget and read-from-root-leaf cells; seven stale comments and spec
  lines (the stale root accounts in both descents, `index_tree.hpp`,
  `insert_placement.hpp`, `index.md`, `heap-and-tuple.md` §5's overclaim,
  `btree.hpp`'s two-pages sentences); the index's hop as a helper
  mirroring the clustered one; the path written inside the hop.
  **Rejected, with the reason**: an index stale-internal-root cell and an
  index between-pages cell - the index's hop is the clustered one's shape
  line for line, and its outrun-hop and root-leaf cells pin the two
  branches a mutant there would change; and extending the two-core rigs
  (the stage row's "and its index counterpart") - every window D2 adds is
  pinned deterministically by a seam in one thread, and the rigs run D2's
  paths unchanged and green. Noted for the close: a write hop takes each
  intermediate leaf exclusive, which marks it dirty (and may owe a page
  image) though nothing is written there; it is on the race path only.
- Overhead not measured; measured at the milestone's close.

### DK-S3 - D3, 2026-11-21

**Closed with nothing built** (DK-Q1 (a), DK-Q6 not reached): D3 is CW's
C3a and builds only under CW's protocol and gates, and CW is not open. If
CW opens, DK-Q6 (a) - restart at the failed node, now that D2 stands - is
recorded there and the restart-at-node case joins CW's contract suite.

### DK-S4 - the close, 2026-11-21

Measured by `ck-tester`: A = `2c2639df` (`v3.5.0-12-g2c2639df`), B =
`9a551ddd` (`v3.5.0-15-g9a551ddd`), Release, interleaved with a
same-binary control A2; `bench/v3.5.0/results-dk-close-v3.5.0-15-g9a551ddd.md`,
driver `tools/dk_close.py`, about 19 minutes in all, no compilation on the
host in any cell.

- **No cell slower beyond its control.** `cores = 1`, 15 cells (`point`,
  `insert1`, `named`, `ixinsert`, `update1` at 200, 1,000 and 10,000
  rows): every B - A median inside the control's ~1 us or smaller than it;
  the largest, `named` at 10,000 rows, -1.77 us of 35.4 us (B faster).
  `point` nil, as claimed. **D1's one fetch fewer is not resolvable** by
  server CPU at this floor: the claim stands on the census (DK-S0's M1 and
  DK-S1's cells), not on a measured saving.
- **Multi-core** (`cores` 2 and 4, shared issued-key inserts and named
  random-key inserts with a secondary index, 8 rounds an arm): throughput
  -0.39 % to +0.37 % of A, inside the control (client-bound Python
  driver). No client-visible error in any of 96 cells.
- **Refusals did not fall**: `refused_*` A 24, A2 24, B 25 over 32 cells an
  arm; `refused_*_parent` 0 in every arm; B took 373 hops. **CLA's reading
  of why** (from the counts, not a counter of cause): a refusal that may
  hop spends `kMaxLeafHops x (kMaxDescentRestarts + 1)` = 40 hops first, so
  B's 373 hops leave room for at most 9 such refusals, and **at least 16 of
  B's 25 took no hop at all - a write from a named root that is a leaf**,
  the one case DK-Q10 keeps refused. On a relation that starts empty, a
  session's memo names the first root, a leaf, and the refusals cluster in
  the window it is grown over (DK-S0). D2 answers what it was built for -
  a stale internal root and a mid-chain outrun (DK-S2's cells) - and those
  are not what these cells refuse.
- **No remedy built.** The one sound change in reach is to refuse a
  write from a grown-over root leaf at the first attempt instead of the
  fifth (its `grown_over` mark says no restart from it can succeed); it
  changes no refusal count and saves four descents a refusal, at about
  25 refusals in 1.15 million statements, every one re-run inside the
  engine. Hopping from a root leaf is DK-Q10's `[quiet-wrong]` case and is
  not a remedy. What would cure the class is a write descent that re-reads
  its root from the anchor when the root it was given is marked, which is
  the catalog memo's question (`Revalidate()`), not the descent's - outside
  DK's scope (§6).
- **Docs**: `heap-and-tuple.md` §5, `index.md` IX14, `page.md` §6 and
  `client-manual.md` carry D1 and D2 (DK-S1, DK-S2); `CLAUDE.md`'s
  clustered-tree row; `known-gaps.md`'s eight-core re-descent entry
  rewritten. No SQL surface changed, so `manual/` is unchanged.

**DK is closed narrow**: built and enforcing as specified, its cost level
with the opening commit, D1's saving below the floor and D2's refusal aim
not met by the cells measured. Not pushed, not tagged.
