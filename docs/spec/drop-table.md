# DROP TABLE v1 — catalog-scoped, with the oid tombstone

Decisions DT1-DT7. `DROP TABLE` removes the catalog's knowledge of a
relation, and its pages go back to the allocator after the drop's commit,
once no replay and no reader can reach them (DT1). It shares
`docs/spec/alter.md` AL4's RESTRICT predicate, and its transactional
behaviour is `docs/spec/ddl-transactional.md` §5a's.

## DT1 — Catalog-scoped, and its pages reclaimed after the commit

The drop itself writes catalog rows only. Its retype of the `sys.objects`
row also records what the relation owes: the anchor page and the var-heap
root, packed into the tombstone's `pending_roots`
(`catalog/rows.hpp`; superblock 21). A rollback, or a loser undone at
mount, restores the word to 0 with the rest of the row, so nothing is owed
(`instructions/v3.0.0/workorder-bf-drop-table-page-reclaim.md` BF-R1,
BF-R2).

**What is reclaimed** is what those roots reach (BF-R3,
`server/page_reclaim.hpp`):
- the anchor;
- the clustered tree, by descent and by its leaf chain;
- every tree an anchor slot names - a dropped or rolled-back index's
  included, while its own index job (`index.md` §12, BY) has not yet
  removed the slot; the relation's job drops that index job first, so one
  job owns each tree (BY-R3);
- the var-heap chain.

Every page is checked for the class its parent names and for its owner -
the relation's oid, or the slot's index oid. A page that fails is neither
freed nor walked through, and is counted `reclaim_skipped`.

**When**, both conditions together:
- **No replay can name a page** (BF-R4): the durable redo start has passed
  the drop's commit. No WAL record is added.
- **No reader can reach a page.**
  - A tombstone a mount found pending is freed on core 0's tick after that
    mount's completion checkpoint (BF-R8). No statement of that run can
    reach it: the name resolves `NotFound`, and every memo and cache is
    built after the mount. At `cores = 1` that is at once; at `cores > 1`
    it waits for every core's first checkpoint.
  - A drop committed during the run is freed once every core's statement
    epoch has passed the drop's commit (BF-R9). That is the end of every
    statement whose memo could hold the relation, and a statement
    publishes its epoch before it reads the schema word.

**The order** frees children before parents: leaves, then each internal
level, with a map sync after each; each chain - a heap's data pages, the
var-heap's - tail-first, with a map sync before a free leaves the map region
of the one before it; the anchor last. So the frees of a chain that are not
durable yet share one map page, whose every image holds them as a suffix of
the chain, and a crash leaves a prefix still linked from its head; an id of
the chain is handed out again only after that sync, or its reuse would cut
the chain ahead of pages the device still holds allocated. Only once those frees are durable is the tombstone's word
cleared. A crash before the clear leaves the tombstone pending, and the
next mount drives it again; the walk's owner check makes that re-drive
idempotent (BF-R7). A freed id comes back through the store's free list
(`page.md` §5), and the file never shrinks.

**What stays leaked** is every page no root reaches:
- pages left unlinked by a failed growth or split;
- a failed `CREATE INDEX`'s tree where neither BX-S6's free nor BY's
  index job reaches it - a failed build's pages its free does not walk to,
  and a tree logged before a refusal whose slot seed failed (`index.md`
  §12);
- a `CREATE TABLE` that failed before its anchor existed, and one rolled
  back in the run whose queued job a crash lost (DV-Q8). A create that does
  not stand is otherwise reclaimed as a dropped relation is (DV-S2,
  `instructions/v3.5.0/workorder-dv-unreachable-page-reclaim.md`): one
  rolled back or failed in the run is queued at its transaction's end with
  the roots its anchor names, gated as a rolled-back `CREATE INDEX`'s tree
  is (BY-R2), and a crash loser's is found by the mount's undo, which hands
  every `sys.tables` row it retires to the reclaim
  (`txn::RecoveryUndo::SetInsertRetired`, `PageReclaimer::CollectAtMount`);
  the job's clear writes nothing, since no row owes the pages, and its
  gate at a mount is the log's end after undo, since a loser's own rows
  were compensated on the relation's pages. **The walk is from the roots
  the create named, by links, never by owner** `[quiet-wrong]`: a burned
  oid is issued again after a restart (`page.md` §2a), so a relation
  created before the mount's job runs can carry the loser's oid on every
  page, and a reclaim by owner would free it
  (`VolumeCensusTest.ACrashLosersReclaimSparesARelationThatTookItsOid`).
  For the same reason the job takes nothing that is kept under the oid: not
  the leaves the new relation unlinked and has pending, whose links lead into
  its live tree, and not its index jobs, its var-heap reuse notes or its
  statistics
  (`VolumeCensusTest.ACrashLosersReclaimLeavesItsOidsTakersUnlinkedLeavesAlone`);
