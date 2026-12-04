# KEY-AA-001-S1 - the proof: when a deleted key is free, who retires a tombstone, and what a key `UPDATE` owes

[experiment] Written 2026-12-04, 13:44 to 14:15 UTC, on worktree
`wf-key-aa-001` at `81041599a` (`v3.6.10-33-g81041599a`), whose `src/`,
`include/`, `tests/`, `sim/`, `tools/`, `scripts/`, `fuzz/` and
`CMakeLists.txt` are byte for byte those of `863b0c2a5`, the census's
commit (`git diff --name-only 863b0c2a5 HEAD` over them: 0 files).

**Documents only. Nothing was built, run or measured**: no cell was
executed, every argument below is reasoned from the code and the spec lines
it cites, and no suite is reported as a pass. No lock was taken (`mlock`):
nothing built, tested or timed. **A proof here is a reading**: each step
names the line it rests on, and §9 names the cell that fails if the step
is wrong. S2 to S5 write those cells failing before the code that
satisfies them (order R2).

**What it rests on.** `key-aa-001-s0-census.md` (the census; `V`, `D`,
`B`, `W`, `A`, `I-`, `H-`, `K-` and `F` ids are its rows) and the lines
CLA opened in this session. The stage's review then tried each argument
against the code and checked 87 citations; its corrections are applied in
place (§12). A step carries one mark:

- **C** - opened and read by CLA in this session, at `81041599a`;
- **S0** - taken from the census at the row named, not re-opened here;
- **U** - unverified, with the check that would settle it.

Tags as in the order: `[source-read]`, `[derived]`, `[design]` CLA's
proposal, `[assumed]`, `[quiet-wrong]`. `CD` is
`src/server/command_dispatcher.cpp`. `N-1`, `L1`, `RT1`, `IO-1`, `KU-1`
are this file's ids; `Q1`, `R2`, `H3` are the order's.

## 0. What S1 found

**Verdicts on the hypotheses and the questions.**

1. **H3 holds by reading, on conditions the build must meet** `[derived]`.
   A row placed over a tombstone as the slot's next version (C1b) is read
   right by every reader of the census's §5.1, provided the undo record
   that links it restores the slot's whole version state - writer, link,
   delete flag and bytes - and §3.2's eight rules are kept.
   Q1's proposal (b) stands for a btree. §3.
2. **C1b is the only one of Q1's two shapes that serves a key the
   inserting transaction deleted itself** `[derived]`. Under C1a a
   transaction's own tombstone is never resolved for every reader while
   the transaction lives, so `DELETE k` then `INSERT k` in one transaction,
   and a key `UPDATE` onto a key the transaction deleted (a swap of two
   keys through a third), can never be admitted. §3.6.
3. **Q2 (b) is sound under six rules, RT1 to RT6** `[derived]`: PU2, PU12
   and PU6 carried over, the relation's `IX`, no undo or trail entry, and
   the write path's retire placed at an `INSERT`'s full leaf only, which is
   what R3 admits. §2.
4. **The key `UPDATE` is sound as the old key's delete-mark and the new
   key's insert under ten rules, KU-1 to KU-10** `[derived]`. Each of K-1
   to K-8 is closed by one of them or by Q11 (a), Q13 (b). §5.

**What the census expected and the reading did not bear out.**

5. **A3 is refuted: the unique check's decode is not open to a retire**
   `[derived]`. The row it decodes it found live inside a registered
   statement, so no delete of it can pass the horizon gate while the
   statement runs. Lemma L1, §1.2. **No change is owed at D7.**
6. **"Closed by ordering the release" is not what closes A2** `[derived]`.
   No order of the retire's two writes closes the online backfill's and
   the index purge's windows (D10, D11); the re-read `IndexStagedRow`
   already makes for a rollback does, widened to any released value (RD1,
   §1.4). The census's phrase is withdrawn.

**What the census did not find.**

7. **N-1. With K1 lifted, a named `INSERT` that meets an undecided
   `DELETE` of its key is refused where a wait is owed** `[source-read]`
   (`CD:10613-10617`, C). The census's I-2 is one case of it. §3.3, IO-4.
8. **N-2. C1b's rollback written as "restore the image under the deleter,
   then mark" resurrects the deleted row after a crash** `[source-read]`,
   `[quiet-wrong]`: recovery's leaf arm compensates only a version that
   still names the loser (`src/txn/recovery_undo.cpp:202-206`, C). The
   safe order of the two existing records is IO-6, §3.4; the census's
   §4.3 item 7 gave the unsafe one.
9. **N-3. A tombstone restored by a rollback can be retired before the
   rollback's abort record is in the log**, and a crash then leaves
   recovery an undo record whose key is in no leaf, refused `Corruption`
   and the mount with it (`recovery_undo.cpp:213-223`, C). Loud, not
   quiet. Closed for a btree by IO-7; not closable on a heap without
   giving up the heap arm's identity check, which is why Q12 stays (a).
   §3.5, §4.
10. **N-4. An undecided insert over a tombstone turns a write walk's skip
    into a wait or a refusal** (`CD:15969-15970`, `:16001-16003`, C).
    W13, answered against `docs/spec/txn.md` §5 by IO-5, §3.3. Never a
    wrong row.
11. **N-5. The tombstone's spilled values under C1b are KG-117's class,
    and the proof releases none** `[design]`: H7 is then trivial for C1b,
    and the debt is space, counted. §3.7.
12. **N-6, found by the review. A key `UPDATE` judged with no deletable
    check frees a key from any state of a Transition** `[quiet-wrong]`.
    The draft's KU-7 ran none and its §6 still said "`ON DELETE FROM` is
    what bounds a restart". KU-7 now runs the deletable check on the
    state the row leaves its old key in. §6.

**What is adopted, and under what.** §8 carries the marks: Q1 (b) on a
btree, Q2 (b), Q3 (a), Q4 (a), Q11 (a), Q12 (a), Q13 (b), Q14 (a), Q15 (a),
and Q16, added here. Each is **CLA's proposal, adopted under auto gate**
(runner run 1796391760108), not the operator's own word; how that met the
order's R1 is §8.1.

## 1. The retire's sentence (H2 restated), and the decode sites

### 1.1 The sentence

> **A tombstone is retired, and its own cells' spilled values released,
> only when its deleter is not in flight and is resolved for every reader
> (PU2), re-verified under the page's exclusive hold as the tombstone that
> deleter stamped (PU12), the slot retired before any value is released
> (PU6). Then no view of the census's §2.1 loses a row or a value it is
> entitled to.**

`[derived]`, by the census's classes of view (§2.1 there; S0 but V9, V10,
V16, V20, V23 which the census marks C):

| class | views | why the sentence holds |
|---|---|---|
| registered with the horizon | V1 to V6, V8 to V14, V19 | `ResolvedForEveryReader(d)` is `commit_lsn(d) <= min(HorizonLsn, PendingCommitBound)`, the bound read after the lookup (`src/txn/manager.cpp:849-871`, C); the horizon's term is every active transaction's view and every held lease (`:675-691`, C), and a mint lowers its core's slot before it reads the ceiling (`:111-125`, C). A registered view that cannot see `d` holds the gate false |
| latest state under the page's hold | V15, V18 (D12) | reads the header, or resolves under the hold: a retire needs that page exclusive, and the release follows the retire (PU6), so neither has happened while the hold stands |
| latest state, resolved after the hold | V15's unique check (D7); D4, D5, D6 | lemma L1 (§1.2), or the row's own lock held by the reader |
| under a relation `X` | V17 (D8), V21 (D9) | rule RT4: every retirer holds the relation's `IX`, which `X` excludes |
| undo records alone | V16 | reads no slot and no spilled value after its leaf visit (`src/exec/fk_check.cpp:354-378`, C; `ForeignKeyValue` resolves no spill, `:53-59`, C); a recycled record is refused by the walk's key comparison (`src/txn/visibility.cpp:24-29`, C) |
| no view, asks the gate itself | V20 (D10), V22 (D11) | rule RD1 (§1.4) |
| a retirer | V23 to V26 | each judges by the same gate |
| no view over a user row | V7, V27, V28 | nothing to lose |

V4's wire sink (`WireResultSink::AtSliceBoundary`) is still U, as in the
census: the check is to read that it keeps the run and its lease across
the boundary.

