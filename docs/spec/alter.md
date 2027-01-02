# ALTER TABLE — mutations that resize and move no row

Decisions AL1-AL12. `ALTER TABLE` changes catalog facts and no tuple bytes,
but for the slot a type conversion fills (AL12);
a form outside that class is refused at the earliest layer that knows the
byte. AL11 (`ADD`/`DROP COLUMN`) is BW's
(`instructions/v3.3.0/workorder-bw-instant-add-drop-column.md`); cleaning a
dropped column and reusing its slot are CD's
(`instructions/v3.4.0/workorder-cd-dropped-column-cleaning.md`). The data
rewrites here are two, each of bytes no statement can read: that clean, and
the slot a type conversion fills (AL12). `DROP TABLE` is its own feature (`docs/spec/drop-table.md`) and shares
AL4's RESTRICT predicate.

## 1. AL1 — The class: mutations that change catalog facts and no tuple bytes

Five statements:

    ALTER TABLE <t> RENAME TO <new>
    ALTER TABLE <t> RENAME COLUMN <old> TO <new>
    ALTER TABLE <t> ADD [COLUMN] <column definition>     (AL11)
    ALTER TABLE <t> DROP [COLUMN] <name>                  (AL11)
    ALTER TABLE <t> ALTER [COLUMN] <name> TYPE <type>     (AL12)

`ADD` and `DROP COLUMN` stay inside the class because the row size never
moves: an added column takes a slot every row already has, and a dropped
column keeps its bytes (AL11). A type conversion is admitted on the same
ground, and is the one form that writes rows: it fills a slot no statement
can read yet, in place (AL12). Everything else spelled under `ALTER TABLE`
is understood and declined with a position and the reason. The
row-rewriting forms answer **`NotImplemented`**, not `Unsupported`: they
cost a relation rewrite this engine does not do, and `Unsupported` is
reserved for what the architecture forbids (`include/kds/base/status.hpp`,
`docs/spec/protocol.md` §11).

- **Column type changes but AL12's two, and an `ADD` with no free slot.** Invariant 13
  makes a relation's row size a schema constant; changing it means every
  existing tuple *is* `Corruption` by the codec's own rule. Doing it right
  is a relation rewrite — a mover, page allocation, and the reader-horizon
  question — and no mover exists (`heap-and-tuple.md` §7.1); it is not a
  catalog edit. Refused, not
  deferred-and-half-done.
- **Another width of the same text type (`ALTER ... TYPE varchar(n)` over a
  `varchar`, `char(n)` over a `char`).**
  Refused for the same reason: a cell's width is part of the row-size
  constant (invariant 13; `rule-fixed-length-tuple.md` §4 gives
  `varchar(N)` its per-column width), so changing it rewrites every tuple
  of the relation. Refusing it is not a statement about whether per-column
  widths exist.
- **Constraint and default surfaces** (`ADD CONSTRAINT`, `SET DEFAULT`,
  …): each belongs to the feature that owns the object (`CREATE
  ASSERTION` exists; defaults do not), and a second spelling of an
  existing surface is refused on I13's argument.

## 2. AL2 — Identity is the oid; a name is a label

Every cross-object reference in the engine is by oid, never by name:
`sys.fkeys` stores parent/child oids, `sys.indexes` its relation's oid,
`sys.cabins` likewise, and the assertion registry keys on the oid. So a
rename **dangles nothing**: FK enforcement, index maintenance and serving, Cabin
observation and the write hook, and every compiled chain in flight keep
working, unmodified, because none of them ever read the name again after
resolution. The tests exist to pin that claim, not to hope it.

What a rename does affect is **text**:

## 3. AL3 — Patterns are allowed to die

A fingerprint hashes the statement's tokens, names included. After
`RENAME TO`, traffic written against the new name is a different shape:
stored patterns and their Waystone trails for old-name statements simply
stop matching: the opted row's `fetch_id` no longer matches any traffic,
and the new-name shape is not opted, so nothing records for it until the
operator issues `WAYSTONE ON` with the new name (since CF-S1b no `SELECT`
registers a row; `waystone-concpets.md` §4a). That costs replay speed and
nothing else — invariant 8 is the whole reason this is acceptable. **No
pattern migration is attempted**: rewriting stored SQL text would make the catalog
a second parser, and a wrong rewrite is a wrong canon forever.

