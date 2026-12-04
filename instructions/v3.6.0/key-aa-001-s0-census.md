# KEY-AA-001-S0 - the census: who reads a superseded row, who keeps a key, who walks an undo chain, who reads a slot, and what `PURGE FROM` and K2 touch

[experiment] Read 2026-12-04, 12:27 to 12:50 UTC, on worktree
`wf-key-aa-001` at `863b0c2a5` (`v3.6.10-24-g863b0c2a5`). The branch was
then fast-forwarded to `966e6d61c` (`v3.6.10-30-g966e6d61c`, `origin/dev`
with TXN-AA-002's close), whose `src/`, `include/`, `tests/`, `sim/`,
`tools/`, `scripts/`, `fuzz/` and `CMakeLists.txt` are byte for byte those
of `863b0c2a5` (`git diff --name-only 863b0c2a5 966e6d61c` over them: 0
files). `manual/sql/sql.md` and `docs/inflight/known-gaps.md` gained lines
in that merge, so §7's line numbers for those two files are `863b0c2a5`'s.

**Documents only. Nothing was built, run or measured**: no cell was
executed, every scenario below is reasoned from the code it cites, and no
suite is reported as a pass. No lock was taken (`mlock`): nothing built,
tested or timed.

**Method.** Five read-only surveys, each a subagent of this session with
one part of the order's S0 row (§6 of the order) and no write access used:
views (§2), key keepers (§3), undo walkers and formats (§4, §6, §9), slot
readers (§5), the `PURGE FROM` and K2 surface (§7, §8). CLA then re-opened
the lines each conclusion of §0 rests on. The stage's review then checked
64 citations and its corrections are applied in place (§13). A row
carries one mark:

- **C** - opened and read by CLA in this session;
- **S** - read by a survey at the cited line and not re-opened by CLA;
- **U** - unverified, with the check that would settle it.

Tags as in the order: `[source-read]` (`path:line` at `863b0c2a5`),
`[derived]`, `[design]` CLA's proposal, `[assumed]`, `[quiet-wrong]`.
`CD` is `src/server/command_dispatcher.cpp`; `SV` is
`src/exec/step_vm.cpp`. `F1`, `Q12` are `KEY-AA-001-F1`, `-Q12`.

## 0. What S0 found

**The four hypotheses S0 reads.**

1. **H2 is refuted as worded, by one view, and stands for what the retire
   needs** `[source-read]`. The foreign key reverse check's moved-row walk
   reads a superseded version through undo, after its leaf visit, under a
   check view registered with nothing, with no relation `X`
   (`src/exec/fk_check.cpp:354-378`, C; `docs/spec/txn.md:578-590` already
   records it, C). It reads a copied head and undo records, never the slot
   again and never a spill, so a slot retire cannot move its answer. **No
   view was found that a retire gated by `IsInFlight` and
   `ResolvedForEveryReader` would lose a row for**: every statement
   snapshot is registered for its whole life, suspensions included (§2).
   H2 is restated in §10 as the retire's own sentence. **F1.**
2. **H1 holds as worded with K1 and K2 in force, and is not enough for
   K2** `[source-read]`, `[derived]`. Every consumer that reads a stored
   key back re-resolves it or compares the key at the slot, then
   classifies (§3). But "dangling, so skip" is sound for a delete and
   wrong for a move: under a key `UPDATE` the verification skips the row
   it should have found. Thirteen items are open once K1 and K2 are
   lifted: four under C1b, one under a rebind on a declared-Keystone heap,
   eight under a key `UPDATE`, of which K-3 is a design constraint and
   not a site that goes wrong (§3.2). **F2.**
3. **H3's ground holds for the snapshot readers; C1b itself has no
   representation today** `[source-read]`. No reader hands a row's cells
   to a statement before classifying the slot's header under the same
   hold; the only reads made before the classify are of the Keystone id,
   which every version of a slot shares (§5). There is no page-level
   all-visible path in the aggregation fold. What C1b lacks: **every step
   back in `ResolveThroughUndo` sets `deleted = false`**
   (`src/txn/visibility.cpp:36`, `:42`, C), the undo codec refuses an
   image on any type but `kOverwrite` (`src/txn/undo_page.cpp:101-104`,
   C), and no compensation sets a delete flag
   (`src/txn/row_compensation.cpp:25-65`, C). The ladder already answers
   right once `deleted = true` reaches it (`include/kds/txn/visibility.hpp:64-78`,
   C). The proof is S1's. **F3.**
4. **H7's site is named** `[source-read]`. `PurgeKey` releases every
   spill its tombstone names with no referent check
   (`src/exec/purge_key.cpp:60`, `:70-71`, S). **F4.**

**What the candidates meet.**

5. **C2c is not taken** `[source-read]`. A `kDeleteMark` record names the
   leaf as it was and the key, not the relation and not its own writer
   (`include/kds/txn/undo_page.hpp:186-225`, C). The recycler reads no
   record: it compares one in-memory `max_trx_id` a page, runs inside a
   writer's append on growth only, and forgets its chain at a restart
   (`src/txn/undo_log.cpp:68-97`, C). Q2's proposal (b) stands. **F5.**
6. **The retire needs no new log record** `[source-read]`. `SLOT_RETIRE`
   (8) and `VARHEAP_RELEASE` (28) are written at `kNoTxnId` by a core-0
   driver today (`include/kds/wal/record.hpp:57`, `:179`, C;
   `src/exec/heap_release.cpp:137`, `:146`, S). **F6.**
7. **Five decode sites are open to a retire's spill release: two rest on
   a relation `X`, three on no lock at all** `[source-read]`. The fenced
   index backfill (D9) and the assertion and transition builds (D8) are
   safe only because their `X` excludes a retirer's `IX`. The online
   backfill (D10), the index purge (D11) and the unique check (D7) each
   resolve a spill after releasing the leaf, whatever lock the retirer
   takes, and are closed only by ordering the release (S1) (§2.3, §2.4).
   Each fails as a `NotFound` refusal, never as a wrong row. R4 ("takes
   no relation lock a statement waits behind") and D8's and D9's
   exclusion cannot both hold as written: Q15. **F7.**
8. **Under C1b an in-flight insert over a tombstone reads as "not an
   insert"** `[source-read]`. `UndecidedInsert` answers false once the
   chain reaches a decided writer (`CD:10571-10580`, C), so a third
   session naming the key is refused `AlreadyExists` where a wait is owed
   (`CD:10613-10617`, C). The foreign key forward check's busy witness
   reads the same slot shape as an `UPDATE`'s (`CD:8267-8271`, C). **F8.**
9. **A key `UPDATE` cannot be done in place on a heap row**
   `[source-read]`, `[derived]`. `FetchHeapRow` compares the head's
   Keystone before any MVCC (`src/exec/heap_store.cpp:120-126`, S), and
   the version walk refuses a record of another key as `Corruption`
   (`src/txn/visibility.cpp:24-29`, C). The order's §2.3 sentence "a heap
   row keeps its rowid" does not survive a reader older than the update:
   Q13. **F9.**
10. **A key-named `UPDATE` can meet the row it just placed**
    `[source-read]`, `[derived]`, `[quiet-wrong]`. An `UPDATE`'s walk
    marks no row as written by this statement; position alone prevents a
    second write (`CD:17437-17441`, C). `ON CONFLICT` does keep such a
    set, `written_keys`, to catch one row met twice (`CD:10904-10908`,
    `:11029`, C): the precedent for Q11 (c). `UPDATE t SET id = id + 15
    WHERE id IN (10, 25)` with only row 10 present would move 10 to 25,
    then be offered 25 and move it to 40. Q11 (a) as worded admits this
    statement: Q11 is restated. **F10.**
11. **A parent `UPDATE` runs no reverse check at all** `[source-read]`.
    `fkeys_in` is read at `CD:8427` and `CD:21816` only (C, grep); the
    `UPDATE` path consults `fkeys_out` alone (`CD:16879-16887`, C). Q3 (a)
    builds the call, it does not re-enable one. **F11.**

**What the removal and the format meet.**

12. **`PURGE FROM` is in 26 test files, on 115 lines**, not "at least
    twelve" (order §1.7); nine more files are tied to it without the
    literal. In source, 8 groups at 19 locations are the row purge's
    alone, and the sites shared with `PURGE INDEX` and `PURGE DROPPED
    COLUMNS` are edited, not deleted (§7.1). **F12.**
13. **`kSuperBlockVersion` is 44, and nothing in the order has to move
    it** `[source-read]`, `[design]`. A new undo record type is refused by
    an older build on every path that reads it, which by
    `docs/spec/wal.md:116` (C) is
    the whole of the event; a flag bit on `kOverwrite` or an image on
    `kInsert` has quiet paths on an older build and would have to move it;
    a new `sys.tables` field moves it (`include/kds/catalog/rows.hpp:199-212`,
    C). §9. **F13.**
14. **Outside this order: a Cabin set banked after a commit can be served
    to a reader that holds no transaction id and whose snapshot predates
    it** (a `READ ONLY` transaction, an autocommit `SELECT`)
    `[source-read]`, not executed, `[quiet-wrong]` if it reproduces.
    KG-521; §12. **F14.**

## 1. The horizon gate, as it stands `[source-read]`

`TransactionManager::ResolvedForEveryReader` (`src/txn/manager.cpp:846-871`, C):

| step | reads | answer |
|---|---|---|
| 1 | the always-visible id (`:847`) | true |
| 2 | `trx_id < Floor()` (`:848`) | true |
| 3 | `LookupCommit(trx_id)`, window and floor under one hold; below that floor (`:849-850`) | true |
| 4 | no commit LSN: in flight, or aborted above the floor (`:851`) | false |
| 5 | **after** the lookup, `min(HorizonLsn(), PendingCommitBound())` (`:869-871`) | `commit_lsn <= bound` |

- The horizon is the minimum over cores of each core's published bound:
  its active transactions in `live_` and its held reader leases
  (`src/txn/manager.cpp:649-655`, `:675-692`, S).
- **A future registered mint is covered**: `MintReadView` lowers its
  core's slot before it reads the ceiling (`src/txn/manager.cpp:111-126`,
  C). The order of the two reads in step 5 is the argument
  (`:852-868`, C).
- **A check view is not covered**: `MintCheckView` reads the ceiling and
  touches no slot (`src/txn/manager.cpp:91-109`, C).
- Callers today: the heap slot release (`src/exec/heap_release.cpp:114`),
  the index backfill (`src/exec/index_ddl.cpp:328`, `:1140`), the catalog
  mark purge (`src/catalog/catalog.cpp:1269`), `PURGE FROM` (`CD:21190`),
  `PURGE DROPPED COLUMNS` (`CD:21468`), the purge wait (`CD:1326`) (C,
  grep).

## 2. Census A - the views (H2)

### 2.1 Every kind of view `[source-read]`

Class (1) registered with the horizon; (2) latest state, the header, or
live rows only; (3) excluded by a relation `X`. Rows new since BH-S1's
census (`10593366`, 2026-10-08) are marked **new**.

| # | view | where | registration, and for how long | class | mark |
|---|---|---|---|---|---|
| V1 | explicit `READ WRITE` transaction; re-minted a statement under `READ COMMITTED` | `src/txn/manager.cpp:150`, `:187`; `CD:12304-12328` | in `live_` from `Begin` to the decide | (1) | S |
| V2 | **new** `BEGIN ... READ ONLY` | `CD:17899-17920` | a reader lease held on the session for the transaction's life; a `READ COMMITTED` boundary re-points the lease and never releases it (`docs/spec/txn.md:170-181`, C) | (1) | S |
| V3 | autocommit `SELECT` | `CD:18337`, `CD:13412-13418` | the lease lives in the run for the run's life | (1) | S |
| V4 | **new** a `SELECT` walk yielding on slices | `CD:9955-9957` | the run's lease, or a lease-less copy under V1 or V2 | (1) | S; U for the wire sink's `AtSliceBoundary` (check: read `WireResultSink`) |
| V5 | **new** a `SELECT` parked on a page handed to the disk queue | `CD:9763-9778`; `CD:851-896` | a walk parked at a leaf keeps its run and lease; a descent that was refused a page discards the run and re-runs whole under a fresh registered view | (1) | S |
| V6 | **new** rows streaming to a client | `CD:9946-9949` | the walk parks on the unread reply with its lease held | (1) | S |
| V7 | **new** a suspended KWP portal | `include/kds/server/kwp_session.hpp:56-69` | holds buffered rows, no view: the statement ran whole | no view | S |
| V8 | an aggregated walk; the in-place fold | `CD:13956-13981`; `SV:3080-3111` | the run's snapshot; the fold reads only a slot classified `kVisible`, under the leaf's hold | (1) | S |
| V9 | autocommit `UPDATE`/`DELETE`, with slice pauses and parks | `CD:14770`, `:14786`, `:14796` | **covered only by the owned transaction `BeginWrite` registered first**; the comment pinning the order is present (`CD:14779-14785`, C). BH's row 4, still fragile | (1), by ordering | C |
| V10 | a write parked and resumed inside a `READ COMMITTED` transaction (BH's row 5) | `CD:14745-14767` | **the fix is present**: `statement_boundary_taken_ = true` (`CD:14765`, C) | (1) | C |
| V11 | **new** `SELECT ... FOR UPDATE` | `CD:13573`, `CD:17559` | the transaction's view; its emit pass re-reads claimed rows at latest state under the `U` claim (`CD:17727-17748`) | (1) | S |
| V12 | **new** a templated `CALL` | `CD:4760-4766` | its statements run as V1 or V2 | (1) | S |
| V13 | a `READ COMMITTED` re-run after a lost race | `CD:500-562` | a whole fresh statement | (1) | S |
| V14 | **new** the query layer, subqueries, derived tables, `INSERT ... SELECT`, the `ON CONFLICT DO UPDATE` arm | `CD:13413`, `CD:15159` | lease-less copies, each nested in a registered holder alive for the call | (1) | S |
| V15 | foreign key forward check; unique key check | `CD:7839-7850`; `CD:18936-18940` | unregistered check view; reads the header under the held leaf | (2) | S |
| V16 | **foreign key reverse check, the moved-row walk** | `src/exec/fk_check.cpp:299-345`, `:354-378` | unregistered; walks undo after the leaf visit; no `X` | **none of the three** (F1) | C |
| V17 | assertion and transition builds | `CD:5667-5671`, `CD:7605-7627` | unregistered check view, minted a slice, under the relation `X`; reads live rows only | (2), (3) | S |
| V18 | the Cabin controller's build; `CREATE CABIN` | `src/exec/cabin_optimizer_exec.cpp:26-34`, `:145` | unregistered check view, no lock, live rows only | (2) | S |
| V19 | Cabin serve and bank, Waystone replay, the probe memo, the inner build | inside the step VM | the reader's own view | (1) | S |
| V20 | **new** the online `CREATE INDEX` backfill under `IS` | `src/exec/index_ddl.cpp:327-335` | no view: it asks `ResolvedForEveryReader` itself | not a view (§2.3 D10) | C for `:352-366`, `:524-556` |
| V21 | the fenced backfill (`UNIQUE`, `REINDEX`, a create inside `BEGIN`) | `CD:6505-6507`, `:6530-6543` | no view; relation `X` | (3) (§2.3 D9) | S |
| V22 | **new** `PURGE INDEX`, `index_purge_driver` | `CD:5904-5928`, `CD:12051-12071` | no view; relation `IX` by try, a row `U` per key | not a view (§2.3 D11) | S |
| V23 | `PURGE FROM` | `CD:21128` | an owned transaction an attempt; judges headers, reads no row through the view | (1); a retirer | C for `CD:21180-21195` |
| V24 | **new** `exec::HeapSlotRelease` | `CD:12015-12042`; `src/exec/heap_release.cpp:109-148` | no view; `IX` by try; a retirer of a hidden-Keystone heap's tombstones only (`:76-78`, C) | a retirer | S |
| V25 | `Catalog::RetireDeleteMarks` | `src/catalog/catalog.cpp:1170-1227`, `:1268-1270` | no view; catalog chains only | a retirer | S |
| V26 | **new** `ALTER TABLE ... PURGE DROPPED COLUMNS` | `CD:21332-21480` | no view; `IX` a slice; re-locates each key under an exclusive hold | not a view | S |
| V27 | `GATHER STATISTICS`, the sampled prior, `SHOW ACCESS`, backups, checkpoints, `sys` views | `CD:5766-5811`; grep | pages and counters, no view over a user row | no view | S; backup from `docs/spec/backup.md` only |
| V28 | no manager | `CD:18314` | `ReadView::Everything()`; no retirer runs without a manager | (2) | S |

**The sim harness has a manager** (`sim/instance.cpp:145`, S), so its
readers are V1 to V3; BH's "no manager, so no `PURGE`" row covers only a
storage rig.

### 2.2 What the views say for a retire `[derived]`

- A retire judged by `IsInFlight` and `ResolvedForEveryReader` and
  re-verified under the leaf's exclusive hold loses no row for any view
  of §2.1: classes (1) are seen by the gate, classes (2) read no
  superseded slot, and V16 reads no slot after its visit.
- **`docs/spec/txn.md:764-767` names two exemptions, and neither reads
  as the code does.** "Views that never outlive one synchronous span" is
  no longer leaned on by any statement snapshot found: every lease-less
  copy is nested in a registered holder (V14), so the sentence is wider
  than the code needs. "Latest-state check views ... never read a
  superseded version, and they touch no slot" is contradicted by V16,
  which `txn.md:578-590` itself records reading a superseded version
  through undo under a check view. Both sentences are S1's to restate
  and S6's to land.
- V9 is the row a later change breaks most easily: one comment at one
  site holds it.

### 2.3 Every site that decodes a row's spilled values `[source-read]`

One primitive (`ResolveSpills`, `src/exec/row_codec.cpp:1230`, C). **A
released var-heap slot reads `NotFound` and its number is never reused**
(`src/storage/varheap.cpp:116`, `:205-207`, S), so a read after a release
is a refusal, never another row's bytes.

| # | site | classifies first | resolves under the row's page hold | what protects it otherwise | mark |
|---|---|---|---|---|---|
| D1 | step VM `AcceptTupleAt` (walk, point, index, Cabin serve, Waystone replay, inner build, layer walks), `SV:3221` | yes (`SV:3061`) | yes | - | S |
| D2 | `WriteWalk::Judge`, `CD:15991`, `:16030` | `kNoVersion` dropped first; a `kNeedsUndoWalk` head is decoded before the visible version is chosen | yes | - | S |
| D3 | `UPDATE` apply, `DELETE` mark | yes | yes | - | S |
| D4 | `FOR UPDATE` emit, `CD:17743` | latest-state test | no | the row's `U` claim | S |
| D5 | `RETURNING`, `CD:15305-15309` | the statement's own keys | no | its own writes: the gate is false for a writer in flight | S |
| D6 | `RowHoldsUniqueKey`, `CD:11077` | `!deleted` | no | the row's `U` | S |
| D7 | **`CheckUniqueKey`**, `src/exec/index_maintain.cpp:473-484` | yes, live only | **no**: leaf released at `:481`, resolve at `:482` | **none stated**: the key's unit only, under an unregistered view | C |
| D8 | assertion and transition builds, `src/exec/assertion_build.cpp:243` | yes, live only | no | relation `X`; CLA's reading is that a live row cannot become retirable under `X` at all - written nowhere in the tree | S |
| D9 | **the fenced index backfill**, `src/exec/index_ddl.cpp:346`, `:395` | **no**: every unretired slot is staged, tombstones included (`:526-547`, C) | **no**: decode after the leaf is dropped (`:549-555`, C) | **relation `X` alone**; a decode failure is returned (`:362-363`, C) | C |
| D10 | the online backfill, same code | no | no | a released head spill is tolerated only for a delete-marked row whose deleter is resolved (`:355-366`, C); an older version's decode failure is returned (`:395-416`, S) | C |
| D11 | `OwedIndexEntries`, for `PURGE INDEX` and its driver, `src/exec/index_ddl.cpp:1117-1148` | a resolved tombstone owes nothing | no | the row's `U`, which fences writers and not a retirer | S |
| D12 | the Cabin controller's build | yes, live only | yes | - | S |

Where spills are released today, each after its retire or overwrite:
`src/exec/purge_key.cpp:56-71`, `src/exec/heap_release.cpp:135-148`,
`src/exec/clean_dropped.cpp:91-105`, rollback (`src/txn/manager.cpp:430`),
loser undo (`src/txn/recovery_undo.cpp:53`), the mount sweep
(`src/exec/varheap_sweep.cpp:55`) (S).

### 2.4 Rows open for the retire `[derived]`

| | row | why it is open under a retirer that takes no relation lock | how it fails |
|---|---|---|---|
| A1 | D9, the fenced backfill | its only protection is `X` against the retirer's `IX` (`CD:21150-21157`) | `NotFound`; the build fails. Not a wrong entry |
| A2 | D10, D11 | the "superseder resolved" test and the decode are not atomic against a release; the window exists today against `PURGE FROM` under `IS`, and a driver makes it continuous | the build or the purge step is refused |
| A3 | D7 | a `DELETE`, its commit, a retire and a release fitting between two lines on another core | the `INSERT` or `UPDATE` is refused `NotFound`. Estimate: rare (basis: a two-line window against a whole transaction and a retire; confidence: medium) |
| A4 | D8 | the dependency is stated in code and in BH as "`X` keeps `PURGE` out" | none expected; open until a spec or a cell owns the argument |

The hidden-Keystone heap's release already runs under these rows: it
takes the relation `IX` by try, never waiting (`CD:12022-12028`, S), which
is what keeps A1 closed for it.

## 3. Census B - who keeps a key (H1)

### 3.1 Every consumer `[source-read]`

(a) no row at `k`; (b) a different row at `k`, a version placed over the
tombstone included; (c) the same logical row at a new key.

| # | consumer | keeps, and for how long | verified against the row now there | verdict |
|---|---|---|---|---|
| B1 | secondary index entry | `key, tuple key, [rowid], covered cells`, on disk until an index purge | pk dedup, descent, `NotFound` skipped, `Classify`, residual (`SV:1732-1751`, `:1845-1888`, `:3061`, `:3317-3339`) | verifies (a, b); **open (c)**, K-1 |
| B2 | covering index; ordered index walk; join probe | entry bytes; a statement's batch | a filter only, then as B1; re-sought by entry bytes, never a page id (`SV:2016`, `:2120`) | verifies |
| B3 | write-side key lists (index arm, unique key whole, a heap's Keystone window) | a sorted pk vector, a statement, across pauses | descent, `Classify`, the whole `WHERE`, the claim (`CD:17410`, `:15969`, `:16001`, `:16049-16094`) | verifies (a, b); **open (c)**, K-4 |
| B4 | the index purge's judge (IX2a); the online backfill | one leaf's entries; staged copies | row re-read by key; a stale copy yields a surplus entry | verifies |
| B5 | the unique check under `kIndexKey` | the run's pk set, one check; the lock unit holds no pk | each pk by `LocateRow`, `CheckVisibility`, key columns compared (`src/exec/index_maintain.cpp:463-496`, C) | verifies (a, b); **open (c)**, K-1 |
| B6 | hashed primary key `$pkey_<oid>` | index entries; the home is computed, stored nowhere | the home concludes only on a visible row passing a residual over every key column | verifies |
| B7 | embedded primary key | nothing: the id is the key's code | - | keeps nothing |
| B8 | a heap's Keystone index entry | `(key, tuple key, rowid)` on disk | the page is this heap's, the slot holds a tuple, the slot's Keystone equals the key; the first rowid that verifies (`src/exec/heap_store.cpp:109-126`, `:196-199`) | verifies today; **open (b)**, H-1; **open (c)**, K-3 |
| B9 | `HeapSlotRelease`; heap free-slot hints | candidate rowids, one job | deleter resolved, re-checked under the hold; every candidate an entry names is struck | verifies |
| B10 | Cabin value set: serve, heal | `{tuple_key, page_id, page_epoch, slot}` a value, memory, append-only | `VerifyTupleAt` (`src/exec/tuple_verify.cpp:23-59`), else `LocateRow`; classify and residual | verifies (a, b); **open (c)**, K-2 |
| B11 | the statement's inner build; Waystone trail; the probe memo | an entry a row | `VerifyTupleAt`, else `LocateRow`; `AcceptTupleAt` | verifies |
| B12 | assertions, the Bound Cabin | `{tuple_key, page_id, slot, value, group_id}` on disk | the key is read nowhere; a group comes from the row's values at write time | keeps a key, never acts on it |
| B13 | foreign key forward check | the child's cell holds the parent's id on disk; `S(parent, key)` to the decide | `S` before the descent, the view after the grant, absent or retired is a violation (`CD:8243-8252`, C) | verifies; **open under C1b**, I-4 |
| B14 | foreign key reverse check | nothing: reads the children's stored values | called after the row's `X` (`CD:21792-21829`) | verifies (a, b); **open (c)**, K-2, K-5 |
| B15 | a kept parse; a named `SELECT`'s kept chain | the chain holds `rel_oid` and a key literal overwritten a bind; no page, slot or hint (`src/exec/kept_chain.cpp:200-227`) | every execute descends afresh | keeps nothing |
| B16 | `sys.plans`, captured orders, administrator plans | fetch ids, oids, positions, shape text | no user tuple key | keeps nothing |
| B17 | a template's carried `INTO $a` | one cell for one `CALL` | the source row is under the call's `U` or is its own version | verifies |
| B18 | the lock table's tuple unit | `{rel_oid, kTuple, k}` to the decide | a unit names a key, not an incarnation; every grant is followed by a slot read | verifies |
| B19 | a named key meeting an undecided insert | transient | the lock first, then the slot's state: `NamedKeyVerdict`, `UndecidedInsert` (`CD:10571-10618`, C) | verifies; **open under C1b**, I-2 |
| B20 | the live rollback trail | `{action, rel_oid, page_id, slot, tuple_key, prior ids, image}`, a transaction | **key compare at the slot only, no `trx_id` compare** (`src/txn/manager.cpp:468-474`); a mismatch re-descends | verifies by key; **open under C1b**, I-3 |
| B21 | undo record | target page and slot, type, tuple key, no oid; on disk | a record of another key is `Corruption` (`src/txn/visibility.cpp:24-29`, C) | verifies; **open under C1b**, I-1 |
| B22 | recovery's loser undo | from B21 | btree: re-found by key, `trx_id == loser`; heap: the exact slot, key compare only (`src/txn/recovery_undo.cpp:142-159`, `:177-224`) | verifies |
| B23 | WAL row records | page id and slot, no key | the page LSN gate; `BTREE_INSERT` refuses a present key (`src/wal/redo.cpp:343-352`) | keeps nothing by key |
| B24 | a walk across a yield or park | `SELECT`: the next leaf's page id; a write walk: a cursor key (btree) or page and slot (heap) | every slot classified again | verifies; **open (c)**, K-4 |
| B25 | collected `targets` (a `WHERE` with a subquery) | a set of keys, a statement | classify and claim; the `WHERE` is not asked again | verifies |
| B26 | `RETURNING` | the statement's trail keys | descent only, covered by the statement's own lock (`CD:10264-10273`) | verifies today; **open (c)**, K-6 |
| B27 | `ON CONFLICT` | `written_keys`, the holder's key, a statement | `X` or `U`, then a re-read | verifies; **open (c)**, K-7 |
| B28 | statistics, the decay score, backup manifests, the plan store, views and the query layer | nothing by key | - | keeps nothing |
| B29 | `sys.tables.next_id` | one mark a relation | an issue returns the mark and advances; no free list, no backward move (`src/catalog/catalog.cpp:3087-3135`) | a freed key is never issued (R7 holds as built) |
| B30 | Transitions | nothing by key: checked from the row alone | - | keeps nothing |
| B31 | a spilled value's pointer | `{page_id, slot}` in the row and in undo images, no owner key | **no referent check** at the release (`src/exec/purge_key.cpp:60`, `:70-71`) | **open (c)**, K-8 (H7) |

Every row is S except where a C line is cited. The survey's own
re-opened lines and what it left to documents are in §11.

### 3.2 The thirteen open items, smallest scenario each `[derived]`

No cell was run; each is reasoned from the lines it cites. Twelve are
sites that go wrong; K-3 is a design constraint (F9), counted here
because the key `UPDATE` owes it an answer (Q13).

**Under C1b (a named `INSERT` placed over a tombstone as the slot's next
version):**

- **I-1. The version walk cannot step back into a deleted version**
  `[quiet-wrong]`. T1 deletes `k` and commits; reader R mints; T2 inserts
  `k` over the tombstone with an overwrite-shaped record. R walks one step,
  `deleted` is set false, and R reads the deleted row as live
  (`src/txn/visibility.cpp:31-58`, C).
- **I-2. A third insert is refused where a wait is owed.** T2's insert
  over T1's tombstone is in flight and holds `X(k)`. T3 names `k`; its
  refused borrow is judged by `NamedKeyVerdict`; `UndecidedInsert` reads
  T2's record, meets `prior_trx_id` = T1, decided, and answers "not an
  insert"; T3 gets `AlreadyExists` at once (`CD:10571-10580`,
  `:10613-10617`, `:11376-11404`, C). T2 rolls back; `k` was free.
- **I-3. Rolling back the insert retires the tombstone** `[quiet-wrong]`.
  `CompensateInsert` is `RetireSlot` (`src/txn/row_compensation.cpp:25-34`,
  C), reached from the live trail (`src/txn/manager.cpp:515-522`) and from
  recovery (`src/txn/recovery_undo.cpp:230-234`). The version a reader
  older than the delete needs goes with the slot, and the key is freed.
- **I-4. The foreign key forward check's busy witness reads slot shape.**
  A busy parent head that is not deleted and has an undo pointer is read
  as present, on the premise that only an `UPDATE` under `U` looks like
  that (`CD:8263-8271`, C). An insert over a tombstone has that shape. It
  is closed while the inserter holds `X(k)` to its decide, which a named
  `INSERT` does (`CD:11376-11404`, C) and which refuses the child's `S`.

**Under a rebind on a heap whose Keystone is declared (b):**

- **H-1. Two slots can carry key `k`.** `LocateRow` returns the first
  rowid whose slot carries `k`, delete-marked included
  (`src/exec/heap_store.cpp:196-199`, S). If the new row is placed by
  space at `r2` while the tombstone at `r1` keeps its Keystone entry, a
  lookup of `k` can land on the tombstone and miss the live row. Today the
  duplicate refusal prevents it (`CD:11362-11368`). Not open on a btree,
  where the new row takes the tombstone's slot or meets a keyless one.
  Q12.

**Under a key `UPDATE` (c):**

- **K-1. An index the `SET` does not touch gets no entry for the new
  key** `[quiet-wrong]`. `AppendIndexEntry` returns before the append
  when no key or covered column moved (`src/exec/index_maintain.cpp:199-211`,
  C). Unique index on `email`; `UPDATE t SET id = 9 WHERE id = 5`. A
  probe on the email resolves entry 5, a tombstone, and misses row 9; a
  later insert of the same email finds nothing live and two rows share it.
- **K-2. A Cabin on an unchanged column does not learn the new key**
  `[quiet-wrong]`. `NoteCabinWrite` skips a column whose value did not
  change (`CD:14484-14487`, C). Cabin on `child.fk`, value `P`, set
  `{c}`; `UPDATE child SET id = c2 WHERE id = c`. A served `WHERE fk = P`
  loses the row, and a `DELETE` of parent `P` finds its set exhausted and
  passes under a live child (`src/exec/fk_check.cpp:261-264`, S).
- **K-3. A heap row cannot change its Keystone in place** (F9). So a key
  `UPDATE` on a heap is a delete-mark at its rowid and an insert at a new
  one. Q13.
- **K-4. The statement meets the row it just placed** (F10)
  `[quiet-wrong]`. Also a walk's resume by cursor key (B24).
- **K-5. A parent's key `UPDATE` runs no reverse check** (F11).
  `docs/spec/foreign-keys.md:499-500` closes the case "by contract, not
  by code".
- **K-6. `RETURNING` emits nothing or the tombstone.** Its filter keeps
  the statement's own action (`CD:15289-15291`, S); a delete-mark and an
  insert match neither for an `UPDATE`, and read by the old key
  `ReadRowByKey` returns the tombstone's image unclassified
  (`CD:10264-10273`, S). A template's `UPDATE ... RETURNING ... INTO`
  would then carry "no row".
- **K-7. `ON CONFLICT DO UPDATE SET <key> = ...` misses a second touch.**
  `written_keys` records the holder's old key (`CD:11029`, S).
- **K-8. A spill shared across the two keys is freed under the live
  row** (F4, H7) `[quiet-wrong]`.

### 3.3 What passes today on a lock, not on an incarnation check `[source-read]`

- **Key compare only, no `trx_id` compare**: live rollback
  (`src/txn/manager.cpp:468-474`, S) and recovery's heap arm
  (`src/txn/recovery_undo.cpp:142-159`, S).
- **Why a loser's undo of a `DELETE` cannot meet a retired or re-placed
  slot today**: a retire needs the deleter not in flight and resolved for
  every reader (`CD:21184-21193`, C), re-verified under the hold
  (`src/exec/purge_key.cpp:36`, C); and the deleter holds `X(oid, k)`
  until after its compensations (`src/txn/manager.cpp:556-595`, S).
- **A retire takes no row unit**; its order against a named `INSERT` is
  the leaf's latch (`src/exec/purge_key.cpp:17-23`, C).
- **PU12 compares exactly two fields**, the `deleted` flag and `trx_id ==
  deleter` (`src/exec/purge_key.cpp:36`, C). Under C1b a version placed
  over the tombstone is not `deleted`, and a re-delete stamps another
  `trx_id`; ids are never reissued (`include/kds/txn/trx_id.hpp:23`, S).
  The two cases stay distinguished.

### 3.4 What a key `UPDATE` means to three declared checks `[derived]`

- **Foreign keys.** What keeps a committed child from naming a deleted
  parent today: the child holds `S(P)` from before its descent to its
  decide (`CD:8243-8247`, C); the parent `DELETE` takes `X(P)` first, then
  refuses on a live child and waits on an undecided one
  (`CD:8455-8479`, S). What that does not cover is a snapshot reader that
  still sees an old child version naming `P` and then reads parent `P`:
  the horizon rule carries that today (`docs/spec/foreign-keys.md:19-23`),
  and the retire's rule or C1b's chain must carry it after. A child's own
  key `UPDATE` with its `fk` column unassigned takes no `S(P)` and runs no
  forward check; only K-2 exposes it.
- **Assertions.** As a delete and an insert, a key `UPDATE` writes one
  departure and one arrival (`src/exec/assertion_check.cpp:849-851`,
  `:715-716`, S). Arrival first, a full group refuses the statement: a
  false rejection, not a false admission.
- **Transitions.** As a delete and an insert, a key `UPDATE` would run
  the deletable check and the initial-state check, so a row in a
  non-initial state could not change its key. Q4 (a) as worded ("a key
  updates") needs the statement judged as an update of an unchanged
  state: restated in §10.

## 4. Undo: the record, and every walker (order §1.8 item 3)

### 4.1 The record `[source-read]`

Types (`include/kds/txn/undo_page.hpp:121-160`, C): `kInvalid` 0;
`kOverwrite` 1, the full prior payload from the Keystone word;
`kDeleteMark` 2, image empty; `kInsert` 3, image empty, **written since
2026-08-11**; `kVarHeapAppend` 4, image empty, its target a var-heap slot.

One 44-byte header for every type (`:186-225`, C): `prior_trx_id`,
`prior_undo_ptr` (the row's previous version); `target_page_id`,
`target_slot` ("where the row was"); `image_len`; `type`; `flags` and
`reserved`, written 0; `txn_prev_undo_ptr` (the writing transaction's
chain); `tuple_key`. **No relation oid, and not the record's own writer**
(that is in the `UNDO_WRITE` envelope only, `src/txn/undo_log.cpp:62-63`,
C).

- **A `kDeleteMark` record**: the slot's writer and link before the
  delete, the target, the key, no image (`CD:21855-21861`, S). The slot is
  rewritten with the deleter's id and a pointer to the record, then
  marked. The log record is `HEAP_DELETE_MARK {trx_id, slot}`; redo
  re-applies the mark alone (`src/wal/redo.cpp:148-158`, S).
- **A `kInsert` record**: prior 0/0, the target, the key, no image; the
  tuple is not stamped with the pointer (`CD:11668-11683`, S).
- **Nothing today says "the prior version was delete-marked by T"**
  (F3). `prior_trx_id` would already hold T, since a tombstone's `trx_id`
  is its deleter; only the bit is missing. `flags` and `reserved` are
  free and unchecked (`src/txn/undo_page.cpp:77-106`, C for `:86-106`).
- **An unknown type**: refused at append and at redo of `UNDO_WRITE`
  (`InvalidArgument`, `src/txn/undo_page.cpp:92-95`, C), at a page read
  (`Corruption`, `:314-317`, S), in recovery's `Apply` (`Corruption`,
  `src/txn/recovery_undo.cpp:252-256`, S). `ResolveThroughUndo`'s switch
  has no `default` and no `kVarHeapAppend` case: a whitelisted type with
  no case is stepped over with payload and `deleted` unchanged
  (`src/txn/visibility.cpp:31-53`, C).

### 4.2 The walkers `[source-read]`

`UndoLog::Read` has three callers (`src/txn/recovery_undo.cpp:273`,
`src/txn/visibility.cpp:20`, `CD:10575`), `Walk` one in production
(`src/exec/index_ddl.cpp:379`), `ResolveThroughUndo` three (`SV:3143`,
`CD:16025`, `src/exec/fk_check.cpp:364`) (S, grep over `src/`, `include/`,
`sim/`).

| # | walker | purpose | a deleted version in the middle of a chain, today | for C1b |
|---|---|---|---|---|
| W1 | `ResolveThroughUndo`, `src/txn/visibility.cpp:9-73` (C) | a reader's visibility | typed `kInsert` it stops, and a reader older than the delete loses v1; typed `kOverwrite` the tombstone's image comes back live `[quiet-wrong]` | **changes**: a case that sets the payload to the image, `deleted = true`, the writer to the deleter. The re-entry at `:57` then answers right by itself |
| W2 | `ClassifyFor`, `include/kds/txn/visibility.hpp:64-78` (C) | phase 1 | an invisible writer with `undo_ptr == 0` is "no version"; any other pointer goes to the walk | as is, **provided the insert stamps the slot's `undo_ptr`** |
| W3 | `UndoLog::Walk`, `src/txn/undo_log.cpp:213-230` (S) | generic walk, cycle guard | type-blind | as is |
| W4 | `IndexStagedRow`, `OwedIndexEntries`, `src/exec/index_ddl.cpp:325-458`, `:1117-1148` (S) | the index backfill; what judges an entry owed (IX2a) | type-blind: any non-empty image is indexed; deleted is tested at the head only | as is, over-keeping and never under-keeping, **on one condition**: decoding the tombstone's image fails the build if its spills were released while the record is reachable (`:411-415`) |
| W5 | `UndecidedInsert`, `CD:10571-10580` (C) | "is this in-flight version an undecided insert" | `ptr == 0` is an insert; a decided prior writer is "not an insert" | **changes** (I-2): read the record's type |
| W6 | recovery's loser undo, `src/txn/recovery_undo.cpp:263-303`, `:226-261` (S) | along `txn_prev_undo_ptr` | `kInsert` retires the slot; `kOverwrite` restores image, writer and link, never the slot's flags | **changes**: an arm restoring image, link, deleter and flag. The "not the loser's version, so done" rule (`:202-206`) stays sound. Three `kInsert` "nothing to retire" tolerances (`:86-90`, `:142-145`, `:217-220`) need a ruling |
| W7 | live rollback, `src/txn/manager.cpp:412-600` (S) | from the in-memory trail | `TrailEntry` has no deleted field (`include/kds/txn/manager.hpp:117-134`); an insert is always `RetireSlot` | **changes**: a trail action and a primitive |
| W8 | the compensation primitives, `src/txn/row_compensation.cpp:25-65` (C) | shared by W6 and W7 | none sets a delete flag | **changes** |
| W9 | redo of undo writes and of `UPDATE_ROW`, `src/wal/redo.cpp:206-223`, `:436-452` (S) | writes undo pages | a non-`kOverwrite` record with an image is refused | **changes** with the codec's image rule |
| W10 | analysis, `src/wal/analysis.cpp:146-211` (S) | a chain head a transaction | type-blind | as is |
| W11 | `UndecidedWithEarlierVersion`, `src/exec/fk_check.cpp:48-51` (S) | the reverse check's "written over an earlier version" | an undecided insert over a tombstone is collected as moved and resolved by W1 | as is, on W1 |
| W12 | `CheckVisibility` and its eight call sites in six files, `include/kds/txn/visibility.hpp:220-226` (C, grep) | latest-state checks | never reads `undo_ptr` | as is |
| W13 | `WriteWalk::Judge`, `CD:15950-16036` (S) | which row an `UPDATE`, `DELETE` or `FOR UPDATE` qualifies | a plain undecided insert is `kNoVersion` and passed over; an undecided insert over a tombstone would be `kNeedsUndoWalk` and reach the claim | **behaviour differs**; U against `docs/spec/txn.md` §5 (check: read "which version selects a row"). S1 |
| W14 | leaf compaction and division, `src/storage/btree/btree.cpp:751-773`, `:837-842`, `:990-994` (S) | carriers | copy writer, link and delete flag verbatim | as is |
| W15 | `PurgeKey`, `HeapSlotRelease::Collect`, the catalog mark purge (S; `purge_key.cpp:17-42` C) | retire and release | the slot only, no chain read | as is |
| W16 | `CleanDroppedCells`, `src/exec/clean_dropped.cpp:44-96` (S) | zeroes dropped cells on the head | does not touch undo images | as is |

**Stale against `docs/spec/txn.md` §3.6** (`:529`, `:537-538`, "every
write leaves an undo record, the insert included"):
`include/kds/txn/visibility.hpp:70-75` (C; the order's §1.1 cites
`:70-73`), `src/txn/visibility.cpp:45-46` (C, "defined and never written
today"), and `include/kds/txn/undo_page.hpp:434-435` (S, "a type beyond
kInsert", while 4 is accepted). S2 corrects the three.

### 4.3 What C1b changes, in one list `[derived]`

1. **A representation of "the prior version was a tombstone"**: a new
   undo record type, or a flag (Q14; §9 for what each costs).
2. **W1, W5, W6, W7, W8, W9**, and the codec's image rule
   (`src/txn/undo_page.cpp:101-104`).
3. **The slot's `undo_ptr` stamped by the insert** (W2), which today's
   insert leaves 0 by design (`CD:11668-11671`, S).
4. **Redo's refusals**: `BTREE_INSERT` refuses a key already present
   (`src/wal/redo.cpp:343-352`, S), and redo's re-application of a row
   write to a slot that exists is `OverwriteTuple`, which moves no slot
   flag (`src/wal/redo.cpp:144`, `src/storage/heap/heap_page.cpp:499-509`,
   C; `:262-292`, S). That is every `HEAP_OVERWRITE`'s path, not
   `UPDATE_ROW`'s alone.
5. **The doors that say "the key is bound"**, changed together:
   `src/storage/btree/btree.cpp:1134-1138` (C), `CD:10597-10618` (C; and
   through it `ON CONFLICT DO NOTHING` at `CD:10467`), `CD:10935-10943`,
   `CD:11362-11368`, `CD:11465-11467` (the hashed home's probe),
   `CD:14222-14229` (S).
6. **The tombstone's spills**: under C1b the tombstone is overwritten,
   not retired, so its spilled cells are named only by the undo image,
   and the three releasers are slot-driven (`src/exec/purge_key.cpp:70-71`,
   `src/exec/heap_release.cpp:144-147`, `src/exec/clean_dropped.cpp:104-105`,
   S). A release at insert time would break the insert's rollback and W4.
   The order's §2.1 names the debt; no releaser for it exists.
7. `[design]` **The page operations for both directions exist**: forward,
   `ClearDeleteMark(slot, trx, undo_ptr)` logged `HEAP_DELETE_UNMARK`,
   then `HEAP_OVERWRITE`; rollback, `OverwriteTuple(image, deleter,
   prior_undo_ptr)` then `DeleteMark(slot, deleter)` logged
   `HEAP_DELETE_MARK` (`src/storage/heap/heap_page.cpp:262-343`,
   `src/wal/redo.cpp:148-172`, S). Whether a statement may be two page
   records that a crash can part is S1's to prove or refuse.

## 5. Every reader of a slot's bytes (order §1.8 item 4)

### 5.1 The readers `[source-read]`

The set is complete by grep: every file under `src/` and `include/` that
names `heap::PageView`, `ReadTuple`, `PayloadAt` or `TryReadTupleIn` (41
files) was read at the cited lines or is a declaration-only header (S).

| group | sites | classify before the bytes, under the same hold | a `DELETED` slot |
|---|---|---|---|
| **the step VM**: full and reverse walk, point, key set, embedded probe, index probe and range, ordered index walk, Cabin serve, inner-build fill and probe, join probes | `AcceptTupleAt`, `SV:3009-3171`: `TryReadTupleIn` `:3060`, `Classify` `:3061` | **yes, one site for all**. `kVisible`: the bytes are used under the leaf's hold. `kNeedsUndoWalk`: header and payload copied under the span (`:3072-3077`), the walk after its release (`:3143`). `PayloadAt` before it reads the Keystone id only (`SV:2600`, `:2942`) | a visible deleter: no row; an invisible one: the walk |
| `VerifyTupleAt`, `src/exec/tuple_verify.cpp:10-65` | the epoch and the Keystone id only; the held ref is handed to the caller, which classifies under it | key only | returned like any slot |
| **the global fold** that reads the page's bytes | `SV:3100-3112`, `src/exec/aggregate.cpp:350`, `:373` | **per slot, inside `case kVisible` only**. No page-level judgment exists: a grep of `src/` and `include/` for `all_visible`, `FoldPage`, `AggregateFold` finds nothing | never folded |
| **write paths**: `WriteWalk::Judge`, the claim, `UPDATE` apply, `DELETE` mark | `CD:15950-16094`, `:16995-17312`, `:21759-21884` | yes: `ReadTuple` `:15951`, `Classify` `:15969`, under the leaf exclusive for a write and with no suspension to the write | a visible deleter: skipped |
| `FOR UPDATE` emit; `RETURNING`; `ON CONFLICT`'s re-reads | `CD:17727-17742`, `:15302-15323`, `:10920-10951`, `:11061-11086` | latest-state readers by design, each under the row's own lock | refused, or "not held" |
| **a named `INSERT`'s doors** | `src/storage/btree/btree.cpp:1132-1138` (C), `CD:10597-10618` (C), `CD:11362-11368`, `:11465-11467` | header only | `AlreadyExists`, text at `btree.cpp:1071-1077` (C): "duplicate tuple key N: a row with this key was deleted; PURGE frees its key (page P slot S)" |
| **the wait for an undecided insert** | `CD:11376-11404` (C): a borrow of `Tuple(oid, k)` in `X`; the judge runs only on a refused borrow | a lock wait, then the slot's state | - |
| **checks and builds**: foreign key forward and reverse, the unique check, assertion and transition builds, the Cabin build | `src/exec/fk_check.cpp:87-125`, `:163-379`; `src/exec/index_maintain.cpp:442-496`; `src/exec/assertion_build.cpp:196-233`; `src/exec/transition.cpp:312-337`; `src/exec/cabin_optimizer_exec.cpp:196-232` | `CheckVisibility` on the header first; the reverse check reads the `fk` column before it (`:224-227` then `:241`) and skips an absent row after | absent: skipped |
| **the index backfill, `REINDEX`, the index purge** | `src/exec/index_ddl.cpp:499-550`, `:325-458`, `:1117-1148` | **no classify by design**: every unretired slot is copied, the head and every undo image indexed until the superseder is resolved; a stale copy is answered by a re-read | walked like any row |
| **`PURGE FROM`, the heap release, compaction and division, `PURGE DROPPED COLUMNS`** | `CD:21173-21209`; `src/exec/purge_key.cpp:24-92`; `src/exec/heap_release.cpp:89-149`; `src/storage/btree/btree.cpp:751-1026`; `src/exec/clean_dropped.cpp:44-126` | header only, or a verbatim copy of writer, link, flag and bytes. `PURGE DROPPED COLUMNS` zeroes the head version only, when its writer is resolved for every reader | - |
| **rollback and recovery** | `src/txn/manager.cpp:412-531`; `src/txn/recovery_undo.cpp:94-224` | key identity; recovery's btree arm also `trx_id == loser` | - |
| **statistics, `sys` views, the volume census, backup, writeback** | `src/stats/plan_stats.cpp:55-63`; `src/server/sys_views.cpp:2502-2515`; `src/server/volume_census.cpp` | counts by flag or page-level; estimates and inspection only | counted |
| **the sim's integrity check** (outside `src/`, found by the review) | `sim/integrity.cpp:294-295`, `:500-536` (C) | reads every slot's `undo_ptr` and checks that it is plausible and names a `kUndo` page; it reads no record and walks no chain | as any slot. Under C1b an insert's stamped `undo_ptr` (W2) keeps the check true |

All S but the C lines. Backup, restore and writeback bodies were read by
grep only (no tuple-level `PageView` use): U. The grep above covers
`src/` and `include/`; `sim/` was not swept for other slot readers: U
(check: the same grep over `sim/`).

### 5.2 The short-circuits that assume "an insert has nothing before it" `[source-read]`

These are what C1b changes; each is a row of §4.2 or §3.2 seen from the
slot.

| | site | assumption | under C1b |
|---|---|---|---|
| R1 | `include/kds/txn/visibility.hpp:70-76` (C) | `undo_ptr == 0` under an invisible writer is "no version" | right only if the insert stamps `undo_ptr` (W2) |
| R2 | `CD:10571-10580` (C) | a chain reaching a decided writer is a committed row under an update or delete | I-2 |
| R3 | `CD:8267-8271` (C) | a busy head, not deleted, with an undo pointer is an `UPDATE` over a live row | I-4 |
| R4 | `src/exec/fk_check.cpp:48-51` (S) | a busy row with an undo pointer moved off the parent | a false wait through I-1, not a wrong pass |
| R5 | `src/txn/row_compensation.cpp:25-34` (C) | undoing an insert is retiring the slot | I-3 |
| R6 | `src/wal/redo.cpp:144`, `src/storage/heap/heap_page.cpp:499-509` (C) | redo's re-application never touches slot flags | a replayed insert would stay delete-marked, **only if** C1b logs the overwrite without the `HEAP_DELETE_UNMARK` that §4.3 item 7 puts before it |

`RetireTombstone`, BH-S1's test seam, no longer exists (0 hits in `src`,
`include`, `tests`, `sim`, C). The seam is `SetPurgeSeamForTest`
(`include/kds/server/command_dispatcher.hpp:2612`, C), which `PURGE
DROPPED COLUMNS` also fires.

## 6. The delete's undo record and the recycle (order §1.8 item 2; C2c)

`[source-read]`

| | | where |
|---|---|---|
| what is recycled | a whole undo page | `src/txn/undo_log.cpp:68-79` (C) |
| on what | the page's largest writer id, kept in memory, below the instance's floor; from the old end, stopping at the first unsettled page, never the tail | same (C) |
| when, by whom | **growth only**: inside `TailFor`, on the appending core, inside the writer's statement, under whatever that writer holds (an `UPDATE` reserves undo with its leaf held). No task, no cadence | `src/txn/undo_log.cpp:93-97` (C); `include/kds/txn/undo_log.hpp:171-177` (S) |
| reads records | **no**: it compares `max_trx_id` a page; reuse wipes the page | `:74` (C), `:119-121` (S) |
| across a restart | the chain and the recycle list are forgotten; an earlier run's undo pages are not reclaimed at mount | `include/kds/txn/undo_log.hpp:102-104`; `docs/spec/txn.md:810-812` (S) |

**From a `kDeleteMark` record, with no descent**: the tuple key; the leaf
as of the delete (a row only moves right, so recovery re-finds it from
that leaf rightward, `src/txn/recovery_undo.cpp:183-212`, S); the slot,
stale after any shift. **Not** the relation (only the target page's
`owner_oid`, valid while that page is still that relation's leaf), and
**not** whether the deleter committed: the slot says that.

**A descent by `(oid, key)` needs**, on the heap release's pattern:
`Catalog::Revalidate` and `InitTableAccess(oid)`, the relation `IX` asked
without waiting (`CD:12022-12028`), `LocateRow(..., kWrite)`, and the
row's spills decoded with the relation's layout before the retire
(`src/exec/purge_key.cpp:27`, `:56-61`) (S). That driver runs one bounded
step every 50 ms in core 0's `system` group
(`src/server/expeditor.cpp:2492-2502`, S).

**Verdict on C2c** `[derived]`: the record is a usable hint and the
recycle is not a usable driver. As built it would need a record scan
before the wipe; it runs under a writer's leaf hold on whichever core
appends; it fires only on growth; and it never sees an earlier run's
records, so a tombstone older than a restart would never be retired by
it. U: whether a live rightward walk from a stale page id is safe against
a `DROP TABLE`'s reclaim and a page's reuse (check:
`src/server/page_reclaim.cpp`, `docs/spec/drop-table.md`); recovery's
argument is that a recovered tree frees and relinks nothing under the
walk.

`[design]` What survives of C2c is a queue: a `DELETE` (or the recycle)
notes `(leaf, key)` for a core-0 driver that judges the slot, as
`heap_space().NoteDead` does for a heap (`CD:21909-21911`, S). A queue in
memory loses its entries at a restart, so a leaf scan is still owed for
old tombstones. That is C2a's driver with a hint, and R3 forbids only the
retire, not the note, on the deleting statement's path.

## 7. `PURGE FROM`'s surface (order §1.7)

`[source-read]` at `863b0c2a5`; counts by grep (C for the test counts and
the issuers, S for the rest).

**Three statements share the word.** Row purge (`PURGE FROM`) goes;
`PURGE INDEX` and `ALTER TABLE ... PURGE DROPPED COLUMNS` stay (R8).

### 7.1 Source

**Row-only (8 groups at 19 locations; deleted or rewritten at S4).** The
survey counted "17 sites" by a grouping it did not record; the table is
what is re-derivable, one location a `path:line` or a whole file:

| | site | what |
|---|---|---|
| 1 | `src/parser/parser.cpp:3707-3712`, `:3759-3770` | `ParsePurge`'s row arm |
| 2 | `include/kds/parser/ast.hpp:1133-1139`, `:1148-1150` | `PurgeStmt::where`, `where_byte_offset` |
| 3 | `CD:21036-21261` | `HandlePurge`'s row body: the refusals (inside `BEGIN` `:21024-21027`, hidden-Keystone heap `:21057-21062`, Transition `:21063-21078` (C), live key `:21211-21217`), the owned transaction, phase 1's judge (`:21158-21209`, C for `:21180-21195`), the wait, phase 2 (`exec::PurgeKey` at `:21246`), the count |
| 4 | `CD:14101-14179`; `CD:19248-19293` | `EmbeddedPurgeWindow`; `PurgeConjunctRefusal` |
| 5 | `src/storage/btree/btree.cpp:1071-1077` (C) | the duplicate text "PURGE frees its key" |
| 6 | `CD:10936-10942`; `CD:14223-14229` | "not yet purged; PURGE frees it"; "until a PURGE frees its key" |
| 7 | `include/kds/exec/purge_key.hpp`, `src/exec/purge_key.cpp`, `CMakeLists.txt:181` | `PurgeKey`: **one production caller** (`CD:21246`) and one test caller (`tests/purge_key_crash_test.cpp:104`) (C) |
| 8 | `include/kds/stats/relation_stats.hpp:19-26`, `:63-91`; `src/stats/relation_stats.cpp:18`; `src/server/sys_views.cpp:890`, `:959`; `CD:21258` | `RelationWrite::kPurge`: one writer, one reader (`sys.relation_stats.purged`) |

**Shared with the two statements that stay (edited, not deleted).** The
survey counted 17 sites and listed the twelve locations below; the other
five are not recorded: U (check: `grep -n -i purge src include`, each hit
sorted by the statement it serves). Among them `ParsePurge`'s shell and
dispatch arm
(`src/parser/parser.cpp:3706-3771`, `:4077-4080`), `PurgeStmt`, the route
(`CD:2419-2423`), the archive gate (`CD:2112`), `HandlePurge`'s head
(`CD:21020-21035`), the purge-wait loop (`CD:1308-1347`),
`DispatchOutcome::PurgeWait`, the statement kind "PURGE"
(`src/stats/statement_stats.cpp:15`), the template refusal
(`src/exec/template_catalog.cpp:58`), the wait event `app.horizon_wait`
(`include/kds/stats/wait_event.hpp:100`, `:157`).

- **`kPurgeHorizonWaitNs` lives in `include/kds/exec/purge_key.hpp:50`
  and is `PURGE DROPPED COLUMNS`'s bound too** (`CD:1318`, C;
  `tests/lock_family_test.cpp:3586`, `:4081`, C). It moves before the
  file goes.
- **`exec::HeapSlotRelease` does not call `PurgeKey`**; it carries its
  own retire (`src/exec/heap_release.cpp:126-148`, S). The order's §2.4
  "`exec::PurgeKey` stays if the retire is built on it" is a choice S3
  makes between two existing retires, not a given.
- No keyword table, no purge-specific role code, KWP tag, lock-table case
  or fuzz dictionary exists; `PURGE` is matched by text
  (`src/parser/parser.cpp:4077`), and `kFingerprintVersion` is not
  affected (`src/parser/fingerprint.cpp:126-132`, S).
- 50 comment-only mentions in 27 source files (S; listed in the survey,
  not reproduced: `grep -rn "PURGE" src include` re-derives them).

**The sim** `[source-read]` (S): `sim/workload.cpp:301-352` generates the
statement, **a `PURGE` taking a `DELETE`'s place in the draw**
(`:340-352`), so removing it changes every seed's sequence;
`sim/loop.cpp:620-660` checks it; `sim/oracle.cpp:96-144` models K1 by a
`consumed_` set and answers a consumed key named again `kDuplicate`. S2
changes the oracle before S4 removes the generator.

### 7.2 Tests `[source-read]` (C for the counts)

**26 files, 115 lines matching `PURGE FROM`** (`grep -c`, a line counted
once; the review's re-count agrees, and a case-insensitive grep finds
the same 26 files). (i) tests the statement; (ii) uses it as setup;
(iii) pins a refusal.

| file | n | class |
|---|---|---|
| `tests/purge_key_test.cpp` | 42 | i, iii (BH's Census B cells at `:134-289`) |
| `tests/btree_primary_key_test.cpp` | 14 | i, iii |
| `tests/lock_family_test.cpp` | 10 | i (`PurgeWaitTest`) |
| `tests/heap_rowid_consumers_test.cpp` | 9 | i, ii, iii |
| `tests/purge_key_rig_test.cpp` | 7 | i (PU12's races through the seam) |
| `tests/purge_key_crash_test.cpp` | 3 | i |
| `tests/index_purge_test.cpp`, `tests/read_only_txn_test.cpp`, `tests/show_sugar_contract_test.cpp` | 3 each | ii; i, iii; i (statistics) |
| `tests/walk_slice_rig_test.cpp`, `tests/space_stats_test.cpp`, `tests/statement_stats_test.cpp`, `tests/transition_test.cpp` | 2 each | ii; ii; i; iii |
| `tests/column_name_case_test.cpp`, `contention_counters_test.cpp`, `fingerprint_test.cpp`, `heap_hidden_key_test.cpp`, `index_purge_premise_test.cpp`, `index_reindex_test.cpp`, `index_unique_test.cpp`, `in_run_reclaim_test.cpp`, `keyed_write_test.cpp`, `key_set_test.cpp`, `plan_capability_test.cpp`, `varheap_carry_crash_test.cpp`, `where_bool_test.cpp` | 1 each | iii, ii, i, iii, ii, ii, ii, i, ii, iii, iii, i, iii |

Tied without the literal (S): `tests/btree_test.cpp:2288` and
`tests/dml_forms_test.cpp:267` (the refusal texts),
`tests/relation_stats_test.cpp:22`, `tests/sim_loop_test.cpp:1006`,
`tests/wal_redo_test.cpp:187-209`, `tests/fu_premise_cells_test.cpp:175-186`,
`tests/heap_rowid_test.cpp:147`, `tests/index_purge_driver_test.cpp:620`,
`tests/wait_event_test.cpp:25` (shared). U: cells that pin K1 without the
word (check: `grep -rn "duplicate tuple key" tests`).

### 7.3 Documents `[source-read]` (S)

- `docs/spec/heap-and-tuple.md`: §4.1c whole (`:308-330`, PU1 to PU12),
  and K1's sentences at `:51`, `:57`, `:61`, `:66-93`, `:109`, `:137`,
  `:142`, `:154`, `:178`, `:201`, `:222`, `:232`, `:371`, `:391`.
- `docs/rules/keystoneid-invariant.md:9-35`, `:73-110`;
  `docs/spec/transition.md:6`, `:52-53`, `:167-172`; `docs/spec/txn.md:177-207`,
  `:736-785`; `docs/spec/index.md:379`, `:1052`, `:1278`;
  `docs/spec/sys-views.md:381`, `:430-435`, `:515-541`;
  `docs/spec/wait-events.md:300-311`; `docs/spec/parser-v2.md:110-131`,
  `:318`; `docs/spec/cabin.md:119-136`, `:431-435`, `:470`, `:836`, `:889`;
  one line each in `assertion.md`, `foreign-keys.md`, `namespace.md`,
  `view.md`, `extension.md`, `plan-stats.md`, `wal.md`, `client-manual.md`,
  `protocol.md`.
- `manual/sql/sql.md:1489-1546` (the statement's section), `:3046-3077`
  (its refusals), and seventeen dependent lines. **At `966e6d61c` the
  section also carries TXN-AA-002-S4's "a relation used as a queue"
  paragraph, which tells the user to run `PURGE` on a schedule**; S4 of
  this order rewrites it (order §8).
- `README.md:56`, `overview.md:30`, `:102`, `CLAUDE.md` (the K1 lines).
- `docs/inflight/known-gaps.md`: sixteen entries name the row purge -
  KG-059, 060, 065, 156, 274, 314, 333, 358, 397, 402, 404, 407, 422, 445,
  451, 452 - and, at `966e6d61c`, KG-520 (an emptied leaf stays in the
  chain: Q7's subject).

### 7.4 Issuers outside `tests/` (C)

`tools/dm_s0_premise.py:171`, `tools/ee_s0_premise.py:169`,
`tools/fr_agent_proof.py:53`, `scripts/bs/fuzz_seeds.py:27`,
`fuzz/corpus/fuzz_sql/f261b11c9195f8b9883ef855b58b515c4c7f7ec5:1`,
`sim/workload.cpp:325`. No driver under `bench/` issues it (one results
line and one archived data file carry the literal). **TXN-AA-002's arm P
driver is not in this tree** (the perf archive's `OLTPC_PURGE_EVERY_S`;
its record is `txn-aa-002-s1-switches.md:165-177`), so H5's arm M re-run
needs no change here.

## 8. K2 as built, and what a heap row owes (order §1.5, §1.8 item 5)

`[source-read]` (S but the C lines)

- **One function refuses**: `exec::CompileAssignments`,
  `src/exec/step_compiler.cpp:2724-2729` (the tuple key column, by
  position 0) and `:2734-2741` (a column of an embedded key) (C). Every
  path reaches it: `UPDATE` (`CD:16791`), `ON CONFLICT DO UPDATE SET`
  (`CD:10998-11012`), a template's registration (`CD:20146`), `CREATE
  PLAN` over an `UPDATE` (`CD:20442`). The hidden Keystone is nameable in
  `SET` as `keyidentity` and is refused by the same line.
- **Cells that pin it**: `tests/step_compile_test.cpp:1482-1542`,
  `tests/command_dispatcher_test.cpp:692-703`,
  `tests/column_name_case_test.cpp:413-419`,
  `tests/set_expr_typing_test.cpp:193-201`, `tests/dml_forms_test.cpp:276-277`,
  `tests/btree_primary_key_test.cpp:101`, `:619-621`, `:652-654`.
- **A primary key over a hidden Keystone already updates**: the new value
  is checked under `kIndexKey` (`CD:17376-17377`, `:18893-18940`), a new
  entry appended (`src/exec/index_maintain.cpp:166-262`), the old entry
  left for a purge; the row keeps its Keystone, rowid and undo chain.
- **The mark**: `Catalog::AdmitExplicitRowId`
  (`src/catalog/catalog.cpp:3152-3197`), one caller (`CD:11416-11418`);
  the range refusal at `CD:11148-11154`; below the mark on a hidden heap
  at `catalog.cpp:3171-3178`. A key `UPDATE` reuses these.

**A heap, by the kind of its Keystone:**

| | declared first `int64 PRIMARY KEY` | hidden |
|---|---|---|
| a deleted key named again | `AlreadyExists`, the "PURGE frees its key" text, through `LocateRow` (`CD:11362-11367`) | `OutOfRange`, below the issue mark (`src/catalog/catalog.cpp:3171-3178`) |
| `HeapSlotRelease`'s collect | **keeps the tombstone "until a PURGE"** (`src/exec/heap_release.cpp:76-78`, C) | retires each tombstone whose deleter is resolved, then releases its spills |
| `PURGE FROM` | admitted; queues the release | refused `Unsupported` (`CD:21057-21062`) |

`[derived]` **What a key `UPDATE` on a heap row owes** (F9, K-3): the
Keystone word could be re-encoded in place, and then a reader older than
the update finds nothing at the old key (`src/exec/heap_store.cpp:120-125`),
the version walk refuses the before-image as another key's record
(`src/txn/visibility.cpp:24-28`, C), and a new id below the page's
`min_key` cannot stay at the rowid (invariant 3;
`src/exec/heap_store.cpp:215`, `:265`, C). So the statement is a delete-mark
at the old rowid and an insert at a new one, with a Keystone index entry
for the new id and every secondary entry appended again (entries carry
the tuple key and the rowid). With K1 lifted, the declared-Keystone
heap's tombstone must also be retired by the release (`:76-78`'s branch),
which the order's §2.1 already says.

## 9. What moves the superblock (order §1.8 item 6)

`[source-read]`

- `kSuperBlockVersion = 44` (`include/kds/server/superblock.hpp:322`, C).
  It moves "whenever the layout below changes"; a catalog-row size change
  and a new bootstrap relation are "each as breaking as a superblock
  field" (`:55-59`, C).
- For a record kind: "A version moves with the type when an older build
  could otherwise answer wrongly, and that hard error is the whole of the
  event when it could not" (`docs/spec/wal.md:116`, C). Kinds 35, 37, 38
  to 41 and 42 to 43 moved none; 33, 34 and 36 moved it (S).
- **Undo is persisted format**: records are logged (`UNDO_WRITE` 14,
  packed 41, inside `UPDATE_ROW` 42 and 43) and live on `kUndo` pages
  that are written back; the page carries no format version (S). After a
  mount no reader walks an earlier run's records (the floor starts at the
  post-recovery high-water); only a loser's undo does.

| what the order might add | what an older build does with it | superblock, by precedent |
|---|---|---|
| a new undo record type (C1b, Q14 (a)) | every path that reads it refuses it (§4.1; `UndoLog::Read` goes through the page read's refusal, so an unknown type never reaches `ResolveThroughUndo`). After a mount nothing reads a committed writer's record, and a written-back page holding one outside the redo range is never read at all | **none**; the hard error is the event, named by the stage that makes it (R11) |
| a new `flags` bit on `kOverwrite` (Q14 (b)) | replays it silently; recovery's undo restores the tombstone as a live row | **must move** `[design]` |
| a `kInsert` carrying an image | redo refuses it, but a record on a written-back page is read and the slot retired | **must move** `[design]` |
| a slot's `undo_ptr` not 0 after an insert | nothing walks it after a mount; `BTREE_INSERT`'s payload already carries `undo_ptr` | none by itself |
| the retire's records (S3) | `SLOT_RETIRE` 8 and `VARHEAP_RELEASE` 28 at `kNoTxnId`, both appliers idempotent (`src/wal/redo.cpp:184-199`, `:233-242`, S) | **none: no new kind** |
| a new `sys.tables` field | the row is pinned at 108 bytes (`include/kds/catalog/rows.hpp:199-212`, C) | **moves** |
| a `sys` view column counted in memory | views are built by builders; no superblock entry names a column | none; U, no precedent line found (check: `git log` on `src/server/sys_views.cpp` against `superblock.hpp`) |
| `RelationWrite::kPurge` re-scoped to the engine's retires (order §2.4) | a memory counter | none |

`[derived]` **As proposed, KEY-AA-001 moves no superblock**: Q14 (a), the
existing retire records, and S3's count on the re-scoped `purged`. The
tag groups of the order's §6 stand as `z` tags unless S1 chooses
otherwise.

## 10. The plan after S0

### 10.1 The hypotheses

The order words H1 and H2 "at `393f95fb`", the commit it was written
from. Each verdict below is at `863b0c2a5`, which has `393f95fb` as an
ancestor (`git merge-base --is-ancestor`, C).

| | at S0 | what changes |
|---|---|---|
| H1 | **holds as worded, by reading; not enough for K2** (F2). BH's six Census B cells are still in `tests/purge_key_test.cpp:134-289`; they were not run here | S5 carries a rule H1 does not: **a key `UPDATE` writes every index entry and every Cabin observation of the new key, whatever the `SET` touched** (K-1, K-2) |
| H2 | **refuted as worded** by V16 (F1) | restated: *every view that reads a slot or a spill of a superseded user row is registered with the horizon, reads latest state only, or is excluded by a relation `X`; a view that reads undo records alone is outside it*. Under the restatement no row of §2.1 is open; §2.4's four rows (A1 to A4, five decode sites) are the retire's, and S1 closes each |
| H3 | ground laid (§5); the proof is S1's | C1b's list is §4.3, longer than the order's §2.1: I-1 to I-4, R1 to R6, the spills |
| H7 | the site is named (F4) | unchanged |

### 10.2 The order's readings corrected

- §1.1: the stale comment is `visibility.hpp:70-75`, with two more (§4.2).
- §1.7: 26 test files, not "at least twelve" (F12).
- §1.8 item 2: answered, C2c not taken (F5).
- §1.8 item 3: answered (§4.2). Item 4: answered for the readers (§5);
  the proof is S1's. Item 5: answered (§8, F9). Item 6: answered (§9).
- §1.8 item 1: Census A re-run by reading (§2); Census B re-run by
  reading (§3). Neither was run as cells.
- §2.3: "a heap row keeps its rowid" does not hold for a key `UPDATE`
  (F9).
- §2.4: `PurgeKey` is not what the existing unasked retire is built on
  (§7.1).
- §8: "TXN-AA-002 is open, S3 landed" is stale. That order closed on
  2026-12-04 at its S4 (`instructions/milestones.md`); its S4's manual
  paragraph on `PURGE` is in the tree (§7.3) and is this order's S4's to
  rewrite.

### 10.3 Items S0 adds for the operator `[design]`

Entered in the order's §5 as open, with CLA's proposals; S0 depends on
none and adopts none.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q11, restated `[quiet-wrong]` | A key `UPDATE` that can meet a row it placed: a walk, and also a key-named statement whose new keys fall in its own key set (F10) | (a) refused unless the statement names exactly one row by its key whole; (b) built: targets and new keys collected before any write, duplicates judged at the statement's end; (c) built on `ON CONFLICT`'s precedent (`written_keys`, `CD:10904-10908`): the statement keeps the keys it placed and passes over one it meets again, no pass before the first write, duplicates still judged row by row, so a shift that is unique at the statement's end can be refused for its order (a refusal, not a wrong row) | (a) first; (b) or (c) its own stage if asked |
| Q12 `[quiet-wrong]` | A deleted key named again on a heap whose Keystone is declared (H-1) | (a) the new row waits for the release to free the tombstone's slot and entry, refused retryable at a bound; (b) the new row is placed at the tombstone's own rowid as its next version; (c) both rowids stay under the key, and each keyed reader takes the rowid whose slot its view classifies visible: `LocateRow` already walks every rowid the Keystone index names for a key (`src/exec/heap_store.cpp:194-199`), so it costs every heap caller of `LocateRow` a classify a rowid in place of the first match, and the key's uniqueness becomes that classify's | (a) if Q1 is (a); otherwise S1 proves (b) on the heap's slot or keeps (a) for heaps; (c) is read in S1 beside (b) |
| Q13 | A key `UPDATE` on a heap (F9) | (a) a delete-mark at the old rowid and an insert at a new one; (b) refused `NotImplemented` on a heap in this order | (b): the operator's word of 2026-12-04 names the btree, and (a) is a second build with its own proof |
| Q14 `[quiet-wrong]` | How C1b says "the prior version was a tombstone" (§9) | (a) a new undo record type, refused by an older build on every path that reads it, no superblock move; (b) a flag on an existing type, with a superblock move | (a) |
| Q15 | The retire's relation lock (F7) | (a) the driver takes the relation `IX` by try for one bounded step, as the heap release does, and R4 is restated to admit what that costs: the retirer never waits, and a DDL asking the relation `X` while a step runs waits for that one step (`CD:12025-12032`, C: the `IX` is held to the step's end); (b) no relation lock, and the fenced backfill, the assertion and transition builds, the online backfill, the index purge and the unique check each tolerate `NotFound` for a version whose superseder is resolved | (a): it keeps A1 and A4 closed by an existing rule at the price of that one bounded wait, which R4 as written forbids and its restatement must name; A2 and A3 are closed by ordering the release (S1) under either option |
| Q4, a note | A key `UPDATE` on a relation with a Transition (§3.4) | under (a) it is judged as an update of an unchanged state, not as a delete and an insert | to be said in S1's proof |

### 10.4 What S1 proves, and the cells it names

1. The retire's sentence (H2 restated) against §2.1, and A1 to A4 each
   closed by Q15's shape or by an ordering of the release.
2. Q1's two shapes against I-1 to I-4, R1 to R6 and §4.3's item 6 (the
   tombstone's spills), with Q14's encoding; whether C1b's forward write
   is one record or two (§4.3 item 7).
3. W13's behaviour change against `docs/spec/txn.md` §5.
4. Q2's shapes against R3 and R4, with §6's queue as C2a's hint.
5. The key `UPDATE` against K-1 to K-8, §3.4's three checks, Q11
   restated, Q13.
6. Cells to name, each failing without its rule: a reader between the
   delete and the insert at both isolation levels; a reader older than
   the delete; the insert's rollback restoring flag, deleter and link,
   live and across a crash; a third insert waiting on the second's
   decide; a child's forward check against an in-flight insert over a
   tombstone; a unique index and a Cabin on a column the key `UPDATE`
   does not assign; `SET id = id + 15 WHERE id IN (10, 25)`; a parent's
   key `UPDATE` under a live child; a retire racing each of D7, D9, D10,
   D11.

## 11. What is not verified

- **No cell was run.** Every "verifies" of §3 and every scenario of §3.2
  is a reading.
- **Rows marked S** rest on a survey's reading at the cited line. The
  key-keeper survey split its reading across four read-only forks and
  re-opened twenty sites itself; the view survey marked its own rows read
  or delegated, and its delegated rows are: `SV:2323-2456` (since read
  by the review, §12), `src/exec/transition.cpp:337-343`,
  `src/stats/plan_stats.cpp:49-64`, `src/server/backup.cpp:193-221`,
  `src/server/sys_views.cpp:2421-2504`, the rollback, loser-undo and
  mount-sweep spill releasers, and recovery's view
  (`src/server/expeditor.cpp:1072-1106`).
- **The review's own list of what it did not check**: the `docs/` and
  `manual/` rows of §7.3, `src/wal/analysis.cpp:146-211` (W10),
  `include/kds/txn/undo_page.hpp:434-435`, and
  `WireResultSink::AtSliceBoundary` (V4, still U).
- **From documents alone**: that index writers hold the row's `U` or `X`
  (`docs/spec/index.md:137-145`); that trails are renewed empty at mount;
  `PURGE`'s horizon gate as the foreign key's snapshot guard
  (`docs/spec/foreign-keys.md:19-23`); backups reading no row.
- **Not opened**: `WireResultSink::AtSliceBoundary` (V4); the assertion
  enforcer's admission path (no row read through a view was found by
  grep); `IndexRemoveEntries`' body; `btree::BtreeLookup`'s key compare
  at the slot; `plan_catalog.cpp` and `captured_plans.cpp` bodies;
  `IndexBuild::ForReindex` beyond its `BackfillLeaf` call; whether
  `LocateRow` on a btree returns a delete-marked slot, end to end
  (`PurgeKey` relies on it at `src/exec/purge_key.cpp:27-37`, and
  `NamedKeyVerdict` at `CD:10599-10606`, C, reads `deleted` off what it
  returns); `docs/spec/sched.md` §5 and §7; a `tests/` reader of undo.
- **Counts by pattern, not by reading every line**: the split of the 479
  source lines matching `purge` among the three statements.
- **The cost of any of it** (order §1.8 item 7): nothing is measured.
  Overhead not measured; measured at the milestone's close.

## 12. Outside this order: the Cabin's banking gate and a reader with no id (F14)

`[source-read]`, not executed; `[quiet-wrong]` if it reproduces. **The
entry is KG-521** (`docs/inflight/known-gaps.md`, "Multi-core state"),
which carries the gate's lines, the scenario, the cell that would check
it and the candidate fix. This section keeps only who read what.

- **Read by CLA (C)**: the gate (`SV:1126-1130`, `:1185-1192`),
  `AnyUnresolved` (`include/kds/txn/instance_visibility.hpp:375-377`;
  `src/txn/manager.cpp:98-108`), the assumption's own sentence
  (`docs/spec/cabin.md:556-564`), the serve's entry (`SV:1047-1052`),
  `CabinStore::Find` (`src/stats/cabin_store.cpp:112-129`), the store's
  contract "observed, complete, per snapshot"
  (`include/kds/stats/cabin_store.hpp:35-48`), the id-less autocommit
  snapshot (`include/kds/txn/manager.hpp:951-962`),
  `docs/spec/txn.md:170-202`, `tests/read_only_txn_test.cpp:245-246`.
- **Read by the review, not by CLA**: `ServeFromCabin`'s body
  (`SV:2323-2462`), which judges each entry it holds and never compares
  the set with the reader's snapshot, so a member that is missing is
  never reached. The review tried to refute the entry and did not.
- **Corrected at the review**: the exposed readers are wider than the
  draft said (an autocommit `SELECT` merely running on another core, not
  only a suspended one), an `UPDATE` moving a row off the value makes the
  same miss as a `DELETE`, and the autocommit arm is not CS's doing: the
  autocommit snapshot has minted with no id since `0a547b305`
  (2026-08-19, C by `git grep` at that commit).
- Estimate: reproducible (basis: every link read, by CLA or the review;
  no cell run; confidence: medium).

Recommendation: the three-session cell of KG-521, before any change. /
Basis: the spec's own warning that "no test fails". / Trade-off: one
cell; if it fails, a gate on the horizon declines more banks while any
older reader lives.

It is not KEY-AA-001's: the order changes neither the gate nor the
lease. It is why §2.1's V19 is read as "the reader's own view" and no
further.

## 13. The review (2026-12-04, runner run 1796390493734)

`critics-developer`, read-only, on `wf-key-aa-001` at `966e6d61c`;
verdict **pass with corrections**. The first run's review (runner run
1796387199860) ended on an API usage limit before it reported; this is
the stage's one review.

- **Citations**: 64 rows checked against the code; 62 hold as cited, one
  is a line early with its content right (`heap_store.cpp:214`, `:264`)
  and one was wrong: `src/wal/redo.cpp:416-421`, re-cited in §4.3 item 4
  and §5.2 R6. Outside the table, `ResolveSpills` was cited nine lines
  late. §4.2's caller counts, §1's list
  of the horizon gate's callers and §7.2's test counts were re-derived
  and hold.
- **Verdicts**: no finding of §0 and no hypothesis verdict was refuted.
  KG-521 was tried and stands as read.
- **Completeness**: no view outside V1 to V28, no decode site of a user
  row outside D1 to D12 and no key keeper acting on a stored key outside
  B1 to B31 was found. One reader of a slot's undo link was missing
  (`sim/integrity.cpp`, now in §5.1).
- **Applied** (CLA re-opened the evidence of each): Q15 (a)'s "a try
  never queues a statement" (a DDL's `X` waits one step: §10.3); F7's
  "four sites rest on a lock" (two rest on `X`, three on none: §0); F10
  and Q11 (c), from `ON CONFLICT`'s `written_keys`; Q12 (c), both rowids
  under the key; the redo citation; the Stage log's `[verified]` tags on
  readings; KG-521's readers, mechanism and cause, and its place in
  `known-gaps.md`; `txn.md:764-767`'s second sentence (§2.2); the
  order's stale §8 (§10.2); W12's count; F13's and Q14's "every path
  that reads it"; `heap_store.cpp:215`, `:265`; `row_codec.cpp:1230`;
  "115 lines"; §7.1's counts as the table gives them; K-3 named a
  constraint; §10.1's commit; §12 cut to a pointer at KG-521.
- **Found by CLA while applying**: §7.2 lists nine files tied to the
  statement without the literal, and §0 said ten; §0 now says nine.
- **Not applied**, with the reason: cutting §5.2's table to
  cross-references (R1 to R6 are cited by id in §10.1 and §10.4, and the
  table is their index from the slot's side); reducing §10.1's "at S0"
  column to F-numbers (it carries H2's restated sentence, which the
  order's §3 does not); folding §2.4 into §2.3's table (A1 to A4 are
  cited by Q15 and §10.4).
- **Aspects that do not apply**: no build input changed, so there is no
  suite, no crash or recovery aspect, no concurrency run and no
  measurement to read. Conformance was read against the order's S0 row
  and §1.8's seven items (§10.2).
