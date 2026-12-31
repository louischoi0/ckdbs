# VHEAP-AA-001-S0 - the census: who holds a var-heap pointer, who follows one, who replaces a spilled cell, and what a release costs

Stage S0 of `workorder-vheap-aa-001-superseded-values-given-back.md`, on
`wf-vheap-aa-001` at `7919c0ccd` (`v3.7.11-101-g7919c0ccd`). No engine code was
changed. Tags: `[source-read]` at `7919c0ccd` with `path:line`; `[measured]`
from `bench/v3.7.11/results-vheap-aa-001-s0-v3.7.11-101-g7919c0ccd.md`;
`[design]` CLA's, unbuilt. `D:` before a line number is
`src/server/command_dispatcher.cpp`. H, R and Q are the order's. An untagged
statement about code is `[source-read]`.

## 0. The answers

- **H1 holds as a closed set, and the order's list is short by four** (§1):
  the dispatcher's last written row, which outlives its statement; the link
  inside a chained value's chunk; an `INSERT`'s list of retired values; and the
  page copies of the column gather. Each is covered by a task's stamp or a
  transaction's, or is never followed.
- **H5 holds** `[measured]`: a release logs about 25 bytes, and the first one
  on a page that owes an image logs that page's image beside it - a page for
  incompressible bytes. The value's page is read back where the pool no longer
  holds it. Against the log of the `UPDATE` that made the garbage, one release
  adds 47 % at 3,072 B, 50 % at 8,000 B and 38 % at 200 B once the page was
  written back; before, under 0.4 % at the two larger sizes and 4.2 % at 200 B
  (§4).
- **The close's cells do spill, against the order's S6** (§5): every stock and
  order-line row of C01 to C04 holds spilled values, and `c_data` is the one
  spilled column their `UPDATE`s assign. S6 needs a control that has no spill,
  for H6.
- **A pointer owed by a dropped relation can release another relation's
  slot** `[quiet-wrong]`: the release checks a page's type and never its
  owner. The driver has to hold the relation's `IX` and revalidate its oid (§6).
- **The two lemmas the readers rest on assume a superseded value is never
  released.** S1 restates both before S2 builds (§6).

## 1. Holders of a pointer (H1)

| | holder | how long | what covers it |
|---|---|---|---|
| P1 | the row's cell | the live version | R1: a live version names it |
| P2 | an undo image, `kOverwrite` and `kInsertOver` (`src/txn/visibility.cpp:31`) | until its record is recycled | R1's resolve: no reader descends past a superseder that is resolved for it |
| P3 | a live transaction's trail: `TrailEntry.image`, and a `kVarHeapAppend` entry's page and slot (`src/txn/manager.cpp:255`) | the transaction | its stamp, which an abort ends after `TXN_ABORT` is appended |
| P4 | a loser's undo at mount (`src/txn/recovery_undo.cpp:51`) | recovery | no driver runs then; R3 orders what it can meet |
| P5 | an index entry's covered cell, and the copies an index purge's step takes of entries | the entry | never followed: a covered read stops at a spill (`src/exec/step_vm.cpp:2342`), and `SameOwedEntry` compares it (`src/exec/index_maintain.cpp:312`) |
| P6 | a task's copies: the write walk's payload copy, a version rebuilt from undo, `PendingSpill` lists, staged rows | the task | the task's stamp |
| P7 | **the dispatcher's last written row**, `written_row_.bytes` (`NoteWrittenRow`, `D:13545`) | past its statement, to the next write on that dispatcher | read only by `RETURNING` (`D:17434`) and only for the same transaction id, oid and key: the transaction's stamp |
| P8 | **an `INSERT`'s retired values** (`D:12214`, `D:13123`) and a tombstone's image in `InsertPlacement` | the statement | the task's stamp; the values are the retire's own to release |
| P9 | **a chunk's link**: the next chunk's pointer, inside the chunk's bytes | the value | a value is released whole, first chunk to last; a reader between two chunks is P6 |
| P10 | **the column gather's page copies** (`src/exec/column_gather.cpp:354`) | a gather step | counts spills, follows none |

Holding none: a suspended portal (its rows are bytes already resolved), a Cabin
set (keys), a kept or captured plan, a Waystone trail (page ids and keys), and
`fk_check`'s decode, which resolves no spill.

Neither does a parked write hold one (`Session::ParkedWrite`,
`include/kds/server/session.hpp:403`: keys, a cursor, a snapshot, resolved
subquery answers), nor a `CALL`'s carried names (`AstValue`s, which own their
bytes), nor `WireResultSink::AtSliceBoundary`, which ships encoded batches
(`src/server/kwp_session.cpp:461`). `ON CONFLICT DO UPDATE` adds no holder: its
arm is `UpdateParsed` on the row in conflict (`D:12761`), so P6, P7 and W1.

## 2. Readers, and what each does on a value gone