**A Cabin is not a pattern, and a rename keeps it** (AQ-Q2, AR1-V3). An
expression or predicate Cabin's key function is stored and identified by
column **positions** (`sys.cabin_exprs`, `docs/spec/cabin.md` §10), not
names, so `RENAME TO` and `RENAME COLUMN` move nothing it reads, and the
same `F` respelled with the new name is the same Cabin. The two answer
differently because they cost differently: a pattern lost to a rename is
an opt-in the operator re-issues with one `WAYSTONE ON`, its trails
rebuilt by traffic, while a Cabin is a declared structure with a
maintained witness whose loss is the operator's to decide. `DROP COLUMN` of an input is refused (AL11, BW-R8).

## 4. AL4 — Assertions RESTRICT a rename

`sys.assertions` stores the declaration's `source_text` as the one canon
(AS10), and the mount-time registry rebuild re-parses it
(`src/exec/assertion_catalog.cpp`). A renamed relation would leave an
*enforcing* constraint whose canon names a table that no longer exists:
unlike a pattern, an assertion is not allowed to die quietly. So a rename
of a relation with assertions - and a `DROP COLUMN` on it (AL11) - is
**refused**; `ADD COLUMN` is not, since it moves no name or position a
canon reads. The refusal names the first
assertion — `exec::AssertionsOnRelation()`, the predicate `DROP TABLE`
shares. Drop the assertion, rename, re-declare against the new name: three
honest statements instead of one that silently breaks a constraint's canon.

The same argument does **not** restrict `RENAME COLUMN` for patterns
(AL3's class), but does for assertions: a `GROUP BY` or `SUM` column
named in an assertion's canon is the same canon problem, so the refusal
checks column renames against assertion text too — conservatively, by
relation, not by parsing the text to see whether the column matters. A
coarser refusal is never wrong.

**A view RESTRICTs too** (`view.md` VW6), by what its text names: a
rename of a relation it reads, a `RENAME COLUMN` or `DROP COLUMN` of a
column it names (every column under a `*` body), and an `ADD COLUMN` or a
`RENAME COLUMN` to a name its text writes - a column of that name could
capture a name the body resolves elsewhere today - or any `ADD COLUMN`
under a query-layer `*` body. The refusal names the view.

## 4a. AL4a — A rename takes the relation `X`

Both renames take the relation's `X` (the operator's ruling of 2026-10-21),
under a transaction of the statement's own - `CREATE ASSERTION`'s holder
(`assertion.md` §8.1, `ddl-transactional.md` §5f): it writes nothing and is
rolled back when the statement ends, so the rename stays transactionless
(AL6), and the `X` is held until then, across `AwaitDdlDurability`. The
grant is a moment no writer, positioned reader or declaration build of the
relation is mid-statement: a rename waits for every open transaction that
wrote the relation, and a writer arriving during it waits for the rename.
AL4's check and the column lookup run under the `X`, against a memo made
current at the grant (`Catalog::Revalidate`), and - when the rename took a
holder of its own - the name is resolved again there: one that moved to
another oid while the rename waited is refused `TxnConflict`, one that is
gone `NotFound`.

**The wait is the lock family's**: under `DispatchAsync` the rename parks
on the relation's slot and re-runs whole, and a holder that stays silent
for the 1 s fault net - one that reports no progress, or stopped advancing
(`txn.md` §5) - refuses it `TxnConflict`, retryable; a build that keeps
advancing is waited out. On the synchronous path it is refused at once. It
waits for the relation's open writers, every open child writer or creator
holding the parent's `IS` (D9(a) for a child writer, BF-Q11 (a) for a
child's `CREATE TABLE`; `foreign-keys.md` §2c), a positioned reader for its statement's
length, `PURGE DROPPED COLUMNS`, a KWP load, and an index, assertion or
transition build. The rename reports no progress, so a writer waiting for
it has the plain 1 s net.

**Why.** A `CREATE ASSERTION` building on the relation has no
`sys.assertions` row for AL4 to read until it publishes. A rename landing
inside the build would leave the published canon naming a vanished column,
and a chain of renames could make it name another column at the next mount -
a constraint silently different from the one declared.