### 1.2 Lemma L1 - a version found live inside a registered statement

> **L1.** Let a statement run under a transaction or a lease registered
> with the horizon, its registered snapshot minted before time `t`, and
> let it classify a version of a row **live at latest state** at `t`
> (`CheckVisibility` answers `kLive`, or the row's writer is visible and
> the slot not delete-marked). Then no spilled value that version names is
> released before the statement ends.

`[derived]` Proof.

1. The releasers of a committed version's value **in a cell a statement
   can decode** are the retires alone: rollback and loser undo release
   only what their own transaction appended, which a carried cell never
   is, and a superseded value is not released at all
   (`docs/spec/heap-and-tuple.md:137`, `:142`, C; KG-117). The third
   releaser, `CleanDroppedCells`, releases a dropped column's values on a
   head whose writer is resolved (`src/exec/clean_dropped.cpp:76`,
   `:104-105`, C); a dropped cell is never decoded
   (`src/exec/row_codec.cpp:1198-1202`, C) and is no index's key
   (`docs/spec/alter.md:395`, C), so no decode of §1.1 meets it.
2. A retire releases a tombstone's own cells, and needs
   `ResolvedForEveryReader(d)` for the deleter `d` that stamped it (RT1).
3. The version was live at `t`, so the slot carried no delete-mark at `t`
   by a writer the check could see, and `kLive` excludes one in flight
   (`include/kds/txn/visibility.hpp:220-223`, C). Whatever delete-marks
   the row therefore writes its mark after `t` and appends its commit
   record after `t`, at an LSN above every LSN that existed at `t`, hence
   above the statement's `snapshot_lsn`, which was read from the ceiling
   before `t` (`src/txn/manager.cpp:95`, C).
4. The statement's snapshot is a term of the horizon until the statement
   ends, so `HorizonLsn <= snapshot_lsn < commit_lsn(d)` and the gate's
   last step answers false (`:869-871`, C). Its two floor steps
   (`:848-850`) cannot answer true either: `Reclaim` pins the floor at
   the lowest id whose commit is above `min(HorizonLsn,
   PendingCommitBound)` and never raises it past that id
   (`src/txn/instance_visibility.cpp:391-405`, `:430-434`, C).
5. An `UPDATE` between `t` and the delete changes nothing: its new
   version carries the cells it does not assign, the tombstone's own
   cells include them, and step 3 applies to the deleter whatever it
   deleted. ∎

**What L1 needs of the caller**: one statement, one registered snapshot,
not re-minted between the classify and the decode. A `READ COMMITTED`
transaction re-mints at a statement boundary only, and BH's row 5 fix
keeps a resumed park from re-minting above its walk (census V10, C).

**L1 does not cover a version that was a tombstone at the copy**: its
deleter may have committed below every snapshot now held. That is D10's
and D11's case (§1.4).

### 1.3 A1 to A4, each closed