- a refused catalog report's page;
- a previous run's undo pages (UP4);
- a dropped assertion's Bound Cabin chain;
- the Waystone directory an `OFF`, or a committed `DROP TABLE`'s end of an
  opt-in, clears (a mount's stale directories are taken back:
  `waystone-concpets.md` §4c).

The volume census counts every class of this list (`sys-views.md` §6.4a,
`server/volume_census.hpp`).

`docs/inflight/known-gaps.md` names each. A drop never frees Bound Cabin
pages: DT3 refuses it while an assertion exists.

**Gate 3 is answered for a dropped relation only**
(`heap-and-tuple.md` §7.1). A reused page that would validate a stale
location is a miss, through the walk's owner check, the replay gate and
BF-R10's checks on every remembered location. Gate 3 stays shut for a
mover.

## DT2 — The oid tombstone: a dropped oid is never reissued

`Catalog::GenerateUserOid()` recovers its floor from the highest oid in
`sys.objects`/`sys.columns` — the rows *are* the counter. Removing a
dropped relation's rows outright could hand its oid to the next CREATE,
and a reissued oid falsifies "(oid, tuple key) is forever-unique": stale
advisory structures (trails, access stats) keyed by the dead oid would
validate against the new relation, and with the dead relation's pages
handed out again to another relation (DT1), a recorded location could
serve a dead table's row as a live answer. So the `sys.objects` row is **retyped, not
retired**: `type_oid` becomes `kTypeDroppedTable`, the row keeps its oid
and name forever. Name resolution filters on `kTypeTable`, so the name
frees for reuse immediately; the oid floor stands because the max-scan
reads every row. One row of catalog space per dropped relation is the
whole price, and K3 calls a burned oid free.

## DT3 — RESTRICT in, dependents out

Four things block a drop, each refused naming the blocker:
- a **view reading the relation** (`view.md` VW6) - its text names it,
  and a body never changes under its view's oid. `DROP VIEW` first.
- a **foreign key referencing the relation as parent** (`sys.fkeys` by
  `parent_rel_oid`) — declared-level, so an empty child table still
  blocks: the constraint exists whether or not rows do. Drop the child
  first (v1 has no DROP of a single fk).
- an **assertion on the relation** — `exec::AssertionsOnRelation()`,
  AL4's predicate. Same argument as ALTER's: an enforcing constraint is
  not allowed to die quietly.
- an **enabled administrator's plan naming the relation** (CX-Q24 (a),
  `parser-v2.md` I12) — asked of the instance's table
  (`exec::AdminPlans::EnabledNaming`), before the `X` and again under it.
  `DROP PLAN` or `ALTER PLAN ... DISABLE` first. A disabled plan does not
  block: once the drop commits it is forgotten in the table and its row
  reads `invalid` until its `DROP PLAN`. A **captured** plan never blocks
  and goes with the relation.

Everything the relation *owns* drops with it, in one statement:
`sys.tables`, all `sys.columns` rows (their slots retire and are
reusable, which matters against the columns-ever-created ceiling), its
`sys.indexes` rows, its `sys.cabins` rows (plus the in-memory
`CabinStore::Forget`), and its **child-side** `sys.fkeys` rows.

## DT4 — Advisory structures die, like AL3 said