**Inside an explicit transaction that holds the relation's `X`** - an open
DDL of its own that took it (`ADD` or `DROP COLUMN`, `CREATE` or `DROP
INDEX`) - the rename takes no second holder: the fence is already the
session's. **One that holds a weaker mode** - it wrote the relation (`IX`),
or wrote or created a child relation referencing it (the parent's `IS`,
D9(a) or BF-Q11 (a)) - is refused `TxnConflict` at once, retryable once
that transaction has ended: a statement cannot wait for its own session's
transaction. The refusal poisons nothing: `HandleAlter` is not inside
`InDdlStatement`. A positioned reader's `IS` is a read borrow, not the
transaction's, so a rename waits for that reader's statement rather than
being refused.

## 5. AL5 — Coherency: one bump, no exceptions

A rename ends with `Catalog::BumpVersion()` — the one invalidation choke
point — so every cached `name → oid` mapping, `TableAccess`, and bound
statement stamped with an older `catalog_version` drops or revalidates.
The in-place-update exception the deleted `ClaimPatternWaystoneRoot` took
("read by nothing else") would not apply in any case, since a name is read
by *resolution itself*; since CF-S1b every `WAYSTONE ON`/`OFF` write of a
`sys.patterns` row moves the schema word too, and the mount's renewal of
those rows, which runs before any other core serves, drops core 0's cache
instead (`waystone-concpets.md` §4, §4c). Cross-core, the
schema version word carries the bump and every other core's next boundary
re-reads (`catalog.md` CT2); this spec adds no new coherency mechanism.

## 6. AL6 — Logged and durable, not undone by ROLLBACK

**For the two renames.** `ADD` and `DROP COLUMN` are transactional (AL11).