| | site | closed by | change owed |
|---|---|---|---|
| A1 | D9, the fenced backfill | RT4 and Q15 (a): the build's relation `X` excludes the driver's `IX`, asked without waiting (`CD:12025-12028`, C, the heap release's own ask), and a writer's `IX`, held for its transaction (`CD:10382-10384`, C) | none at the site; the rule is the retire's |
| A2 | D10, D11 | rule RD1 (§1.4) | `IndexStagedRow` |
| A3 | D7, `CheckUniqueKey` | **L1**: its caller mints the check view inside a write's scope (`CD:18937-18940`, C), whose transaction is in `live_` with its view from `Begin` (`src/txn/manager.cpp:150`, `:164-172`, C; census V1, V9); the row it decodes it classified `kLive` (`src/exec/index_maintain.cpp:473-476`, C). The build's caller reads under `X` with `ReadView::Everything()` (`src/exec/index_ddl.cpp:113`, C), which is A1's case | **none**; the census's estimate ("rare") is replaced by "cannot pass the gate" |
| A4 | D8, assertion and transition builds | RT4, as A1. The census's reading that "a live row cannot become retirable under `X`" is now written: under `X` no retirer holds `IX`, so no retire runs at all | none at the site; `docs/spec/assertion.md` and `transition.md` gain the sentence at S6 |

### 1.4 RD1 - a released value under the index build and the index purge

`IndexStagedRow` decodes a staged copy after its leaf is dropped. It
already answers two cases of a value released under the copy: a
delete-marked head whose deleter is resolved owes nothing, online
(`src/exec/index_ddl.cpp:354-367`, C), and a head writer in flight at the
copy whose rollback released its spills is read again (`:342-349`,
`:447-456`, C). What it refuses: a head staged **live** whose row was then
deleted, resolved, retired and released, and an **older** version whose
decode fails for the same reason (`:362-363`, `:411-415`, C).

> **RD1** `[design]`. Online, a decode that answers `NotFound` is
> answered by `ReadRowAgain`: a row that is gone owes nothing; a row that
> differs from the copy is indexed as it now stands; a row exactly as
> copied keeps the failure. The fenced build is unchanged (A1).

`[derived]` Sound because, by L1's step 1, a committed version's value is
released only by the retire of its row's tombstone, after which the slot
is keyless and `ReadRowAgain` finds no row (`:449`, C, "gone: nothing to
index") or the key's next row, which is owed its own entries. A row found
exactly as copied was neither retired nor rolled back, so its dead value
is the row's own damage and the refusal stands, as today (`:451-455`, C).
The loop is bounded by `storage::kMaxDescentRestarts` as today.

RD1 over-keeps and never under-keeps: an entry appended for a version
that was retired a moment later is a surplus entry, which every reader of
an index subtracts by the row's re-check (census B1, B4, S0).

**With a driver the window is continuous, not new**: it exists today
against `PURGE FROM` under `IS` (`docs/spec/heap-and-tuple.md:318`, C,
"a later one runs beside its backfill").

## 2. Q2 - who retires a tombstone nobody names again

### 2.1 The rules every retirer keeps

| | rule | from |
|---|---|---|
| RT1 | **Judge.** The slot is delete-marked, its deleter is not in flight, and `ResolvedForEveryReader(deleter)` holds | PU2, PU3; `src/exec/heap_release.cpp:111-118` (C) |
| RT2 | **Verify under the page's exclusive hold.** Still delete-marked, and `trx_id` still the judged deleter; otherwise skipped | PU12; `src/exec/purge_key.cpp:34-38` (C) |
| RT3 | **Retire first, release second.** The spill references are read off the held page before anything is written; `RetireSlot` and `SLOT_RETIRE` (8) at `kNoTxnId` under the hold; each value released after the hold with `VARHEAP_RELEASE` (28) at `kNoTxnId` | PU6; `purge_key.cpp:56-71` (C) |
| RT4 | **The relation's `IX`.** The driver asks it without waiting and holds it for one bounded step; a writer that retires does so under its transaction's own | Q15 (a); `CD:12022-12032` (C) |
| RT5 | **Nothing else is written**: no undo record, no trail entry, no assertion departure, no index or Cabin write | PU11 (`heap-and-tuple.md:326`, C) |
| RT6 | **The write path retires at an `INSERT`'s full leaf, and nowhere else**: before `CompactLeafAndInsert`, the resolved tombstones of that one leaf. A `DELETE`'s and an `UPDATE`'s walk retire nothing | R3; `src/storage/btree/btree.cpp:1153-1163` (C) |

### 2.2 The three shapes against R3 and R4

- **C2c is not taken** (census F5, C there): the recycler reads no record
  and forgets its chain at a restart.
- **C2a, the driver** `[design]`. A `DELETE` notes its relation for the
  driver, as a heap's does today (`heap_space().NoteDead`,
  `CD:21909-21911`, C): a note in memory, no page write and no log
  record, so **R3 holds** - a `DELETE` writes what it writes today. The
  driver is the heap release's shape: one bounded step a tick in core 0's
  `system` group, the relation's `IX` asked without waiting
  (`StepHeapRelease`, `CD:12015-12042`, C), each tombstone judged shared
  and retired under the page's exclusive hold. The census's §6 queue of
  `(leaf, key)` is the hint that keeps a step from walking a relation's
  every leaf; a note lost at a restart costs a tombstone its retire until
  a write or a whole pass reaches its leaf, never a wrong answer.
- **C2b, the driver and the write path** `[design]`, **CLA's proposal**.
  RT6 is narrower than R3 by choice: the order's "a write that holds a
  leaf exclusive" includes a `DELETE`'s walk, which R3 forbids, and an
  `UPDATE`'s, which R3 admits and RT6 leaves out because an `UPDATE`
  places nothing and gains nothing from the room. A key `UPDATE` is a
  deleting statement whose insert may meet a full leaf at its new key;
  the retire there is not of its own tombstone, which RT1 refuses while
  its deleter is in flight. An `INSERT` meeting a full leaf already scans it for a
  retired slot before it splits (`btree.cpp:1153-1163`, C;
  `heap-and-tuple.md:320`, C); the same scan judges each delete-marked
  slot by RT1 and retires it under the hold the insert has, and the leaf
  is compacted in place of a split. A relation that deletes nothing has no
  delete-marked slot, so the scan calls the gate for none (H4's first
  clause, by reading; its measurement is S3's).

**R4, restated** `[design]` (Q15 (a)): *the retire queues no write and no
read and waits for no lock. The driver asks the relation's `IX` without
waiting and holds it for one bounded step, so a DDL asking the relation's
`X` while a step runs waits for that step; no other statement waits behind
it. It holds one page exclusive at a time, as any writer does, and yields
on slices.* The write path's retire holds nothing its statement did not
already hold.

**What the write path's release costs** `[derived]`: RT3 releases after
the hold, and an inserting statement keeps its leaf until its row is
logged (`CD:11693-11697`, C). So the values are released after the
insert's log record, inside the statement, and a failure there leaves the
row placed and the values leaked - BH-R7's gap, as `PURGE` has it today
(`purge_key.cpp:72-81`, C). S3 may hand the references to the driver
instead; either satisfies RT3.

### 2.3 What the retire meets that `PURGE` did not

- **A tombstone a rollback restored** (N-3): §3.5.
- **A slot rewritten over a tombstone** (C1b): RT2's two fields tell it
  apart. A row placed over the tombstone is not delete-marked; a delete of
  that row stamps another deleter, and ids are never reissued (census
  §3.3, S0).
- **A declared-Keystone heap's tombstone**: retired by the release, as a
  hidden-Keystone heap's is (`heap_release.cpp:76-78`, C, flips), and its
  Keystone index entry is then owed nothing (`index_ddl.cpp:1136-1141`, C,
  `keeps_tombstone` goes). §4.

## 3. Q1 - a named `INSERT` meeting a tombstone, on a btree

### 3.1 The state a slot carries, and the invariant

A slot's version state is four fields: writer `w`, undo link `u`, delete
flag `d`, bytes `B` (`src/storage/heap/heap_page.cpp:262-343`, C).

> **INV.** Every undo record restores the whole state its write replaced.

| record | forward write | restores |
|---|---|---|
| `kOverwrite` (1) | `(w, u, 0, B) -> (T, r, 0, B')` | `w, u, B` from the record; the flag was 0 and stays |
| `kDeleteMark` (2) | `(w, u, 0, B) -> (T, r, 1, B)` | `w, u`, flag cleared; bytes unchanged |
| `kInsert` (3) | no slot `-> (T, 0, 0, B)` | the slot retired |
| **insert-over** (new, type 5 proposed) | `(D, u, 1, B) -> (T, r, 0, B')` | `D, u, B` from the record, **flag set** |

`[source-read]` The first three rows are today's
(`src/txn/row_compensation.cpp:25-65`, C; `visibility.cpp:31-53`, C).
Nothing today restores a set flag: the walk sets `deleted = false` at
every step back (`visibility.cpp:36`, `:42`, C), the codec refuses an
image on any type but `kOverwrite` (`src/txn/undo_page.cpp:101-104`, C),
and the type whitelist ends at 4 (`include/kds/txn/undo_page.hpp:175-183`,
C). The fourth row is what C1b adds, and Q14 (a) is its encoding: the
header's `prior_trx_id` is the deleter `D`, `prior_undo_ptr` the
tombstone's link `u`, the image the tombstone's bytes `B`.

### 3.2 The rules of an insert over a tombstone

| | rule | closes |
|---|---|---|
| IO-1 | **Admitted only over a tombstone whose deleter is decided, or is the inserting transaction itself**, judged under the leaf's exclusive hold; a deleter in flight is the wait. **Judged at latest state, with no write-conflict check against the deleter**: a named key's doors are latest-state by design (`RepeatableReadWait::kCapable`, `CD:11401`, C), and `CheckWriteConflict` (`src/txn/manager.cpp:197-215`, C) would refuse every `REPEATABLE READ` insert that waited for the delete | the deleter's rollback, which compares the key and not the writer (census §3.3); lemma L2 (§3.4) |
| IO-2 | **The insert-over record is appended under that hold, before either page write**, and the slot is stamped with the record's pointer | R1 (census §5.2), W2; N-3's enumeration |
| IO-3 | **The walk's case for the record sets the payload to the image, `deleted` to true and the writer to `prior_trx_id`** | I-1 |
| IO-4 | **`NamedKeyVerdict` answers "duplicate at once" only for an in-flight head that is live over a committed live row**; an undecided delete, an undecided insert and an undecided insert over a tombstone each wait | I-2, N-1 |
| IO-5 | **A write walk judges an invisible head whose record is an insert-over as it judges the state under that record**: a tombstone the view sees is no row and is passed over; one it does not see is judged as a tombstone is today | W13, N-4 |
| IO-6 | **Forward: `HEAP_DELETE_UNMARK{T, r}` then `HEAP_OVERWRITE{T, r, B'}`. Backward: `HEAP_OVERWRITE{T, u, B}` then `HEAP_DELETE_MARK{D}`** - the loser's id leaves the slot in the last record only | I-3, R5, R6, N-2 |
| IO-7 | **Recovery's arm for the record answers a key found in no leaf as done** | N-3 |
| IO-8 | **The new row appends its own spilled values and carries none of the tombstone's; the tombstone's are released by nobody** | §4.3 item 6 of the census, H7, N-5 |

### 3.3 H3 - every reader of the slot

Let `D` delete `k` and commit at `Ld`; `T` insert `k` over the tombstone
and commit at `Li > Ld`. The chain is: head `(T, r, 0, B')`; record `r`
(insert-over: `D`, `u`, `B`); record `u` (`D`'s `kDeleteMark`: prior
writer `W0`, its link).

**`u` is `D`'s record only in the run that made the delete**
`[source-read]`. A `DELETE` writes the link with an `OverwriteTuple` it
does not log, and `HEAP_DELETE_MARK` carries `{trx_id, slot}` alone
(`CD:21881-21889`, C); its redo stamps the writer and the flag and leaves
the link (`heap_page.cpp:311-314`, C). After a crash that replays the
delete the tombstone's link is the one the slot had before it. That is
harmless, today and under C1b: after a mount every committed writer is
below the floor, so no walk follows a link past `D`. The insert-over
record copies whatever link the tombstone carries, and IO-6 restores
that.

**Snapshot readers** `[derived]`. Every one classifies the header under
the hold it read it under before it hands a cell on (census §5.1, S0; the
step VM's one site and the write walk's, `CD:15951-15970`, C).
`ClassifyFor` (`include/kds/txn/visibility.hpp:64-78`, C):

| the view sees | phase 1 on the head | the walk, with IO-3 | answer |
|---|---|---|---|
| `T` | writer visible, not deleted | - | the new row. Right |
| `D`, not `T` | invisible, `r != 0` (IO-2): the walk | record `r`: bytes `B`, `deleted = true`, writer `D`; `Classify(D visible, deleted)` | **no row**. Right: the key was deleted and not yet placed |
| neither | the walk | record `r` as above; `Classify(D invisible, deleted, u)`: the walk again; record `u`, `kDeleteMark`: bytes kept (`B`), `deleted = false`, writer `W0` (`visibility.cpp:38-43`, C) | the row before the delete, if `W0` is visible; further back otherwise, as today |

Without IO-2 the second and third views would read "no version" from
`undo_ptr == 0` (R1): right for the second by accident and **wrong for
the third**, which loses a row it is entitled to. Without IO-3 the second
view reads the deleted row as live (I-1). `[quiet-wrong]` each.

`T` not yet decided is the same table with "sees `T`" true for `T` alone.

**Latest-state checks** `[source-read]`. `CheckVisibility` reads the
writer and the flag (`visibility.hpp:220-223`, C): `T` in flight is
`kBusy`, `T` committed is `kLive`. Nothing changes.

- **The foreign key forward check's busy witness** (I-4, R3): a child
  naming `k` asks `S(k)` before its descent (`CD:8243-8247`, C), and `T`
  holds `X(k)` from its borrow to its decide (`CD:11400-11403`, C), so
  the `S` is refused and the child waits. The witness line
  (`CD:8270-8271`, C) is reached only under a granted `S`, which `T`'s `X`
  excludes. With no lock table the line is not reached at all (`:8268`).
  **Closed with no change**, on IO-1's premise that an insert over a
  tombstone holds `X(k)`: `docs/spec/txn.md:1130-1132` (C) already rules
  "a write that may ... re-bind its key asks `X`".
- **The reverse check's moved-row walk** (W11, R4): a child row placed
  over a tombstone by an undecided writer has an undo link and is
  collected (`src/exec/fk_check.cpp:48-51`, `:322-328`, C). With IO-3 the
  walk reaches the tombstone under a deleter the check view sees and
  answers no version: the row referenced nothing before its writer
  (`:364-372`, C). Without IO-3 it reads the tombstone's bytes as a live
  earlier version and waits where none is owed - a false wait, as the
  census said.

**Writers** `[source-read]`, `[derived]`.

- **A third `INSERT` of `k`** (I-2, N-1). Today's verdict on a refused
  borrow: an in-flight head is "not yet a duplicate" only when its chain
  ends at no version (`CD:10571-10580`, `:10613-10617`, C). The ground is
  K1: a committed row under an undecided update or delete is bound
  whichever way the writer decides. With K1 lifted the key's end state is:

  | the in-flight writer's work on `k` | it commits | it rolls back | owed |
  |---|---|---|---|
  | an insert, with or without updates of its own row | bound | free | wait (today) |
  | an insert over a committed tombstone | bound | free: the tombstone is back | **wait** (I-2) |
  | a delete of a committed live row, then an insert over its own tombstone | bound | bound: the first row is back | wait, then refused: the head's chain is not told apart from the row above without reading two records |
  | an update of a committed live row | bound | bound | duplicate at once (today) |
  | a delete of a committed live row | **free** | bound | **wait** (N-1; today: duplicate) |
  | a delete of its own insert | free | free | wait |

  IO-4 is the table's rule: duplicate at once for a live head over a
  committed live row with nothing but updates between; a wait otherwise.
  The walk reads the record's type where it follows a link, and the
  head's flag. The third row waits where a refusal would also be right; a
  wait that ends in the refusal is no wrong answer. A wait registered in the lock table draws its
  wait-for edge as any does; a cycle is refused naming deadlock
  (`txn.md:1000-1003`, C).
- **A write walk** (W13, N-4). `docs/spec/txn.md:1083-1088` (C): a row
  whose current writer the view cannot see "is judged on the page's
  version first: a match goes to the table, which waits on or refuses that
  writer". A plain undecided insert never reaches that sentence - phase 1
  answers `kNoVersion` and `Judge` returns (`CD:15969-15970`, C). An
  insert over a tombstone has a link, so phase 1 answers
  `kNeedsUndoWalk`, the head is tested, and a match goes to `Claim`, which
  waits on `T` or refuses `T`'s commit as newer than the view
  (`CD:16049-16093`, C). So the same insert is passed over or waited for
  by whether a tombstone lay under it. IO-5 restores one rule: the walk
  reads the head's record, and where it is an insert-over it judges the
  state under it - `(D, u, 1, B)` - as it would have judged the tombstone
  had `T` not come. `D` visible: no row, passed over, as an invisible
  insert is. `D` invisible: today's tombstone, whose bytes are tested and
  whose match is refused first-updater-wins or waited for. `Claim`'s
  guard against writing a version reached through undo stands
  (`CD:16068-16077`, C). **Without IO-5 nothing is written wrongly**: the
  cost is a wait or a retryable refusal where a skip is owed.
- **An `UPDATE` or a `DELETE` of the new row after `T` commits**: its
  record's `prior_trx_id` is `T` and its link `r`; INV carries on.
- **`ON CONFLICT`** (census §4.3 item 5): a tombstone is not a conflict
  once the key is free; its doors change with IO-4, together.

**Readers that do not classify** `[source-read]`.

- **The index backfill and what judges an entry owed** (W4): the walk
  indexes every non-empty image while the superseding writer is not
  trusted (`src/exec/index_ddl.cpp:394-420`, C). At the insert-over
  record it indexes the tombstone's bytes - a version a reader older than
  `D` may still reach - and goes on with `D` as the superseder. A
  superset, never a subset. Its decode needs the tombstone's values, which
  IO-8 never releases while the record can be reached.
- **Carriers** (W14), **the retires** (W15), **the sim's integrity
  check**: as the census said, unchanged; a stamped link keeps the sim's
  check true.

### 3.4 The rollback, live and across a crash (I-3, N-2)

`[source-read]` What exists: `ClearDeleteMark(slot, w, u)` stamps writer
and link and clears the flag, logged `HEAP_DELETE_UNMARK` (23);
`OverwriteTuple(slot, B, w, u)` stamps writer, link and bytes and moves no
flag, logged `HEAP_OVERWRITE` (6); `DeleteMark(slot, w)` stamps the writer
and sets the flag and leaves the link, logged `HEAP_DELETE_MARK` (7)
(`heap_page.cpp:262-343`, C; `src/wal/redo.cpp:144-172`, C). Each applier
is idempotent (`redo.cpp:154-158`, `:167-171`, C). The log is one stream,
so what is durable is a prefix.

**Lemma L2 - no two losers share a slot's chain** `[derived]`.
`RecoveryUndo::RollBack` undoes losers in id order on the premise that
they do not interact (`recovery_undo.cpp:305-310`, C). Under C1b `D`'s
`kDeleteMark` and `T`'s insert-over record name one key. Were both
losers, `D`'s undo would find the slot stamped `T` and count itself done,
and `T`'s would restore a tombstone no committed writer stamped - a
delete that never committed, with no error. It cannot happen: by IO-1 `T`
writes only after `D` is decided, and `D`'s decision - its commit record,
or its compensations and `TXN_ABORT` (`manager.cpp:556-573`, C) - is
appended before `T`'s first record. The log is one stream, so any durable
prefix that holds a record of `T`'s holds `D`'s outcome. The tables below
assume it. (Where `D` is `T` itself there is one loser.)

**The records' kinds.** A row record and an undo write may be logged
packed (`row_compensation.cpp:15-18`, C): `HEAP_OVERWRITE` is kind 6 or
39 and `UNDO_WRITE` 14 or 41, each rebuilt byte for byte at redo
(`docs/spec/wal.md`, kinds 38 to 41). The mark and the unmark, 7 and 23,
have no packed form, and their appliers carry no page-type test
(`redo.cpp:148-172`, C); only `HEAP_INSERT` is refused on a leaf
(`:112-115`, C), and a btree `DELETE`'s rollback already logs the unmark
against a leaf (`manager.cpp:526-528`, C).

**Forward, two records** `[derived]`. Under one exclusive hold (IO-2):
the insert-over record's `UNDO_WRITE`, then `HEAP_DELETE_UNMARK{T, r}`,
then `HEAP_OVERWRITE{T, r, B'}`. A crash leaves one of four prefixes:

| durable prefix | redo leaves the slot | undo of the loser `T` |
|---|---|---|
| nothing | the tombstone `(D, u, 1, B)` | no record: nothing |
| the undo record | the tombstone | the leaf arm finds `trx_id = D`, not the loser's: done (`recovery_undo.cpp:202-206`, C). Right |
| + the unmark | `(T, r, 0, B)` | the loser's version: the compensation below. Right |
| + the overwrite | `(T, r, 0, B')` | the same |

No reader sees the third row's state: in the process it is under the
hold, and recovery ends before service (`txn.md` §8). R6 is closed by the
unmark being its own record.

**Backward, two records, in this order** `[derived]`, IO-6:

1. `OverwriteTuple(slot, B, T, u)`, logged `HEAP_OVERWRITE{T, u, B}`: the
   tombstone's bytes and link, **the loser still the writer**;
2. `DeleteMark(slot, D)`, logged `HEAP_DELETE_MARK{D}`: the deleter and
   the flag.

| durable prefix of the two | redo leaves | the next undo pass |
|---|---|---|
| neither | `(T, r, 0, B')` | the loser's version: both steps. Right |
| the first | `(T, u, 0, B)` | **still the loser's version**: both steps again, to the same state. Right |
| both | `(D, u, 1, B)` | not the loser's: done. Right |

**The other order is wrong** `[quiet-wrong]` (N-2): `OverwriteTuple(slot,
B, D, u)` then `DeleteMark(slot, D)` leaves, after the first record alone,
`(D, u, 0, B)` - the deleted row, live, stamped with a committed writer -
and the next pass reads "not the loser's version" and counts it done. The
census's §4.3 item 7 named that order; it is corrected here.

**Chains of one transaction** `[derived]`. `T` deletes `k` and inserts it
again: the insert-over's `prior_trx_id` is `T` itself and its link `T`'s
own `kDeleteMark` record. Undo runs newest first
(`recovery_undo.cpp:270-289`, C; `manager.cpp:556-563`, C): the
insert-over's compensation leaves `(T, u_del, 1, B)`, still the loser's,
and the delete's compensation clears the mark. By INV the composition
restores the state before `T`, for any sequence of `T`'s writes on `k`.

**The live rollback** `[design]`: a trail action beside the three that
exist, carrying the image, the deleter and the link
(`include/kds/txn/manager.hpp:117-134`, C, has the fields), and a
primitive that makes the two writes of IO-6. W6, W7, W8, W9 and the
codec's image rule change with it, as the census listed.

### 3.5 N-3 - a restored tombstone and the retire

`[source-read]` `Abort` compensates, appends `TXN_ABORT`, then leaves the
in-flight table and releases its locks (`manager.cpp:556-595`, C). A
retire takes no row unit (BH-R4). After `T`'s compensation the slot is
`(D, u, 1, B)` with `D` long decided, so RT1 and RT2 pass for it at once
if `D` is resolved for every reader. On another core the retire's
`SLOT_RETIRE` can therefore enter the log between `T`'s last compensation
record and `T`'s `TXN_ABORT`. A crash that keeps the first and loses the
second makes `T` a loser whose insert-over record names a key that redo
has retired; the leaf arm finds it in no leaf and answers `Corruption`
(`recovery_undo.cpp:213-223`, C), refusing the mount.

`[derived]` **IO-7 is sound on a btree** because a key named by an
insert-over record is absent from every leaf only if its slot was retired,
and a slot is retired only as a tombstone under RT1 and RT2. While `T`'s
version is the head the slot is not delete-marked, or (the fourth row of
§3.1 read backwards) is `T`'s own tombstone with `T` in flight, which RT1
refuses. So a retire implies the tombstone `D` stamped was back, which
implies `T`'s compensation had run and is in the log before the retire's
record. Nothing is left to undo. A key present under another writer is
already answered done (`:202-206`).

**The alternative, not taken** `[design]`: the retirer asks the key's `X`
without waiting, which `T` holds until after its abort record
(`txn.md:1121-1122`, C, names a retire among `X`'s claims). It closes N-3 with
no recovery rule and fences the index purge's row `U` as well; it costs a
lock-table ask a retired tombstone, and BH-R4's reason for taking none
(`workorder-bh-purge-key.md:802-819`, C) is unchanged. Named for S3's
review; IO-7 is the proposal.

### 3.6 Q1's two shapes compared

| | C1a, wait for the horizon | C1b, the slot's next version |
|---|---|---|
| a reader between the delete and the insert | never arises: the insert waits for it | "no row", by IO-2 and IO-3 |
| one idle older snapshot | refuses every reuse of every key deleted after it, retryably, at a bound (KG-060's first clause, moved onto ordinary inserts) | no wait |
| a key the transaction itself deleted | **never admitted**: the transaction's own delete is resolved for no reader while it lives | admitted (§3.4, chains) |
| a key deleted after the inserting `REPEATABLE READ` transaction's snapshot | **never admitted in that transaction**: its own registered view holds the gate false | admitted (IO-1: latest state) |
| new format | none | one undo record type (Q14 (a)); no log record kind, no superblock move |
| sites changed | the named insert's doors, a wait | §3.2's eight rules, the census's §4.3 |
| space | the tombstone's values released by its retire | the tombstone's values stay (IO-8, KG-117's class) |
| what a wrong build costs | a refusal | a wrong row `[quiet-wrong]`: IO-2, IO-3, IO-6 |

`[design]` **CLA's proposal is (b) on a btree**: H3 holds by reading under
IO-1 to IO-8, C1a cannot serve the third row, and the order's fourth
change (a key `UPDATE`) leans on that row for a swap. **C1b is total**:
it is right for every decided tombstone, resolved for every reader or
not, so S2 may build it alone and S3 add "retire first where RT1 holds,
then place as a plain insert" (the order's §2.1 second case), which is a
matter of space and not of correctness.

**A hashed key's home** is unchanged: a home a deleted row keeps costs the
row its place and it is issued an id (`CD:11465-11467`, C). The retire
frees the home later.

### 3.7 The tombstone's spilled values (N-5, H7 for C1b)

`[source-read]` The var-heap's rule: a value is released only once the
newest version naming it is reclaimed, and "a value whose version merely
died - superseded or deleted - is not released; its bytes stay"
(`heap-and-tuple.md:137`, `:142`, C). KG-117 records the consequence: a
value an `UPDATE` re-assigns is never released, and the deferred-release
drain is unbuilt. No sweep reclaims a user relation's values at mount:
the mount sweep walks `kVarHeapCatalogRelations` alone
(`src/exec/varheap_sweep.cpp:75-82`, C).

`[derived]` Under C1b the tombstone is overwritten, not retired. Its
values are named by the insert-over record's image alone: superseded
values, exactly as an `UPDATE` assigning every spilled column leaves
them. IO-8 releases none, so:

- **H7 holds for C1b by construction**: no value is released, so none is
  read released; the index backfill's decode of the image (§3.3) and the
  insert's rollback, which puts the image back, both find their values.
- **The debt is space**, in KG-117's class: one tombstone's spilled
  values a rebind made while some reader could not yet see the delete.
  "Retire first" (§3.6) incurs none.

`[design]` S2 widens KG-117 to name the insert over a tombstone and counts
the values so left. Releasing them is the deferred-release drain's, with
the rule the spec already gives it; it is not built here.

## 4. Q12 - a deleted key named again on a heap whose Keystone is declared

`[source-read]` A heap places by space, and its duplicate is asked of the
Keystone index (`CD:11356-11368`, C); `LocateRow` takes the first rowid
whose slot carries the key (census B8, H-1, S0).

| | shape | what the reading finds |
|---|---|---|
| (a) | the insert waits until the tombstone's slot is retired | no second row under one key (H-1 does not arise: a retired slot verifies for no key); no new record on a heap page |
| (b) | the new row at the tombstone's rowid, as its next version | the slot's writes are §3's, but **N-3 is not closed**: recovery's heap arm compares the key and not the writer (`recovery_undo.cpp:142-159`, C), a retired heap slot is later freed and reused by another key, and a tolerance for "the slot holds another key" gives up the arm's one identity check (`:147-159`, C) |
| (c) | both rowids under the key, each reader taking the one its view sees | every heap caller of `LocateRow` pays a classify a rowid, and the key's uniqueness becomes that classify's |

`[design]` **CLA's proposal is (a), C1a's shape on this heap only**: a
named `INSERT` meeting a tombstone retires it itself where RT1 holds
(RT2, RT3, under the page's hold) and is then placed by space with its
own Keystone entry; where a reader cannot yet see the delete it polls for
the horizon as `PURGE` does today and is refused `TxnConflict
retryable=1` at the bound. **Two cases are refused at once, not
retryably, since no retry inside the transaction can pass**: a key the
transaction itself deleted, and a key whose deleter committed above the
transaction's own snapshot where a re-run does not re-mint it
(`REPEATABLE READ`: `StartStatement` keeps the view, `manager.cpp:185`,
C) - there the transaction's own registered view is what holds the gate
false. The stale Keystone entry of the retired slot verifies for nothing
and goes with the index purge.

**What (a) costs**: on this heap one idle older snapshot refuses every
reuse of a key deleted after it, a transaction cannot delete and name a
key again, and a `REPEATABLE READ` transaction cannot name a key deleted
after it began. The operator's word of 2026-12-04 lifts K1 for every
relation; on a declared-Keystone heap this order delivers it in C1a's
shape. Named in §10 as a narrowing.

## 5. The key `UPDATE` (K2), on a btree

### 5.1 The rules

`UPDATE t SET <tuple key> = <expr> ... WHERE <tuple key> = <literal>`: the
old key's delete-mark and the new key's insert, in one statement. On a
relation whose key is embedded the tuple key is the key's code, and
KU-10 says what the two clauses are there.

| | rule | closes |
|---|---|---|
| KU-1 | **`X` on both keys**, the old as a `DELETE` asks it, the new as a named `INSERT` does, before either write | `txn.md:1130-1132` |
| KU-2 | **The new key is judged as a named `INSERT`'s is**: range, the mark raised, a live row a duplicate, a tombstone §3's | order §2.3 |
| KU-3 | **The new row is maintained as an insert is**: every index gets its entry and every Cabin its observation, whatever the `SET` names. **Its unique checks pass over the old key's row**, which the statement is moving: the check's `self` is the old key | K-1, K-2 |
| KU-4 | **Every spilled value is appended again for the new row; none is carried from the old** | K-8, H7 |
| KU-5 | **The reverse check runs on the old key**, as a parent `DELETE`'s does, unless the new key equals the old | K-5, Q3 (a) |
| KU-6 | **The assertion departure is reserved before the arrival** | census §3.4 |
| KU-7 | **A Transition judges the row as continuing and the old key as freed**: no initial-state check on the new key; the state column's edge is checked if the `SET` names it; **the state the row leaves its old key in must be a deletable one**, as a `DELETE`'s must | Q4 (a), census §3.4, N-6 |
| KU-8 | **Everything read by the old key before the write is read again by the new** (`RETURNING`, a template's `INTO`) | K-6, R12 |
| KU-9 | **Refused**: a statement that does not name exactly one row by its key whole with `=` (`NotImplemented`, Q11 (a)); a heap (`NotImplemented`, Q13 (b)); `ON CONFLICT DO UPDATE SET <key>` (`NotImplemented`); `keyidentity` (`Unsupported`, as today, Q16) | K-3, K-4, K-7 |
| KU-10 | **An embedded key's columns update the same way** (order §2.3): the `SET` may name any of them, the new id is the code of the row's key columns after the `SET`, computed as an `INSERT`'s is, and "the key whole with `=`" is every key column compared with `=` | `src/exec/step_compiler.cpp:2734-2741` (C), the second refusal |

### 5.2 K-1 to K-8, each against a rule

- **K-1, K-2** `[source-read]`. Both skips key on a non-empty `previous`:
  `AppendIndexEntry` returns before the append when `is_update` and
  nothing moved (`src/exec/index_maintain.cpp:175`, `:199-211`, C), and
  `NoteCabinWrite` skips a column equal to `previous[at]`
  (`CD:14484-14487`, C). An insert passes `previous = {}`
  (`CD:11629-11634`, C). KU-3 is that call: with no previous, every entry
  is appended and every value observed. The old key's entries and
  observations stay and are subtracted by the row's re-check, as a
  `DELETE`'s are (`CD:21896-21905`, C). **A unique index's check of the
  new row** meets the old key's entry for the same value, and what it
  finds there depends on the order of the statement's writes: checked
  before the delete-mark, the old row is live and committed, `kLive`,
  its key columns equal, and the statement is refused against itself
  (`index_maintain.cpp:465-493`, C). The check skips one tuple key, its
  `self` (`:464`, C); KU-3 makes that the old key, so the answer does not
  rest on the order. A tombstone at the new key holds nothing: its
  deleter is decided and visible to the check, `kAbsent` (`:474`, C).
- **K-3** is Q13: a heap row cannot change its Keystone in place (census
  F9), so the statement is refused on a heap in this order.
- **K-4** `[derived]`. A statement that names one row by `<key> = c` and
  assigns a key `n != c` cannot meet the row it placed: its point write
  is one descent to `c` (`CD:17405-17434`, C), and where that declines
  and the walk takes over, the placed row fails `<key> = c` on every
  version the walk can judge it by: every version at the slot keyed `n`
  carries key `n`, the undo walk refusing a record of another key
  (`visibility.cpp:24-29`, C). `n = c` is no key change and runs as
  today's `UPDATE`. The
  census's `SET id = id + 15 WHERE id IN (10, 25)` names two rows and is
  refused by KU-9. Q11 (b) and (c) are stages of their own.
- **K-5** `[source-read]`. A parent `UPDATE` runs no reverse check
  (census F11; `docs/spec/foreign-keys.md:499-500`, C, "closed by
  contract, not by code"). KU-5 builds the call a `DELETE` makes
  (`CD:21816-21829`, C), under the old key's `X`. A child's own key
  `UPDATE` with its `fk` column unassigned needs no forward check: a
  concurrent `DELETE` of its parent reads the child's old slot or its new
  one at latest state, finds a live or an undecided row naming the
  parent, and is refused or waits (`fk_check.cpp:331-344`, C); through a
  Cabin the new key's observation is KU-3's.
- **K-6** is KU-8.
- **K-7** is refused by KU-9: `written_keys` records the holder's old key
  (census F10, C there).
- **K-8, H7** `[derived]`. The old key's tombstone is retired by RT3,
  which releases its own cells with no referent check
  (`purge_key.cpp:56-71`, C). A value carried into the new key's row
  would be released under a live row. KU-4 makes the two rows share no
  value, so the release rule's "newest version naming it" is the
  tombstone for every value the tombstone names. The cost: a key `UPDATE`
  appends every spilled value of the row again.

### 5.3 The three declared checks

- **Foreign keys** `[derived]`. With K1 and K2 lifted, F1's sentence
  (`foreign-keys.md:15-24`, C) is restated: *a stored reference names at
  most one committed parent in any snapshot.* A parent `P` at key `k` is
  deleted only with no live child naming `k` (the reverse check under
  `X(k)`), at commit `Lp`. A row placed at `k` later commits at `L2 >
  Lp`. A snapshot below `Lp` reads the old parent and its children
  (C1b's chain, or RT1's gate); one in `[Lp, L2)` reads no parent and no
  child that named it, each such child having gone at or below `Lp`; one
  at or above `L2` reads the new parent and the children placed under it.
  A child placed while `T` holds `X(k)` waits and judges by `T`'s outcome
  (§3.3). No snapshot pairs a child of one parent with the other.
- **Assertions** `[source-read]`. A departure is check-free and an
  arrival is checked (census §3.4, S0; `CD:21831-21846`, C). Departure
  first (KU-6) makes the arrival's check see the group less the row, so a
  full group does not refuse a statement that leaves its count unchanged.
- **Transitions** `[derived]`. §6.

### 5.4 H6 and the cost, read

Nothing is measured. By reading, the statement is a `DELETE`'s writes and
an `INSERT`'s, plus KU-4's appends. H6 is S5's A/B.

## 6. Q4 - a relation carrying a Transition `[quiet-wrong]`

`[source-read]` The Transition's induction (`docs/spec/transition.md:37-55`,
C): every `INSERT` writes an initial state and every `UPDATE` follows an
edge, so every committed value a row holds lies on a walk from an initial
state. Its "one way out" is restarting a row's history under its old
identity, closed today by three facts, the second and third of which are
K1 and `PURGE`'s refusal; "a key on a governed relation is therefore
bound for life".

`[derived]` What each option keeps:

| | per row | per key |
|---|---|---|
| (a) a deleted key is free and a key updates | the induction holds: a row is what one `INSERT` placed, until its `DELETE`; a row placed at a freed key starts at an initial state because it is an insert; a key `UPDATE` continues the row (KU-7) | **"bound for life" is given up**: a key's values over time are a walk, a departure from a deletable state - by a `DELETE` or by a key `UPDATE` (KU-7) - then a new walk. Where `ON DELETE FROM` is omitted every state is deletable, and a key at `CHECKED` can be freed and placed again at `NEW` |
| (b) a deleted key is free, a key `UPDATE` refused | as (a) | as (a) |
| (c) neither | holds | holds, and every tombstone of the relation is kept for its life: the retire skips the relation, a deleted key named again is refused as today |

**N-6, the review's finding** `[quiet-wrong]`. The draft's KU-7 judged a
key `UPDATE` "as an update: no deletable check". Then `UPDATE t SET id =
99 WHERE id = 5` on a row at `FINALIZED`, under `ON DELETE FROM ('NEW',
'CANCELLED')`, frees key 5 from a state no delete may leave it in, and
`INSERT (5, 'NEW')` restarts it: the per-key sentence below would be
false with no error. The census's §3.4 objected to the initial-state
check, which stays off; the deletable check is a different one and is now
on (KU-7).

`[design]` **CLA's proposal is (a)**, with what it costs said in the
contract: *a Transition governs a row, not a key; a key is freed only
from a deletable state, whether its row is deleted or moved to another
key, so `ON DELETE FROM` is what bounds a restart.* The price of KU-7's
check: on a relation that declares `ON DELETE FROM`, a row in a state
outside it cannot change its key. `transition.md` §2's three facts and §5
are rewritten at S4 and S5 (R10). It is still `[quiet-wrong]` for an
application that reads "key `k` once `FINALIZED` is never `NEW` again"
off today's contract: under (a) that holds only where `FINALIZED` is not
a deletable state.

## 7. Contract sentences S1 restates, for S6 to land

- **`docs/spec/txn.md:764-767`** (the two exemptions), restated: *Two
  kinds of view are not registered. A check view (`MintCheckView`) reads
  a slot at latest state under the page's hold; what it resolves after
  that hold is a version it found live inside a statement whose own
  snapshot is registered (L1), or it reads under a relation `X`, which
  excludes every retirer. The foreign key reverse check's moved-row walk
  reads a superseded version through undo records alone, no slot and no
  spilled value, and a recycled record is refused by the walk's key
  comparison (`txn.md` §3.7). Every statement snapshot, a lease-less copy
  included, is nested in a registered holder; no exemption rests on a
  synchronous span.*
- **`docs/spec/txn.md` §3.6** ("the only writer that ever leaves
  `undo_ptr == 0` is an insert"): still true; what changes is its
  converse - an insert over a tombstone leaves a link.
- **`docs/spec/txn.md` §5**, "Which version selects a row": gains IO-5.
- **`docs/spec/heap-and-tuple.md` §4.1c's horizon obligation**: §1.1's
  sentence.
- **`docs/spec/foreign-keys.md` F1 and `:499-500`**: §5.3's sentence and
  KU-5.
- **Order R4**: §2.2's restatement.

## 8. Marks

### 8.1 How the order's R1 was met

R1 reads "auto gate adopts none (Q1, Q2, Q4)". The run's word (runner run
1796391760108, the operator's standing word for the run) reads: where the
order reserves a decision for the operator - "an unmarked operator item,
a quiet-wrong decision" - "do not ask: adopt CLA's proposal ... record it
... and continue". The two cannot both be followed. **The run's word is
followed**: it is the operator's, it is later than the order, and it
names the case; `docs/rules/rule-workflow-mode.md:190-208` (C) is the
standing rule it applies - a decision the loop had to make is made,
stated with what it passed over, and marked as made without the
operator. R1's first sentence stands: S0 and S1 landed no build
input.

**What that leaves for the operator to know**: S2 and every stage after
it open on marks that are CLA's proposals, none the operator's own word,
three of them `[quiet-wrong]` by the order's own tag (Q1, Q2, Q4) and
three more by the census's (Q11, Q12, Q14). Each is reversible until the
stage that builds it lands; the stage's row below says which.

### 8.2 The marks

Each: **CLA's proposal, adopted under auto gate (runner run
1796391760108)**.

| | adopted | ground | first built at |
|---|---|---|---|
| Q1 `[quiet-wrong]` | (b), C1b, on a btree, under IO-1 to IO-8 | §3 | S2 |
| Q2 `[quiet-wrong]` | (b), the driver and an `INSERT`'s full leaf, under RT1 to RT6 | §2 | S3 |
| Q3 | (a), refused as a parent `DELETE` is | §5.2 K-5 | S5 |
| Q4 `[quiet-wrong]` | (a); a key `UPDATE` continues its row and frees its old key only from a deletable state (KU-7) | §6 | S2 (a freed key), S5 (a key `UPDATE`) |
| Q11 `[quiet-wrong]` | (a), one row by its key whole with `=` | §5.2 K-4 | S5 |
| Q12 `[quiet-wrong]` | (a), C1a's shape on a declared-Keystone heap | §4 | S2 |
| Q13 | (b), refused on a heap | census F9 | S5 |
| Q14 `[quiet-wrong]` | (a), a new undo record type | §3.1; census §9 | S2 |
| Q15 | (a), `IX` without waiting; R4 restated | §1.3, §2.2 | S3 |
| Q16, **added at S1** | `SET keyidentity` on a hidden Keystone stays refused `Unsupported`: the id is the engine's, a key over it already updates, and the operator's word names the primary key | (a) refused; (b) admitted as a declared key is | S5 |

**Not marked at S1**, each met by the stage named: Q5 (S4), Q6 (nothing
is built), Q7 (its own order), Q8 (each measuring stage, R9), Q9 (S6; the
proposal is the operator's own wording, which auto gate cannot supply),
Q10 (R7 stands as built, census B29).

## 9. The cells, each failing without its rule

Named for S2 to S5; none exists and none was run. "RR" and "RC" are the
two isolation levels.

| | cell | fails without | stage |
|---|---|---|---|
| X1 | a reader minted between the delete's commit and the insert reads no row at `k`, at RR and RC | IO-3 (it reads the deleted row) | S2 |
| X2 | a reader minted before the delete reads the old row after the insert commits, at RR | IO-2 (it reads no row) | S2 |
| X3 | X1 and X2 through an index probe, a Cabin serve and the global fold | IO-2, IO-3 at each reader | S2 |
| X4 | the insert rolls back: the slot is the tombstone again - flag, deleter, link, bytes - and X2's reader still reads the old row | IO-6 (the slot is retired, or live) | S2 |
| X5 | sim crash cells cutting the log after each of the forward path's three records and each of the backward path's two; after recovery the slot is the tombstone - flag, deleter and bytes, and the link too where the crash did not also replay the delete (§3.3) | IO-6's order (a live row stamped with the deleter after the backward path's first record) | S2 |
| X6 | a third session naming `k` while the insert over the tombstone is undecided waits; placed at the rollback, refused at the commit | IO-4 (`AlreadyExists` at once) | S2 |
| X7 | a session naming `k` while a `DELETE` of `k` is undecided waits; placed at the commit, refused at the rollback; at RR and RC, the RR session's snapshot older than the delete's commit | IO-4 (N-1); IO-1's latest-state clause (the RR arm is refused by a write-conflict check) | S2 |
| X8 | `DELETE k` then `INSERT k` in one transaction; then its rollback restores the first row | IO-1's own-deleter arm; §3.4's chain | S2 |
| X9 | a child naming `k` while the insert over the tombstone is undecided waits; passes at the commit, refused at the rollback | IO-1 (`X(k)` held) | S2 |
| X10 | an `UPDATE` walk at RR whose view sees the delete passes over an undecided insert over the tombstone with no wait; one whose view does not see the delete and whose `WHERE` matches the old row is refused first-updater-wins, as it is at the bare tombstone | IO-5, both branches | S2 |
| X11 | a parent `DELETE` beside an undecided child placed over a child tombstone that named the parent does not wait | IO-3 at the moved-row walk | S2 |
| X12 | rollback of an insert over a tombstone, the tombstone retired on another core before the abort record, crash: the volume mounts | IO-7 | S2 (the arm), S3 (the retire) |
| X13 | a tombstone with a spilled value, inserted over, the insert rolled back: the restored row's value reads | IO-8 | S2 |
| X14 | a named `INSERT` of a deleted key on a declared-Keystone heap under an older reader is refused retryably; with none it is placed and a lookup of `k` finds the live row; a key the transaction deleted itself, and one deleted after an RR transaction's snapshot, are refused at once and not retryably | Q12 (a); H-1 | S2 |
| X15 | a retire racing the online backfill and `PURGE INDEX` over a row staged live: the build and the purge step end without `NotFound` | RD1 | S3 |
| X16 | a retire racing `CheckUniqueKey`: the delete commits after the check's classify and the driver steps; the value still reads | L1 (it passes today by the gate; the cell pins it) | S3 |
| X17 | a fenced build and an assertion build beside a running driver: the driver's step is refused its `IX` | RT4 | S3 |
| X18 | PU2, PU12, PU6 carried over: `tests/purge_key_rig_test.cpp`'s races re-pointed at the retire | RT1, RT2, RT3 | S3 |
| X19 | a unique index on a column the key `UPDATE` does not assign: a probe on the value finds the row at its new key, and a second row with the value is refused | KU-3 (K-1) | S5 |
| X20 | a Cabin on a child's `fk` column, the child's key updated: a served `WHERE fk = P` finds the row and a `DELETE` of `P` is refused | KU-3 (K-2) | S5 |
| X21 | `SET id = id + 15 WHERE id IN (10, 25)` is refused `NotImplemented` with its byte | KU-9 (K-4) | S5 |
| X22 | a parent's key `UPDATE` under a live child is refused as its `DELETE` is | KU-5 (K-5) | S5 |
| X23 | a key `UPDATE` of a row with a spilled value, the old tombstone retired, crash: the row's value reads | KU-4 (K-8, H7) | S5 |
| X24 | two keys swapped through a third in one transaction | §3.4's chain; C1b | S5 |
| X25 | a key `UPDATE` on a governed relation of a row in a non-initial, deletable state passes; of a row in a non-deletable state it is refused `TRANSITION_VIOLATION`; a key freed by a `DELETE` or by a key `UPDATE` and named again must start at an initial state | KU-7 (N-6); Q4 (a) | S5, S2 |
| X26 | a key `UPDATE` that leaves a full assertion group's count unchanged passes | KU-6 | S5 |
| X27 | a key `UPDATE` of a row holding a unique value is not refused against itself | KU-3's `self` | S5 |
| X28 | a `DELETE` writes no retire; an `INSERT` at a full leaf holding resolved tombstones retires them and compacts the leaf where it would have split | R3, RT6 | S3 |
| X29 | a key `UPDATE` of an embedded key's column: the row is found by its new key columns and by no old one | KU-10 | S5 |

## 10. What is not verified, and what is narrowed

- **No cell was run.** Every step is a reading; §9 is the list that turns
  it into evidence.
- **Rows marked S0** rest on the census: the complete set of slot readers
  (§5.1 there), the classes of view other than V9, V10, V16, V20, V23, and
  the key keepers of its §3.1.
- **U**: `WireResultSink::AtSliceBoundary` (V4). How an embedded key's
  code is computed from a row after a `SET` (KU-10; check:
  `EmbeddedKeyHeld` and the insert's encode, at S5). Whether a refused
  `UPDATE` inside an explicit transaction leaves its earlier writes of
  the statement in place, which decides whether KU-1's two writes may be
  parted by a refusal (check: the statement's take-back, at S5). Whether
  a lock-table ask without waiting is free under a leaf hold in the write
  path's retire is not needed by RT1 to RT6 and was not read.
- **Closed at the review, then re-opened by CLA**: the floor's step of L1
  (`instance_visibility.cpp:391-405`, `:430-434`) and the `HEAP_*`
  appliers on a leaf (`redo.cpp:112-115`, `:148-172`).
- **IO-5's cost**: one undo record read for an invisible head, on the
  path S2 chooses (at `Judge`, or at the claim's refusal). Not measured.
- **Narrowed against the operator's word**: on a declared-Keystone heap
  K1 is lifted in C1a's shape (§4); a key `UPDATE` is built for one row
  named by its key on a btree (Q11 (a), Q13 (b)), and on a governed
  relation only from a deletable state (KU-7); the tombstone's spilled
  values under C1b are not released (IO-8).
- **Nothing proposed moves the superblock**: one undo record type an
  older build refuses on every path that reads it (census §9, C there),
  and no log record kind - the forward and backward paths use kinds 6 or
  39, 7, 23 and 14 or 41, the retire kinds 8 and 28. An older build that mounts a volume
  cleanly shut down after an insert over a tombstone reads the slot's
  head and never its link: after a mount every committed writer is below
  the floor (census §9, S0).
- **The cost of any of it**: nothing is measured. Overhead not measured;
  measured at the milestone's close.

## 11. The plan after S1

| stage | what S1 fixes for it |
|---|---|
| S2 | IO-1 to IO-8 and L2 on a btree; Q12 (a) on a declared-Keystone heap; the doors of the census's §4.3 item 5 changed together; the three stale comments (census §4.2); KG-117 widened; the sim's oracle before its generator (census §7.1); cells X1 to X14, X25's second half |
| S3 | RT1 to RT6, R4 restated, RD1; the declared-Keystone heap's release and its Keystone entry (§2.3); "retire first" at a named `INSERT` (§3.6); X12's retire, X15 to X18, X28; H4's A/B |
| S4 | as the order; `transition.md` §5 per Q4 (a) |
| S5 | KU-1 to KU-10; X19 to X27, X29; H6's A/B |
| S6 | §7's sentences; H5's arm |

The tag groups of the order's §6 stand: no superblock move is proposed.

## 12. The review (2026-12-04, runner run 1796391760108)

`critics-developer`, read-only, on `wf-key-aa-001` at `81041599a` with
this file uncommitted; one pass; verdict **pass with corrections**.

- **Arguments tried against the code and standing**: L1, RD1, IO-2, IO-3,
  IO-6 with N-2, N-3 with IO-7, RT1 to RT6, IO-8.
- **Refuted**: §6 with KU-7 (N-6, `[quiet-wrong]`): a key `UPDATE` with
  no deletable check frees a key from any state. Corrected by putting the
  check on, not by weakening the contract's sentence.
- **Citations**: 87 marked C checked; 85 hold. Corrected: `CD:10384`
  (the relation's `IX` is held for the transaction, not the statement);
  `txn.md:1121-1122`; the registration cited at `Begin`
  (`manager.cpp:150`, `:164-172`) and not at the check view's mint; the
  record kinds, which may be packed. Two internal references corrected.
- **Applied**, each after CLA re-opened its evidence: N-6 and KU-7; the
  unique check's `self` in KU-3 (a key `UPDATE` of a row holding a unique
  value was refused against itself if checked before its delete-mark);
  IO-1's latest-state clause; lemma L2 (two losers on one chain); Q12
  (a)'s second non-retryable case and §3.6's row for it; KU-10 (an
  embedded key's columns, which the draft did not address); the third
  releaser in L1's step 1; the tombstone's unlogged link (§3.3) and X5's
  compare; IO-4's table row for an own tombstone over a committed row;
  the two U items closed from the code; RT6 named narrower than R3 by
  choice; K-4's argument reworded for a view that cannot see its own
  write; cells X27 to X29 and the widened X7, X10, X14, X25; §0's items 5
  to 11 cut to their finding and a pointer.
- **Not applied**, with the reason:
  - *IO-4 reduced to "wait on every in-flight head"*, deleting
    `UndecidedInsert`. It turns an undecided `UPDATE`'s immediate
    duplicate into a wait and then the refusal, against `txn.md:1118-1121`
    (`U` keeps the row's existence whichever way its holder decides); a
    behaviour change the order does not ask. Named for S2's review as a
    simplification with that price.
  - *§1.1's class table cut to its two new rows.* It is the retire's
    sentence against the census's §2.1, which the census's §10.4 item 1
    owes, and S6 lands the spec sentence from it.
  - *§3.6's table cut to three sentences.* It is what Q1's mark rests on,
    and two of its rows (the transaction's own tombstone, the
    `REPEATABLE READ` case) are said nowhere else.
  - *§10's "narrowed" bullet and §11 cut.* The first is the one place
    this order's distance from the operator's word is collected; the
    second is the next sessions' work list, read without the rest.
- **Aspects that do not apply**: no build input changed, so there is no
  suite, no crash or recovery run, no concurrency run and no measurement.
  Conformance was read against the order's S1 row and the census's §10.4
  (items 1 to 5 covered; item 6 covered with the cells added above).