Every reader goes through `ResolveSpills` (`src/exec/row_codec.cpp:1497`) or
`DecodeAndResolve` (`:1521`). **A released slot has one answer, `NotFound`,
which refuses the statement** - but for an index build and the purge's judge,
which read the row once more (RD1), and the Cabin build, which defers where its
catalog memo moved. **A reused slot is answered with another value, unnoticed,**
where the two values are the same length `[quiet-wrong]`; of another length it
is `Corruption`.

| reader | where | holds what while it resolves |
|---|---|---|
| a `SELECT`'s step | `src/exec/step_vm.cpp:3823`, `:4001` | its view; the leaf or its copy |
| a keyed or walked write, its predicate | `D:18932` | its view; the row's copy |
| the key move, the `UPDATE`, the `FOR UPDATE` emit, the `DELETE` | `D:19515`, `D:19767`, `D:20511`, `D:25286` | the row's `U` or its transaction |
| `RETURNING` | `D:17444` | its transaction |
| a unique check | `src/exec/index_maintain.cpp:486` | **the leaf already released**: a copy of a row another transaction may replace, under the statement's registered snapshot (lemma L1), or the relation `X` in a unique build |
| `ON CONFLICT DO UPDATE`'s second look at the row in conflict | `D:12826` | the leaf already released; the row's `U` (`D:12710`) |
| an index build, and `OwedIndexEntries` for `PURGE INDEX`, its driver and the heap's slot release | `DecodeVersion`, `src/exec/index_ddl.cpp:216` | walks every version, superseded ones included |
| a transition's and an assertion's build | `src/exec/transition.cpp:343`, `src/exec/assertion_build.cpp:242` | the relation `X` |
| the Cabin optimizer's build | `src/exec/cabin_optimizer_exec.cpp:263` | **no lock, no epoch and a check view that is not registered**: its task's stamp alone |
| `ALTER COLUMN ... TYPE` | `src/exec/convert_column.cpp:85` | the relation `X` |
| a declaration read | `src/exec/declaration_relation.cpp:126` | the catalog's own read |

Two of them set the rule. The Cabin build holds a copied pointer with nothing
but a running task behind it, so the horizon does not cover it and the grace
must (H2). And **`OwedIndexEntries` reads superseded versions outside any
DDL**, so R1's "no DDL open" does not reach it: the grace does, or nothing does.
The unique check is not one of them: a version live at its look is superseded by
a commit above the statement's snapshot, which holds the horizon to its end.

## 3. Sites that replace a spilled cell, and what releases today

| | site | what it leaves |
|---|---|---|
| W1 | an `UPDATE`'s apply (`EncodeAssigned` `D:19917`, `OverwriteTuple` `D:20047`), with `ON CONFLICT DO UPDATE` and a template's `UPDATE` | the assigned columns' old values: **owed** |
| W2 | an `INSERT` over a tombstone, on a btree only (`PlaceOverTombstone`, `D:12281`) | every spilled value of the tombstone: **owed**; counted in `rebind_spills` |
| W3 | an `UPDATE` that moves its key | nothing at the old key: every value is appended afresh and the old ones go with the tombstone's retire. **Its insert at the new key is W2 where that key has a tombstone** |
| W4 | `PURGE DROPPED COLUMNS` (`src/exec/clean_dropped.cpp:107`) | nothing: it releases them itself, after its hold and with **no grace** |
| W5 | `ALTER COLUMN ... TYPE` | nothing replaced: a vacant slot is written; the old column waits for W4 |
| W6 | a rollback's overwrite | nothing: the new value goes by its own append entry |
| W7 | the declaration relations | nothing a driver can see: the mount's sweep takes them |

A `FOR UPDATE` claim and a `DELETE` write the same cell bytes back and owe
nothing. So **two sites owe, W1 and W2**, and both hold the old cell in hand
where they write.