A rename is a catalog write: WAL-logged like every catalog write, and its
records are synced before the acknowledgement
(`CommandDispatcher::AwaitDdlDurability`, `docs/spec/ddl-transactional.md`
§7), because a transactionless DDL statement has no commit record for the
durability class to ride on. It is **not** undone by `ROLLBACK`: `ALTER
TABLE` is outside the transactional-DDL set (`ddl-transactional.md` §5).
It is admitted inside an explicit transaction - unless that transaction
holds the relation in a mode weaker than `X` (AL4a) - and the rename stands
whichever way that transaction ends. **A column whose row that transaction
has rewritten is not renamed** (`Unsupported`, at the old name's byte): a
raised precision (§12.1) is undone by putting the row's prior image back, the
name with it. A column the transaction made - its own `CREATE TABLE`'s, or an
added one - is renamed, and goes with the rollback.

## 7. AL7 — Grammar and refusal bytes

`ALTER` joins the statement heads (the dispatcher's "unknown SQL
keyword" list grows by one word). Nothing is reserved: `alter`, `rename`,
`to` and `column` are ordinary identifiers matched by text at clause
position, `kFingerprintVersion` does not move, and — `ALTER` not being a
patternable leading word — every corpus line for it carries `-` hashes.

Refusals, each with a byte: a missing or non-identifier name is
`InvalidArgument`; `MODIFY`/`SET` after the table name is `NotImplemented`
with AL1's reason, and any verb but `RENAME`, `ADD`, `DROP` and `ALTER` there
is `InvalidArgument` ("expected RENAME, ADD, DROP or ALTER"); `ADD` and `DROP` take
`COLUMN` optionally, and `ADD`'s definition is `CREATE TABLE`'s column
grammar (`Parser::ParseColumnDef`); `RENAME` to a name the catalog's field
cannot hold - 64 bytes and over - is `InvalidArgument` and to an
existing name `AlreadyExists`, each at the new name's byte for a relation
as for a column (DS-S4), to a name another transaction's uncommitted
`DROP TABLE` holds is `TxnConflict`, and to one the renaming transaction's
own open drop holds is `Unsupported` (commit the drop first), both at the
new name's byte too; a relation rename's other refusals - a system
relation, an assertion or a view that names the relation, a relation that
changed while the rename waited - are the old name's or no token's and
carry no byte; renaming a column to a sibling's name is
`AlreadyExists`; a `sys.*` relation is refused outright (the catalog's
names are load-bearing for bootstrap and are nobody's to change).

## 8. AL8 — What a rename must check, and what it must not

- New table name: non-empty, fits `kCatalogNameMax`, no existing relation
  carries it, and no drop that has not committed holds it - a rename lands
  for good, so a drop's rollback would restore the name beside it; that
  holds for the renaming transaction's own open drop too. The check and the
  rewrite are one hold of `sys.objects`' root page, which is what makes
  them one act across cores (`catalog.md` CT7, AT-S17).
- New column name: same checks against the relation's own columns, under
  one hold of `sys.columns`' root page (CT7), **compared ignoring case**:
  a name equal ignoring case to another live column's - or to one whose
  drop is undecided - is refused `AlreadyExists` at the new name's byte,
  naming that column as declared. The column being renamed collides only
  with itself, so `RENAME COLUMN a TO A` lands; `RENAME COLUMN a TO a` is
  `AlreadyExists`. Each refusal carries its token's byte: a missing old
  column the old name's, a collision or a name longer than 63 bytes the
  new name's.
- **The tuple key column may be renamed.** Identity is the Keystone word and
  position 0 (invariant 11), not the spelling; `CheckKeystoneColumn` is
  positional and does not re-run.
- No content validation re-runs: a rename changes no value, so FK, index,
  Cabin and assertion *data* checks have nothing to say (and AL4 already
  refused the assertion case on canon grounds).

## 9. AL9 — Observability

`sys.tables` / `sys.columns` / `DESCRIBE` / `SHOW *` answer with the new
name immediately (they read the catalog, AL5 invalidated it). No history
is kept: the engine does not remember old names, deliberately — a rename
alias table would be a second resolution path, and the first one is the
one every bug in this class hides behind.

## 10. Out of scope, named so nothing drifts in

`DROP TABLE` (`docs/spec/drop-table.md`), any row-rewriting ALTER (AL1),
resizing rows after a drop (AL11), `DEFAULT` and a `NOT
NULL` added column, rollback of a rename (AL6), pattern migration (AL3),
and renaming `sys.*` (AL7).

## 11. AL11 — `ADD COLUMN` and `DROP COLUMN` over reserved slots (BW)

**The slots.** `CREATE TABLE ... SPARE n` (`0 <= n <= 64`, default 0)
reserves `n` 16-byte column slots, recorded on the `sys.tables` row
(`spare_slots`) and laid out by `RowLayout::Build` between the declared
columns and the null bitmap; slot `j`'s null bit is the declared nullable
columns' count plus `j`, held or not. So the row size, every offset and the
bitmap's size are fixed at `CREATE` for the relation's life, and invariant
13 holds through every `ADD` and `DROP` (`rule-fixed-length-tuple.md` §2,
`null.md` §2.1). A relation with no slot lays out byte-identical to one
from before slots existed. Its var-heap chain exists from `CREATE` when it
has a slot, so an added `varchar(16)` allocates nothing.

**A vacant slot is NULL in every row** `[quiet-wrong]`. `EncodeRow` - the
one producer of a row from nothing - sets every vacant slot's bit
(`SetVacantSlotBits`), and `EncodeAssigned` copies the bits with the
before-image, so a column a later `ADD` places there reads NULL in every
row that predates it. Without the bit the zero-filled slot would read as a
present `0`.

**`ADD [COLUMN] <col> <type> NULL`** places the column at the next
position, in the lowest free slot, its `sys.columns` row flagged
`kColumnInSlot`.
- It must be declared `NULL` (`null.md` §2.3's default is `NOT NULL`, and
  the rows that predate it hold no value); there is no `DEFAULT`. A slot
  column is `NOT NULL` only where a conversion proved every row (AL12).
- Its cell is at most 16 bytes - every fixed-width type, `char(N <= 16)`,
  and `varchar(16)`, which holds any length and spills past 13 bytes; a
  wider cell is `NotImplemented` naming the slot, never narrowed.
- `REFERENCES` and a cabin clause are `NotImplemented` (CREATE TABLE's).
- With no vacant slot it takes the lowest-position dropped slot column
  flagged clean (below), at that position and so in that slot (CD-S4); with
  neither - none reserved, or all held - it is `NotImplemented`, naming
  `PURGE DROPPED COLUMNS` when dropped columns hold slots. A dropped
  declared column has no slot to give.
- A name equal ignoring case to a live column's is `AlreadyExists`, naming
  that column as declared (`catalog.md` CT7's column rule); a dropped
  column's name is free in any case. A name longer than 63 bytes is
  `InvalidArgument` at its byte, never stored truncated.

**`DROP [COLUMN] <name>`** sets `kColumnDropped` on the column's row. The
column keeps its position, so every stored position (an index's columns, a
foreign key's, a Cabin's, a Transition's) stays valid, and its bytes stay
in every tuple.
- Storage walks it: the layout, `RowSpills` (purge still releases its
  spills) and the `UPDATE` copy. `EncodeRow` writes it zero with its null
  bit set where it has one (every slot column has one) since CD-S1, so a
  row written after the drop is born clean. A row written before the drop
  keeps its cell and bit, and one written after it by an older binary
  holds the bit clear; either reads NULL and its cell is never
  interpreted.
- The SQL surface does not see it: name resolution, `SELECT *`,
  `DESCRIBE`, `sys.columns`, the wire and KWP load descriptors, and
  positional `VALUES`, which count live columns (`RowLayout::live_columns`)
  and are expanded to physical width behind the writer's `IX`.
- Its name is free for an `ADD` or a `RENAME` once the drop's transaction
  is no longer in flight - and at once for an `ADD` inside that
  transaction, which alone can pass the `X`; its slot is reused only once
  `PURGE DROPPED COLUMNS` has flagged it clean.
- Refused: the tuple key, and a column an index keys or covers, a foreign key
  names, a Transition governs or a Cabin is on - each named, an indexed
  primary key as the key and not by its index's name - and every
  column of a relation an assertion is declared on (AL4's predicate).

**A heap's hidden Keystone** (`heap-and-tuple.md` §3.1b) is flagged
`kColumnHidden` (`0x04`) and skipped by every surface site that skips a
dropped column, the KWP load descriptor and `keyidentity` excepted; no
`DROP` or `RENAME COLUMN` takes it. Hidden is not dropped: storage reads
it as the tuple key. On a hidden-Keystone heap a positional row carries
exactly the declared live columns, whatever `ALTER` changed, and its key is
always issued, so the count question below does not arise there. Such a
heap's last declared column is not
dropped, `InvalidArgument` at its byte: without it no statement could write
or read the relation (BZ-Q3).

**Positional rows after a change** (BW-Q9 (a)). **A positional row is
always read against the relation's current column list, whether or not a
column was dropped**: on a relation whose column set has changed
(`RowLayout::column_set_changed`), a positional row carries every live
column, its key `NULL` to have one issued; the short form is refused,
since after an `ADD` its length is that of a row written for the old
columns with its key named, and admitting it would put every value one
column over. **A row written for an older column list is not told from a
current one beyond its count, and is the writer's to re-read**: after a
`DROP`, a row written for the old columns with its key left out has the
full form's length and is admitted as a current row, its first value read
as the key; after a `DROP` and an `ADD` of one column each, an old full
row has the new full form's length (on a hidden-Keystone heap, an old row
of equal width). Positional SQL text carries no shape to check. This is
the contract, not a gap: the operator's mark on FW-Q5
(`instructions/v3.6.0/workorder-fw-admitted-by-decision.md` §3a,
2026-12-09), "rows always read against the current column list, DROP or
not". No positional row is refused for a `DROP` having happened. A KWP
load is checked by its described shape instead (below). **A column list closes it** (BW-S6, BW-R13 of
`instructions/v3.3.0/workorder-bw-instant-add-drop-column.md`): `INSERT
INTO t (c1, c2, ...) VALUES (...)` names its columns, so no column change
can shift its values. Names match ignoring case, as every column name does
(`parser-v2.md`; `instructions/v3.3.0/raft-marks-2026-10-15.md` §1); an unknown
or dropped name and a repeated one are refused at their byte; a nullable
column the list leaves out is NULL - every added column is nullable, so a
list written before an `ADD` stays valid after it - and a NOT NULL one left
out refuses the statement at the list's `(`; the tuple key left out or
`NULL` is issued; each row has one value per listed name. BW-Q9's rule
never applies to a listed row. A `NULL` key at full width asks for an issued id on every
relation, which is how a KWP load row has always asked (`bulkinsert.md`
BI15); the load passes it through, so a load described before a change is
refused by the same count. **And by its shape** (BW-Q10 (a)) `[quiet-wrong]`:
a load records the relation's oid and column shape at LOAD BEGIN, and a
chunk is refused behind its `IX` unless the relation is still that one in
that shape - a `DROP` and an `ADD` of equal net width would leave the count
right and the values in other columns.

**Isolation and atomicity: `CREATE INDEX`'s shape** (`ddl-transactional.md`
§5e). Both run inside the statement's DDL transaction and take the
relation `X` before their first catalog write, waiting for open writers
and positioned readers (the 1 s fault net refuses `TxnConflict`). `ADD`
inserts its row and `DROP` overwrites its row as the transaction's
(`OverwriteForDdl`, the prior image to the undo log), so `ROLLBACK` and
mount recovery undo either, and the decide moves the schema word before it
releases. **Readers are not isolated** (BW-Q8 (a)): the row is rewritten
in place, so another session's read can see an undecided column set - a
column missing from `SELECT *`, a name refused, an added column reading
NULL - before the decide; no value it shows is wrong. This is the
contract (EZ-Q4 (a)): isolating readers from an open column change is a
catalog-MVCC item of its own, and no order builds it.

**`PURGE DROPPED COLUMNS FROM <t>`** (CD, `instructions/v3.4.0/workorder-cd-dropped-column-cleaning.md`)
cleans every dropped column of the relation in place and flags it. A dirty
row is found again by its key on a btree, and on a heap at the slot the walk
read it from `[quiet-wrong]`: a delete-marked slot can have lost its index
entry, and one passed over would stay dirty under the flag.
- Autocommit, admin, under the relation's `IX`: readers and writers go on;
  a column DDL waits. **It is a run** (FA-S3,
  `command_dispatcher.cpp`'s `PurgeColumnsRun`): a head that waits for the
  relation and asks the gate below, in a transaction that writes nothing; a
  walk that reads 16 leaves a slice, cleans the dirty rows it found and
  **yields its core between two slices**, holding no transaction and no
  view; and a tail that sweeps and flags in a DDL transaction of its own.
  **The `IX` is a slice's** (FX-S2, `[quiet-wrong]`), under a holder of the
  run's own: taken under the head's, **given back at every yield** and asked
  again, try only, at the next slice's start, and kept from the last
  slice's start to the decide - so a column DDL behind the purge is granted
  between two slices. Under each new grant the slice revalidates its core's
  memo (a DDL moves the word before it releases its `X`, so the memo then
  shows every DDL committed on the relation) and asks that the relation's
  column-set digest (`catalog::ColumnSetDigest`) is the head's; a DDL
  holding the relation or a moved digest **stops the run `TxnConflict`**, cleaning
  nothing more and flagging nothing, every row already cleaned staying clean;
  a resumed run that finds a waiter on the relation woken by its own release
  and not yet asked again takes nothing and yields once more, so that
  waiter is granted first (`LockTable::WokenWaiterCount`)
  - so every slice and the tail read the column set the head's gate was
  asked for (`workorder-fx-cures-that-are-quiet-wrong.md` §7, S2-L1 to
  S2-L4). The run's statement epoch and memo pin are kept across its yields
  (below). **An online
  `CREATE INDEX`'s drain does not wait for it**, as it did while the `IX` was
  a transaction's (`index.md` §10.3: the drain passes read holders): a clean
  moves no value of a live column, and a dropped column is no index's key or
  covered column, so the run owes the building index nothing. A btree
  resumes by tuple key and a heap by page id. Where the statement cannot
  park it runs whole in its head, the same slices with no yield. A heap, a
  Transition-governed relation and an FK child are admitted - it frees no
  key. A relation with no dropped column, a `WHERE`, and an explicit
  transaction are `NotImplemented`, each at its byte.
- **The statement epoch** `[quiet-wrong]`: a statement whose `IS` a drop's
  `X` refused may read on with the layout it bound, in which the column is
  live, so nothing is cleaned until every core's running statements
  revalidated at or after the word this one's head published (W): the
  drop moved the word before it released its `X` (`catalog.md` CT2).
- **Per row, under the leaf's exclusive hold**, a heap's row at the rowid the
  walk read it at and never by its key, since a tombstone can stand with no
  Keystone index entry while the key names another slot (`index.md` IX1b)
  `[quiet-wrong]`: a row clean already is left;
  a row whose header writer is not resolved for every reader is left and
  waited for; otherwise every dropped cell is zeroed, its null bit set where
  it has one, and the row rewritten in place as `HEAP_OVERWRITE` at
  `kNoTxnId` keeping the header's writer and undo pointer - no version, no
  undo, no lock - and after the hold the spills those cells named are
  released. A resolved head has no reachable older version, and no writer
  but this pass turns a dirty image clean (an `UPDATE` copies the dropped
  cells, a rollback restores what its writer copied, and an `INSERT` placed
  over a tombstone whose dropped cell is dirty leaves that column's null bit
  clear, which reads as dirty).
- **The waits** - the epoch, an undecided writer, an older snapshot - poll
  in PURGE's loop for up to 1 s, then refuse `TXN_CONFLICT` - a row wait
  naming the key, the rows still blocked and the rows cleaned, the epoch's
  saying nothing was cleaned; the cleaned rows stay clean
  and a re-run finishes - a run again. The gate is asked once, at the head,
  and stays answered across the yields: a statement that begins after it
  publishes a word at or above W.
- **On an attempt that leaves no dirty row** it drops every column Cabin on
  a dropped position (a column `CREATE CABIN` takes no relation lock, so one
  can land there and no statement can name it), and flags each dropped
  column `kColumnSlotClean` in its transaction (superblock 32). Since CD-S1
  `EncodeRow` writes every new row clean.
- **Reply**: `PURGED DROPPED COLUMNS <t>: <k> column(s) clean, <n> row(s)
  cleaned, <s> spill(s) released`, then `, cabin <id> dropped` per swept
  Cabin.

**Reuse** (CD-S4). The `ADD` that takes a clean slot rewrites the dropped
column's `sys.columns` row in place - its oid, which is its Keystone word,
and its position kept, the new definition, `generation` + 1 - so the new
column has the dropped one's offset and bit, every older row reads NULL,
and a rollback restores the dropped clean row. Every `ADD` asks what names
the position it takes: a column Cabin there names no column and is dropped,
anything else refuses. A KWP load compares a digest of the relation's
column rows - position, oid, generation, flags less the clean bit, type,
width, name - at
every chunk, since the counts return to their old values across a drop, a
clean and a reuse.

**What is not built.** Resizing rows after a drop, so a declared column's
dropped bytes and a `SPARE 0` relation's are never reusable - `known-gaps.md`.

## 12. AL12 — `ALTER COLUMN ... TYPE`

`ALTER TABLE <t> ALTER [COLUMN] <c> TYPE <type>` is the one spelling: `SET
DATA TYPE`, `USING` and `MODIFY` are `NotImplemented` at their byte. Two
changes are made: a decimal's precision raised in the catalog (§12.1), and a
conversion through a free slot (§12.2). **What neither covers is
`NotImplemented` at the type's byte**, but a pair of types `CAST` does not
admit, which is `CAST`'s own `InvalidArgument`; the column's own type is
`AlreadyExists` there.

### 12.1 A decimal's precision raised

`decimal(p, s)` to `decimal(p2, s)`, `p2 > p`, both precisions at most 18 or
both above it (`catalog::RaisesDecimalPrecision`). Every stored cell already is
the value under the new type, so `len` on the column's `sys.columns` row is
overwritten and no row is read.

- **Atomicity and isolation are `DROP COLUMN`'s** (AL11): the relation `X`
  before the write, the prior image to the undo log, so `ROLLBACK` and mount
  recovery undo it. Readers are not isolated.
- **The column's statistics are no longer its own** (`plan-stats.md` PS31): it
  has none until it is gathered again. So too after a conversion.
- **It moves what an expression is typed as** (`types.md` §3.2b), never a
  stored value: a query-layer or `SET` operator over the column and one of the
  old type is refused by name, and a quotient of the column has fewer decimal
  places. A native comparison, join or aggregate reads the scale alone.
- **A view that names the column and a template that names the relation
  RESTRICT it**: their stored text would be typed again. **An index, a Cabin,
  an assertion and a plan do not**: none reads a precision. A join between the
  raised column and one of the old type keeps its probe (`parser-v2.md` §5,
  `index.md`), and an assertion's key is coerced by the column as the statement
  resolved it.

### 12.2 A conversion through a slot

Every other pair of types `CAST` admits, where the relation has a free slot
(vacant, or dropped and clean) and the new type's cell is at most a slot's 16
bytes. Each row's value becomes `CAST` of what it held; a pair or a value
`CAST` refuses is refused in `CAST`'s words, and no second conversion table
exists. `CAST` rounds a scale and does not refuse it. A `varchar`'s or
`bytea`'s width is its cell's, not a cap: a longer value spills. A `vector(N)` converts from a text and to one, out of the row; no N and no place becomes another (`types.md` §2g). A `char(n)`
refuses one.

    ALTERED COLUMN t.c TYPE int64: 900 row(s) converted, now column 3 of 3

- **The column ends where its slot is, and the reply says where**: a column's
  position is its display order and its layout's. An `INSERT` without a column
  list fills the columns in the new order, and AL11's positional rule holds from
  then on: the row that leaves its key out is refused where the relation
  declares its key. It keeps its name, its nullability
  (a converted `NOT NULL` column refuses NULL) and its Cabin policy.
- **Four steps under one relation `X`** (`ConvertColumnRun`): a pass that only
  reads, proving every row's writer resolved for every reader and every value
  convertible; the new column **placed dropped**, in a transaction that commits
  before a row is written `[quiet-wrong]`; a pass that writes each row's cell
  in place, header kept and no version made, **at the page and slot it was read
  from and never by its key** `[quiet-wrong]` (a heap's delete-marked slot can
  have lost its index entry and its key be another row's); and one transaction that drops the
  old column and gives the new one its name. The passes yield between slices;
  the relation's writers, and those of a relation that references it (D9(a)'s
  `IS`), wait for the whole statement; its readers wait for no lock of it, but
  share its core with its log writes (`known-gaps.md` KG-545).
- **All or nothing.** A refusal in the reading pass names the row's tuple key
  and changes nothing. A stop past the placing - a cancel, a crash - leaves the
  old column whole and a dropped column on the slot, which `PURGE DROPPED
  COLUMNS` frees. A delete-marked row's value refuses nothing.
- **A schema scan reads the last transaction's two rows as one**
  (`Catalog::ReplaceColumn` holds `sys.columns`' root over both). **Its rollback
  does not**: while the pair is put back, another core's scan can find no
  column of that name, and refuses the statement by name (`known-gaps.md`
  KG-543). It never finds two, and no cell is read under the wrong type.
- **An older build refuses the relation** by name where a converted column is
  `NOT NULL`, and reads no row of it.
- **Two waits come before a slot is taken.** An open writer, an open child
  writer and a positioned reader hold off the `X`, waited for as a rename waits
  (AL4a) and refused `TxnConflict` by the relation. A row an older snapshot
  still reads past is waited for up to `kPurgeHorizonWaitNs` with the `X` given
  back meanwhile, then refused `TxnConflict` by its key.
- **Refused inside an explicit transaction**, which stays usable: the statement
  is several transactions.
- **What `DROP COLUMN` RESTRICTs on refuses it by name, and an administrator's
  enabled plan over the relation does too.** Nothing is rebuilt.
- **A Cabin left on the slot's position is dropped**, before the first row is
  read and again in the last transaction `[quiet-wrong]`: it would answer for
  the converted column from a set that saw none of its rows. One created on the old
  column while the statement runs takes no relation lock: it stays on the
  dropped position, read by nothing, until `PURGE DROPPED COLUMNS`.
- A width changed within one text type, the type of the tuple key or of a
  column embedded in it, and a relation with no free slot are
  `NotImplemented`.
