# VHEAP-AA-001-S1 - the proof: when a superseded value may go, when its page may be used again, and every crash between

Stage S1 of `workorder-vheap-aa-001-superseded-values-given-back.md`, on
`wf-vheap-aa-001` at `78c7da6a1`, whose engine source is `7919c0ccd`'s.
**Documents only: nothing was built, run or measured.** A proof here is a
reading: each step names the line it rests on, and §8 names the cell that
fails if the step is wrong.

"The census" is `vheap-aa-001-s0-census.md`; P, W are its rows; R, Q, H, S are
the order's; "KEY" is `instructions/v3.6.0/key-aa-001-s1-proof.md`. OW, RL, SB,
L, E and Y are this file's. `D:` is `src/server/command_dispatcher.cpp`. A
statement about code is `[source-read]`; a rule is `[design]`; a lemma is
derived from both.

## 0. What S1 found

1. **R1, R2 and R3 hold by reading, under the rules of §2.** H2 holds with two
   stamps, not one (item 3).
2. **W2 cannot be noted where the census put it** `[quiet-wrong]`: an insert
   over a tombstone can be taken back after the slot is written (OW2, §3.1).
3. **"Resolved for every reader" can go back for an instant** (G1, found by the
   review). One stamp after it can leave a purge or an index build refused
   `NotFound`. RL1 asks and stamps twice.
4. **A page on the reuse list can take an append after its look**
   `[quiet-wrong]`: the append asks the list again under the page's hold (SB6).
5. **The set-back logs before it writes** (SB4), as the undo recycle does.
6. **The "no DDL open" clause of R1 is implied by the grace** (§3.3). It is
   kept, since Q2 (a) names it. Its cost is space while a DDL is open.
7. **RD1's text stands unchanged** (§3.4).

## 1. Terms

- **V**: a spilled value. **A** appended it, **S** is the transaction whose
  write replaced the last version naming it (W1), or placed a row over the
  tombstone naming it (W2). `A` may be `S`.
- **Resolved**: `ResolvedForEveryReader(S)` answered true for an `S` known to
  have committed (`src/txn/manager.cpp:994`).
- **Stamp**: the value `UnitStamps::Advance` returned; **past**: `AllPast` of it.
- **Unit**: a task stamped at `Submit`, code run by a reactor iteration outside
  a task, or a transaction stamped at `Begin`
  (`include/kds/sched/unit_stamps.hpp:11`).

**G0, the grace.** *If an event happens before `Advance` returns `s`, every
unit begun before that event has ended once `s` is past.* Such a unit loaded a
stamp below `s`; its core's word stays below `s` until it ends (`seq_cst` on
counter and words). A bare `Now` does not give this: a unit begun just before
it carries the same number. A driver's own step carries a stamp below its own
`s`, so `s` is past in a later step at the earliest.

**G1, a verdict of resolved holds once every unit begun before it has ended.**
`S`'s commit LSN is fixed, the floor only rises, and a commit marker set after
the verdict carries a ceiling that covers `S`. A mint begun after it takes its
snapshot from such a ceiling. **A mint already under way is the exception**:
`MintReadView` reads the ceiling, then stores it as its core's bound
(`src/txn/manager.cpp:125`). Between the two, `S` can commit and be judged
resolved, and the store then puts the horizon below `S` until the mint
publishes again. The view itself is minted after the store and sees `S`, so no
reader is owed anything; a walk that asks in that instant is told "not
resolved". That mint runs in a unit begun before the verdict.

## 2. The rules

### 2.1 Owing (S2)