Patterns and trails whose text or entries name the dead relation stop
resolving and answer nothing — invariant 8's license, the rename
argument verbatim. `sys.access_stats` shapes for the dead oid stay as
ghosts until a restart (keyed by an oid that can never be reissued, they
can never mis-attribute; `SHOW ACCESS` may list them and honesty costs a
row, which counts against its core's bound).

## DT5 — One bump; atomic, not isolated

A catalog write like all DDL: WAL-logged and durable
(`ddl-transactional.md` §7), `BumpVersion()` once at the end (a dropped
name is read by resolution itself — no in-place exception), every other
core re-reading at its next boundary through the schema version word
(`catalog.md` CT2). `sys.*` relations are refused, ALTER's AL7 verbatim.

Every production drop **delete-marks** its dependent rows and records the
`sys.objects` retype's before-image, both on its transaction's trail, so
`ROLLBACK` restores the relation and its rows. That includes an autocommit
drop, which runs in the implicit transaction `BeginWrite` opens. The marks
retire once settled, through the §5d purge or at the next mount. Only a
drop at the bootstrap id retires outright, and only tests reach one
(BF-Q12 (a)). The drop is **atomic but
not isolated** — other sessions see it before it commits;
`docs/spec/ddl-transactional.md` §5a says why.

## DT6 — Grammar

`DROP TABLE <name>`. Nothing is reserved; `DROP` is not a patternable
head, so corpus lines carry `-` hashes. Refusals: unknown name `NotFound`;
a `sys.*` relation refused; the DT3 blockers named with their objects.

## DT7 — It waits for a statement already using the relation

The drop takes the relation in `X` from the lock family (`txn.md` §5, AR2
§3's DDL row) before its first catalog write. Every statement that names
the relation - `FROM`, `JOIN`, subquery, or the target of an
`INSERT`/`UPDATE`/`DELETE` - holds a read borrow in `IS` from the bind to
the end of the statement, and every writer of the relation holds `IX` until
its transaction decides. So a drop waits for a running statement on the
relation and for an open writer of it, then runs whole. **Under the `X` the
name is resolved again** and DT3's blockers asked again: a grant nobody
contended re-runs nothing, so a rename finished since the first resolution
would otherwise have the drop take the relation under its new name. A name
gone is refused as an absent one is, a name now another relation's
`TxnConflict`, retryable. Background:
AO-S6e-b (2026-09) introduced the `X` and the scan borrow; AT-S1 moved the
borrow to the bind (`workorder-at-m3-uniformity.md` AT-R1).

**What that buys**: a reader already walking finishes against a live
schema, instead of meeting the clean error the post-park re-`Bind` gives
it (`exec/step_vm.cpp`), and a writer's relation is not retired under it.

**What it does not buy - DT5 is unchanged**: the drop is not isolated. A
read that *starts* after the drop has taken the relation is refused its
borrow and reads on holding nothing. A fresh resolution answers `NotFound`
once the drop's catalog write is made; a reader whose memo predates the
drop stays correct because no page of the relation is freed while it runs
(DT1's statement epoch) and the oid is never reissued (DT2). The guarantee
is "a positioned reader is not overtaken", never "no reader sees the drop
before it commits".

Consequences:

- **The wait is bounded by the lock family's fault net**, 1 s
  (`lock_wait_fault_net_ms`, AT-S6), and reaching it refuses the drop
  `TxnConflict`, retryable. Readers do not queue behind the drop, so under
  a continuous stream of statements on the relation a drop can be refused.
  Where a client holds a writing transaction open, the wait can reach the
  net.
- **A drop inside a transaction that holds rows can close a deadlock
  cycle**: its wait registers an edge in the wait-for graph and is refused
  naming deadlock (`txn.md` §5). An autocommit drop holds nothing while it
  waits and registers none.
- **A refusal by a read borrow names "a positioned reader"**, not a
  transaction: the borrow is a statement's, held under an identity that is
  not a transaction id (`command_dispatcher.cpp`, `txn::IsReadHolder`).
- **A drop reached over the synchronous path is refused rather than
  waited**, there being no reactor to park on.
- **Inside a transaction the drop does not poison it while the wait is
  still possible**: the statement wrote nothing and is re-run after the
  wait; only the refusal that ends the wait poisons (`txn.md` §5's rule for
  a write refused by an undecided holder).