Releasers today: a rollback's `Compensate` and `ReleaseSpillsAbove`
(`src/txn/manager.cpp:478`, `:709`), a loser's undo, `ReleaseRetiredSpills`
(`src/exec/tombstone_retire.cpp:44`: the retire's driver, an `INSERT` at a full
leaf or naming a deleted key, the heap's slot release), W4, and
`SweepUnownedSpills` at mount for the six declaration relations. Beside them,
`DROP TABLE`'s reclaim frees the chain's pages whole, no slot at a time
(`src/server/page_reclaim.cpp:434`).

## 4. What a release costs (H5) `[measured]`

One value released, by the state of its page.

| value | page owes no image | page written back since | the `UPDATE`'s own log |
|---|---|---|---|
| 200 B, 39 a page | 24.8 B | 225.6 to 228.1 B | 588.4 B |
| 3,072 B, 2 a page | 24.8 B | 3,437.6 B | 7,381.1 B |
| 8,000 B, 1 a page | 26.3 B | 8,239.6 B | 16,449.1 B |

The images are 205 of 206 pages, 999 of 1,000 and 999 of 1,000: **one a page,
shared by the values released on it**. With the pages evicted, 1,027 and 1,015
misses were read for 1,000 pages, one read a page, in the one run of two that
could read it. The `UPDATE`'s log is of pages that owed no image, so the shares
in §0 set a release after a writeback beside an `UPDATE` before one.

What it says for the design `[design]`:

- The release itself is cheap; the image is the price, paid once a page per
  writeback. Releasing a page's values together pays it once.
- A page set back to empty is mostly zeros, so its image packs to little,
  against the full image a chain's growth logs of its old tail for the link.
  Reuse should give back part of what the release costs; S3 reads it.

**FC and the perf archive hold no figure for either**: FC moved KG-117 here
unmeasured, and the archive's reports name no var-heap byte. The nearest are
TYPE-AA-001-S0's append at 2.05 times its bytes, and C04's var-heap read
wait, 2.3 to 2.5 s a cell (`results-plan-ag-001-s5`, `results-plan-ae-002-s5`).

## 5. Corrections to the order

- **S6's "C01 to C04 with no spilled column" is false.** A `varchar(N)` holds
  N - 3 bytes in the row (`InlineCapacity`,
  `include/kds/storage/tagged_cell.hpp:116`), and the driver declares each
  column at its longest value (`db-perf-archive` at `0c0af0b`, `dialect.rs:22`,
  `oltpc.rs:109` to `:135`). So **always spilled**: the ten `s_dist_NN` of a
  stock row and `ol_dist_info` of an order line, 24 characters in
  `varchar(24)`, and `c_phone`, 16 in `varchar(16)`. Spilled at their longest
  values: `c_first`, `c_last`, `i_name`, the street and city columns, `s_data`, `i_data`, `h_data`.
- **Of them only `c_data` is ever assigned**, so it is the one column that owes
  under W1; no table with a spilled value is deleted from. It is `varchar(500)`,
  room 497. It is loaded at 300 to 500 characters, so 3 lengths in 201 spill (1.5 %), and a
  bad-credit customer's (10 %) grows with each Payment until it is cut at 500
  and spills from then on. The templated Payment assigns `c_data` for every
  customer (`tmpl.rs:128`), so a good-credit one that spilled at the load is
  appended again each time. C01 to C04 therefore exercise the driver, and H6
  needs a cell of its own. The load's `c_data` shares its var-heap pages with
  `c_phone` and the addresses, which nothing releases, so **those pages are
  never set back**: only pages filled after the load can be.
- **§1.1's list of releasers** is short by the mount's sweep of the
  declaration relations. The sweep releases, and logs, every unreferenced slot
  at each mount, the already dead included.
- **Line numbers** in the order are `909ea42e2`'s; the ones here are current.

## 6. What S1 owes

1. **Lemma L1's step 1 and RD1** (`instructions/v3.6.0/key-aa-001-s1-proof.md`
   §1.2, §1.4) rest on a superseded value not being released at all. Restate
   them with the superseding writer in the deleter's place. **RD1's test does
   not carry over**: it takes a `NotFound` for a rollback or a retire when the
   row read again has changed, and for the row's own dead value when it has not
   (`src/exec/index_ddl.cpp:456`). The driver releases a superseded value and
   changes no row, so a walk it overtook is refused `NotFound`. The grace has to
   keep that from happening; RD1 cannot answer it.
2. **H2 for a version walk that is no reader**: `OwedIndexEntries` and an
   online index build. The reading to prove: a walk begun before the stamp is
   waited for, and one begun after stops above a resolved superseder. The stamp
   is `Advance`'s, not `Now`'s: a task begun before a bare read of the counter
   carries the same number and would not be waited for.
3. **The owner** `[quiet-wrong]`. `ReleaseVarHeapSlot`
   (`src/txn/varheap_release.cpp:12`) checks no owner, so the driver takes the
   relation's `IX`, revalidates the oid as `StepTombstoneRetire` does
   (`D:13906`), and forgets a dropped relation's queue.
4. **The set-back covers the older releasers.** W4 and the retire release
   with no stamp of their own. If the set-back's stamp is taken only after the
   page is read with no live slot, it covers all of them; S5's refill of one
   slot would need a stamp a slot.
5. **R3's order**: an abort appends its releases, then `TXN_ABORT`, then ends
   its stamp; the image follows in one log. An abort that failed to compensate
   keeps its stamp for good and has stopped the log (`src/txn/manager.cpp:658`),
   so nothing is released or set back after it in that process. A statement's
   `ReleaseSpillsAbove` releases while its transaction lives and leaves the undo
   records that name the slots: the transaction's stamp, not the task's, covers
   those.
6. **Where the owed values are handed over**: `FinishCommitBody`
   (`src/txn/manager.cpp:339`), shared by a commit and a deferred commit's
   second half, where the trail is dropped.
7. **A counter for a chain's dead value bytes.** None exists, and S3's Q6
   reading (30 %) cannot be made without one.

## 7. Verdicts

- **H1: holds**, with P7 to P10 added. It is a reading of the source; a holder
  missed is what R2's cells in S2 and S3 look for.
- **H5: holds**, measured on random bytes at one core.
- **Q2 (a) stands on what was found**: §2's Cabin build and purge judge show the
  grace is needed for the release as well, or a build fails and a `PURGE INDEX`
  is refused `NotFound` for a row it could read.
