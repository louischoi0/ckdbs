# Secondary indexes: multi-column and covering

Status: **built** — the storage layer, the catalog, the grammar, the write
hook, its WAL records, the backfill and its online build (§10.3, CI), the compiler, the read path, the
`indexes` switch and **unique indexes** (§10.2, BX). A statement on an
indexed column **descends the index**,
and `tests/index_contract_test.cpp` is the suite that keeps it honest.
Documented in `CLAUDE.md`, `docs/spec/client-manual.md` and
`docs/spec/heap-and-tuple.md` §7. §13 names what this spec does **not**
settle.

This document owns the secondary index. It does **not** own the clustered
tuple key tree (`include/kds/storage/btree/`), which is a relation's
*storage* and is a different thing wearing a similar shape — §4 says why
that module is not reused.

---

## 1. What an index is here, and which trust class it lands in

A secondary index is a durable, always-maintained, ordered map from an
**index key** — one or more non-tuple-key columns — to a **tuple key**, over one
relation.

The engine already has three trust classes. This is not a fourth; it is the
second entry in the first one, and stating exactly where it lands is the
whole of the design:

| structure | authoritative for | maintained on |
|---|---|---|
| clustered tuple key tree | every tuple key | every write |
| **secondary index** | **every key value** | **every write** |
| Cabin | values queries have observed | every write, for observed values |
| Waystone trail | nothing — advisory always | nothing |

An index is a Cabin that observed everything. That is not a metaphor: the
invariant is `cabin.md` §1's, verbatim, with the observation
precondition struck out.

> **IX1 — observed ⇒ complete becomes simply complete, superset form, per
> snapshot.** An index's entry set for a key value is a **superset** of the
> tuple keys of the visible rows qualifying on that key, and the surplus is
> subtracted at read time by verification — MVCC visibility, plus a re-check
> of the key predicate against the resolved version.