| | rule |
|---|---|
| OW1 | Only a write under a transaction owes. A write with no transaction, and the declaration relations (`kVarHeapCatalogRelations`), owe nothing; the mount's sweep has the latter |
| OW2 `[quiet-wrong]` | **Noted once the write can no longer be taken back.** W1: after UPDATE_ROW is appended (`D:20062`), or after the overwrite where there is no log. W2: after `LogInsert` answered OK (`D:13488`), never in `PlaceOverTombstone` |
| OW3 | The note is the replaced cell's `SpillRef`, of the assigned columns for W1 and of the whole tombstone for W2, read under the hold that replaces it |
| OW4 `[quiet-wrong]` | Handed to the queue in `FinishCommitBody`, with `S`'s id, after `PublishCommit` and before the borrows go. Every other end drops the notes |
| OW5 | A note that does not fit is dropped and counted (R6) |

### 2.2 Releasing (S2)

| | rule |
|---|---|
| RL1 `[quiet-wrong]` | `S` resolved, then no DDL open, then `Advance`. Once that stamp is past, the same three again. Released only once the second stamp is past |
| RL2 `[quiet-wrong]` | Every step that releases, looks or sets back does it under the relation's `IX`, asked without waiting, the memo revalidated and the oid found. An oid not found forgets the relation's queue, notes and list |
| RL3 | `VARHEAP_RELEASE` at `kNoTxnId`, first chunk to last, each link read before its slot goes, as `ReleaseVarHeapValue` does |
| RL4 | A note leaves the queue before its release starts, so a refused release leaks and is counted; it is never tried twice |

### 2.3 Setting back and using again (S3)

| | rule |
|---|---|
| SB1 | The look, under the page's exclusive hold: type and owner right, the link valid (so not the tail, R4), no live slot. ~~`Advance` is called under the same hold~~ **Restated at S3: under a shared hold, which excludes an append's as well, and one `Advance` after the step's last look at a relation's pages.** No append can land in a page between its look and that stamp (SB2, SB6), and G0 asks only that the look precede the `Advance` |
| SB2 `[quiet-wrong]` | Under that hold, before the `Advance`, the page leaves the reuse list. One note a page |
| SB3 `[quiet-wrong]` | Set back only when the stamp is past and, under the exclusive hold, SB1's tests hold again |
| SB4 `[quiet-wrong]` | The empty page, link and owner kept, is built in a buffer; its image is appended at `kNoTxnId`; only then are the bytes laid and stamped, under SB3's hold |
| SB5 | It joins the reuse list in the step that set it back |
| SB6 `[quiet-wrong]` | An append takes a listed page only under a transaction, through `SpillLogFor`, whose undo record and `VARHEAP_APPEND` go in under the page's hold. **Under that hold it asks again whether the page is listed**, and goes to the next listed page, then the tail, where it is not. An append with no transaction logs outside the hold, and takes the tail |
| SB7 | An append into a listed page never moves the tail hint to it |

## 3. R1 and the release

### 3.1 L1 - one owner

*Every value has at most one releaser that acts.* The releasers and what each
needs:

| releaser | needs |
|---|---|
| rollback, `ReleaseSpillsAbove`, a loser's undo | `A` did not commit, or its statement wrote no row |
| the retire | a tombstone names V |
| `PURGE DROPPED COLUMNS` | a head names V in a dropped cell, its writer resolved; the cell is zeroed first |
| the driver | `S` committed and replaced the last version naming V |