On a heap an entry maps an index key to a **rowid and the Keystone**
(DN-Q3): the rowid is fetched, and the Keystone at the slot is checked
against the entry's before the key re-check, so an entry that outlived its
slot (DN-R2's defect) is a miss, never another row. An entry naming a page
that is not the heap's - one a crash left before its growth's record - is a
miss too (`heap-and-tuple.md` §3.1b).

*Complete* because maintenance runs on every write, with no threshold and no
cap that could decline. *Superset* because entries are appended per version
and removed only by `PURGE INDEX` (§2.2), once no reader can reach the
version and no writer can need it, so an entry may name a row whose current
version no longer carries that key.

What that buys is the same thing a Cabin buys and more of it: an index probe
that finds no entries is an authoritative **"no rows" without opening the
relation** — for *every* value, not only the observed ones. Absence has a
witness, and the witness is that the write path could not have skipped it.

### 1.1 Why the surplus is not a defect

Work the two-version case through, because it is the case that makes the
design sound rather than merely convenient. Version identity is per logical
tuple (`docs/spec/txn.md`): `OverwriteTuple` keeps `(page_id, slot)`, and undo
versions have no address. So an UPDATE of key `v → v′` leaves two entries,
both naming the same tuple key.

- Old-snapshot reader probing `v`: finds the entry, resolves the tuple key to the
  version its snapshot sees — the old one — key matches. Correct.
- New-snapshot reader probing `v`: finds the same entry, resolves to the new
  version, key re-check fails, row dropped. Correct.
- Either reader probing `v′`: symmetric.

No entry has to be removed for any of those four to be right, which is the
same reason `cabin.md` §5 calls removal *incorrect* rather than merely
unnecessary. An older snapshot may still match through the undo chain.

---

## 2. Maintenance

> **IX2 — every maintenance action is an append.** INSERT appends one entry
> per index on the relation. UPDATE appends an entry for the new key and
> leaves the old one. DELETE does nothing. Nothing on the write path removes
> an entry, ever, and nor does a rollback.

Two rules ride along, and both are load-bearing rather than tidy:

- **An UPDATE that touches no key or covered column of an index must not
  append to it.** Otherwise the entry set grows by one per write forever:
  correct by IX1's superset rule, and useless. This is `cabin.md` §5's
  third row, and the index carries the same contract test.
- **Nothing on the write path reclaims.** A superseded entry costs memory,
  a page, and a read-time skip until a purge takes it out (§2.2): an
  administrator's `PURGE INDEX`, the unasked driver where
  `index_purge_driver` is on (§2.3), and on a heap its slot release for the
  rows it deleted, a run of deleted keys' Keystone entries ahead of it
  (`heap-and-tuple.md` §3.1b). With the driver off nothing
  unasked purges a btree's indexes, nor a moved key's entry on either kind.

### 2.1 Failure on the write path

Unlike a Cabin — where un-observing is always legal, so any failure in the
hook is absorbed — an index **cannot** absorb a failed append: an index
missing an entry is not slower, it is wrong. So a failed index append fails
the statement, and inside a transaction poisons the session exactly as any
other statement failure does (`docs/spec/txn.md`: failure atomicity is per
transaction, not per statement).

This is the one place an index is more expensive to be correct about than a
Cabin. An ordinary index refuses no write for a reason of its own; a
**unique** one does, and IX11 says how.

### 2.2 The index entry purge (DD)

`PURGE INDEX <name>` (admin, autocommit) takes out of a live tree the
entries no reader can reach and no writer can need
(`exec/index_purge.hpp`, `instructions/v3.5.0/workorder-dd-index-entry-purge.md`).

> **IX2a - what is removed is what a rebuild would not append, and more
> only for a deleted row.** For a row, the entries it is owed are the ones
> `CREATE INDEX`'s backfill would append for it now - one walk,
> `IndexStagedRow`, given a sink that collects (`OwedIndexEntries`): its
> head version and every older one whose superseding writer is not
> resolved for every reader, a head writer in flight never trusted
> resolved. A row with no slot is owed nothing, and so is a delete-marked
> row whose deleter every reader sees. Every other entry naming the row is
> removed. **An entry serves an owed one** when it is byte-equal to it, or
> differs only in a spilled covered `varchar` or `bytea` cell of the same length
> (`SameOwedEntry`): an `UPDATE` assigning a spilled value it already held
> moves nothing by value and appends nothing, while its cell names a new
> spill. So spilled covered churn under one key is never purged.

> **IX2b - a row's entries are judged and removed under its tuple unit in
> `U`, asked without waiting.** Every writer that puts a version of a row on
> a page holds the row's tuple unit in `U` or `X`, or a range or relation
> unit over it, from before the page write to its decide, and a rollback
> compensates before it releases; so no version of a row is written, and no
> byte-identical append (`IndexInsert`'s duplicate arm) relies on an entry,
> while the purge holds the unit. A refused unit skips the row, whose
> entries stay. A dispatcher with no lock table or no transaction manager
> refuses the statement `Unsupported`.

> **IX2c - a leaf's first entry is never removed.** A leaf's upper bound is
> its right sibling's first entry (§12.2), the separator that sibling's
> divide copied up, so a removed first entry would send an insert to the
> leaf left of where a seek looks. No leaf is emptied, merged, freed or
> re-linked, and no separator changes: a tree's page count falls only by a
> `REINDEX`. At most one dead entry a leaf survives a purge.

The statement is a `PurgeIndexRun` (`command_dispatcher.cpp`): a run of
slices, the `analytic` level's 16 leaves each, **yielding its core between
two**, and holding nothing across a yield. A slice is one attempt under a
holder of its own - a read holder's id, with no transaction, no view and
no purge horizon held: the relation's `IX`, asked without waiting (a
refusal skips the slice and asks again after the yield, up to the lock
family's fault net, then refuses `TxnConflict`), and each row's tuple `U`,
all given back when the slice returns. Per leaf it copies the entries under
a shared hold, judges each row it names under the row's unit with no page
held, and removes the dead ones under the leaf's exclusive hold, logged as
one `FULL_PAGE_IMAGE` at `kNoTxnId` under that hold - no new record kind,
replayed whole, never undone. Every view an index is probed under is
registered with the horizon or reads latest state, so a version the judge
owes nothing is reached by no probe. An index flagged building is refused
(its backfill appends with no row unit), and one gone from the relation's
indexes at a slice stops the run. It answers `PURGED INDEX name=<name>
entries=N skipped_rows=M attempts=A`; a refusal part-way ends it with what
it removed, retryable. A caller that cannot park runs it whole in its
head, as a build. **The reply is not a durability point**: the images are
at `kNoTxnId` and no commit follows, so a crash can lose a purge that
answered, which leaves those entries in place. A DDL on the purge's own
core passes between two slices; one on another core is not queued for, and
gets its `X` only in the gap between a slice's release and the next one's
`IX`.

### 2.3 The unasked purge (DW)

`index_purge_driver` (a boot key, **off by default**) runs §2.2's pass
with no statement asking (`exec/index_purge_driver.hpp`,
`instructions/v3.5.0/workorder-dw-btree-purge-driver.md`): for a btree
relation, what a heap has from its slot release; and for both kinds, the
entry of a key a row moved off, which no retired slot ever queues.

> **IX2d - the driver chooses what a pass runs on and when, and nothing
> of what it removes.** A pass is every index of one relation walked once
> (`RelationIndexPurge`, the walk a heap's release runs), each slice one
> `PurgeIndexLeaves` attempt: IX2a's judge, IX2b's fence and IX2c's first
> entry, unchanged. So a result is the same with the key on and off.

**What it runs on** is two counts of `sys.relation_stats`' store, each a
write that left a dead entry, read once a second by core 0's `system`
tick. A relation is queued once its writes since it was last queued
reach its threshold - 4,096, and one fifth of the entries an index kept
at its last whole pass, the indexes averaged, which is the rows near
enough - and no page is read to choose.

- **`deletes`**: a deleted row's entry, one an index, which a pass takes
  but for a row an older view still sees. A pass such a view makes
  fruitless has spent the writes that bought it, and the next is bought
  by the same rule, with no back-off: a fifth of what that pass kept, the
  entries the view holds included. **On a heap a delete does not count**:
  its slot release purges for it. The driver reads a relation's kind at
  its first pass.
- **`key_updates`** (DW-Q7 (b)): the rows an `UPDATE` wrote with a new
  entry appended to some index (`MaintainIndexes`' `appended`). A row is
  owed one entry an index, so an append is exactly one dead entry more:
  the row's old one. It is counted at the row, on the core that wrote it,
  **and only where the driver is switched on**; it is no column of
  `sys.relation_stats`. A row of a statement that failed or rolled back
  is counted too, rightly: a rollback removes no entry (IX2), so the
  entry it appended is dead. Not counted, and buying nothing: an `UPDATE`
  that moves nothing an index carries, and one back to a value whose
  entry is still in the tree, which kills one entry and revives another.
  **Only while that entry is in the tree, and a pass takes it**: where a
  row goes back and forth between a few values the driver removes the
  entry the next write appends again, so every such write is counted and
  the passes go on, where with the driver off the index would stand at
  one entry a value a row and no more (`known-gaps.md`).
  **One count that no pass can answer**: a spilled covered value changed
  to another of the same length appends an entry IX2a keeps.

A relation dropped and a catalog chain end their pass with nothing
walked. **A rolled-back `INSERT`'s entries are in neither count**: they
go with the next pass something else buys.

**How it runs** is the heap release's way: one slice - the `analytic`
level's 16 leaves - on each 50 ms tick of core 0's `system` group, under
the relation's `IX` taken try-only by a read holder's id and given back
when the slice returns, the catalog memo made current under it. **Nothing
is held between two slices**, so a relation `X` asked on any core is
granted in the gap, and a slice that finds the relation held is skipped,
not waited for. No transaction, no view and no purge horizon is held; the
horizon is read as the statement reads it (`ResolvedForEveryReader`).
**One pass runs at a time**, the relations in the order they were queued,
and a relation is not offered while its own pass runs: the writes made
during it count toward the next, queued at the first offer after it ends.

**Off, nothing exists**: no driver is built, no tick is submitted, no
count is read and `key_updates` is not counted. On, `sys.meta` on core 0
carries the `index_purge` section (`sys-views.md` §7). The driver's state
is memory-resident and a restart starts it empty, its counts and every
relation's threshold with it, so a relation's first pass of a boot is
bought by the floor's 4,096 writes; a pass's images are §2.2's, so a
crash can lose a pass, which leaves those entries in place for the next.

---

## 3. Which clustered types may carry one

> **IX3 — a secondary index is built on a btree-clustered relation or a
> heap only.** The refusal reaches only a system relation, whose catalog
> chain has neither a tuple key descent nor a rowid
> (`Catalog::CheckIndexDef`, `InvalidArgument`, naming this rule).

An entry's payload is the tuple key, and resolving one costs one descent of
the clustered tree. On a heap the entry carries the row's Keystone and its
rowid, and resolving it fetches the rowid's page (IX1,
`heap-and-tuple.md` §3.1b).

> **IX1b - on a heap, a rowid an entry names is the key's row only while
> its slot is live; a delete-marked slot falls to the Keystone index.** A
> heap's key is bound by its Keystone index, not by the slot. The slot
> release's purge, and the purge of a run of deleted keys ahead of it,
> remove a tombstone's Keystone entry once every reader is past its delete
> (IX2a), whether or not the slot is retired, and
> the key named again is then placed in another slot while the tombstone
> still carries the key. Two entries of one index can so carry the same
> `(key, tuple key)` under two rowids, and a probe keeps one entry a tuple
> key. So a resolve that finds its rowid's slot delete-marked drops the
> page and asks the Keystone index (`LocateRow`), which answers that same
> slot while any reader may still need the deleted row - its entry is
> purged only after the last one - the key's row where it is placed now,
> or no row. Visibility is then decided as for any row (IX2). A Waystone
> trail and a Cabin's location hint follow the same rule in
> `exec::VerifyTupleAt` (`exec/tuple_verify.hpp`). The flag is read off
> the tuple already fetched: one branch
> (`step_vm.cpp` `ResolveIndexedRow`; `tests/heap_rowid_consumers_test.cpp`).

Three consequences of the entry format:

1. **The entry carries no location hint** — no `(page_id, slot)`, no
   epoch — so nothing here can dangle and nothing needs healing.
2. **No tuple move can invalidate an index.** A tuple key is stable for life
   (invariant 11, K1), so moving a tuple moves nothing an index knows about.
3. **An index step grants no key order.** Phase 1 collects in index-key
   order and sorts into **tuple key** order before resolving (IX8a), so an
   `ORDER BY` on the key column keeps its sort step, and a planner that
   reads sortedness out of a `kIndexProbe` is reading something it never
   promised.

---

## 4. The pages, and why `btree/` is not reused

> **IX4 — an index gets its own page classes: `PageType::kIndexInternal =
> 11`, `PageType::kIndexLeaf = 12`, and they split by dividing their
> contents.**

`storage/btree/btree.hpp` cannot host this, and not by accident: an index
page is a different *kind* of page. The clustered tree's leaf is a heap page
holding tuples addressed by one Keystone id; an index page holds entries
ordered by their own bytes (§4.2), with no Keystone word, no MVCC header and no
`PageView`. Teaching the clustered module to also store entries would be the
merge that costs both, and **a secondary key is not monotonic** —
arbitrary-order arrival is the defining property of the thing, so its
splits were mandatory from the first line.

The escape is that an index page is **not a heap page**:

- It holds **entries**, not tuples. No Keystone word, no MVCC header, no slot
  directory, no `PageView`.
- It has no `min_key`, so **invariant 2** (min_key immutability) has nothing
  to be about here.
- It contains no tuple, so **invariant 3** (no tuple with `id < min_key`) has
  nothing to be about here either.

Dividing a full index leaf therefore decides exactly one thing — how *index*
pages split — and that decision is made here, scoped to this page class:

> **IX4a — an index leaf splits at its entry midpoint**; the new right
> sibling takes the upper half, and the separator copied into the parent is
> the **first entry of the right sibling**. `[PROPOSED]: the midpoint.` The
> fill target is a parameter of the split function, never a constant a caller
> may assume. Any divide point is sound, because no two entries share a sort
> key (IX4b): the copied separator is above every entry left behind and below
> the parent's next separator, so a parent never holds it twice.

Same separator convention as `btree_page.hpp`: a separator is the **low key
of the subtree it points at**, so a separator and a page's own first key can
never disagree about where a descent lands.

### 4.1 Leaf layout

```
[ common page header    ]  offset 0, 32 bytes (page_header.hpp)
[ IndexLeafHeader       ]  nr_entries, entry_width, right_sibling, level=0
[ entry array           ]  nr_entries * entry_width, sorted ascending, packed
[ ... free space ...    ]
```

The entry array is **fixed-width and sorted**, so a leaf is binary-searched
directly — no slot directory, because there is nothing of variable length to
address. A leaf carries a `right_sibling` link so a range walk crosses leaves
without re-descending, which is the clustered tree's `next_page_id` under a
different name.

Internal nodes are `btree_page.hpp`'s shape with the key widened from
`uint64` to the **sort key** of §4.2 — separator array, `leftmost_child`,
`level`, binary-searched, no right-link. A separator is a whole entry wide,
which `key_width` alone does not give, so the internal header stores that
`sort_key_width` beside it, checked against the index's layout like a leaf's
`entry_width`.

### 4.2 Entry layout

```
[ key       : key_width bytes ]  the encoded composite key (§5)
[ tuple_key : 8 bytes         ]  zero-extended Keystone id (invariant 7)
[ covered cells         ]  ncovered * inline_cell_width, or 0 bytes (§7)
```

`entry_width` is a **schema constant of the index**, computed once at
`CREATE INDEX` and stored on the catalog row — the same relationship
`RowLayout::row_size` has to a relation. An entry whose length disagrees is
`Corruption`, never interpreted, exactly as invariant 13 requires of a tuple.

Duplicate keys are ordinary: entries sort by **the whole entry** - key, then
tuple key, then covered bytes - so the tuple key breaks a tie on the key, the
covered bytes a tie on both, and the order is strict over every entry the
tree stores. That also makes an entry's position deterministic, which a
split's arithmetic and redo's slot check want.

> **IX4b — the tree routes on the whole entry as its sort key, and a probe
> that knows less is zero-padded rather than compared short.** A
> correctness rule, not a convenience. (Superblock 28, 2026-10-15: before
> it the sort key was `(key, tuple key)`, and a version-27 volume is
> refused.)

A secondary key is not unique, so a run of duplicates can span leaves. If a
separator carried only the key, a probe for a duplicated key would compare
*equal* to it and route right — past the entries in the left subtree carrying
that same key with a lower tuple key. Half the duplicates would be unreachable by
descent while still being reachable by walk, which is the shape of bug a walk
test cannot see.

So separators are full sort keys, and a probe for key `K` seeks `(K, 0, 0...)`
and bounds its walk with `(K, FF..., FF...)`.
Padding is the correct floor for free: §5's discriminator byte is `1` for
every value that exists, so a zero byte in that position sorts below all of
them — which makes a partial composite-key probe (`WHERE a = 3` on an index
over `(a, b)`) encode `a`, leave the rest zero, and land on the first entry
that can match.

Two entries may also share a `(key, tuple key)` pair — an UPDATE that changes a
covered column appends one, as does a rolled-back or deleted key named again
with another covered value — and that is information, so it is kept. A
**byte-identical** entry is not, and `IndexInsert` reports it rather than
storing it twice: nothing reclaims an index entry, and a probe that resolved
one tuple key twice would emit its row twice. The check is complete, because
an entry is its own sort key and lives in the one leaf that covers it.
Deduplicating *by tuple key* remains the read path's job - and a unique
index's check's (IX11).

**Why the covered bytes are in the order.** With `(key, tuple key)` alone, one
row whose covered column moved often enough - 169 times on a three-`int64`
covering, 20 on a 4 x `varchar(128)` one, measured at `0479cb29`
(`bench/v3.2.0/results-ix4b-whole-entry-sort-key-v3.2.0-110-g4d10a613.md`) -
built a run of equal sort keys longer than a leaf; a divide inside the run copied up a separator its
parent already held, the parent refused it after the leaf was divided and
linked, and every later write of that pair was refused for good. With every
entry distinct, no divide can promote a duplicate separator. The cost is
fanout: a separator is as wide as a leaf entry, so a wide `COVERING` clause
gives internal nodes as few children as its leaves hold entries, and the tree
is deeper for it.

**An index is at most 16 levels high** (`storage::kMaxBtreeDepth`), and an
entry that would grow it past that is refused `OutOfSpace` before the index is
written: the statement fails, a build (`CREATE INDEX`, `REINDEX`) with it, and
the index stays readable and takes every entry that needs no new level. The
wider the entry, the fewer rows it takes: by arithmetic over the divide, not
measured, about 65,000 in ascending key order where a node holds two
separators (an entry past about 2.7 KB) and about 98,000 where it holds three
(past about 2 KB). A narrower `COVERING` is the way out.

---

## 5. The composite key encoding

> **IX5 — a key is one order-preserving byte string, compared with
> `memcmp`.**

One function, `exec::EncodeIndexKeyColumn`, encodes one column's value, and
every encoder walks the index's key columns in declared order and appends
per column:

| column type | encoding | bytes |
|---|---|---|
| int32 / date | sign bit flipped, big-endian | 4 |
| int64 / timestamp | sign bit flipped, big-endian | 8 |
| uint64 | big-endian, no flip | 8 |
| decimal | unscaled int64, sign bit flipped, big-endian | 8 |
| decimal128 | unscaled int128, sign bit flipped, big-endian | 16 |
| uuid | its 16 bytes as stored, no flip (`types.md` §2c) | 16 |
| float64 | its 8 bytes big-endian, the sign bit flipped at or above zero and every bit inverted below (`types.md` §2d) | 8 |
| interval | none: it has no order (`types.md` §2e), refused at the DDL | - |
| char / varchar / bytea | value bytes, zero-padded, **truncated** (§6) | `kIndexStringKeyBytes` |

Each column is preceded by **one discriminator byte**: `0x00` for NULL,
`0x01` for a value. A nullable key column is refused at `CREATE INDEX`
(`docs/spec/null.md`), so the byte is always `0x01` and always costs —
deliberately, so that admitting a NULL key would be a semantic change and
not a **format** event.

Big-endian with the sign bit flipped is the whole trick: `memcmp` over the
concatenation then reproduces the tuple-wise ordering of the columns, so the
descent has **no per-type dispatch at all** and cross-scale or cross-width
disagreement is impossible — a column's scale and width are schema constants,
fixed at `CREATE TABLE`.

Note this is a *different* encoding from `MakeCabinKey` and from the
aggregate group key, and the difference is the point: those encode
**identity** (two NULLs are one group), this encodes **order**. Merging them
would give one function two jobs and one of them would lose.

---

## 6. Truncation: how a string is a key under a fixed-width entry

> **IX6 — a string key column contributes a fixed prefix of its value.
> Truncation costs precision and can never cost correctness.**

A string lives in a tagged cell of `inline_cell_width` bytes and may spill.
Storing it whole would make an entry variable-width and a leaf slotted, which
is the fixed-length rule surrendered for one column type. So the key stores
the first `kIndexStringKeyBytes` bytes, zero-padded.

That makes an equality on the encoded key a **prefix test**, i.e. a superset
of the true match set — false positives only, never a false negative. And a
superset is exactly what IX1 already hands to the reader, which already
re-checks the predicate against the resolved base row. **Truncation adds
nothing to the read path**, because the verification it would need is
unconditional anyway.

- The re-check is unconditional. There is no "was this key truncated?" flag
  and no branch, because a branch is a thing that can be wrong.
- A **spilled** value has no inline bytes, so the write hook resolves it
  through the var-heap to take its prefix: one page fetch on the write path
  for a long key, one a chunk past a page, and never on the read path. The var-heap value is immutable
  per version (invariant 14), so the prefix cannot go stale.
- A range on a truncated key is correct for the same reason and less precise
  in the same way: the walk returns a superset, the residual subtracts it.

`kIndexStringKeyBytes` is `[PROPOSED] 32` (`include/kds/exec/index_key.hpp`)
and nothing may depend on the number: it trades entry width against how
often a probe pays a base descent it did not have to.

---

## 7. What an entry decides, and why there is no index-only scan

Covered columns are stored in the entry after the tuple key, as their **inline cell
bytes verbatim** — tag included, so a spilled covered value stores its spill
pointer and reading it costs the var-heap fetch it would have cost anyway.

> **IX7 — there is no index-only scan, and there cannot be one. A covering
> index avoids the *base descent for rows that will be filtered out*, not
> the base read for rows that are returned.**

Visibility is decided at exactly one site, `ChainRunner::AcceptTupleAt`, from
the tuple's MVCC header and its undo chain. There is **no visibility witness
outside the tuple** — no purge, no commit watermark, no visibility map — so
an index entry cannot say whether its version is visible to the reader
holding it. Emitting a row from the entry alone would be answering a
visibility question with a structure that has never seen a snapshot.

So the base row is always fetched before a row is emitted, and even
`COUNT(*)` over an index is not servable from the index.

What covering does buy, and it is the larger half of the win on a selective
statement: **residual predicates on covered columns are evaluated from the
entry**, so a row that will not survive the filter never costs a tuple key descent.
On a probe returning 10 rows from 10,000 entries, that is the whole cost.

> **IX7a — a conjunct on a key column that the bounds do not hold is asked of the
> entry too (PLAN-AG-001).** Over an index on `(a, b, c)`, `a = 1 AND c = 3`
> enters by `a` and drops the entries whose `c` is not 3, each a descent saved.

It is any of `=`, `!=`, `<`, `<=`, `>` and `>=` between a key column and a literal,
encoded at the compile (`IndexProbe::entry_tests`) and compared with the entry's
bytes by `memcmp`, which orders them as the values (§5): no value is decoded and
no page read. A range's strict end is one, its bounds holding the equal entries.
Every reader of entries asks it: the collection, its value lists and correlated
form (§8a), the ordered run (IX8c), the step that stops (IX8d), the step that skips
its leading column (IX8f), an index union's
branch and a write's collection (§9a). Two rules are correctness statements
`[quiet-wrong]`:

- **A string or `bytea` key's equal bytes decide nothing**, `!=` and an inclusive
  end included: the values may differ past the cut or in the padding (§6). Unequal
  bytes decide every comparison.
- **What is not a comparison with a literal the key encoder takes is no test**: a
  value list, a `LIKE`, an `OR`, another relation's column, an integer wider than its
  column. The residual, which holds every conjunct still, decides the row.

`ANALYZE` prices both: `index_filtered` counts the entries whose own key or covered
bytes failed a conjunct, at most a descent saved each: a row with several entries
counts each that fails. Where no conjunct stands on a key column past the bounds and it
is zero, a `COVERING` clause bought exactly the write cost it added.

**An entry judges itself, never its row** (AT-S22). Maintenance is
append-only (a purge, §2.2, removes only what no reader reaches), so a row can own several entries, and a stale one can be walked
first: a tested key column moved, or an update of a covered column
alone appended an entry with the same `(key, tuple key)`, which sorts before the
older one whenever its covered bytes do. So the probe claims a tuple key for its dedup only once one of its entries
passes the filter, and keeps the row when **any** entry does. That is still a
superset - every version that wrote a key or covered value has an entry
carrying it, the version a snapshot sees among them, and the base read's
residual and visibility decide the row - where claiming the tuple key at the first
entry dropped a row whose stale entry failed and whose current one would have
passed.

The covered columns' test is **conservative by construction**: it answers "drop
this row" only when a residual predicate the entry's own values can decide
says so. A predicate on an uncovered column, an operand that is not a
literal, or a **spilled** covered value all keep the row and let the base
read filter it — the last because resolving a spill would be a page fetch
under the index leaf's span, which `parser-v2.md` I15's R1 forbids, and
because the spill pointer an entry carries may name a var-heap slot a
rollback has since released: entries are never compensated on rollback, and
`CoveredRowSurvives` (`step_vm.cpp`) never follows the pointer. Getting that
direction wrong is the difference between a lost row and a wasted descent.

---

## 8. Three access kinds, all search-class

> **IX8 — `AccessKind` gains `kIndexProbe` and `kIndexRange`. Both are
> search-class; `IsTrailReplayable` does not move.**

- `kIndexProbe` — equalities covering a prefix of the index's key columns.
- `kIndexRange` — equalities covering a prefix, plus a range on the next
  key column; or a range on the first. The range is inclusive at both ends
  wherever the ladder ranks it (IX9); a strict `>`/`<` end is read as the
  inclusive end on its literal, the residual dropping the equal entries, and
  an open end is the template's padding - each only at the ranks IX9's
  "open or strict end" item names (EB-S1).

- `kIndexUnion` (PLAN-AD-001) — an `OR` read through a structure a branch,
  several indexes among them (§8b). Search-class too.

> **IX8a — an index step emits its rows in tuple key order** - every index
> step but one an elided `ORDER BY` rests on (IX8c), and one in a sub-chain
> that stops at a row, whose order nothing reads (IX8d).

The walk collects tuple keys in *index key* order; a scan of the same relation emits
them in tuple key order. Without a sort between the two phases, creating an index
would **reorder a reply** — and "an accelerator may cost performance and must
never change a query result" is the standard invariant 8 holds Waystone to,
which an authoritative structure does not get to fall below. The equivalence
test compares byte for byte precisely so this cannot be missed.

It costs one sort of the matched set against one descent per element of it,
and it buys locality as well: on a btree relation tuple key order *is* leaf order,
so the descents walk the tree forwards instead of jumping.

> **IX8c — an index step an `ORDER BY` rests on emits in entry order (CV
> O1).** Where the compiler drops a statement's sort onto the driving step's
> index (IX9's last rule), the step walks its entries in entry order - the
> whole key, then the tuple key (IX4b) - a leaf at a time: the leaf's
> matching entries are collected under its hold, the leaf released, and
> each entry resolved in that order, so a LIMIT stops the walk at the last
> row it lets out. After a leaf's entries are resolved, the next leaf is
> sought again from the last entry the leaf held, never reached by pointer:
> no divide moves an entry left and no maintenance removes one, so a divide
> on another core between two leaves neither skips an entry nor repeats
> one. Within one pass, a leaf that adds nothing - its entries past what
> was read, or all dropped by their own bytes (§7) - is followed by its
> right sibling, as any index walk follows it. It yields at a leaf boundary
> every `pages_per_slice` leaves while it is the statement's outermost
> walk, holding no page.

**Descending (CV O3)**, the same entries from the high end down, ties by
descending tuple key (CV-Q4 (a), `parser-v2.md` I12). An index leaf links
forward only (CV-Q1 (a)), so a step left is a descent: once a leaf is read,
the next holds the greatest entries below its first, sought for that entry
less one - the greatest byte string below it - and the leaf found is asked,
under its hold, whether its right sibling's first entry is above that key,
moving right while it is not (`index::IndexFetchLeafAtOrBelow`). A leaf's
first entry never changes - a divide keeps the lower half and no entry is
removed - but the leftmost's, which only gains entries below it, each newer
than the walk's view; so each step is a seek by key. The walk ends at the
low bound, or when the descent returns the leaf it just read: the leftmost.
**Not priced**: the join planner prices an elided chain at the rows its
LIMIT lets out, and adds no descent per leaf for either reverse walk.

Two checks at each entry are a correctness statement `[quiet-wrong]`
(CV-R2):

- **The key check**: a row is emitted only from the entry whose key equals
  its visible version's, encoded again from the decoded row. Maintenance is
  append-only (IX1), so a row whose order column moved has an entry at
  every value it held that a reader can still reach (§2.2); only the one the reader's view sees is in its place.
- **The seen set**: each tuple key is emitted at most once, for the entries
  a covered column's move leaves side by side under one key.

**The decline keeps the order.** Where the step must decline -
`indexes = off`, an index dropped or redefined under the chain - a walk
would emit tuple key order. So the walk collects each matching row's
encoded key and tuple key, sorts them into the index's order and resolves
the rows in it, holding every match as IX8a's collection does.

> **IX8d — an index step a few rows can end resolves its entries as it reads
> them (PLAN-AG-001).** `EmitOrder::kIndexKeyStream`: the driving step of
> a statement with a `LIMIT`, no `ORDER BY` and no aggregate, over an index
> its equalities pin whole; and the first step of an `EXISTS`, `NOT EXISTS`,
> `IN` or `NOT IN` sub-chain, over any probe or range, correlated (§8a) or
> not.

**The rows are the collection's** `[quiet-wrong]`: the entries between the
same bounds, each tuple key resolved once in the run, each row judged by its
visible version and the residual. So it makes no key check (IX8c): a row is
not placed by its entry. Over an index pinned whole every entry has the same
key bytes, so entry order is tuple key order (IX4b), and what a `LIMIT` lets
out is byte for byte what IX8a's sort would. **Over a partial prefix or a range
it would be other rows, so under a `LIMIT` those keep the collection.** In a
sub-chain no order leaves; a pass's rows are sorted by tuple key for locality
alone.

**A pass is bounded**: the first collects `OFFSET + LIMIT` rows, eight where
that is fewer and 4,096 where it is more, over as many leaves as that takes,
and resolves them holding no page; each later pass takes eight times as
many, to 4,096 - where the index is not pinned whole, 64 and then the rest,
as the collection would. A pass cut by its bound resumes from the last entry
it read, not the leaf's last. The outermost step's slice counts its leaves
and its descents together, to the collection's `descents_per_slice()`; one
spent on leaves ends the pass, and the yield follows with no page held.

**Its decline is the plain walk**, on a heap too, which is what the collection
declines to. **What keeps the collection**: a value list (one walk a value), a
unique index pinned whole (one row), a scalar subquery and
`UPDATE ... FROM` (each reads for a second row), and a step a plan pins to
`INDEX (PROBE)`. `ANALYZE` prints `order=index_asc` and the form `ORDERED`.

> **IX8e — a plan may bound the descents a step makes through its index,
> `INDEX [<name>] [(<form>)] CAP n` (PLAN-AG-001); past `n` the step walks its
> relation.**

What is counted is the tuple keys the collection keeps: an entry a test or a
covering clause dropped takes none, two entries of one row take one, and a value
list's walks share the one bound. The collection stops at the `n + 1`th, what it
holds is dropped, no row having left, and the walk answers, the conjuncts being in
the residual. **So the entries read are not bounded**: where a filter drops most of
a long run, the run is read whole. An index union's bound (§8b) is spent by the
same allowance, an entry read at a time.

**It changes no row** `[quiet-wrong]`, and is unmet where it would. On a heap under
a `LIMIT` or an `OFFSET`, an `ORDER BY` beside it or not, the walk in page order would
let out other rows than the index does; without either a heap's rows are the same and
leave in the walk's order. Unmet too on a step that is not the first read, on an
index union, and beside the form `ORDERED`: a step that stops has let rows out by
then. Where such a step's pin names no form it stops as it would (IX8c, IX8d) and
the bound is not read. A write's pin takes none (`NotImplemented`): its collection
is bounded by `max_locks_per_txn` (§9a).

**The fall is the plan, not a departure from it**: `PLAN STRICT` is met,
`plan_declined` does not move. `ANALYZE` prints `cap=<n>` on the step and
`cap_declined=1` where it fell, `sys.statement_stats` counts the falls
(`cap_declined`), and `sys.indexes` counts the index's use either way. No engine
choice sets a bound (IX9).

> **IX8f — a plan may enter an index without its leading column, `INDEX [<name>]
> (SKIP) [CAP n]` (PLAN-AG-001): the step finds each value that column holds and
> reads one run for each.**

The step is `kIndexProbe` or `kIndexRange` with `IndexProbe::skip_width` set. Its
bounds hold the columns after the leading one - equalities, then a range whose ends
may be strict or missing, at least one of the two - and padding in the leading one's
bytes. The collection takes the tree's first entry, copies its leading bytes into both
bounds, collects between them, seeks past every entry with those bytes, and so on until
the tree ends; the sort and the resolve phase are the probe's, run once. **A seek whose
target is in the leaf in hand is a search of that leaf, and any other a descent**, so
where a leaf holds several values the tree is descended about once a leaf. A leaf is
held across the values it holds and none across a descent or a yield; the collection
yields by `descents_per_slice()`, a leaf read counting one, a long run inside it too.

**One seen set across the values** `[quiet-wrong]`, for IX8b's reason: a row whose
leading column moved has an entry under both, and the residual passes it whichever
entry reached it. A leading value read off an entry may be one no visible row holds: it
costs a run and answers nothing. A string's value is its key's bytes, so two that share
the cut (§6) are one run. A conjunct on the leading column that no bound holds is an
entry's test (IX7a).

**It is the one arm no rank of §9 takes**: the engine never chooses it, reading no count
of values (IX9). A pin asks for it, and is met only where the statement leaves the
leading column open: no equality, value list or range with two ends on it, each of which
enters the index as it is. An equality is one written as a conjunct of its own; one that
every branch of an `OR` holds is an entry's test. Unnamed, it takes the index with the longest prefix past the
leading column, then the lowest oid. The statement keeps its own sort beside it.

**Its bound is IX8e's**: under `CAP n` a value found and a tuple key collected each take
one, and past `n` the step walks. **With no `CAP` it stops at 1,024 values**
(`kMaxSkipValues`), which bounds what a wrong belief about that column costs; the
tuple keys looked up are then not bounded, as no index step's are. What IX8e leaves unmet is unmet here,
a heap under a `LIMIT` or an `OFFSET` among it `[quiet-wrong]`, whether the pin has a `CAP` or
not. `ANALYZE` prints `skip=col<n>`, `skip_values=<found>` and the form `SKIP`; a fall is
`cap_declined`.

> **IX8b — a value list on a prefix column is served by one walk per value
> into one seen set (CU-S2).**

`owner IN (1, 9)` is not a new kind. The step is `kIndexProbe` or
`kIndexRange` and carries a **key set** (`parser-v2.md` I10,
`step_chain.hpp`'s `KeySet`): the probe's bounds once per distinct value
of the list, encoded at compile like the probe's own. The collect phase
walks each pair of bounds in turn; the sort and the resolve phase are the
single probe's, run once over everything collected.

**The seen set is shared across the values, and that is a correctness
statement** `[quiet-wrong]` (CU-R2). An entry an earlier version left under
`owner = 1` names a row whose visible version may hold `owner = 9`. The
list's conjunct, which stays in the residual, passes that row whichever
entry reached it, so two seen sets would emit it twice. An entry's filter
keeps its rule across the values too: an entry judges itself, and a row is
kept if any entry of any value passes (§7).

The row a value's entry found is tested against the leaf of that value
first (CU-Q9); a row reached through a stale entry fails that leaf and is
decided by the whole list, as it would have been.

Invariant 9's line is **lookup versus search**, not authoritative versus
advisory. An index probe returns a *set*, and a set missing a row inserted
since a trail was recorded is wrong in a way no per-tuple validation can
detect, because absence has no witness *in the trail*. That is exactly why
`kCabinProbe` is search-class despite the Cabin being authoritative, and the
index inherits the reasoning unchanged. A trail may prefetch for an index
step; it may never replace one. **A unique index does not change this**
(IX11, BX-R10): its run still holds surplus entries, so an equality on
every key column still returns a set, and no index step is lookup-class.

### 8a. The correlated probe

> **IX17 — a `kIndexProbe` may be keyed by an earlier step's row.** When an
> index's key prefix is bound by equalities, at least one of them to a
> column of an earlier step or an enclosing chain — a join key — and the
> rest to literals, the step compiles to a `kIndexProbe` whose correlated
> columns are encoded **per outer row** from the chain frame
> (`IndexProbe::key_from`, one entry a column, in key order) and whose
> literal columns are encoded at compile, instead of the relation being
> walked once per outer row. A join on every column of a composite key
> descends by the whole key (EB-S2).

This is what an index-served inner join side is, and it serves the shape
equality propagation cannot reach: a join with **no literal** to propagate
— `ON l.user_id = u.id WHERE u.id BETWEEN ? AND ?`, a correlated `EXISTS`.

What it deliberately does not change:

- **Trust class.** Still search-class; `IsTrailReplayable` does not move.
  The set-completeness argument above is unchanged by where the key value
  comes from.
- **The per-row-encoding rule, by one priced exception.** §9's "no per-row
  key building" stands for every literal-keyed step; the correlated form
  encodes one fixed-width column per correlated key column per outer row,
  priced against the inner walk it replaces. The compile-time `low`/`high`
  carry the literal columns and pad the rest; the executor copies them and
  fills the correlated widths.
- **Selection purity.** The longest prefix, ties to the lowest `index_oid`,
  each column pinned by a literal equality or by the first qualifying
  correlated equality in residual order — the literal arm's rule (§9), so
  it is still `f(shape, catalog)`. **A literal probe yields to a correlated
  one only where the correlated prefix is longer** (EB-S2): at equal length
  the literal probe, encoded once, wins as it always did; a longer prefix
  descends by more of the key for every outer row, where the literal probe
  would filter its run. No range follows a correlated prefix.
- **The decline rule.** The outer column must share the key column's exact
  type descriptor (`type_val`, `len`; a decimal's scale and not its precision)
  — the executor encodes the outer
  row's decoded value into this column's key format, and only an identical
  descriptor makes that the encoding the index was built from. Any decline,
  at compile or per row, takes the walk and returns identical rows by the
  residual.
- **Cross-core.** An index step runs on the session's core with the rest
  of its statement (`crosscore.md` CC1).

---

### 8b. The index union

> **IX18 — an `OR` whose every branch has a structure of its own is read by
> `kIndexUnion`: each branch's tuple keys into one seen set, sorted, each
> resolved once (PLAN-AD-001).**

`WHERE v = 5 OR id = 7` reads the index on `v` and the key 7. A branch is a
comparison or an `AND` of them, and its structure is, in this order:

- **tuple keys**: `=` or a value list on the tuple key;
- **a tuple key range**, on a btree: both ends given, a strict end read as an
  end, an embedded key's prefix as its window (`heap-and-tuple.md` §3.1c). It is
  collected off its leaves, a leaf at a time and none held across two;
- **an index**, by IX9's own choice over the branch's conjuncts and the
  conjuncts beside the `OR`: a probe, a list (IX8b), or a range with both ends
  given.

An `OR` directly under the root `OR` is the root's, and a value list is one
branch. A conjunct of a branch that no structure reads - a `LIKE`, an `!=`, a
nested `OR` - leaves the branch what its other conjuncts give it. **One branch
with no structure, more than 8 branches, or a subquery anywhere in the tree,
and the step walks.** IX9 says when the kind is asked at all.

Four things are correctness statements `[quiet-wrong]`:

- **One seen set over every branch.** A row two branches name, or that a stale
  entry of one and the live entry of another name, is resolved once. The
  residual holds the `OR` whole and passes a row whichever branch found it, so
  two sets would emit it twice.
- **An entry's key is judged by its branch's conjuncts and those beside the `OR`,
  its covered bytes by those beside the `OR` alone** (§7): a row that fails there
  by one entry is kept if any entry of any branch passes.
- **A key range's leaf gives its live and its delete-marked slots alike**: a row
  deleted since may be the version the statement's view sees, and the
  visibility check of the resolve decides it.
- **The branches are read one after another, and a writer between two of them
  loses no row**: an entry is in its index before its writer commits and is
  removed only behind every reader (§2.2), and the statement's view was taken
  before the first branch was read.

The rows come in tuple key order (IX8a); where the reverse walk
would have served an `ORDER BY <tuple key> DESC LIMIT` without a sort, the keys
are resolved from the high end and the sort stays dropped.

**It declines to the walk whole, before a row is emitted**, and the walk's order
is the one it owed: in tuple key order on a btree, from the high end where the
sort was dropped for it. A heap's walk is in no key's order, so a heap's
union without an `ORDER BY` and its decline answer the same rows in two orders. It
declines where `indexes` is off, where one branch's index was dropped or
redefined, and **past 4,096 reads over all branches** (`kMaxUnionReads`): an
entry, a leaf, a leaf's slot, a named key and a walk's descent are a read each.
So the most a declined union loses to the walk is what it collected and dropped.
A `LIMIT` stops the resolves and never the collection.

**Where it does not pay** (measured,
`bench/v3.7.10/results-plan-ad-001-s3-v3.7.10-46-g8535cc11f.md`). In the pool a
union costs more than its walk past about 1 row in 5 to 6.5 of the relation. The cap
is a constant, so it is about right at 20,000 rows and below the crossover on a
larger relation, which then walks where the union would win. At 8,192 a statement
that passed it cost 1.204 times its walk of 20,000 rows, over the 1.2 it was held
to; at 4,096, 1.12. **On pages in no cache a union under the cap can cost twice its
walk**, from about 500 scattered keys of 200,000 rows and 2,000 of 1,000,000, a miss
being waited for one at a time (`known-gaps.md` KG-550); the cap bounds that cost, so
a relation of several million rows walks for longer than a union can take
(estimate). A `LIMIT` that common values fill at once is reached later by up to the
collection's cost, some 0.3 ms.

**It yields as the walk it stands for does**: between two walks of a list,
between two leaves of a key range and between two resolves, holding no page. A
page it misses is waited for where it is read, as an index step's is, and not
handed to the disk queue as a walk's leaf is.

**`ANALYZE`** prints `IndexUnion <table>`, a line a branch under the plan's step
(`tuple_keys=<n>`, `tuple_key_range=[lo, hi]`, `index_probe index=<oid>`,
`index_range index=<oid>`, `values=<n>` for a list, or `empty` for a branch whose
values name no row) and under the counted step `reads=`, `index_scanned=` and
`resolved=` a branch, a key found by two counted for the first;
`union_declined=1` where the walk answered. `sys.indexes` counts a use for each
branch's index. The kind replays and records no trail. Its pin is `INDEX`
unnamed (IX9).

## 9. How the compiler picks one

> **IX9 — index selection is `f(shape, catalog)`. No statistics, no data, no
> cardinality estimate** - given the relations placed before the step. **Since
> CC-S3 the order of a planned join block reads the join planner's
> statistics** (`docs/spec/plan-stats.md`, `parser-v2.md` I12), and the order
> decides which relations precede a step, so which correlated index (or
> build, or Cabin arm) a step takes can move with a statistics generation.
> The index a step takes, given its predecessors, cannot. **That movement is
> `join_order = planned`'s, the operator's choice since CX-S0** (`parser-v2.md`
> I12): under `fixed`, the default, a shape's order is captured once and its
> steps' predecessors no longer change with the data; under `written` they
> never did.

Among the relation's indexes, take the one matching the **longest usable key
prefix** of the step's residual equalities; break a tie by **lowest
`index_oid`**, which is creation order.

**A value list counts as one equality column of the prefix since CU-S2**
(IX8b): the first prefix column that has a list on it and no single
equality. One list a probe - a second list ends the prefix and filters.
The list may stand anywhere in the prefix (`owner = 2 AND qty IN (...)`,
`owner IN (...) AND qty = 3`) and before the range column. Three rules
keep the choice a function of the shape and no worse than it was:

- **At one equality prefix length, single equalities outrank a prefix a
  list fills** (CU-Q10), before the range column and before `index_oid`
  are asked: the order is equality columns, then no list over a list,
  then a range on the next column, then the lower oid. So a statement
  that an equality put on an index before lists were read stays on that
  index when a list could enter another of the same length, whatever
  range follows the list there. Among probes with no list the order is
  what it was.
- **A longer equality prefix still wins**, list or not: with indexes on
  `(v)` and `(g, v)`, `v = 50 AND g IN (0, 2)` enters `(g, v)` once per
  value of `g`, where it entered `(v)` once.
- **An item the key encoder refuses declines the list for that index**
  (CU-Q11), and the index is scored without it. A NULL item is left out
  instead: `col = NULL` is true of no row.
- **No list is read on a step a join key could enter** (CU-Q13): where a
  correlated index probe (§8a) or a correlated Cabin probe stands on the
  step, the step is compiled as though the list were any other filter and
  takes what it took before lists were read. A set is asked once per outer
  row and walks every entry of every listed value each time; the join
  key's probe asks for one key's rows. The join planner may still order
  the relation first, where no join key reaches it and the list is its
  set.

CU-Q10, CU-Q11 and CU-Q13 are each (a), the operator's marks of
2026-11-16 (`instructions/v3.4.0/workorder-cu-key-set-access.md` §4,
`raft-marks-2026-11-16.md` §4).

Deterministic and stable is not a preference here: a recorded pattern must
not compile differently as the data changes, or `pattern_id` stops naming a
plan. Since CC-S3 a planned block's order is the exception, and what keeps a
recorded trail sound across it is that a step's id is its relation's written
position (CB-Q3) and replay re-derives the key (I17); a reorder costs misses. It is the same argument `CabinProbeOf` gives for taking the *first*
cabined equality rather than the most selective one.

There is a crossover this rule cannot see (against `bench/` at `1769487`: a
200-row range 11% slower with the index, a selective equality 9.7× faster at
10,000 rows). Declining the index there needs the cardinality estimate IX9
refuses; the loss is bounded at about one page's worth of rows, and is the
price of a stable plan.

Two rules that keep every existing proof standing:

- **The key equalities stay in `Step::residual`.** Exactly as a lookup's key
  and a `BETWEEN`'s bounds do. So "downgrading any step to a plain `kScan`
  cannot change the result" holds with no new proof — and it is what makes
  IX1's surplus subtraction free rather than a new mechanism.
- **An index beats a Cabin on the same column.** The index is complete for
  every value; a Cabin is authoritative only for observed ones. `CREATE
  INDEX` does not drop an existing Cabin — the Cabin simply stops being
  probed and its memory is the operator's to reclaim with `DROP CABIN`.

- **A tuple key range ranks by its spelling, until a ruling says
  otherwise.** A range bounded inclusively at both ends (`BETWEEN`,
  `>=`/`<=`) is taken ahead of every index and Cabin arm, as it always was.
  A range with a strict `>`/`<` end ranks **last**: it replaces only a step
  every other arm left a bare walk with no build (the operator's ruling (a),
  2026-10-15), so a wide window never displaces an index, a Cabin, a filter
  scan or a statement-local build. Where a range belongs against those arms
  is undecided, and the two spellings rank apart until it is decided
  (`TupleKeyRangeOf`, `src/exec/step_compiler.cpp`).

- **An open or strict end ranks where a strict tuple key range ranks**
  (EB-S1, EB-Q2 (b) as adopted on the operator's standing go-ahead of
  2026-11-27). Below that range, in this order, and each only on a step
  still a bare walk with no build: **a window bounded at both ends on an
  index with a strict end** - a heap's Keystone index included - is the
  index's range; then **a btree's tuple key bounded at one end** is the
  range from the bound to the key space's end (`1` or `2^52 - 1`), a subset
  of the walk's leaves in the walk's order, which seeds the reverse walk
  under `ORDER BY <tuple key> DESC LIMIT`. An index bounded at one end is no
  range to the ladder: with no order to stop it, it would resolve entry
  after entry at random where the walk reads in page order; it is taken by
  the ordered walk alone (next item). **The write ladder reads none of this**
  (EB-Q9 (a)): `WriteIndexArmOf` and `WriteRangeOutranksIndex` read the
  inclusive two-sided bound they always read (§9a).

- **An `ORDER BY` an index holds moves the driving step to that index**
  (CV-Q3 (a) as revised, CV-S2). After the ladder has chosen, on the
  driving step alone, under a LIMIT (CV-Q2 (a)) and where the plan's pin
  admits the index class and names no other index: among the indexes whose
  key columns are exactly the equality prefix the ladder's own index choice
  used, in any order, followed by the `ORDER BY` keys - one direction, a
  last key on the tuple key allowed - the lowest `index_oid` is taken and
  the sort dropped (IX8c), walked forward for an ascending order and from
  the high end down for a descending one. It never displaces a lookup, a key set, a
  correlated probe or a longer prefix, and it reads no statistic. Over a
  bare walk the prefix is empty, and the index is taken only where the step
  carries no conjunct at all, or none but bounds on the first order key by
  literals (EB-S1): then a strict or an open end seeds the walk, which
  resolves only rows the reply wants but a strict end's equal entries, and
  the LIMIT stops it. After a prefix the range on the next key may be open
  or strict too. **A heap's tuple key alone is an order key** (EB-S1): its
  Keystone index holds the tuple key as its one, unique key, so `ORDER BY
  keyidentity [DESC] LIMIT n` walks that index, from a bound where one is
  written; a heap's walk itself is in no key's order. **A string order key keeps its sort**
  (CV-Q7 (a)): IX6 truncates it, and values sharing the prefix sit in tuple
  key order. A key the prefix also binds by equality keeps the sort too.
  Because the keys after the prefix are exactly the `ORDER BY`'s, ties come
  out by ascending tuple key, the sort's tie order over IX8a's emission -
  and by descending tuple key under a descending order (`parser-v2.md`
  I12). **The tuple key alone over an index pinned whole** (PLAN-AA-001):
  where the `ORDER BY` is one key, the driving relation's tuple key, in
  either direction, and the ladder left the step a plain probe whose
  equalities pin every key column of its index - no range, no key set, no
  correlated key, not a unique index - the entries the probe admits are in
  tuple key order (IX4b), so among the indexes whose key columns are exactly
  that equality set, in any order, the lowest `index_oid` is walked in entry
  order and the sort dropped (IX8c), and the LIMIT stops it. A string key
  column in the equality set is admitted: its truncated entries interleave
  other values' rows, each in tuple key order, which the residual drops. On
  a heap it is asked only after the Keystone choice above declines. A
  statement pinned to an index form other than `ORDERED` keeps its probe
  and its sort. An index pinned in part, a range and a key set keep IX8a's
  collection and the sort (KG-343).

- **A `LIMIT` with no `ORDER BY` over an index pinned whole**, and a sub-chain
  that stops at a row, keep the ladder's index and read it as IX8d has it
  (PLAN-AG-001). No arm is chosen by it.

- **An index is entered without its leading column only where a plan's pin asks**
  (IX8f). No rank here tries it.

- **An index union is asked last** (IX18): after the ladder and what an `OR`'s
  branches all hold (`parser-v2.md` §5), and only of a step still a bare walk or
  a filter scan with no build. It is `f(shape, catalog)` as every arm is: a
  branch whose values name no row (`v = NULL`, `id = -1`, a window whose ends
  cross) keeps its structure and is empty at the bind, so no value moves the
  arm - but a value its column's key encoder refuses, which declines the union as
  it declines an index. **Only the outermost block's driving step takes it**: an
  inner step or a block below would collect once an outer row, and an `EXISTS`
  stops at its first row where a union collects before it. Where two conjuncts
  are such an `OR`, the first is taken. A plan's pin `INDEX` with no name is met
  by it, a named index or an index form is not, and `NOT TUPLE_KEY` leaves it
  only to an `OR` with no branch on the tuple key; `ANALYZE`'s `plan_clause=`
  prints `ACCESS <table> INDEX`. A pin so written names no index, so it restricts
  no `DROP INDEX`. A write takes it by the same rules (§9a).

The compiler asks the relation's cached index list (`TableAccess::IndexOn`,
§12), which answers for an index's **leading** key column only — exactly the
right question — and never for a building index (§10.3).

The probe and the range **execute identically** — both walk the entries between two
encoded bounds — so the split is a statistics distinction, the same one
`kFilterScan` draws against `kScan`. The bounds are encoded **at compile
time**: coercion is a compile-time act (`types.md` §3.1) and so is the
encoding that follows it, so no per-row key building happens on the read path
— except the correlated form (§8a), which prices its one per-row encode there.
`low` pads its unpinned tail with `0x00` and `high` with `0xFF`, which are the
true bounds because a key column's discriminator byte is 1 for every value
that exists.

A value the key encoder refuses — an integer wider than its column —
**declines the index** rather than failing: the step falls through to the
walk, which returns the identical rows because the residual is untouched.

---

### 9a. A write's index arm (DU)

> **IX9a - an `UPDATE`, a `DELETE` and a locking read enter the index a
> `SELECT` of their `WHERE` would enter, and write what their walk would
> write.** The choice is `IndexProbeOf`'s over the write's compiled `WHERE`
> (`exec::WriteIndexArmOf`): the longest equality prefix, one value list as
> a prefix column, an inclusive range on the column after it, the lowest
> oid at a tie, never a building index, a named one under a plan's pin. A
> correlated form has no meaning for a write and no Cabin is read.

**Collect, then write.** The statement reads the entries between the
arm's bounds holding no page of the relation - one range, or a list's one
range a value -
keeps their tuple keys, sorts them and makes them distinct, and writes
each by the point arm (`CommandDispatcher::CollectWriteKeys`,
`WriteWalk::WriteKeys`). Three properties follow, and each is a
correctness statement:

- **An entry finds a candidate and never decides a row** (IX1, IX2): the
  row is found at its slot, qualified on the whole `WHERE` and claimed by
  the row function the walk runs, so a stale entry, a truncated string
  key's neighbour (IX6) and a deleted row's entry write nothing, and a row
  two entries name is written once.
- **The collection ends before the first write**, so a statement that
  moves the column it is found by never meets an entry it appended; a
  statement parked on a held row collects again at its resume and starts
  at the key it stopped on, every row it wrote sorting below that key.
  **A statement that gave its core back at a slice boundary** (DT,
  `sched.md` §3: every 64 descents, 16 for an `analytic` session) **takes
  its collection with it** and goes on from the same key, reading no
  index again and choosing no arm again: the collection is the one made
  before its first write, under a view the pause keeps.
- **A row the collection missed is a row the statement's view cannot see
  matching.** A version the view sees, or one this transaction wrote, had
  its entry appended under the leaf hold that wrote it, before the
  collection; it is owed while the view is live (IX2a), so no purge
  removes it. What the collection can miss is a version an undecided or
  later writer put on the page after the collection passed it: a walk
  that met it would wait on that writer or be refused, and the collection
  does not meet it. That is a wait forgone and, under `READ COMMITTED`,
  the row a re-run after that wait would have written - both answers the
  level allows (`txn.md` §5).

**The rank is the read ladder's** (`parser-v2.md` I10): after a tuple key
equality, a list on it, a unique key named whole, a btree's two-sided
tuple key range and an embedded key's window; before a one-sided or strict
bound on the tuple key and any bound on a heap, which then drop the
collected keys outside them; and an `OR`'s branches last (below). A bound or an equality an `OR`'s branches
share is asked after the written conjuncts (`parser-v2.md` §5): its index is
entered where they enter none and give no tuple key window of both ends, and
before a tuple key range the branches share as well, where a read takes that
range first. **A heap's tuple key window is a range of its
Keystone index** by the same collection, for every window shape, where a
read ranges a heap's Keystone only for `>=` with `<=`.

**The collection is bounded** (DU-Q2): a statement's first collection is
read to one entry past `max_locks_per_txn` - 65,536 by default - and past
it nothing is written from it and the next arm in rank answers: a heap's
Keystone range, a btree's bounded walk, or the walk. The bound is on
entries, which is what lets the read stop; a held row's resume reads its
collection whole, a pause's resume reads none, and a statement run again
whole counts its use of the index again. **An entry its own key drops (IX7a)
counts to the bound and to the index's use**: it was read, and it saves a descent
and no lock, a write judging a row before it claims it. A write asks no covered
column.

**An `OR` whose every branch has a structure is collected by each** (§8b,
PLAN-AD-001-S2; `exec::WriteUnionOf`, `CommandDispatcher::UnionArmKeys`): the
branches' tuple keys into one ascending, distinct collection `[quiet-wrong]`,
written as one index's is - the three properties above, the pause that takes its
collection with it and the held row's resume that collects every branch again are
this arm's too. It is a read's union but for four things:

- **a range needs both ends inclusive**, as every range arm of a write does;
- **the bound is DU-Q2's**, over the branches together: past `max_locks_per_txn`
  entries, leaf slots and tuple keys asked for, nothing is written from it and
  the walk answers;
- **it stands last and replaces a walk of the whole relation alone**: not a
  btree's bounded walk, not a heap's Keystone range, which every bound on the
  tuple key beside the `OR` is, and not after an index's collection past the
  bound;
- **a locking read of a window's first rows** (`ORDER BY <tuple key> LIMIT n`)
  does not ask it: it claims `n` rows and stops, where a collection comes first.

It declares no window, so each row written takes its row unit, in key order. A
`WHERE` holding a subquery walks. The pins it meets are the read's (IX9).

**What it costs where it does not pay.** The arm is taken by rank, never
by a count, as a read's is (IX9): a write of more than about 1 row in 9
to 11 of its relation costs more through an index than by its walk - 11.2 %
more at 1 row in 2 of a 100,000-row relation, measured
(`bench/v3.5.0/results-du-close-v3.4.17-155-g0babe36e6.md`,
`known-gaps.md`). The bound caps it (DU-Q8), and an administrator's plan
pinning the shape to `SCAN` gives the walk back, measured level with it
(`parser-v2.md` I12).

**On a heap the arm writes in key order and the walk in page order**
(DU-Q7 (a), accepted): per-row checks against the rows as they stand - a
unique key the statement shifts, an assertion's bound - can answer one order
and refuse the other, so a statement the walk answered can be refused by the
arm, and the reverse (`tests/keyed_write_test.cpp`,
`OnAHeapAnOrderDependentWriteIsJudgedInKeyOrder`). A btree's walk is in key
order, so nothing differs there; a heap walk's order is the page chain's and
cannot be had from the keys.

---

## 10. Grammar

```
CREATE INDEX <name> ON <table> (<col> [, <col>]...) [COVERING (<col> [, <col>]...)]
DROP INDEX <name>
REINDEX INDEX <name>
SHOW INDEXES
```

`CREATE UNIQUE INDEX` declares a unique one (IX11); it is the one spelling
of a unique key, and `UNIQUE` before anything but `INDEX` is refused
`InvalidArgument` at the next token's byte. `sys.indexes` (and so `SHOW INDEXES`) prints `unique`, and, since the instance started, how often each index served a read: `probes`, `ranges`, `entries_scanned`, `rows_resolved`, `last_used` (`sys-views.md` §6.2b; a statistic nothing in the engine reads). **A write that descends by a unique key counts one probe** (DR-Q23): the key's run is one walk, its entries scanned and its tuple keys resolved, counted at the statement's first collection and not at a resume's. **So does every write that collects through an index** (DU): one use a statement - a probe for an equality prefix, one a value for a list, a range for a range and for a heap's Keystone window - the entries it read and the rows it then descended for, counted where the collection is written from and not where the walk answered for it. **`PURGE INDEX` takes an engine-named index by the name `sys.indexes` shows** (DR-Q21): `PURGE INDEX $pkey_<oid>`, a primary key's, or `$keystone_<oid>`; the `$` spelling is a name in that statement alone.

> **IX10 — nothing is reserved.** `index` and `covering` follow the rule the
> aggregate function names settled: a keyword hashes exactly as the
> identifier it used to be, so a column may still be named `index`, and
> `kFingerprintVersion` does not move. The golden corpus is the evidence, and
> every pre-existing line must pass unchanged.

`CREATE INDEX`, `DROP INDEX` and `REINDEX INDEX` (§12, BY) run under a
transaction;
`docs/spec/ddl-transactional.md` owns what each guarantees. **A plain
`CREATE INDEX` in autocommit builds online since CI** (§10.3): it holds the
relation `IS`, and writers keep writing through its backfill. A unique
index, a `REINDEX`, a `CREATE INDEX` inside `BEGIN`, and any `CREATE INDEX`
on a dispatcher that cannot park or has no lock table, transaction manager
or clock build under
the relation's `X` (AT-S5e) as before, as `DROP INDEX` does - and **on a
relation other relations reference
that `X` waits for every open child writer's `IS` on it** as well as for
the relation's own writers (D9(a), AY-Q4; `foreign-keys.md` §2c): a child
writer holds the parent relation's `IS` and a parent row's `S` until it
decides, so a steady stream of child writers can refuse the DDL
`TxnConflict` at the lock family's 1 s fault net, as AO-0 item 25 accepts
for `DROP TABLE`. **The other direction is not refused**: a writer
arriving during an `X` build - an autocommit `CREATE UNIQUE INDEX` or a
`REINDEX INDEX` - waits for its
decide however long the backfill runs, because the build reports its
progress to the waiter's fault net (`txn.md` §5, `txn/holder_progress.hpp`)
and the net ends the wait only after a net's length in which the build did
not advance. **The backfill yields its core** every 64 relation leaves
(`sched.md` §3), so the build's own core keeps serving its other sessions -
under the `X` a writer of the relation among them waits on it like any other - and
a cancel ends the build at the next boundary with nothing published
(`protocol.md` §10).

**`DROP INDEX` is RESTRICTed by an enabled administrator's plan that pins the
index by name** (CX-S3a, CX-Q4 (a); `parser-v2.md` I12): refused naming the
plan, under the relation `X`, until `DROP PLAN` or `ALTER PLAN ... DISABLE`.
`REINDEX INDEX` keeps the name and is not restricted.

**And by a template that holds the index** (GB-S3, `template.md` §3): one a
body statement's plan in force pins by name, or the unique index a carrying
statement's one row is proved by. Refused naming the template, under the
same `X`, until `ALTER TEMPLATE ... REPLAN` gives a pin up or `DROP
TEMPLATE`.

An index's **name is unique instance-wide**, so `DROP INDEX` names only it.
That is where an index and a Cabin differ and why: `(relation, column)`
identifies a Cabin uniquely because C3 keeps it to one column, while two
indexes on one relation may share a leading column and differ after it — so
there has to be something to point `DROP` at.

`SHOW INDEXES` prints the declared column order, not a sorted set: that order
*is* what §5 concatenates, so a probe must match a prefix of what is printed.
It also prints `height` and `entries`, walked from the tree, because the
catalog can say an index exists and never what is in it — and prints `-` for
both rather than zeros when the tree cannot be walked, since an unreadable
tree is unknown and zeros would read as "empty".

### 10.1 Building over existing rows

`CREATE INDEX` on a populated relation backfills, and the backfill has one
non-obvious requirement:

> **IX10a — the backfill walks each tuple's undo chain and appends an entry
> per distinct key value across its versions**, not merely for the current
> one — and under the `X` it runs **before** the `sys.indexes` row exists
> (the online build announces its row first, flagged building, §10.3).

A reader holding an older snapshot must find its version through the new
index. Every version of a logical tuple shares one tuple key, so the walk is bounded
by the chain and the entries are the same shape. Omitting it would make an
old-snapshot read silently return fewer rows — the failure `cabin.md` §5
calls invisible without a baseline. A **delete-marked** row is walked like
any other: gone for newer readers, still there for older ones, which is
exactly the case the undo chain exists for.

**The walk stops where the oldest reader would.** A version whose superseding
writer is resolved for every live and future reader
(`TransactionManager::ResolvedForEveryReader`) is reachable by none, and the
undo purge may already have recycled its record, so the pointer to it is
stale. The walk appends the version that writer wrote and does not read the
pointer below it; a row whose current writer is resolved contributes its
current version alone. A record whose tuple key is not the row's is
refused `Corruption` - unless its superseder was resolved between the check
and the read (another core's purge recycled it), when the walk ends there.
That window has one rarer case: a recycled record holding **another
relation's** row of the same tuple key passes the check, and its append is
then refused or leaves a surplus entry (IX2) - a refusal or an extra entry,
never a wrong answer (`known-gaps.md`). With no transaction manager the walk runs to the
chain's end.

**A failed append refuses the `CREATE INDEX`**, naming the row: the walk's
visitor fails by its `Status` (`UndoLog::Walk`), so no version a reader can
reach is dropped from a published index.

*Distinct* needs no bookkeeping: a version that did not move the key produces
a byte-identical entry, and `IndexInsert` already reports one rather than
storing it twice (IX4b).

Building before publishing is what makes an index **complete or absent, never
partial** — a failed build leaves an unreachable tree and no catalog row,
where the reverse order leaves a declared index missing rows, which is a wrong
answer with a right answer's shape. Under the `X` build nothing can observe
the half-built tree: it is reachable only through the catalog row, which is
published after the build, and the build holds the relation `X` (AT-S5e).
The online build publishes its row first and keeps it from every read by
its flag instead (§10.3). A split during the `X` build moves
the root, so the root written into the catalog row is the one the build ended
at, not the page first allocated.

Two consequences worth stating. The walk runs **two phases per leaf** — copy
the page's tuples out, drop the span, then append — because appending fetches
pages and `parser-v2.md` I15's R1 forbids a fetch under a live span; that also
bounds the memory at one page rather than at one relation. And every refusal
runs **before** the walk, through `Catalog::CheckIndexDef` — the same checks
`CreateIndex` makes, factored out rather than copied, so a system relation
is refused by name instead of surfacing as a page-type error from inside
the build.

**A `REINDEX` is this backfill again** (BY-R6); §12 states what it keeps.

---

## 10.2 Unique indexes

> **IX11 — a unique index refuses a write that would give two live rows one
> key value** (BX, `instructions/v3.3.0/workorder-bx-unique-index.md`).
> `CREATE UNIQUE INDEX` writes `kIndexFlagUnique` (superblock 27).

It makes the index a **constraint**, and the four questions that made it one
are answered by machinery the engine already had, plus one lock unit:

- **Which rows hold a key: latest state** (BX-R1), `foreign-keys.md` §4's
  rule under a view minted at check time with the writer's own id. A row
  whose page version is live, visible and carries the key holds it - the
  write is refused `AlreadyExists`, naming the index, its columns and
  values, the holder's tuple key and the written value's byte. A
  delete-marked, rolled-back, purged or moved-off row holds nothing. A row
  whose latest writer is undecided is **busy**, whatever its pending version
  carries: the committed one under it may hold the key, and latest state
  does not walk undo. The writer's own pending rows count.
- **The superset** (BX-R2). The check walks the key's whole run, which IX1
  and IX2 leave holding surplus entries and IX6's prefix leaves holding
  other strings, deduplicates by tuple key, resolves each and compares
  **full values** - never the encoded key alone.
- **Two writers of one key** (BX-R3). `LockUnit::kIndexKey`, named under the
  relation's oid with a 63-bit hash of the index oid and the encoded key,
  overlapping no fence and no tuple, taken `X` before the check and given
  back once the row's entry is appended (BX-Q2 (a)): after that a second
  writer finds the row and is busy. A hash collision costs a wait.
- **Where the check runs** (BX-R4, BX-R5). Holding no page - it descends the
  clustered tree, and two user relation pages are unordered (`page.md` §6) -
  and before the row is placed, so a refused write wrote nothing. An INSERT
  checks before its admission; an UPDATE stops its walk or its tuple-key
  probe at a row that moves a unique key, checks with the span released and
  resumes at the row. Only a write that moves a key column is checked; a
  covered column moving appends an entry and is not.

A busy verdict uses the waits that exist (BX-Q3 (a)): a statement that has
written nothing waits for the holder's decide and runs again; an UPDATE
that has written rows parks mid-walk; row 2 onward of a multi-row `INSERT`,
and a KWP load row past its chunk's first, is refused `TxnConflict`. **The
wait is on the named row's wake**: the key unit is the waiter's own and was
granted, so the busy arm probes the busy row's tuple unit in `U`, which the
holder's `U` or `X` on the row (or a range fence over it) refuses. The
probe registers on the refusing unit, the holder's release flips that
registration and kicks the waiter's core, and nothing of the probe
outlives the ask. This is the reverse foreign-key walk's wait
(`foreign-keys.md` §3a), and so is its one other arm: a writer that has
committed and released while its commit is still above the check view's
ceiling - another commit's marker holds the ceiling down for up to one
`strict` sync - is still busy, its probe is granted, and the statement
waits for the ceiling to cover that commit, kicked at the marker's lift.
The check
runs **per row, immediately** (BX-Q4 (a)), so `UPDATE t SET k = k + 1`
over consecutive keys is refused where the standard admits it. A nullable
key column stays refused (BX-Q5 (a)).

`CREATE UNIQUE INDEX` checks while it builds (BX-R7): each row's latest
version, once its entries are in, under an everything-visible view - the
build holds the relation `X`, so every version on a page is committed or
its own transaction's. A duplicate refuses the create naming both tuple
keys, and the tree it filled is freed as every failed build's is (§12).
Recovery checks nothing (BX-R9): it replays committed state, which was
unique when it committed. The read path does not move (§8, BX-R10).

## 10.3 The online build

> **IX15 — a plain autocommit `CREATE INDEX` holds the relation `IS`, not
> `X`, across its backfill** (CI,
> `instructions/v3.4.0/workorder-ci-online-index-build.md`). Writers of the
> relation keep writing and maintain the index themselves; no read chooses
> it until its backfill has finished.

It rests on §2: every maintenance action is an append, a byte-identical
entry is reported rather than stored twice (IX4b), and a surplus is dropped
at read time (IX1), so a writer's appends and the backfill's compose in any
order. The acts, in one autocommit transaction at READ COMMITTED:

1. **H2.** The root is formatted and logged as a full page image, before
   any writer can log an entry into it.
2. **H3, in the head.** The anchor slot, then the `sys.indexes` row flagged
   `kIndexFlagBuilding`; the schema word moves. From here every write
   maintains the index (the unfiltered list of `ScanAll`'s null view), and
   every path that chooses an index for a read skips it: the literal and
   correlated probes, `IndexOn`, `FindIndexOnColumn`. A unique index is
   never building (`CheckIndexDef`, `Decode`), so the join cost model, the
   ON CONFLICT arbiter and the writers' unique check never meet one. The
   tree is owed to the reclaimer from H3, once, whatever ends the build.
3. **D, the drain.** After the word move, the relation's `IX` holders are
   read under the unit's partition latch (`LockTable::IntentionWriters`)
   and waited out: each may have resolved the index list without the
   index. A writer granted `IX` after the read meets the moved word at its
   first covering intention and runs again (`BorrowChain`; an earlier `IS`
   does not make a later `IX` a repeat). The lock family's net bounds the
   wait, restarted each time the set shrinks. A writer open past it refuses
   the build `TxnConflict`, as it refuses an `X` build. The drain draws a
   wait-for edge to the front of the set it waits on, so that writer's
   transaction asking the relation `X` closes a cycle and is refused as a
   deadlock - the writer at its ask, or the build at its next edge if the
   ask came first. A cycle through another member is found once the front
   decides, or by the net.
4. **B, the backfill** - §10.1's walk with four differences:
   - Every append logs as a writer's does (`INDEX_INSERT`, `BTREE_SPLIT`),
     under the holds that placed it, from the root the slot names.
   - The walk ends at the first leaf past the highest key the relation held
     after the drain. A leaf is never freed, retyped or moved left, and keeps
     its id and lower half, so resuming at a leaf id under `IS` misses no row
     that existed then.
   - A row's head writer that was in flight at the copy is never trusted as
     resolved later (`ResolvedForEveryReader` answers true for a rolled-back
     id below the floor, a statement about a version still on a page). Where
     the walk below it fails and the writer has decided, the row is read
     again by its tuple key, a bounded number of times. **So is such a row
     when a version its head writer wrote - the head or an older one -
     names a spilled value the decode finds released** (the audit's G24): a
     rollback on another core restores the row before it releases its
     spills, so the re-read meets the row restored, not the dead value; a
     re-read that finds the row exactly as copied fails the build with the
     decode's own status. Before G24 the build was refused `NotFound`,
     never wrong. **Any version's released value is answered the same way
     since KEY-AA-001-S3** (RD1): the retire of a row's tombstone releases
     its values beside the backfill, under `IX`, once the slot is keyless -
     so a row staged live and then deleted, resolved and retired is read
     again and found gone, owed nothing; one that differs is indexed as it
     stands; one exactly as copied keeps the failure. The index purge's
     judge (§2.2) reads the same way. It over-keeps and never under-keeps:
     an entry appended for a version retired a moment later is subtracted
     by the row's re-check.
   - The build's view is re-minted per slice, so its core's snapshot bound
     moves. Its in-flight id still holds the floor, and its open DDL keeps
     every core's undo recycling to the floor's rule (`txn.md` §4.1), for the
     build's length.
5. **R.** The flag is cleared in place and logged (`HEAP_OVERWRITE`), and the
   word moves. Between R and the decide the index is complete and
   maintained, so a read that chooses it is right.

**An append refused by a root another core grew is retried from the slot**
(CI-Q11 (b)): with an anchor given, `AppendIndexEntry` reads the index's slot
after a `TxnConflict`, which wrote nothing, and asks again from the root it
names. This covers every writer, not only the online build's.

**A rolled-back create's tree is re-gated** (CI §3.5 A5). A peer whose
statement began before the rollback can still log into the tree until the
statement ends. So once the statement epochs pass, the reclaimer takes the
gate again at the log's end, on its next step, and frees nothing until the
redo start passes that too.

## 11. What is refused, each with an exact byte

Refused, each naming the reason:

- **A system relation** (IX3, `InvalidArgument`): its catalog chain has no
  tuple key descent. A heap is admitted (`heap-and-tuple.md` §3.1b).
- **A nullable key column** (`NotImplemented`, `docs/spec/null.md`).
- **An index on the tuple key** — the clustered tree already is one.
- **More than `kMaxIndexKeyColumns` key or `kMaxIndexCoveredColumns` covered
  columns.** A cap **refuses**, never truncates: a truncated index declared
  complete is a wrong answer with a right answer's shape. Same rule
  `aggregate_max_groups` follows, and the opposite of a Cabin cap, which may
  fall back because a Cabin is only ever a shortcut.
- **`ORDER BY` served from an index.** An output sort exists
  (`docs/spec/parser-v2.md`), and an index is not it, for four independent
  reasons. **IX8a** has `RunIndexStep` sort its matched tuple keys *back* into tuple key
  order on purpose, because creating an index must not reorder a reply.
  **IX2's append-only maintenance** leaves an updated row with entries at
  two keys, and the dedup keeps the lowest rather than the visible
  version's — which today only picks an entry and would then pick a row's
  *position*. **§6's 32-byte truncation** makes index order a prefix order,
  not a total order on values, and IX6's "truncation cannot cost
  correctness" is an argument about superset-plus-recheck that does not
  carry here. **IX9's crossover** would be walked into deliberately by an
  index chosen for its order rather than its selectivity, with no
  cardinality estimate to see it coming.
- **Expression, partial and descending indexes.** The key encoding of §5 is
  ascending by construction and reversing a column is a format-visible
  change, so this is a decision and not an omission.

---

## 12. Catalog, format and WAL

> **IX12 — `SysIndexRow` is 116 bytes.** It arrived with superblock 12; the
> superblock now refuses every version but the current one (35), so every mountable volume
> carries it. Its `flags` byte carries `kIndexFlagUnique` since 27 (IX11) and
> `kIndexFlagBuilding` since 34 (§10.3); `Decode` refuses any other bit, and
> the two together.

The row (`include/kds/catalog/rows.hpp`):

```
index_oid, table_oid, root_page_id, key_width, entry_width,
name[kCatalogNameMax], nkeys, ncovered, flags, reserved0,
key_cols[kMaxIndexKeyColumns], covered_cols[kMaxIndexCoveredColumns]
```

`kMaxIndexKeyColumns = 8` and `kMaxIndexCoveredColumns = 8` `[PROPOSED]`,
chosen to keep the row inside one catalog slot; both are refusals, never
truncations (§11). **So is the name's length**: an index name of 64 bytes or
more is `InvalidArgument` at its byte (`catalog.md`, "the same bound holds"),
never stored cut to the field. The column arrays are in **declared index order**, which
is the order §5 concatenates them in — part of the format, not a
presentation detail. `Decode` refuses a count past its array, so one corrupt
byte cannot make every later reader index out of bounds.

`Catalog::FindIndexOnColumn` answers for an index's **leading** key column
only. Not "contains": an index on `(a, b)` can serve an equality on `a` and
cannot serve one on `b`, so answering yes for `b` would stop the compiler
calling that step a filter scan while leaving it exactly as slow — a lie to
the access statistics, which is that function's only consumer.

The row's `root_page_id` is the root allocated at `CREATE INDEX` and is
never rewritten: a root split writes the relation's **anchor slot** for the
index (`Catalog::StageAnchorRoot`, inside the split's own `BTREE_SPLIT`,
`wal.md` §5.2, as the clustered tree's is), and `InitTableAccess` reads the
root from the anchor. **A live index with no slot is `Corruption`** (BY-R10):
the slot is written at create - **before the row**, so no core reads a live
row whose slot is not yet down - and removed only once its tree is
reclaimed, so its absence would mean the row's creation root names a freed
page. The storage layer has no catalog, so it reports a new root and
something above it writes one down.
`DropIndex` **delete-marks** the row under the statement's transaction -
an autocommit statement's implicit one included - which a rollback clears;
it **retires** the row only at the bootstrap id (no transaction manager).

**A dropped index's tree is reclaimed since BY** (BF-Q8 reversed,
`instructions/v3.4.0/workorder-by-reindex-drop-index-reclaim.md`). The
anchor slot outlives the row and names the current root, so it is the
durable record of what is owed (BY-R1): a slot of a live relation whose
index no live row names. A committed `DROP INDEX`, a rolled-back
`CREATE INDEX` and the old tree of a `REINDEX` each queue an **index job**
at the decide (BY-R2), gated as a relation's drop is - the durable redo
start past the decide (BF-R4) and every statement epoch past its schema
word (BF-R9) - and the mount re-drives what a crash left, read unfiltered
after undo. The job reads the root from the slot when it walks, frees the
tree children first, and then **removes the slot** (`ANCHOR_SLOT_REMOVE`,
kind 33, superblock 29; BY-R5), which is what lifts the anchor's slot cap.
**One job owns a tree** (BY-R3): a relation's drop job walks every slot,
so it drops that relation's index jobs before any job walks. A
`CREATE INDEX` refused after its tree is logged seeds its slot if the
refusal came before it, and the next mount reclaims it.

**`REINDEX INDEX <name>`** (BY-R6) drops the index and builds it again
under a new `index_oid` (BY-Q2 (a)) and the same name, in one autocommit
statement under the relation `X`; inside `BEGIN` it is refused
`NotImplemented`. A transaction's own delete-mark frees an index name for
it (BY-R8), so the new row takes the old one's - and so may
`DROP INDEX x; CREATE INDEX x` in one transaction. The new tree holds an
entry for each row's current version and every older one a reader can
still reach (§10.1, IX10a) - so a rebuild drops the entries of rows that
left the relation (rolled back, purged) and of versions no reader reaches,
an `UPDATE`'s superseded values among them. The rebuilt definition is the old
row's own column positions, widths and unique flag, never names re-resolved
(a `RENAME COLUMN` takes the `X` too since `alter.md` AL4a, so none lands
under the rebuild; the positions stay as defense in depth), and an index
the name no longer finds on the relation the `X` was taken for is
`TxnConflict`. Through
`CREATE INDEX`'s build, the old row, slot and tree are untouched by a
refusal (BY-R7). **A rebuild needs a free anchor slot**: the old slot is
held until the reclaimer frees the old tree, so on a relation whose anchor
is full a `REINDEX` is refused `ResourceExhausted` before any page is
built - a stated limit, cleared by the reclaimer's progress.

**A failed `CREATE INDEX`'s tree is freed since BX-Q6 (b)**: a failed
backfill walks the tree from the root it grew to - refusing a page that is
not an index page carrying the index's oid, or one reached twice - and gives
each page back through `FreePage` (`page.md` §5): nothing has logged the
tree yet and nothing names it. Best-effort: a page a failed divide left
unlinked, a frame a writeback holds, or every page of a tree the walk
refuses is left allocated, and a failure after the tree is logged leaves
the tree too.

`TableAccess` carries a `std::vector<IndexRef>`, built at
`InitTableAccess()` beside `cabin_columns` / `cabin_ids` — the compiler needs
the leading columns and the `building` bit, the executor the root page and
the widths. The
list is **sorted by `index_oid`**, so §9's lowest-oid tie-break is a property
of the list rather than of how rows happened to land on the catalog page.
`IndexOn` answers for **leading** key columns only, for the reason
`FindIndexOnColumn` does. The per-column bit mask that stood beside the list
had no reader and is deleted (CI-S1).

> **IX12a — a root move changes `TableAccess` without DDL, so
> `Catalog::AdoptRoot` updates this core's cached entry **in place** rather
> than invalidating it**, and bumps the instance's schema word
> (`BumpWord`, not `BumpVersion`) so every other core drops its memo at its
> next task boundary (`catalog.md` CT2).

A root split republishes the root from inside an ordinary INSERT. Dropping
this core's cache there would dangle the `const TableAccess*` the running
statement holds — a multi-row UPDATE holds it across every later row. A root
belongs to one index (or, for `desc_page_id`, one relation) and is read by
nothing else, which is `catalog_cache.hpp`'s license for an in-place update;
the clustered tree's root move takes the same path (`UpdateDescPage`).

Building the list **fails shut**, on the foreign-key argument rather than the
Cabin one: an index the *compiler* cannot see costs only speed, but an index
the *write hook* cannot see is an entry never appended — and an index missing
an entry is a row lost to every later probe. Both halves read this one list.

`CREATE INDEX` and `DROP INDEX` both bump the catalog version
(`BumpVersion()`), because the cached index list is derived from
`sys.indexes`.

### 12.1 WAL

**One record type, `kIndexInsert = 17`**, carrying the entry's slot and its
bytes. The record's `page_id` names the leaf and the leaf's own header carries
the widths, so redo needs neither the index's oid nor its layout — there is no
second place for either to be wrong.

> **IX13 — `INDEX_INSERT` is logged *before* the row record it points at**
> — the `BTREE_INSERT`, the `BTREE_SPLIT` carrying the row (BD-R12), or the
> `HEAP_OVERWRITE`.

The direction is forced, not stylistic. If the index record is durable and the
row's is not, redo produces a **dangling entry**, which verification drops on
sight (IX1) — harmless. The reverse produces a row with no index entry, which
is a **lost row** the moment anything probes for it. Same reasoning that puts
`kVarHeapAppend` before its row record, arriving at the same order from the
opposite pointer direction.

> **There is no `INDEX_PAGE_INIT` record, by decision.**

A new index page cannot be described by its header the way a new heap page
is: a **dividing** split leaves the new sibling already holding half the
entries, so only a full page image describes it. So a split takes one
`BTREE_SPLIT` (`wal.md` §5.2), the clustered tree's record: every page it
created or rewrote as an image, replayed whole or not at all, and, when it
grew the index a level, the relation's anchor page with the index's root
slot already moved - so a log cut never leaves the anchor naming a root that
has grown a level, from which every later insert is refused.

That gives one rule with no exceptions: **an append that split nothing logs an
`INDEX_INSERT`; an append that split logs one `BTREE_SPLIT` and no
`INDEX_INSERT`.** The images are taken after the entry is in, so emitting both
would apply it twice.

The hook **reports** its writes and the dispatcher emits them, which is
`btree.cpp`'s division ("it mutates pages; it does not know about the WAL").
Collection happens only when there is a log to write to, so the unlogged path
is the code it always was. Redo of these records is `docs/spec/wal.md`'s.

### 12.2 Cross-core

> **IX14 — every core writes one index, and an insert's descent re-checks
> the leaf it lands on (AT-S15).**

An index hangs off its relation's catalog row; a write runs where its
session is, and `CREATE INDEX` does too (AT-S5e), so two cores maintain one index concurrently. The pages carry the
page latch (`page.md` §6). A descent is not latch-coupled - it releases a
parent before reading the child - so another core's divide can run inside
that gap and leave the descent holding a leaf that has given the key to a
new right sibling. A write descent takes its leaf exclusive at once below a
level-1 node (DK's D1, as `heap-and-tuple.md` §5 states it); only at a root
leaf does it drop a shared hold before taking it exclusive, a second gap of
the same kind.

- **The write side checks coverage.** Once the leaf is held exclusive,
  `IndexInsert` asks whether the key still sorts below the right sibling's
  first entry - which a key below the leaf's own last entry does, with no
  read of the sibling; if not, the descent **moves right** to that sibling (DK's
  D2: the failed check proved the key at or above its first entry, which
  no removal touches) and asks again under the new hold, up to
  `storage::kMaxLeafHops` hops, then starts over from the root, at most
  `storage::kMaxDescentRestarts` more times, then refuses `TxnConflict`
  (retryable). A write never moves right from the named root itself: a
  growth goes over `path[0]`, so it must stay the root (DK-Q10). It is the clustered tree's check (`heap-and-tuple.md` §5,
  AT-S5c) with one difference: an index leaf has no immutable `min_key`, so
  the bound is the sibling's first entry.
- **That bound rests on a premise: no leaf's first entry is ever removed**
  (IX2c). The right sibling's first entry equals the separator its divide
  copied up only while it stays; `PURGE INDEX` removes other entries and
  refuses the first (`index_tree.hpp`, "Concurrency"). **DK's D1 and D2
  rest on it too, with no leaf ever removed** (DK-R5,
  `workorder-dk-descent-low-key.md`): an order that would remove a leaf's
  first entry or a leaf reopens them by name.
- **A stale root** - a core whose memo predates a level growth
  (`Catalog::AdoptRoot` bumps the schema word; the memo drops at the
  next task boundary) - routes a key outside its subtree to a leaf that no
  longer covers it. The descent moves right from there (DK's D2) and, within
  `storage::kMaxLeafHops`, reaches the leaf the current root routes the key
  to; a divide from that leaf, when the hop crossed out of the stale root's
  subtree, finds no parent below the stale root and is refused with nothing
  written. A stale root that is itself a leaf, or a key past the hop budget,
  fails every attempt alike and is refused retryable rather than placed
  where no descent from the current root looks. Inside its subtree the
  placement is right, and a divide it causes is placed right too, up to the
  stale root itself, which the root's mark (below) refuses to grow over.
- **The read side checks nothing, and the reason is directional.** A probe's
  seek names where a forward walk along `right_sibling` starts; a divide only
  moves entries right, so an outrun seek lands left of the key and the walk
  reaches it. No caller treats one leaf's silence as the index's.
- **The walk back up finds its parents before it writes** (AT-S16). A
  divide's separator goes into the parents the descent recorded, which the
  descent held none of, so another core can divide one first and move the
  divided child to the new half. Once the leaf is known to divide,
  `IndexInsert` climbs while the nodes are full, taking each parent
  exclusive and asking it whether it still routes the entry's sort key to
  the node below - exact, because that node is held and every change to its
  range is a divide of it. On a miss it re-descends from the root it was
  given, bounded by `storage::kMaxDescentRestarts`. It then claims every
  page the divide will create (`page.md` §14) and, when a level grows, pins
  the relation's anchor with no latch (`page.md` §3), as the clustered tree
  does. Only then does it write,
  so a refusal - `TxnConflict`, retryable, naming a stale path, or a device
  that cannot grow - leaves the tree as it found it. It is the clustered tree's walk (`heap-and-tuple.md`
  §5), which states why the holds cannot deadlock and why a restart makes
  progress.
- **A root is marked when a level grows over it** (AT-S16,
  `kIndexFlagGrownOver` in the leaf or internal header's `flags`, the
  operator's word of 2026-09-28). The mark is the only thing on the page that
  says it now has a parent. A stale root's insert that would grow a level
  over it finds the mark under its hold and is refused before it writes,
  instead of growing a second root whose publication would drop the other
  one's half. A page written before the mark existed carries 0, which claims
  nothing; the mark is never cleared and survives a divide of the page.

---

## 12.3 The switch

`indexes` (default on) is a **read-path** switch - and a write's read of an
index is a read (§9a): off, a write's index arm and a heap's Keystone range
are not taken and its walk answers, `ANALYZE` of the write naming the walk
it ran. Off makes an index step take
the walk it would have taken had the index not existed, and **the compiled
chain is unchanged either way** — the kind is still `kIndexProbe` and `ANALYZE`
still says so. That is the same arrangement `cabins` has, and it keeps the plan
`f(shape, catalog)`: the switch steers the branch inside a kind, never which
kind was compiled. It also makes the A/B comparison sharper than a compiler
switch would — identical plan, identical rows, different work. The join
planner's statistics move only a planned block's order, at compile, never
at run (`plan-stats.md`); they are index-blind, so `indexes` changes none of
them.

> **There is deliberately no switch for index maintenance.**

An index that stops being maintained is *wrong* rather than slow, and a config
key that can produce a wrong answer is not a config key. Turning the write cost
off is a catalog act: `DROP INDEX`.

---

## 13. Open decisions this spec deliberately does not settle

The decisions this spec leaves unsettled — `kIndexStringKeyBytes`, the leaf
split point and fill factor, the column caps, whether the unasked purge
(§2.3) is on by default (its key is off), a leaf merged or freed after a purge thins it, an index-only scan, NULLs in a unique key (a nullable key column
stays refused, BX-Q5 (a)), descending/partial/expression
indexes, and index cost as a `CABIN AUTO` input — are unrecorded here; the refusals that stand
in their place are §11's.