`A` committed separates the first row from the rest. A tombstone and a head are
the newest version of their row, and by OW2 no newest version names V once it
is owed: an `UPDATE` never copies a pointer to another cell (the order's §1.1),
a key move appends afresh (W3), and a restored tombstone was never noted. The
clean's zeroed cell is named by no later version, and a dropped cell is never
assigned. So V is owed by one `S`, once. `S` may owe several values of one cell,
one an `UPDATE`; each is another V, the later ones `S`'s own appends, committed
with it. ∎

**Without OW2** the retire's row and the driver's both hold for a restored
tombstone. Today that is one release repeated, which is idempotent; with reuse
it is another row's value gone.

### 3.2 L2 - a registered view (KEY's L1, step 1 restated)

*A unit holding a registered snapshot that took V's pointer from a version its
view sees, or from one live at latest state, finds V until that snapshot ends.*

KEY's step 1 said a superseded value is never released. In its place: the
releasers of a committed version's value in a cell a statement decodes are the
retire, for its deleter, and the driver, for `S`. KEY's steps 2 to 4 then run
with `S` where the deleter stood. `S` was not committed below the snapshot, or
the view would not have read a version under it; a version live at latest state
at time `t` is replaced after `t`, so `S`'s commit is above the snapshot, which
is no higher than the ceiling at `t`. The snapshot holds the horizon below
`S`'s commit, so `S` is not resolved and RL1 stops. Where `S` is the holder's
own transaction it is still active, and not resolved. KEY's step 5 (carried
cells) is unchanged: a version that carries V is not `S`'s. ∎

This covers a portal and a transaction whose later tasks begin after a stamp:
their old view is registered, so no stamp is taken for a value they can reach.

### 3.3 L3 - an unregistered walk (H2)

*A unit that holds V's pointer without a registered snapshot covering it began
before the second stamp RL1 takes for V.*

Such a unit read the pointer from a page or an undo record (H1). Two cases:

- **From a head**, before `S` wrote: before `S` resolved, so before the stamp.
- **From a version under a superseder**: it descended because its view does not
  see `S`, or because it asked and was told "not resolved". An unregistered view
  is minted in the unit that uses it, and one minted after `S` resolved sees
  `S`. An answer of "not resolved" came before RL1's second verdict: after the
  first stamp is past no mint of G1's kind is left, and a bound one left behind
  makes the second ask answer "not resolved", so the release waits. Either way
  the unit began before the second stamp.

G0 then waits for it. The walks, each:

| walk | falls under |
|---|---|
| the Cabin optimizer's build | a head, inside one tick, which no `co_await` splits |
| `OwedIndexEntries`: `PURGE INDEX`, its driver, the heap slot release | under a superseder; the judge copies and decodes one row in one call, and between steps keeps index entries and rowids only |
| an online index build | under a superseder; its transaction is a unit from its begin to its end |
| a head writer in flight at the copy, never trusted later (CI-R7) | the copy was made while `S` was in flight, so before the stamp |

So **a build open at the stamp is waited for, and one opened after it stops
above `S`** without reading V: R1's DDL clause adds nothing here. ∎

A walk that reads an undo record recycled under it (KG-086) holds a pointer of
another relation's version. It can be refused, or keep a surplus entry, as
today; a reused slot gives it other wrong bytes for the same surplus entry.

### 3.4 RD1

RD1 reads the row again on `NotFound`, and refuses where the row is unchanged.
The driver releases V and changes no row, so a walk it overtook would be
refused. By L2 and L3 no walk holding V's pointer is alive when V goes, so
`NotFound` still means a rollback's release, a retire's, or damage. ∎

### 3.5 The other holders

| | why no release or reuse reaches it |
|---|---|
| P1 | V has no live version (OW2) |
| P2 | read only by a reader or walk above, or by an undo: L4 |
| P3, P4 | L4, L5 |
| P5 | never followed. Two entries whose covered cells name one reused slot compare equal: an insert finds its own bytes there and adds none, which serves both versions, since a covered read goes to the row at a spill; the purge keeps on equality, so it over-keeps |
| P6 | L2, L3 |
| P7 | read only for the transaction that wrote it, which holds the row and is active |
| P8 | the statement's own list, each value the retire's by L1 |
| P9 | one releaser walks the chunks (L1), each link read before its slot goes |
| P10 | follows none |
| a checkpoint's run (S3) | holds page ids, no pointer: it writes back whatever frame an id names by then. BTREE-AB-001's proof §5 gate 1 says the same of a freed leaf's id, and gate 3 keeps a leaf unlinked after the run began until an anchor above its `page_lsn`. So it is submitted as no unit, and no grace waits for it |

### 3.6 The owner

An oid is never issued again. Under the `IX` no `DROP TABLE` holds its `X`, and
with the oid found the chain's pages are still the relation's, since a chain
loses no page while its relation lives (R4). So RL2 makes every noted page and
slot the relation's own. It also keeps a drop's reclaim whole: its gate rests on
no record of the relation's pages after the drop's commit
(`src/server/page_reclaim.cpp:103`), an image included. Without it, a dropped relation's page may have a new
owner, and the release checks the type alone
(`src/txn/varheap_release.cpp:12`) `[quiet-wrong]`.

## 4. R2 and R3: the set-back

**L4 - no loser names an owed value.** *In any durable prefix of the log that
holds V's release, no loser's undo writes V's slot or restores a pointer to
it.* A transaction whose undo names V - its appender, one that replaced a
version naming it, one whose insert over its tombstone was taken back - wrote
that record while some version named V, so before `S` resolved. It began before
RL1's stamps, and by G0 it ended before the release. A transaction leaves its
stamp only after its end record is appended (`src/txn/manager.cpp:672`, `:683`;
at a commit, `:339`), and the log is one stream. ∎

**L5 - no loser names a page set back.** *In any durable prefix that holds a
page's set-back image, every transaction that appended to the page before the
image has its end record.* No append lands between the look and the image: the
page is not the tail and, by SB2 and SB6, not listed, both read under the page's
hold. So each append came before the look, its transaction began before the
stamp, and L4's last three sentences apply. ∎

Two ends append no record, and neither can lose anything: an abort whose
compensation failed keeps its stamp for the life of the process, and one whose
`TXN_ABORT` was refused has stopped the log, so no image after it is durable.

`ReleaseSpillsAbove` is covered by the same words: the slot goes while its
transaction lives, that transaction's undo chain still names it, and its stamp
holds the page.

**R2.** At the image no live version names a slot of the page (no live slot,
L1). A unit that holds a pointer into it read the pointer before the slot was
released: before the look, so G0 waited for it. That holds whoever released,
the retire and the clean included, which take no grace of their own. A unit
begun later finds no pointer: no version it may read names the slot. ∎

**Why SB6 asks again.** `T` reads the page off the list and is held. The driver
takes it off the list, looks and stamps. `T`, begun before the stamp, appends
and commits; the row is deleted and retired, which takes no grace; a unit begun
after the stamp copied the pointer from the row while it lived. `T` ends, the
stamp is past, no slot is live, and the page is set back under that unit. S3 may
assert that `page_lsn` has not moved since the look; no step rests on it.

## 5. The crash points

The log is one stream, so what survives is a prefix; redo applies a record only
over a lower `page_lsn` (`src/wal/redo.cpp:657`); undo then runs over losers.

**The release.** `S`'s row record, its commit, the releases of V's chunks.

| | prefix ends after | the mount leaves |
|---|---|---|
| E1 | the row record | `S` a loser: the row names V again, and V stands: no release is logged before the commit |
| E2 | the commit | V dead and never released: leaked (Q3 (a)) |
| E3 | some of the chunks | the rest leaked. No undo names any (L4) |
| E4 | all | done |

**The rollback, the image and the next append.** `T` appended to the page and
rolls back; `U` appends after the set-back.

| | prefix ends after | the mount leaves |
|---|---|---|
| E5 | `T`'s append, or its row's compensation | `T` a loser: the slot released |
| E6 | `T`'s release, before `TXN_ABORT` | released a second time, a no-op; by L5 no image follows it |
| E7 | `TXN_ABORT` | the page empty of live slots, set back by no one: Q4's walk finds it (S4: the first append's own, on its way to the tail; a note only, so SB1 to SB3 hold over it as over any) |
| E8 | the image | an empty page in its chain, in no list: the same walk |
| E9 | `U`'s undo record | `U` a loser naming a slot past the directory: nothing to release (`src/txn/varheap_release.cpp:33`). The image precedes the record, so the slot does not read as an older value |
| E10 | `U`'s append, or its row | slot released |
| E11 | `U`'s commit | done |

**Between the image and its page.** By SB4 the frame changes after the append,
under the hold a writeback's copy needs, so a page on the device is the old one
or one stamped with the image. A refused append leaves the frame as it was. The
old page under a surviving image is rebuilt whole; so is a torn one, an image
being a whole-page record. The new page meets only skipped records.

**After a mount (added at S4).** No reader of the life before is alive, and a
walk of this one is told "resolved" of every writer before the stop: the
manager opens with its floor at the recovered high-water
(`include/kds/txn/manager.hpp:359`). So L3 and R2 start afresh, and a page
found at E7 or E8 goes through SB1 to SB3 as any other.

**A second crash in recovery.** Undo's releases are idempotent, and nothing is
set back before the mount serves, by when every loser has its `TXN_ABORT`.

**Backup, restore to a point, a standby's promotion.** Each is a mount over a
prefix of the same stream, and the tables hold for any prefix.

**A slot filled again (S5) is not covered.** E9 rests on a page whose slots past
its count were never used; a refill needs a stamp a slot and its own proof.

## 6. The locks

The release and the set-back hold one var-heap page and no other. A reuse append
holds what an append holds today: an `UPDATE`'s leaf outside, an `INSERT`'s
nothing, and the undo page inside the var-heap page's hold. A listed page that
is full is let go before the tail is asked, so two var-heap pages are held only
at a growth. The queue and the list are leaf-level latches, taken
under a page's hold and held over no page fetch (R9 puts both in `rules.md` §3 first). The driver waits for
nothing: a refused `IX` or a stamp not past is asked again next tick (R7).

## 7. What this leaves S2 and S3

**S2.** OW1 to OW5, RL1 to RL4; the counters: values and bytes noted, dropped,
queued, released, refused. `rebind_spills` stays an upper bound, since it is
counted before the take-back. `unit_stamps.hpp`'s "moves only at an unlink" is
restated: it moves once a batch as well.

**S3.** SB1 to SB7, and:

- a fetch, for the look and the set-back both, that leaves the owed image unpaid, as `GetForReformat` does for a
  `PAGE_INIT`; through a plain write fetch a page that owes an image logs its
  dead bytes first, about a page for incompressible values. Its contract is
  widened from a `PAGE_INIT` to any whole-page record;
- a packed image, or the empty page logs 8 KiB;
- ~~the listed page found before a no-refuse window opens, beside `FindTail`~~
  **Restated at S3: not built.** The append asks the list inside the window. It
  meets at most one part-filled page before an empty one, and pages a look took
  off meanwhile, so its faults are within the window's share;
- the dead share of a chain's value bytes, for Q6: no counter gives it, and a
  walk of the chain's slot lengths does.

**Unverified.** The two catalog callers of `MintCheckView`
(`src/catalog/catalog.cpp:1801`, `:5043`), `ALTER COLUMN ... TYPE` past the
census's row, and backup's page copies and a standby's replay, whose reading as
a prefix of the stream §5 assumes. How long a sleeping core holds the grace: its
word is published at the top of an iteration, so it stands until the core wakes.
That is delay, not correctness; S2 reads it. W7's writers were read at the sweep's header
and the codec's gate, not at each declaration's write.

## 8. The cells

None exists and none was run. The third column is the line whose removal must
fail the cell; the stage that builds one shows that it does. Y5 needs a seam
inside `MintReadView`, Y9 one before `TXN_ABORT`.

| | cell | fails without | stage |
|---|---|---|---|
| Y1 | an idle `BEGIN READ ONLY` at `REPEATABLE READ`, older than `S`: V reads in it, and goes after it. It holds a lease and no stamp | RL1's resolve (R1) | S2 |
| Y2 | an `UPDATE` rolled back: nothing is queued and the old value reads | OW4's drop | S2 |
| Y3 | inside `BEGIN`, an insert over a tombstone taken back by a structural refusal noted at `after_placement_for_test_`, run again and committed. Where the second run places over it again, each value is queued once; where it finds the tombstone resolved and retires it, never | OW2 | S2 |
| Y4 | `S` committed, held unresolved by an idle `READ ONLY` lease; `PURGE INDEX`'s judge, told "not resolved", held at a seam between its copy and its decode; the lease ends and the driver steps: the judge ends without `NotFound` | RL1's stamps | S2 |
| Y5 | a mint held between its ceiling read and its store, `S` resolved meanwhile, a judge begun after the first stamp and held at Y4's seam: no `NotFound` | RL1's second stamp | S2 |
| Y6 | the relation dropped with values owed, its pages taken by another: the other's values read | RL2's oid | S2 |
| Y7 | the sim, the log cut at every record of E1 to E4, a chained value among them: every committed value reads | a sweep: it pins no one rule | S2 |
| Y8 | the Cabin optimizer's build held at a seam between copy and decode; the row deleted and retired, its page emptied, set back, filled with a value of the same length: the build does not read it. It is the one walk with no lock and no registered view | SB3's stamp (R2) | S3 |
| Y9 | `T` rolled back and held before its `TXN_ABORT`, its page emptied; `U` appends after a set-back and commits; crash: `U`'s value reads | SB3's stamp (R3) | S3 |
| Y10 | §4's schedule for the list, narrowed at S3 to its first half: the driver looks between an append's read of the list and its hold, and the append goes elsewhere | SB6's second ask; SB2 | S3 |
| Y11 | the sim, the log cut at every record of E5 to E11: every committed value reads | SB4's image: without it redo's append meets a released slot and drops the value (`src/storage/varheap.cpp:169`) | S3 |
| Y15 | two cores appending to one listed page, crash: the mount opens and every committed value reads | SB6's hold over the undo record and the append | S3 |
| Y12 | the image's append refused: the frame is as it was | SB4's order | S3 |
| Y13 | the tail emptied: never set back. A page set back: the chain's length and `DROP TABLE`'s page count unchanged | SB1's link test; SB4's kept link (R4) | S3 |
| Y16 | added at S4: a mount over an emptied page and one set back, its first append's walk, their set-backs and reuse, the log cut at every record: both pages are used again and every committed value reads | the walk's note; no rule of §2 | S4 |
| Y14 | a relation dropped with a page noted: no image of it is logged after the drop | RL2 at the set-back | S3 |

## 9. Marks

OW1 to OW5, RL1 to RL4 and SB1 to SB7 are **CLA's proposal, adopted under auto
gate (runner run 1798758497108)**; none is the operator's. They narrow Q2 (a)
and change no option of it. Each can be changed until the stage that builds it
lands.

## 10. The review (2026-12-31)

`critics-developer`, read-only, one pass over the draft. Nine findings, all
applied, none rejected: G1 was false as stated (a mint under way), so RL1
stamps twice; the set-back was not said to run under the `IX`; L4 missed the
writer whose insert was taken back, and is now argued by the grace; the draft's
schedule for SB3 contradicted SB2, so the append asks the list again and the
draft's `page_lsn` test is dropped as a rule; Y1, Y8 and Y9 would have passed
with their rules removed; three cells named a lemma in place of a line; a view
minted after a publish need not see `S`, only one minted after it resolved; an
`INSERT` spills before it holds a leaf.

A second pass read the corrected rules and found no defect left in a rule or a
lemma; its corrections, all applied, are to the cells (Y3, Y4, Y7, Y8, Y10, Y11;
Y15 is new) and to four sentences. Found standing by the review:
G0, L1, L2, L5, R2, the crash table and every citation of the draft.
