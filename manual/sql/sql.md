# KDS SQL Reference

Everything a client can say to KDS in SQL, verified against the parser
(`src/parser/parser.cpp`, `include/kds/parser/ast.hpp`), the lexer
(`src/parser/lexer.cpp`), the dispatcher (`src/server/command_dispatcher.cpp`)
and the step compiler (`src/exec/step_compiler.cpp`) as of 2026-08-09.
Where a statement below is marked *verified*, the production was read in code;
nothing here is taken from a spec alone.

The server speaks a newline text protocol: one statement per line, one reply
per line (multi-row replies are a single response with embedded newlines).
Statements are case-insensitive. A trailing `;` is accepted and ignored on a statement the parser
reads. **Send these without one**, since the server reads it as part of the word
and refuses the statement: `BEGIN`, `START`, `COMMIT`, `ROLLBACK`, `ABORT`,
`PING`, `SYNC`, `STOP`, `SHOW`, `DESCRIBE`, `SET ISOLATION LEVEL`,
`SET DURABILITY` and `SET PRIORITY`. (`tools/ckdbs_cli.py -f` splits a script at
each `;` and sends none.)

The full statement list (the `Statement` variant in `ast.hpp`, plus the
dispatcher's own commands):

| Class | Statements |
|---|---|
| Session | `USE <namespace>` |
| DDL | `CREATE TABLE`, `CREATE NAMESPACE` / `DROP NAMESPACE`, `CREATE INDEX` / `DROP INDEX` / `REINDEX INDEX`, `CREATE ASSERTION` / `DROP ASSERTION`, `CREATE CABIN` / `DROP CABIN` |
| DML | `INSERT`, `UPDATE`, `DELETE` |
| Query | `SELECT` (joins, subqueries, `GROUP BY`, aggregates), `ANALYZE <select>`, `ANALYZE <update | delete>` |
| Hint | `WARM <relation> WHERE <keys>` |
| Waystone | `WAYSTONE ON <select>`, `WAYSTONE OFF <select>`, `WAYSTONE OFF <fetch_id>` |
| Transactions | `BEGIN`/`START`, `COMMIT`, `ROLLBACK`/`ABORT`, `SET ISOLATION LEVEL`, `LOCK ADVISORY` |
| Introspection | `SELECT ... FROM sys.<view>`; `SHOW META/TABLES/NAMESPACES/PAGE/PATTERNS/ACCESS/BUDGET/CABINS/INDEXES/FKEYS/ASSERTIONS/TRANSITIONS/CABIN_OPTIMIZER` and `DESCRIBE` as its shorter spellings |
| Session | `PING`, `SYNC`, `STOP` |

`DROP TABLE` and `ALTER TABLE` exist and are **catalog-only**, but for a
column's type conversion, which writes every row in place (see their
sections): a drop tombstones the oid and its pages are reclaimed after it
commits, a rename edits a label, and `ADD`/`DROP COLUMN` change a column's
catalog row and no stored row. The catalog is append-only apart
from those, `DROP CABIN`, `DROP INDEX`, `REINDEX INDEX`, `DROP ASSERTION`
and `WAYSTONE ON`/`OFF`, which sets or clears a bit on a `sys.patterns` row.

---

## 1. DDL

### CREATE NAMESPACE / DROP NAMESPACE

```sql
CREATE NAMESPACE ledger;
CREATE TABLE ledger.accounts (id int64, owner varchar) BTREE;
DROP NAMESPACE ledger;              -- only when nothing is in it
```

Grammar (verified):

```
CREATE NAMESPACE <name>;
DROP   NAMESPACE <name>;
```

**A namespace groups relations and scopes their names, and nothing else.**
It is not a separate storage area, it does not scope a transaction, and
since v3.0.0's M3 it decides nothing about cores: every statement runs on
the core its session is on, whatever namespaces its relations are in. Two
namespaces may each hold a relation of one name — see "Qualified names and
USE" below.

**Put relations that are joined, foreign-keyed or read together in one
namespace.** That is the grouping the engine records for a future use
(the relation's declared affinity) and the grouping a reader of the catalog
sees; today it changes no answer and no cost.

- `sys` and `public` are reserved and cannot be created or dropped. `sys`
  names the catalog views; `public` is every session's namespace until a
  `USE`.
- `DROP NAMESPACE` is **RESTRICT**: a namespace holding any relation is
  refused, and the refusal names one of the relations that blocked it.
  There is no `CASCADE`.
- A namespace is never created by being mentioned. `CREATE TABLE
  ordrs.line` when there is no `ordrs` is an error with the byte, not a new
  namespace — so a typo cannot become a silent second namespace.

```
> CREATE NAMESPACE ledger
CREATED NAMESPACE ledger oid=4001
> SHOW NAMESPACES
sys public ledger
> DROP NAMESPACE ledger
DROPPED NAMESPACE ledger oid=4001
```

### Qualified names and USE

Any relation name may be written `<namespace>.<relation>`, everywhere a
relation is named: `FROM`, every `JOIN`, inside a subquery, `INSERT INTO`,
`UPDATE`, `DELETE FROM`, `PURGE DROPPED COLUMNS FROM`, `REFERENCES`, `ALTER TABLE`,
`DROP TABLE`, `CREATE INDEX ON`, `CREATE CABIN ON`, `CREATE ASSERTION ON`,
`CREATE TRANSITION ON` and `DESCRIBE`.

**A relation's name is unique within its namespace.** `ledger.accounts` and
`trading.accounts` are two relations. A qualified name means the relation in
that namespace; an **unqualified name means the relation in the session's
namespace**, and only there — `public` until the session says otherwise:

```
USE <namespace>;
```

```
> CREATE NAMESPACE ledger
CREATED NAMESPACE ledger oid=4000
> CREATE TABLE ledger.accounts (id int64, owner varchar) BTREE
CREATED oid=4001
> SELECT * FROM accounts
ERR no relation named 'accounts' in namespace 'public'; 'accounts' is in namespace 'ledger' - write ledger.accounts (byte 14)
> USE ledger
USE namespace=ledger
> SELECT * FROM accounts
id,owner
> CREATE TABLE public.accounts (id int64) BTREE
CREATED oid=4004
> SELECT * FROM tables
ERR no relation named 'tables' in namespace 'ledger'; 'tables' is a catalog relation: read it as sys.tables (byte 14)
```

(Transcript from the debug text surface; a namespace name is matched
exactly, so `USE LEDGER` is `no namespace named 'LEDGER'`.)

- There is no search path: a relation in another namespace is reached only
  by its qualifier, and the refusal names the qualifier to write.
- An unqualified `CREATE TABLE` creates in the session's namespace.
- `USE` lasts for the connection, may be given inside a transaction, and is
  not undone by `ROLLBACK`. An unknown namespace is refused with its byte,
  and `USE sys` is refused.
- **The catalog is read only as `sys.<view>`**: `SELECT * FROM sys.tables`.
  A bare `tables` is no relation of the session's namespace and the refusal
  says `read it as sys.tables`; no statement other than a `SELECT` of a view
  names a catalog relation.
- A KWP load names its relation `ns.t`, or `t` for `public`'s.

### CREATE TABLE

```sql
CREATE TABLE accounts (id int64, owner varchar, balance decimal(10,2)) BTREE;
CREATE TABLE trades   (id int64, sym varchar, qty int64) BTREE;
```

Grammar (verified):

```
CREATE TABLE [<namespace>.]<name>
                    ( <col> <type> [NULL | NOT NULL] [PRIMARY KEY] [REFERENCES <parent>]
                     [CABIN | CABIN AUTO | NO CABIN]
                     [, ...] [, PRIMARY KEY (<col> [BITS <n>], ...)] ) [HEAP | BTREE] [EXPLICIT] [SPARE <n>];
```

- **Column names are unique ignoring case.** `(id int64, a int64, A int64)`
  is refused at the later name's byte: `ERR column 'A' repeats column 'a'
  (names are unique ignoring case) (byte <n>)`, and so is an exact repeat.
  A name is at most 63 bytes; a longer one is refused at its byte. The
  same holds for a table's name and an index's.
  **Case is ignored everywhere a column is named**: `SELECT A` reads `a`,
  and so do a `WHERE`, an `ORDER BY` and a `SET` value; `UPDATE ... SET A`,
  an `INSERT` column list, `DROP COLUMN A`, `RENAME COLUMN A TO b`,
  `CREATE INDEX`, `CABIN`, `ASSERTION` and `TRANSITION` resolve `A` to `a`
  the same way. `SET ID = ...` on a relation whose tuple key is `id` is the
  tuple key. A relation's own name is not covered by this.

- **`SPARE <n>` reserves `n` column slots** (0 to 64, default 0) for
  `ALTER TABLE ... ADD COLUMN` (below). Each slot is 16 bytes plus one null
  bit in every row, used or not, so the row size is fixed for the life of
  the relation and an `ADD` writes no row. A relation created without it
  has no slot and can take neither an added column nor a converted one (`ALTER
  COLUMN ... TYPE`), and none can be reserved later: reserve one or two on a
  relation whose columns are likely to change, and none on one of narrow, fixed
  rows. `sys.tables` shows `spare_slots` and `spare_free`. `SPARE` is an identifier, not a reserved
  word; a count past 64 or a second `SPARE` is refused with its byte.

- **The storage clause defaults to `BTREE`**: a clustered B+ tree on the
  tuple key. With no `PRIMARY KEY` that key is the relation's first column,
  which must be an integer type.
- **`PRIMARY KEY` declares the relation's key, on either kind** - on one
  column (`<col> <type> PRIMARY KEY`) or as a list (`PRIMARY KEY (<col>,
  ...)`), of up to eight columns, none `NULL`. What the engine makes of it
  is decided once, from the declaration, and never changes:

  | the declared key | on a `BTREE` | on a `HEAP` |
  |---|---|---|
  | one `int64`, the first column | **the tuple key itself** - the relation exactly as without the keyword | **the tuple key itself**, visible and named by an `INSERT` or issued |
  | `int8`, `int16`, `int32`, `date` and `bool` columns, and any integer column with `BITS`, of 52 bits or less together (`int32`; `(int32, int16)`; `(w_id BITS 12, o_id BITS 26)`) | **embedded**: the key is the row's identity, with no index. Rows are stored in key order | a unique index beside a hidden tuple key |
  | anything else - wider, or a string, an `int64` without `BITS` beside another column, a decimal | **refused** | a unique index beside a hidden tuple key |

  - **Recommended: one `int64` first column.** It is the only form with no
    second structure and none of the limits below. Where the key is several
    columns or another type, see Choosing a primary key, below.
  - **A key that is neither the tuple key nor embedded needs a `HEAP`** -
    one wider than 52 bits together, or holding a string, a decimal or an
    `int64` that `BITS` cannot bound:

    ```
    CREATE TABLE shipment (carrier varchar(16), tracking int64, state int32,
                           PRIMARY KEY (carrier, tracking)) HEAP;
    ```

    A `BTREE` stores its rows in the key's order, so it refuses such a key.
    **`BTREE` is what a table with no storage clause is**, so write `HEAP`
    out. The refusal says which it is, at the key's byte: `this key takes 64:
    give an integer column fewer in the key's list (a BITS <n> holds 0 to 2^n
    - 1), or declare the table HEAP`. Where a narrower type holds the values
    (`int32` or `int16` for `int64`), or `BITS` does (below), the key embeds.
    A key's columns are among the table's first 255.
  - **A `HEAP`'s key that is a unique index** may change: `UPDATE t SET <key
    column> = ...` moves the key and the row stays the same row. A value
    is free the moment no live row holds it - after a `DELETE`, or a move
    off it. A string column of the key is ordered by its first 32 bytes
    and compared in full, so keys that share those bytes cost each read
    and each insert a lookup per such key: make keys differ inside them.
    A deleted row's space and its key's dead index entries are reclaimed in
    the background. The entries of key values a row moved off stay until a
    `PURGE INDEX $pkey_<oid>` (the name `sys.indexes` shows); a server
    started with `index_purge_driver = on` purges them by itself
    (`manual/server/server.md`).
  - **An embedded key** is the row's id: an `UPDATE` that assigns a key
    column moves the row to its new key (UPDATE, below: one row, named by
    the whole key with `=`), the column cannot be dropped, and a deleted
    key can be inserted again. In return a row is found by its key in one descent,
    and a range of the key (`a = 1 AND b BETWEEN 10 AND 20`, or `a = 1`
    alone) reads rows stored side by side. Its largest key - the largest
    value of every column together, where the key fills all 52 bits - is
    refused. `ON CONFLICT` arbitrates by it - no target, or `(a, b)` in any
    order - and a join on every key column descends to the row by it.
  - **`BITS <n>` after a key column's name makes room for a wider key.** The
    column then holds 0 to 2^n - 1 and takes `n` of the key's 52 bits, where
    without it the column takes its type's whole width (`int8` and `bool` 8,
    `int16` 16, `int32` and `date` 32):

    ```
    CREATE TABLE order_line (
      w_id int32, d_id int32, o_id int64, ol_number int32, qty int64,
      PRIMARY KEY (w_id BITS 12, d_id BITS 4, o_id BITS 26, ol_number BITS 6)
    ) BTREE;                                               -- 48 of 52 bits
    ```

    - It takes `int8` (up to 7), `int16` (15), `int32` (31), `int64` and
      `uint64` (52), and no negative value. It is written in the list only,
      and not for a `HEAP` or for a single `int64` key, which need none.
    - **A value outside the bound is refused**, by an `INSERT`, a load, a
      template or an `UPDATE` of the key: `ERR primary key column 'd_id'
      is BITS 4, 0 to 15, and cannot hold 16 (byte <n>)`.
    - **In a `WHERE` it is an ordinary value that no row has**: `d_id = 16`
      finds nothing, `d_id BETWEEN 5 AND 999` finds 5 to 15, `d_id != 16`
      finds every row.
    - **The bound never changes.** A table that outgrows one is made again
      with a wider one, so leave room (Choosing a primary key, below).
  - **A statement that names the whole key is found by it**, a write as
    well as a read: `UPDATE`, `DELETE` and `SELECT ... FOR UPDATE ...
    WHERE a = 1 AND b = 2` go to the row, as they do for every unique
    index.
  - `DESCRIBE` and `sys.columns` show the key: `primary_key` is a column's
    place in it, from 1, or 0, and `key_bits` the bits it takes in an
    embedded key, `NULL` for any other column.
- **`HEAP` declares a relation stored as data pages in no key order**, each
  row at a fixed place for its life, and every key access goes through an
  index that names that place. A full scan reads the pages, in no promised
  order - write `ORDER BY` for one. Its key, the **Keystone**, is one of two:
  - **a single `int64` `PRIMARY KEY` declared first**, under any name
    (`id int64 PRIMARY KEY`, or `PRIMARY KEY (id)` in the list): that column is the key, visible, named
    by an `INSERT` or issued when omitted, unique, never updated. An `int64`
    primary key declared anywhere but first is refused at its byte.
  - **anything else** - no primary key, or one of several columns or of
    another type: the engine adds a hidden `int64` key in front of your
    columns, issued per row. `SELECT *`, `RETURNING *`, `DESCRIBE` and
    `sys.columns` show only your columns, and a positional `INSERT` supplies
    exactly them. A primary key you declared is then a unique index beside
    it. A key named into such a heap - the KWP load's field 0, or an
    `INSERT` naming `keyidentity` - must be above every key the heap has
    placed, so a deleted key is never named again: a load names its keys
    ascending.

  **`keyidentity` reads any relation's key by name** - the hidden one
  included - in a select list, a `WHERE`, an `ORDER BY`, `RETURNING` and an
  `INSERT` column list; it is reserved and names no table, column, index,
  namespace or alias. A statement the query layer answers (SELECT, below)
  cannot read it, and neither can an `INSERT ... SELECT`'s source. A deleted row's space is reused once no index names
  it, by a background release. A `HEAP` relation may carry secondary
  indexes, Cabins, assertions and Transitions and be an FK child and an FK
  parent. A heap's deleted rows are retired, and their space taken back,
  by that background release; no statement retires them.
  `sys.tables.clustered_type` reads `HEAP`, `BTREE`, or `CHAIN` for a system
  relation. **A volume made before superblock 45 does not mount** here: a
  row's key was then 48 bits. `manual/server/server.md` §7 says how to move
  its tables.
- **There is no key mode.** A relation whose tuple key is a column takes a
  caller-named one or issues one when `INSERT` omits it, so nothing about keys is declared
  here. `EXPLICIT` is still accepted and **does nothing** — it states what is
  true of every relation, so old scripts keep working. `ASSIGNED` is refused:
  `ERR the ASSIGNED key mode no longer exists (byte <n>) - every relation
  takes a caller-supplied tuple key or issues one when INSERT omits it, so
  there is nothing for this word to select`.
- **The words are order-free**: `BTREE EXPLICIT` and `EXPLICIT BTREE` are the
  same statement. Each *category* may appear at most once, and a repeat is
  refused with its byte (`ERR CREATE TABLE takes one storage word - HEAP or
  BTREE - and this is the second (byte <n>)`) rather than resolved
  last-one-wins: `HEAP BTREE` names two different relations.
- The words are ordinary **identifiers**, not reserved (see the appendix) — a
  column may still be named `explicit` or `btree`.
- **`EXPLICIT` does not change the storage default.** `CREATE TABLE t (...)`
  and `CREATE TABLE t (...) EXPLICIT` are both `BTREE`.
- At least one column is required.
- The optional per-column suffixes come in a **fixed order**: nullability,
  then `REFERENCES`, then the cabin policy. Two optional suffixes in either
  order would be a grammar with two spellings of one declaration.
- **Columns are `NOT NULL` by default — the opposite of standard SQL.**
  A column that says nothing refuses `NULL`; writing `NULL` after the type
  opts it in, and writing `NOT NULL` spells the default out loud for
  standard-minded schemas. This is deliberate (null.md D1): a
  nullable-by-default rule would have silently reinterpreted every
  `CREATE TABLE` written before the feature existed. Consequences: a
  declared tuple key (the first column, except on a `HEAP`) may not be `NULL`; neither may any index
  key or covered column (D2 — `IS NULL` answers by scan); a nullable
  column costs its relation a tail bitmap byte per 8 nullable columns,
  and a relation with none costs nothing.

**The Keystone contract (tuple key).** On a `BTREE` with no
`PRIMARY KEY`, or with a single `int64` one, the first column *is* the tuple
key; so is a `HEAP`'s declared `int64` `PRIMARY KEY`. Every other table's is
hidden (above): it is `keyidentity`, and what follows about naming or omitting
a key is not said of it.

- It must be declared with an integer type (`catalog::CheckKeystoneColumn`,
  checked at CREATE TABLE).
- **Where its values come from is decided per `INSERT`, not per relation.**
  Supply a value in the tuple key's position and that value *is* the key; omit it
  and the engine issues one. Both work on every such relation, and one statement
  may mix the two across its rows.
- **An issued key clears every key you named before it.** The relation
  keeps a high-water mark, `DESCRIBE`'s `next_id`, which every named key at
  or above it advances past itself. So naming 500 and then omitting the key
  gives 501. An issued key that meets a key another session named at the
  same moment is drawn again; after 8 such draws the `INSERT` is refused
  `AlreadyExists` (see the error table). Issued keys ascend in the order
  they are issued.
- **A named key may be any key not already bound, in any order, on a
  `BTREE` relation.** There a row is placed where its key sorts, so after `tuple_key = 100`,
  `tuple_key = 99` is placed, and a multi-row `VALUES` may name its keys in any
  order. A named key is refused because of its value for **exactly two
  reasons**, each naming the key's byte in the statement, and nothing is
  written:
  - **duplicate**, `AlreadyExists`: a live row with this key exists
    (`ERR duplicate tuple key <k> already present at page <p> slot <s>
    (byte <n>)`), or a deleted one whose key is not free yet (`ERR
    duplicate tuple key <k>: held by a deleted row whose key is not free
    yet (page <p> slot <s>) (byte <n>)`; see below). A key named twice in
    one statement is a duplicate at its second row;
  - **exhausted**, `OutOfRange`: the key is outside `[1, 2^52 - 1]`
    (`ERR tuple key <k> is outside the Keystone id space [1,
    4503599627370495] (byte <n>)`) — zero, negative, too large, or a literal
    too long for 64 bits.

  **A key whose insert rolled back is free**, and naming it again places
  it. **A key whose row was deleted is free too**, once the `DELETE` has
  committed: naming it again places a new row, with nothing run first. A
  transaction that started before the delete still reads the deleted row,
  and one transaction may delete a key and insert it again. A named key
  meeting another session's uncommitted insert of the same key waits for
  that session to commit (then `AlreadyExists`) or roll back (then
  placed); one meeting an uncommitted `DELETE` of it waits the same way
  (placed if it commits, `AlreadyExists` if it rolls back); one meeting a
  committed row that another session is updating is `AlreadyExists` at
  once. **On a `HEAP` table with an `int64 PRIMARY KEY`** a deleted key is
  free once no running transaction can still read the deleted row: until
  then an `INSERT` of it is refused `TXN_CONFLICT retryable=1` (an
  autocommit `INSERT` waits up to 1 s first), and a transaction cannot
  insert again a key it deleted itself (`ALREADY_EXISTS`). A named key can also wait on another session's
  open write over a range that covers it. Every `BTREE` page's rows stay in
  key order however keys arrive, so `ORDER BY <tuple key>` costs nothing (see
  ORDER BY). No relation refuses a named key for being below the keys it
  already holds.
- **An `UPDATE` that assigns it moves the row to the new key**, one row at a
  time, named by its key with `=` (UPDATE, below). A `HEAP`'s tuple key and
  a hidden one are never updated.
- It cannot carry a Cabin — a cabin on the tuple key is refused with the
  position of the `CABIN` keyword.
- Ids are unique, never gapless.

**Per-column cabin policy** (verified in `ParseCreateTable`):

```sql
sym varchar CABIN          -- a Cabin is created now (n=1)
sym varchar CABIN AUTO     -- the engine may decide: the Cabin controller, when cabin_optimizer is on
sym varchar NO CABIN       -- never, by any route
sym varchar                -- unset, which reads as auto
```

Unset and `AUTO` are stored as different values so the catalog keeps the
difference between "nothing was said" and "the engine may decide".
A column declared `AUTO` behaves exactly as an undeclared one: both are
eligible for the Cabin controller (`docs/spec/cabin-controller.md`), which
creates Cabins from runtime access statistics and drops the ones it created
while `cabin_optimizer` is on (off by default, experimental). A Cabin the
controller created is read only by a statement whose plan names it
(`CREATE PLAN ... ACCESS <table> CABIN (<column>)`, under SELECT); until
then it changes how no statement runs. `NO CABIN` keeps a column out of
every route, the controller's included.

**Foreign keys** (built and enforced, FK-M1..FK-M5):

```sql
CREATE TABLE orders (id int64, account_id int64 REFERENCES accounts, amount int64) BTREE;
```

- No parent column is written **and none may be**: the parent side is always
  the referenced relation's Keystone id. `REFERENCES accounts(id)` is refused
  (`Unsupported`) — it would spell out the only thing it could mean.
- **A parent whose tuple key is hidden is referenced by its
  `keyidentity`.** The child's column always holds the parent's tuple key;
  where the parent declared another primary key, read that id when you
  insert the parent (`INSERT ... RETURNING keyidentity`) or afterwards by
  its key (`SELECT keyidentity FROM accounts WHERE branch = 1 AND no =
  100`), and store it in the child. The parent's primary key may then
  change without touching its children, and a key value deleted and
  inserted again is another parent, which no earlier child references.
  A reference by the primary key's own value is not built.
- v1 is RESTRICT-only and fail-fast. INSERT/UPDATE of an fk column checks the
  parent exists; DELETE of a parent checks for live children and stops at the
  first one. Violations answer `ERR FK_VIOLATION retryable=0 ...`.
- **A parent being inserted or deleted is waited for, not refused**: the
  check holds the statement until that transaction commits or rolls back
  and then runs it again, wherever in the instance the writer is. A parent
  being updated is read as present, since an update keeps the row and its
  key. A `DELETE` that meets a
  child row being written still answers `ERR TXN_CONFLICT retryable=1 ...`,
  and so does a wait that runs out of time.
- `SHOW FKEYS` lists declarations. CASCADE / SET NULL do not exist (FK-M6,
  out of v1 by decision F2).

### Choosing a primary key: `BTREE`, `HEAP` and `BITS`

A `BTREE` table stores its rows in the order of its primary key, and has 52
bits to do it in. A `HEAP` stores them in no order and finds them through an
index, so its key may be of any type and width an index takes. The kind and
the bounds are fixed when the table is made.

| your key | declare | what you get |
|---|---|---|
| one integer from 1 to 2^52 - 1, yours or issued by the engine | `id int64 PRIMARY KEY`, first, `BTREE` | the fastest form: one descent, no index |
| several integers, dates or flags, the largest value of each known | `BTREE`, with `BITS` where they do not fit | one descent, no index, and rows that share leading columns stored side by side |
| a string, a `uuid`, a `timestamp`, a decimal, or several columns with an integer whose largest value you cannot name | `HEAP` | any such key; a read by it goes through its unique index |
| one `int64` that may be 0, negative or above 2^52 - 1, such as another system's 64-bit id | `HEAP` with no `PRIMARY KEY`, and `CREATE UNIQUE INDEX` on it | the value whole: a single `int64 PRIMARY KEY` is held to 1 to 2^52 - 1 on a `HEAP` too |
| a key of either row above, on a table read mostly by ranges of an `int64` | `id int64 PRIMARY KEY` first, `BTREE`, and `CREATE UNIQUE INDEX` on the other columns | rows in `id` order, the other key enforced by its index |

- **Choose a `BTREE` when you read rows by the key's leading columns** - an
  order's lines, an account's days. Those rows are on neighbouring pages, where
  a `HEAP` fetches each from wherever it was put.
- **Choose a `HEAP` when the key's values change**, or when you cannot say how
  large they will get. A `BTREE` changes one row's key a statement and
  refuses it for a row a foreign key references; a `HEAP`'s key that is a
  unique index changes like any column, and the rows that reference it are
  untouched.

**How to choose `BITS`.** `BITS n` holds 0 to 2^n - 1:

| n | largest value | n | largest value |
|---|---|---|---|
| 1 | 1 | 20 | 1,048,575 |
| 4 | 15 | 24 | 16,777,215 |
| 7 | 127 | 26 | 67,108,863 |
| 8 | 255 | 30 | 1,073,741,823 |
| 10 | 1,023 | 32 | 4,294,967,295 |
| 12 | 4,095 | 36 | 68,719,476,735 |
| 16 | 65,535 | 40 | 1,099,511,627,775 |

1. Put the columns in the order you read by: those you pin with `=` first,
   the one you range over after them.
2. For each, write the largest value it will **ever** hold, not today's, and
   take the smallest `n` that holds it.
3. Add the bits up, a column without `BITS` at its type's width. Past 52, the
   key is a `HEAP`'s.
4. **Give the bits left over to the column that grows with time**, here `o_id`.
   `(w_id BITS 12, d_id BITS 4, o_id BITS 26, ol_number BITS 6)` leaves 4. At
   one order a second in a district, 26 bits last two years, and `o_id BITS 30`
   lasts 34.

`BITS` changes what the key admits, not the column's type or the row's size. A
column that must hold a negative value takes no `BITS` and counts its type's
width; an `int64` that must cannot be in a `BTREE`'s key beside another
column.

**When a bound is outgrown**, the rows there stay and every statement about
them works; only a row past the bound is refused, `OutOfRange`: `ERR primary
key column 'd_id' is BITS 4, 0 to 15, and cannot hold 16 (byte <n>)`. Nothing
warns before that, and `SHOW BUDGET` does not measure it: compare `SELECT
MAX(<column>)` with the column's `key_bits` in `sys.columns`. To widen it,
with the table's writers stopped:

1. Make a second table. Its bounds together still take at most 52 bits; where
   they cannot, make it a `HEAP`:

   ```sql
   CREATE TABLE order_line_new (
     w_id int32, d_id int32, o_id int64, ol_number int32, qty int64,
     PRIMARY KEY (w_id BITS 12, d_id BITS 8, o_id BITS 26, ol_number BITS 6)
   ) BTREE;                                                  -- 52 of 52 bits
   ```
2. Copy the rows: `INSERT INTO order_line_new SELECT w_id, d_id, o_id,
   ol_number, qty FROM order_line`. One statement places at most
   `max_insert_rows` rows (1,024 by default), so copy a larger table by ranges
   of its key.
3. **Make each table that references it again too.** A child holds its parent's
   `keyidentity`, and **a row's `keyidentity` is another number under other
   bounds** (only a wider `BITS` on the key's first column alone leaves it).
   Read `SELECT keyidentity, <key columns>` from both parents, match them on
   the key, and write each child row into a new child table with the new
   number in place of the old. A number copied unchanged may be another
   parent's, and nothing would refuse it. Do this in a client: `INSERT ...
   SELECT` does not read `keyidentity`.
4. **Keep the child's own ids**, for the tables that reference it in turn. Where
   its tuple key is hidden and it is a `HEAP`, read its `keyidentity` too and
   name it in the `INSERT`, in ascending order; left out, each row is issued a
   new one. Where it is a `BTREE` whose primary key includes the reference, its
   ids change with its parent's: treat it as a parent, and go on down.
5. Compare `SELECT COUNT(*)` of each table and its copy.
6. Drop what refuses the old tables' `DROP`, keeping its text: their
   assertions, and the views, templates and enabled plans that name them.
   Then, outside a transaction, `DROP TABLE` the old children, the old parent
   after them, and `ALTER TABLE ... RENAME TO` the old names.
7. **After the renames**, create again those, and the indexes, Cabins and
   transitions, which went with the old tables. An assertion, a view or a
   template made on a new table before its rename refuses the rename.

### DROP TABLE (built 2026-08-10, DT1-DT7 / DT01-DT05)

```sql
DROP TABLE <name>
```

**Catalog-scoped**: the relation becomes unreachable, its name frees
immediately, and its oid is tombstoned — never reissued — so stale
advisory structures keyed by the dead oid can never mis-attribute.

**Its pages are reclaimed after the drop commits**: the tree, every index
tree, the var-heap chain and the anchor go back to the allocator, and a
later `CREATE` reuses their ids. The file never shrinks. Two conditions
gate the free:
- **Durability.** No page is freed before the log's redo start has moved
  past the drop's commit. That is at the next checkpoint or two, and at a
  mount with more than one core it waits for every core's first
  checkpoint.
- **Readers.** No page is freed while a statement that could still read the
  relation is running.

A drop that rolls back frees nothing. A crash in the middle of a reclaim is
finished by the next mount. `SHOW META` reports `pages_allocated`,
`pages_freed`, `pages_reused` and `reclaim_pending`, and the pages no
structure of the relation reaches - a failed split's, a failed
`CREATE INDEX`'s - stay allocated.

- **It waits for a statement already reading or writing the relation**
  (2026-09-09). A scan that is already walking finishes against a live
  schema instead of failing part way, and an open transaction that has
  written a row of the relation is waited for until it commits or rolls
  back. Two things follow for a client: a `DROP TABLE` can now sit for a
  while, and one that waits more than 1 second is refused with a
  retryable conflict rather than dropping the table - so a drop issued
  against a busy relation may need retrying. A read that *starts* after the
  drop has begun is not waited for and still sees the drop early, which is
  the "not isolated" entry below, unchanged.
- **RESTRICT, named**: a foreign key referencing the relation as parent
  blocks (declared-level — an empty child still blocks; drop the child
  first), and so does an assertion on it (drop it first).
- **Dependents drop with it**: its indexes, Cabins (catalog rows and
  in-memory sets), columns and child-side foreign keys.
- Patterns and trails naming the dead relation die quietly (advisory);
  `sys.access_stats` ghosts stay until a restart, keyed by an oid that
  cannot return.
- **Atomic inside a transaction as of 2026-08-16**: `ROLLBACK` restores
  the relation and its rows. Unlogged still, so a committed drop is no
  more crash-durable than any catalog write.
- **Not isolated, and this one is visible to users.** Between the `DROP`
  and the `COMMIT`/`ROLLBACK` that resolves it, *other* sessions already
  see the relation as gone; if the transaction rolls back, it returns.
  The rows are never at risk — data pages are untouched — but the schema
  change is early. Isolating it needs undo records for catalog rows,
  which is not built (`docs/spec/ddl-transactional.md` §5a).

### ALTER TABLE (renames built 2026-08-10, AL1-AL9; `ADD`/`DROP COLUMN` BW, v3.2.0; `ALTER COLUMN ... TYPE` v3.7)

```sql
ALTER TABLE <t> RENAME TO <new>
ALTER TABLE <t> RENAME COLUMN <old> TO <new>
ALTER TABLE <t> ADD [COLUMN] <col> <type> NULL
ALTER TABLE <t> DROP [COLUMN] <col>
ALTER TABLE <t> ALTER [COLUMN] <col> TYPE <type>
```

Every form but a type conversion is **catalog-only**: it changes catalog rows and no stored row,
so it costs the same on ten rows and on ten billion. A rename changes a
label. Identity is the oid, so nothing dangles — foreign keys still
enforce, indexes and Cabins still serve, all with no re-declaration.

- **A new column name - `ADD COLUMN`'s or `RENAME COLUMN`'s - may not equal
  another live column's ignoring case**: `ERR the relation already has a
  column named 'a' (names are unique ignoring case)`, with the new name's
  byte. A column may be renamed to its own case variant (`RENAME COLUMN a
  TO A`), but not to the name it already has, and a dropped column's name
  is free in any case.

- **`ADD COLUMN`** places the column in the relation's lowest free slot
  (`CREATE TABLE ... SPARE n`). Every row that predates it reads `NULL`
  there.
  - **It must say `NULL`.** A column is `NOT NULL` unless declared `NULL`,
    and the rows that predate it have no value, so `ADD COLUMN c int64` and
    `... NOT NULL` are refused `NOT_IMPLEMENTED`; there is no `DEFAULT`.
  - **One slot, at most 16 bytes.** Every integer, `bool`, `date`,
    `timestamp`, `uuid`, `float64`, `interval` and `decimal(p, s)` up to 38 digits fits, as does
    `char(N)` with N ≤ 16. A string column is `varchar(16)` and a byte column
    `bytea(16)`, which
    hold a value of any length: up to 13 bytes are stored in the row and a
    longer value spills to the var-heap. A `vector(N)` of any N fits, outside the row; `IN ROW` is refused here. A wider `varchar(N)` or `char(N)`
    is refused, naming the slot, and so is a bare `varchar` unless the
    instance's `kds.inline_cell_width` is 16 (it is 64 by default).
  - `REFERENCES` and a cabin clause are refused (declare a foreign key at
    `CREATE TABLE`; `CREATE CABIN` after the `ADD`). Because the column is
    nullable, it cannot be indexed or carry a Transition.
  - With no vacant slot, `ADD` takes the slot of a dropped column that
    `PURGE DROPPED COLUMNS` has cleaned, and every older row reads the new
    column as NULL. With neither - none reserved, or all taken - it is
    refused `NOT_IMPLEMENTED`: adding the column would rewrite every row.
    The refusal says when a cleaning would free a slot.
- **`DROP COLUMN`** flags the column. Its name is free for an `ADD` or a
  `RENAME` once the drop commits (at once for an `ADD` in the dropping
  transaction), and it leaves `SELECT *`, `DESCRIBE`, `sys.columns`
  and positional `VALUES`, which count the remaining columns. Its bytes stay
  in every row until `PURGE DROPPED COLUMNS` cleans them (§3), and its slot
  is free for an `ADD` only after that. The row size never shrinks.
  - Refused for the tuple key, and for a column an index keys or covers,
    a foreign key names, a Transition governs or a Cabin is on, each named.
    Any column of a relation that carries an assertion is refused too,
    naming the assertion.
- **`ADD` and `DROP COLUMN` are transactional**: each takes the relation
  exclusively, waiting for open writers and positioned readers (refused
  `TXN_CONFLICT` after 1 s), and `ROLLBACK` - or a crash before the commit
  - undoes it. Another session's *read* can see the undecided column set:
  a column missing from `SELECT *`, or an added one reading `NULL`, before
  the commit. It never sees a wrong value.
- **`ALTER COLUMN ... TYPE` raises a decimal's precision** without reading a
  row: the scale stays, and both precisions are at most 18 or both above
  it. It is transactional as `DROP COLUMN` is, and every stored value reads as
  it did. Statements can change, because `(p, s)` is an expression's type:
  `a + b` or `SET b = a` over two columns that no longer share one is refused
  by name, and a quotient of the column has fewer decimal places (`w / 3` is
  `0.67` over `decimal(38,2)` where it was `0.666666666666666667` over
  `decimal(19,2)`). A view that names the column, and a template that names
  the relation, refuse the statement; drop it first.
- **`ALTER COLUMN ... TYPE` converts to any other type `CAST` allows, through a
  free `SPARE` slot**, when the new type's cell is at most 16 bytes
  (`varchar(16)`, `bytea(16)` and a `vector(N)` outside the row hold a value of any length). Every value
  becomes `CAST` of itself: a decimal's scale is rounded, not refused.
  - **The column moves to its slot's place, usually last**, and the reply says
    where: `ALTERED COLUMN t.c TYPE int64: 900 row(s) converted, now column 3 of
    3`. Check every `INSERT` that names no columns: its values fill the new
    order, and the form that leaves the key out is refused from then on.
  - It is all or nothing. A value `CAST` refuses is named by its row's key and
    nothing is changed. A cancel or a crash leaves the column as it was, and may
    leave a dropped column that `PURGE DROPPED COLUMNS` frees.
  - The relation's writers, and those of a relation that references it, wait for
    the whole statement: 0.3 to 0.7 s a million rows with the log in memory, up to
    10 s on an NVMe drive. Readers take no lock against it, but one
    on the same core can stall while a slow drive takes the log. An
    undecided writer, or a snapshot older than a row's last write, is waited for
    up to 1 s, then answered `TXN_CONFLICT`.
  - It is refused inside `BEGIN`, and by what refuses `DROP COLUMN` and by an
    enabled plan over the relation. The old column's slot is freed by `PURGE
    DROPPED COLUMNS` only if it was itself in a `SPARE` slot.
- A change with no free slot, of a text's width, or of the tuple key answers
  `NOT_IMPLEMENTED` with a position: it would rewrite every row (invariant 13).
  The column's own type is `ALREADY_EXISTS`.
- **Assertions RESTRICT both renames** (and `DROP COLUMN`, above): the
  stored canon is the declaration's text, so a rename of a relation
  carrying one refuses, naming it — drop, rename, re-declare. `ADD COLUMN`
  is not refused.
- **Patterns are allowed to die**: statements against the old name stop
  matching stored patterns and trails, which costs replay speed, never a
  row. A rename ends the opt-in for the old name's shapes; issue
  `WAYSTONE ON` with the new name to opt them in again.
- The tuple key column renames like any other (identity is the Keystone word,
  not the spelling); a `sys.*` relation refuses; a taken name is
  `AlreadyExists`.
- A rename is logged and durable but **not transactional**: `ROLLBACK` does
  not undo it.
- **A rename takes the relation exclusively** for its statement (since
  2026-10-21), so it cannot land inside a `CREATE ASSERTION` building on the
  relation. It waits for the relation's open writers, open writers or
  creators of a relation that references it, a positioned reader's
  statement, `PURGE DROPPED COLUMNS`, a KWP load, and an index, assertion
  or Transition build (refused `TXN_CONFLICT` after 1 s in which the holder
  makes no progress; a build that keeps advancing is waited out), and is
  refused `TXN_CONFLICT` if the name moved to another relation while it
  waited.
  Inside an explicit transaction that has written the relation, or written
  or created a relation referencing it, it is refused `TXN_CONFLICT` at
  once - a statement cannot wait for its own transaction. None of these
  refusals fails the transaction; after the own-transaction refusal, end
  the transaction, then re-issue the rename. After the transaction's own
  `ADD` or `DROP COLUMN`, or `CREATE` or `DROP INDEX`, on the relation, a
  rename is admitted.

### CREATE INDEX / DROP INDEX (built, IX01-IX16)

```sql
CREATE INDEX ix_owner ON accounts(owner) COVERING (balance);
DROP INDEX ix_owner;
```

- Multi-column keys: up to `kMaxIndexKeyColumns` (8) key columns and
  `kMaxIndexCoveredColumns` (8) covered columns. The caps refuse, never
  truncate, and the parser names the byte of the offending column.
- A `BTREE` relation and a `HEAP` may each carry one; a system relation may not.
- **`CREATE UNIQUE INDEX`** (BX) refuses any write that would give two live
  rows the same key value, with `ERR unique index '<name>' on (<columns>):
  (<values>) is already held by tuple key <n> (byte <n>)`. It is the one
  way to declare a unique key: `UNIQUE` in `CREATE TABLE` and `ALTER TABLE
  ... ADD CONSTRAINT` are not accepted.
  - **What counts is the latest committed state**, not your snapshot: a row
    deleted, rolled back or moved off the key frees it; your own
    transaction's uncommitted rows count, so `DELETE` then `INSERT` of one
    key inside one transaction works.
  - **An undecided writer of the key is waited for.** The statement waits
    for its `COMMIT` (then refused) or `ROLLBACK` (then admitted). Two
    exceptions answer `TXN_CONFLICT retryable=1` instead of waiting: the
    second or later row of a multi-row `INSERT`, and a KWP load row past its
    chunk's first, because those statements have already written rows.
  - **Checked per row, immediately.** `UPDATE t SET k = k + 1` over
    consecutive keys is refused on the first row whose new value another
    row still holds, although standard SQL would accept it.
  - Building one over existing duplicates is refused, naming both rows'
    tuple keys; the pages the attempt filled are given back, so retrying
    does not grow the file.
  - Reads are unchanged: a unique index answers queries exactly as an
    ordinary one does. `SHOW INDEXES` has a `unique` column (1 or 0).
- Maintenance is append-only; DELETE does not touch an index; there is no
  index-only scan (no visibility witness exists outside the tuple), so
  `COVERING` buys avoided base descents, nothing more.
- **A key column past the ones a query enters by still filters.** On
  `(a, b, c)`, `WHERE a = 1 AND c = 3` reads the entries of `a = 1` and fetches
  only the rows whose entry holds `c = 3`; any of `=`, `!=`, `<`, `<=`, `>`, `>=`
  with a literal does, in a `SELECT`, an `UPDATE` and a `DELETE`. `ANALYZE`
  counts the entries dropped so, or by a covered column of a `SELECT`, as
  `index_filtered`. A string key is indexed by its first 32 bytes, so a value
  equal in those is fetched and compared there.
- **A plain `CREATE INDEX` outside a transaction builds online** (CI):
  writes to the relation keep running while it fills, on any core,
  and each maintains the new index itself. It first waits for the writes
  that were already open when it started - a transaction left open past
  the lock family's 1 s bound refuses it `TXN_CONFLICT`, and no index is
  created; run it again. No query uses the index until it is
  complete. A write that asks for the relation exclusively while the build
  waits on it - `ALTER TABLE`, `DROP TABLE`, a `CREATE INDEX` inside the
  same transaction - is refused as a deadlock.
- `CREATE UNIQUE INDEX`, `REINDEX INDEX`, `DROP INDEX`, and a `CREATE INDEX`
  inside `BEGIN` **wait** for every open write to the relation and for a
  statement already reading it, and hold new writes until they commit or
  roll back - on any core. Like `DROP TABLE`, a wait that reaches the lock
  family's 1 s bound is refused `TXN_CONFLICT`.
- `SHOW INDEXES` lists them.
- **A dropped index's pages are returned** (BY, v3.2.0). They are not freed
  at the `DROP INDEX` itself: once the drop is committed, checkpoints have
  moved the recovery start past it, and every statement that started
  before it has ended, a
  background job frees the tree and they are reused by later allocations
  (the data file never shrinks). The same happens to the tree of a
  `CREATE INDEX` that rolled back. A crash in between only defers it to
  the next start.

### REINDEX INDEX (BY, v3.2.0)

```sql
REINDEX INDEX ix_owner;
-- REINDEXED INDEX name=ix_owner index_oid=12 replaced=9 root=4410
```

Builds the index again from the relation's current contents: the same key
and covered columns, the same `UNIQUE`, the same name, under a new
`index_oid` (`replaced=` names the old one). Because index maintenance is
append-only, an index keeps entries for rows that no longer exist - rolled
back inserts, deleted rows the engine retired - and for every earlier value an
`UPDATE` moved an indexed or covered column away from; a rebuild leaves
out each of them that no running transaction can still read. A deleted row
not yet retired keeps its entry, and a row inserted again at its key with
the same indexed values takes that entry as its own.

- **Autocommit only.** Inside `BEGIN` it is refused `NOT_IMPLEMENTED`, and
  the transaction goes on.
- It **waits** like `DROP INDEX`: for every open write to the relation and
  every statement already reading it, and holds new writes until it ends.
- Queries answer exactly as before; the old tree's pages are returned as a
  dropped index's are.
- A refused rebuild changes nothing: the old index stays and serves.
### PURGE INDEX

```
PURGE INDEX ix_owner;
-- PURGED INDEX name=ix_owner entries=2711 skipped_rows=0 attempts=3
```

Takes out of a live index the entries `REINDEX` would leave out - rolled
back inserts, retired rows, earlier values no running transaction can still
read - and, unlike `REINDEX`, the entries of a deleted row once every
running transaction sees the delete. **Writes go on while it runs**: it
works 16 leaves at a time, holding the relation the way a writer does -
never the `REINDEX`'s exclusive hold - and gives everything back and lets
other statements on its core run between two batches.

- **Admin, autocommit only.** Inside `BEGIN` it is refused
  `NOT_IMPLEMENTED`, and the transaction goes on.
- **A row being written is passed over**, its entries kept, and counted in
  `skipped_rows=`; running it again later takes them.
- **A primary key's index is named as `sys.indexes` shows it**: `PURGE
  INDEX $pkey_4012`. The engine made it and no other statement names it.
  It is what takes out the entries of key values a row moved off; those of
  deleted rows the `HEAP` takes out itself.
- **A server started with `index_purge_driver = on` runs the same purge by
  itself** over a relation's indexes once enough of its rows were deleted,
  or updated in a value an index carries (`manual/server/server.md`); the
  statement is then for the moment an administrator wants it done now.
- Queries answer exactly as before. The tree keeps its pages: a leaf left
  thin is refilled by later inserts, and only `REINDEX` returns pages.
- **Each leaf keeps its first entry**, so at most one dead entry a leaf
  survives.
- A spilled `COVERING` value an `UPDATE` assigned again keeps its old
  entry: such churn is never purged.
- If a statement holds the relation exclusive for longer than the lock wait
  limit, or it is refused part-way, it stops with what it removed and says
  so; running it again goes on. A `DROP` or `REINDEX` of the relation from
  another connection can in turn be refused `TXN_CONFLICT` while a long
  purge runs; it can be run again.
- Refused on an index still being built (`TXN_CONFLICT`), and on a server
  with no lock table (`UNSUPPORTED`).

- **A relation's anchor page holds at most 679 index slots**, and a dropped
  index keeps its slot until its pages are returned, so on a relation whose
  slots are all taken `REINDEX` is refused `RESOURCE_EXHAUSTED` until that
  happens.
- `REINDEX TABLE` and other forms are refused `INVALID_ARGUMENT`.
- Inside one transaction, `DROP INDEX x` followed by `CREATE INDEX x` is
  accepted: the name is free to the transaction that dropped it.

### CREATE ASSERTION / DROP ASSERTION (built and **enforcing**, AST01-AST10)

```sql
CREATE ASSERTION seat_cap ON bookings GROUP BY (flight_no) CHECK COUNT(*) <= 180;
CREATE ASSERTION risk_cap ON positions GROUP BY (desk) CHECK SUM(exposure) < 1000000;
DROP ASSERTION seat_cap;
```

Grammar (verified — the grammar *is* the supported predicate class, AS2):

```
CREATE ASSERTION <name> ON <table> GROUP BY (<col> [, ...])
    CHECK { COUNT(*) | SUM(<col>) } { < | <= } <non-negative integer literal>
```

- `GROUP BY` is mandatory and parenthesized (unlike SELECT's). No cap on the
  list length.
- Only `COUNT(*)` and `SUM(<column>)`; only `<` and `<=`. Both operators map
  to one enforced ceiling (`< N` means `<= N-1`), computed once at parse.
- Refused with a position: `>` / `>=` (a lower bound would need DELETE and
  decreasing-UPDATE checks, which is exactly what v1 excludes), `=`
  (enforcing it needs the lower-bound half; reading it as `<=` would enforce
  something other than what was written — AS11 as revised 2026-08-08),
  `MIN`/`MAX`/`AVG` bounds, `COUNT(<column>)`, `DISTINCT`,
  `DEFERRABLE` / `NOT DEFERRABLE` / `INITIALLY ...` / `NOT VALID`.
- A `GROUP BY` column or the `SUM` column that is the relation's tuple key
  is refused `NOT_IMPLEMENTED` at that column's byte: an `INSERT` is checked
  before its tuple key is issued. A stored assertion over the tuple key
  found at a restart comes up `enforcing=0`, and its relation's writes are
  refused until `DROP ASSERTION`.
- `!=` and a negative or non-literal bound are `InvalidArgument` (simply
  wrong, not a pending decision). `COUNT(*) <= 0` / `< 1` are refused as
  degenerate — a group exists only because it holds a row.
- **Status, plainly: declared, validated at CREATE, and enforced on the
  write paths.** A prior description of this feature as "enforcing nothing"
  is stale — since AST07 (2026-08-09) INSERT is admission-checked before the
  row id is allocated, UPDATE per its delta, and a violation answers
  `ERR ASSERTION_VIOLATION retryable=0 ...` naming the group and the
  *enforced* ceiling. A `DELETE`, or an `UPDATE` that moves a row to
  another group, is checked too where it removes a **negative** `SUM`
  value from a group: removing it raises the sum, and the statement is
  refused when the group would then pass its ceiling. Rows are judged one
  at a time in the order the statement meets them, so a multi-row `DELETE`
  removing values of both signs can be refused although the group would
  fit once all were gone; delete the positive values first. Every other
  `DELETE` is unchecked. **Room an open transaction made is not room for
  another until it commits**: while a transaction that deleted a row,
  moved it to another group, inserted a negative `SUM` value or lowered one
  is undecided, another transaction's write into that group is checked as
  if it had not (refused, or waiting for its decide where the statement can
  wait), since its `ROLLBACK` would put the amount back. The transaction
  itself may use the room it made. CREATE scans the relation synchronously and fails on
  already-violating data; an unsettled (in-flight-written) relation is
  refused retryably. ~~The one caveat: after a restart the surviving catalog
  row honestly reports `enforcing=0` until recovery (which does not exist)
  can replay the directory~~ — **stale, corrected 2026-08-26**: recovery has
  replayed the directory at every mount since 2026-08-12 (RC07), so an
  assertion enforces immediately after a restart; `SHOW ASSERTIONS` still
  reports `enforcing=0` for the one whose directory could *not* be rebuilt,
  which is the honest remainder rather than the ordinary case.
- **On a multi-core instance an assertion is one constraint for the
  instance.** `CREATE ASSERTION` builds on the core it runs on, and a write
  arriving on any core is checked against the same aggregate; two sessions
  on two cores inserting into a group with room for one row get one row
  and one `ASSERTION_VIOLATION`. `SHOW ASSERTIONS` answers the same from
  every core. `CREATE ASSERTION`'s success line carries no
  `built_by_core=` and `SHOW ASSERTIONS` no `enforced_by_core=` field any
  more. A `CREATE ASSERTION` waits for every open write to the relation,
  and a write arriving while it builds waits for it to finish - on any
  core - so the new constraint counts every row.
- **A volume mounted by an older server that lacks a column's type** loses
  the assertions of that column's relation. A server from before `uuid`,
  `float64`, `interval`, `bytea` or `vector` mounts a volume that holds one and refuses the relation's statements by
  name; back on this server, an assertion on that relation reports
  `enforcing=0` and the relation refuses writes until `DROP ASSERTION` and
  `CREATE ASSERTION`. No row is changed.

### CREATE TRANSITION / DROP TRANSITION (built and **enforcing**, BV, v3.2.0)

```sql
CREATE TRANSITION order_status ON orders(status)
  ON INSERT ('NEW')
  ON UPDATE ('NEW' => 'CHECKED', 'CHECKED' => 'FINALIZED',
             'NEW' => 'CANCELLED', 'CHECKED' => 'CANCELLED')
  ON DELETE FROM ('NEW', 'CANCELLED');
DROP TRANSITION order_status;
```

A Transition is a column's allowed state changes. It is checked per row,
from the row alone (`docs/spec/transition.md`).

What each clause allows:

- **`ON INSERT`**: the states a row may be inserted in.
- **`ON UPDATE`**: the `old => new` moves an UPDATE may make. Assigning the
  current value again is allowed. An UPDATE that does not assign the column
  is not checked.
- **`ON DELETE FROM`**: the states a row may be deleted from. Leave it out
  and every DELETE is allowed.

`ON INSERT` and `ON UPDATE` are required, in that order. Together they make
a path property hold without any history being stored: with the
declaration above, a row reaches `FINALIZED` only through `CHECKED`.

Rules:

- **The state column.** It is `NOT NULL`, of an integer type, `char(N)` or
  `varchar(N)`, and not the tuple key. A column carries at most one
  Transition. A state is an integer or a string literal matching the
  column, and every state must be reachable from an `ON INSERT` state.
  `=>` is written without a space.
- **Existing rows.** `CREATE` scans the relation and refuses if a row's
  state is not named in the declaration. It does not check how a row got to
  its state.
- **Violations.** A violating write answers
  `ERR TRANSITION_VIOLATION retryable=0 transition '<name>' on column '<c>': ...`
  and, like every failed write, fails its transaction.
- **When `CREATE`/`DROP` take effect.** They wait for open writes to the
  relation and commit at the statement, never with the session's
  transaction. `SHOW TRANSITIONS` lists them.
- **A deleted key is free** on a relation that carries a Transition as on
  any other: an `INSERT` naming it places a new row, which must start at an
  initial state.
- **`DROP TABLE`** removes the relation's Transitions in autocommit. Inside
  an explicit transaction it is refused while one stands: `DROP TRANSITION`
  first.
- **`ALTER TABLE RENAME COLUMN`** keeps the Transition. It names the column
  by position.

### CREATE VIEW / DROP VIEW (built, DP, v3.2.0)

```sql
CREATE VIEW open_orders (order_id, customer, amount) AS
    SELECT id, cid, amount FROM orders WHERE status = 1;
SELECT order_id, amount FROM open_orders WHERE customer = 7;
DROP VIEW open_orders;
```

A view is a named `SELECT`, stored as its text (`docs/spec/view.md`). Its
name is a relation name: no table and view share one in a namespace, and
`ns.v` reaches a view in another. `CREATE VIEW` and `DROP VIEW` are `admin`'s,
and **transactional** - inside `BEGIN`, a `ROLLBACK` takes them back, and no
other session sees an uncommitted view.

- **Columns.** The column list names them; without one, each is named by
  its select-list item. Two columns of one name, or an expression with no
  name, are refused: write a column list.
- **The body's unqualified names mean the view's namespace**, whoever reads
  it. A `SELECT *` body is the columns live at the create, stored expanded:
  a column added to the table later does not appear in the view.
- **A body is refused at its create** if it does not compile - an unknown
  column, a relation that does not exist.
- **No `CREATE OR REPLACE VIEW`**: a view's body never changes. `DROP VIEW`,
  then `CREATE VIEW` - a new view, with a new oid, so no plan or trail made
  through the old one applies to it.
- **Nesting**: a view may read views, eight levels deep.

**How a view is read.** A view whose body is one plain block - one table or
inner joins, conditions, plain columns - is **absorbed**: the statement runs
exactly as if its body had been written out in place, so its conditions
combine with yours, its keys and indexes are used, and `ANALYZE` shows its
tables as `<table> AS <view>.<binding>`. Any other body (`GROUP BY`,
`DISTINCT`, `ORDER BY ... LIMIT`, a set operation, a select-list `AS`) is
read as a derived table: the whole body runs, then your conditions filter
its rows. `CREATE VIEW` warns when a body is of that kind, and
`sys.views.absorbable` says which a view is.

A view's base columns are not yours to name: `SELECT amount FROM v` reads
the view's `amount` and refuses a column the view does not list.

**Plans.** A statement through a view is its own shape, apart from the same
statement written over the tables. `CREATE PLAN` names a view's tables by
the view's path - `ORDER (v.o, v.c)` - and an enabled plan made through a
view must be dropped or disabled before `DROP VIEW`.

**What a view protects.** While a view reads a table, `DROP TABLE`, `ALTER
TABLE ... RENAME`, renaming or dropping a column the view's text names, and
adding a column whose name its text writes are refused, naming the view;
`DROP NAMESPACE` is refused while it holds a view, and `DROP VIEW` while
another view reads it.

**What names a view.** A `SELECT`, a write's `FROM`, `INSERT ... SELECT`,
`ANALYZE`, `WAYSTONE ON`, `CREATE PLAN`, `ADVISE PLAN` and `DESCRIBE`.
`SELECT ... FOR UPDATE` through a view over one table locks that table's
rows. Nothing writes through a view: `INSERT`, `UPDATE`, `DELETE`, `PURGE DROPPED COLUMNS`,
an index, a Cabin, an assertion, a transition or a foreign key naming one
is refused `NOT_IMPLEMENTED`. There is no materialized view.

### CREATE EXTENSION / DROP EXTENSION (built, FP-S2)

```sql
CREATE EXTENSION bucket;
SELECT id FROM t WHERE bucket.thousand(amount) = 3;
DROP EXTENSION bucket;
```

An extension is a module linked into the server at build time
(`kds_server --version` lists them) that adds scalar functions. It does
nothing until an administrator creates it; its functions are always written
qualified, `<extension>.<function>(...)`, and are admitted in a `WHERE`
comparison only - a `SET` value, a select-list expression and a Cabin's key
refuse one by name. Calling a function of a linked extension that is not
created is refused `Unsupported`, naming `CREATE EXTENSION`; an unknown
extension or function is `InvalidArgument`. Both statements are admin and
autocommit only. `DROP EXTENSION` is refused while a view, plan, Cabin
key, assertion, Transition or template names one of its functions. `SELECT * FROM
sys.extensions` and `sys.functions` list what is linked, created and
callable (`docs/spec/extension.md`, `manual/extension/README.md`).
An extension created in a server whose build no longer links its module, or
links it at another interface version, reads `unavailable` in
`sys.extensions` (its `problem` says why); a statement calling it is refused
`Unsupported`, naming it, and a plan naming it reads `invalid`. Drop it with
`DROP EXTENSION`.
A created extension's `kImmutable` function may key a Cabin, `CREATE CABIN ON
t (bucket.thousand(v))`; `sys.cabins.key_origin` and `supplier` say so, and
while its module is unavailable that Cabin is unserved and every write to its
relation is refused until the module returns or the Cabin is dropped.

### CREATE TEMPLATE / ALTER TEMPLATE / DROP TEMPLATE / CALL (built, FQ-S1; carriage and `CHECK` since GB-S2; stored plans since GB-S3)

```sql
CREATE TEMPLATE transfer (src int64, dst int64, amt decimal(18,2)) AS
  UPDATE accounts SET balance = balance - $amt WHERE id = $src;
  UPDATE accounts SET balance = balance + $amt WHERE id = $dst;
  INSERT INTO transfers (src, dst, amt) VALUES ($src, $dst, $amt);
END;

CALL transfer(41, 7, 100.00);
-- CALLED transfer statements=3 rows=1,1,1

DROP TEMPLATE transfer;
SELECT name, namespace, parameters, statements, state FROM sys.templates;
```

A templated transaction is a body of statements registered once and called
as **one transaction**: the call begins it, the body's end commits it, and
any refusal rolls the whole call back (`docs/spec/template.md`).

- `CREATE TEMPLATE` and `DROP TEMPLATE` are `admin`'s and autocommit only.
  The name is unique in the instance; the template belongs to the namespace
  it was created in and is called from that namespace.
- At most 16 parameters, typed `int8`/`int16`/`int32`/`int64`, `decimal`,
  `decimal128`, `char`, `varchar`, `date`, `timestamp`, `uuid`, `float64`, `interval`, `bytea`, `vector(N)` or `bool`, named in
  the body as `$name`.
- The body is 1 to 64 `INSERT`, `UPDATE`, `DELETE`, `SELECT` and `CHECK`
  statements, each ended by `;`, then `END`. A `SELECT` that carries nothing
  is the body's last statement. Transaction control, `SET`, DDL and `CALL`
  are refused `Unsupported` at their byte; `RETURNING` with no `INTO` and
  `WITH` are not built.
- **A statement carries values to the statements after it**:

  ```sql
  CREATE TEMPLATE transfer (src int64, dst int64, amt decimal(18,2)) AS
    SELECT balance INTO $bal FROM accounts WHERE id = $src FOR UPDATE;
    CHECK ($bal >= $amt);
    UPDATE accounts SET balance = balance - $amt WHERE id = $src
      RETURNING balance INTO $src_after;
    UPDATE accounts SET balance = balance + $amt WHERE id = $dst;
    INSERT INTO ledger (account, delta, balance_after) VALUES ($src, 0 - $amt, $src_after);
  END;
  ```

  `SELECT <columns> INTO $a, ... FROM ... FOR UPDATE`, `UPDATE ... RETURNING
  <columns> INTO $a, ...` and `INSERT ... VALUES (<one row>) RETURNING
  <columns> INTO $a, ...` bind new names, at most 32 a body, each once; a
  later statement reads one wherever a parameter stands. The statement must
  name one row - its `WHERE` pins the tuple key or a whole unique key by
  equality - and a carrying `SELECT` must be `FOR UPDATE`, so the row is
  held until the call ends. A carried column is `NOT NULL` and an integer,
  a decimal, a string, a date, a timestamp, a `uuid`, a `float64`, an `interval`, a `bytea` or a `vector`. A carrying statement that
  finds no row refuses the call (`ERR ... the statement found no row`); its
  row is not sent to the client.
- **The first row of a key range** is carried by `SELECT ... INTO $a FROM
  <table> WHERE <key range> ORDER BY <tuple key> LIMIT 1 FOR UPDATE`; a
  second call that meets the same row waits for the first to finish, then
  takes the next.
- **`INTO $a, ... OPTIONAL`** (a locking read or an `UPDATE`) binds nothing
  where no row is found instead of refusing the call: each later statement
  that reads one of those names is skipped, counted `0`, and the reply ends
  ` skipped=<k>`. A `CHECK` or a body's last `SELECT` that reads such a name
  is refused at `CREATE TEMPLATE`.
- **`UPDATE ... RETURNING SUM(<column>) INTO $x`** carries the sum of an
  integer column over every row the `UPDATE` wrote, as an `int64`; no row
  written is no row (refused, or unbound under `OPTIONAL`), and an overflow
  is `ERR OUT_OF_RANGE`.
- **A key may be computed** in a `WHERE`'s compared value from integers,
  parameters and carried names with `+ - * / %` and parentheses:
  `WHERE id = $w * 100 + $d`, `ol_key BETWEEN $o * 100 AND $o * 100 + 99`.
  It is folded once at the call; overflow is `ERR OUT_OF_RANGE` and a zero
  divisor `ERR INVALID_ARGUMENT`, each at its operator's byte. A value that
  begins with `(` is read as a subquery: write `0 + (...)`.
- **`CHECK (<predicate>)`** is a predicate over the parameters and the
  carried names - no column, no subquery - written as a `SET` value is and
  typed at `CREATE TEMPLATE`. Where it is false or unknown the call is
  refused `ERR CHECK_VIOLATION retryable=0 CHECK (...) does not hold ...`
  and everything the call wrote is rolled back.
- Registration checks the body's shape and binds and compiles every
  statement, running none: an unknown relation or column and a mistyped
  expression are refused at `CREATE TEMPLATE`, at their byte. A parameter
  is typed as declared - declare a value read as a date `date`. What is
  left to the call (a bare literal's type against its column, a `SELECT`
  with grouping or an outer join, `INSERT ... SELECT`) is refused there,
  naming the template, the statement's ordinal and its byte in the stored
  source (`docs/spec/template.md` §2).
- A template holds the relations and views it was bound to: their `DROP`,
  `RENAME` and their columns' `RENAME` and `DROP` are refused until `DROP
  TEMPLATE`. `sys.templates`' `state` reads `bound`.
- `CALL` takes literals, one per parameter (`NULL` for any). It is refused
  `Unsupported` inside a transaction. Its reply is one row count per
  statement, after the last statement's rows where that is a `SELECT`.
- A call needs `readwrite` where its body writes, else `readonly`.
- A relation or view a template's body names cannot be dropped or renamed,
  nor its columns renamed or dropped, until the template is dropped.
- **Each statement's plan is fixed at `CREATE TEMPLATE`** (GB-S3,
  `docs/spec/template.md` §4b). An `UPDATE`, a `DELETE` and a `SELECT` that
  neither locks nor carries run under one `PLAN` clause: the statement's
  own where the body wrote one, else the plan the server finds at
  registration - the tuple key or the unique index a write's `WHERE` names,
  the chain a `SELECT`'s search gives - stored with the template. A stored
  clause outranks an administrator's plan for the statement's shape.
  `sys.templates`' `plans` column lists each statement's clause and who set
  it (`written`, `registration`, `replan`, `admin`), and `revision` counts
  the changes. An `INSERT`, a locking read, a write its `WHERE` finds by a
  range or a walk and a `SELECT` with grouping or an outer join store no
  plan and are planned at each call.

  ```
  ALTER TEMPLATE transfer REPLAN;                       -- derive every plan again
  ALTER TEMPLATE transfer REPLAN STATEMENT 2;           -- derive one
  ALTER TEMPLATE transfer REPLAN STATEMENT 2 PLAN (ACCESS accounts TUPLE_KEY);
  ```

  `ALTER TEMPLATE ... REPLAN` is `admin`'s and autocommit only, and changes
  plans alone: no form changes a statement. Statements are numbered from 1.
  A clause the statement cannot take - an index the relation does not have,
  a statement that takes no clause - is refused at its byte and the
  template is unchanged. The reply is `ALTERED TEMPLATE name=<name>
  revision=<r> plans=<k>`. Nothing derives a plan again on its own: after a
  load, a new index or a change of `join_order`, run `REPLAN`. A `PLAN`
  clause names no `$name`, and a `SELECT` with grouping, an outer join or a
  `sys` view takes no clause - written or set, it is refused.
- **`CREATE TEMPLATE`, `ALTER TEMPLATE` and `DROP TEMPLATE` run one at a
  time, and not beside a `CREATE PLAN`, `ALTER PLAN` or `DROP PLAN`**: one
  that meets another is refused `TxnConflict` ("another template or plan
  DDL is running; retry") and has written nothing. Send it again.
- **An index a template's plan pins, and the unique index a carrying
  statement's one row is found by, cannot be dropped** until the pin is
  replanned away or the template dropped; `DROP INDEX` names the template.
- **The server keeps a template's definition and its statements' parses,
  and nothing compiled**: a call reads no catalog row after the template's
  first and parses no statement whose parse is kept, and compiles each of
  its statements under its plan.
  `sys.templates`' `kept` column says whether the definition is held and
  `kept_parses` how many of its statements' parses are. A
  `TxnConflict` is retried by calling again; the server retries no call.

### CREATE CABIN / DROP CABIN (built, CB01-CB11; expressions and predicates since AQ)

```sql
CREATE CABIN ON accounts(owner);
CREATE CABIN ON trades (DATE(ts));
CREATE CABIN ON orders (state = 'closed' AND amount > 1000);
DROP CABIN ON trades (DATE(ts));
```

- A Cabin is named by what it is on — its table and its key — never by a
  name of its own. The key is a column, an **immutable** function of columns
  (`DATE(ts)`; `NOW()` is refused), or a **conjunction** of comparisons of a
  column or an immutable call with a literal (`=`, `<`, `<=`, `>`, `>=`, `!=`,
  `IS [NOT] NULL`). Refused, at their byte: `OR`, `NOT`, `BETWEEN` (write its
  two bounds), `IN`, `LIKE`, a subquery, a comparison of two columns, `=
  NULL`, a key reading only the tuple key or no column, a second Cabin on the
  same key (conjuncts in any order are one key), a comma-separated column
  list (multi-column keys are not built).
- Refused on the tuple key and on a `NO CABIN` column, whoever asks — as a
  column Cabin or as any input of a key.
- **What is served.** `DATE(ts) = '2026-10-01'` from a `DATE(ts)` Cabin; a
  range of `ts` bounded on both sides (`BETWEEN`, or `>=`/`>` with `<=`/`<`)
  from the sets of every day it touches, when every one of those days has
  been observed and they number no more than `cabin_max_values`; and a
  statement whose WHERE carries **every** conjunct of a predicate Cabin,
  written exactly - `amount >= 1001` is not `amount > 1000`. Every other
  statement walks; no answer changes either way. A column renamed is a key
  kept (keys name columns by position); a column a key reads cannot be
  dropped until the Cabin is.
- The expression and predicate forms wait for open writes to the relation,
  as `DROP INDEX` does.
- `DROP CABIN` is refused inside the transaction that created the table with
  the Cabin; commit it first.
- **A join on a cabined column.** `ON i.k = o.k` with a Cabin on `i(k)`
  answers each outer row whose key the Cabin has seen from its set. Every
  other outer row is answered from an in-memory copy of the inner table,
  read once for the statement on the first such row - the same copy a join
  on a column with no Cabin uses (`ANALYZE`'s `inner_built`,
  `build_rows`, `build_probes` beside `cabin_hits` and `cabin_misses`).
  The exception is the row that makes the Cabin see a key, its second
  sight of it: that row still reads the whole inner table, unless another
  session's write is in flight, in which case the Cabin records nothing and
  the copy answers that row too. So a join over keys that never repeat
  costs one read of the inner table, and the statement in which many keys
  are seen for the second time costs one read per such row. The copy is
  bounded by `join_build_max_rows` (65,536 rows by default): past it, every
  row the Cabin has not seen reads the inner table. `join_build_max_rows =
  0`, or a plan's `BUILD <table> OFF`, turns the copy off; no reply changes
  either way. A correlated `EXISTS` over a cabined column uses the copy
  too: its reads of the inner table stop at the first match, the copy
  holds what they have reached, and a later row's read starts where the
  last one stopped.
- `SHOW CABINS` lists them, with each one's `shape` (`column`, `expression`,
  `predicate`) and `key`. Entry sets are memory-resident and do not survive
  a restart; only the catalog row persists.
- `SHOW CABINS` no longer prints `scope_declines`: every walk covers the
  whole relation, so no probe falls through for its scope.

### CREATE PATTERN / DROP PATTERN — withdrawn

These statements existed and were removed on 2026-08-31. **A pattern is a
case the engine identifies by fingerprint and tracks by statistics**; there
is no way to declare one by name. What replaced the declaration's one
useful effect - asking the engine to remember a shape - is
`WAYSTONE ON <select>` (§4, "WAYSTONE ON / WAYSTONE OFF"), which sets a
bit on the shape's own row and stores no name and no text. `SHOW PATTERNS`
lists the shapes ever opted in that way, each row identified by its
`fetch_id` in decimal: the statement's shape with its select list left
out, so `SELECT a ...` and `SELECT COUNT(*) ...` over the same
`FROM ... WHERE` share one row and one trail. `ANALYZE` prints a
statement's `pattern_id` (its whole shape) and its `fetch_id` in hex, the
second being the one to look for in `SHOW PATTERNS` and the one
`WAYSTONE OFF` takes. A row whose `fingerprint_version` is not the
server's was opted under an older build; its `waystone` column reads 0 and
it is never used. A row's `use_count` and `last_seen` read 0: executing a
pattern writes its trail and nothing to its row, so a repeated read makes
no logged write.

`CREATE PATTERN ...` now answers the ordinary refusal for an unknown
`CREATE` target, and `$name` parameters are refused wherever they are
written — the token stays reserved for a future extended protocol's named
binds.

---

## 2. Types

Registered in `sys.types` (verified in `src/catalog/catalog.cpp`):

| Declared name | Storage | Notes |
|---|---|---|
| `int8`, `int16`, `int32`, `int64` | 1/2/4/8 bytes | a declared tuple key (the first column) must be one of the integer types |
| `uint64` | 8 bytes | full range preserved via the literal's digit text |
| `bool` | 1 byte | |
| `varchar` | one tagged cell of `inline_cell_width` (64) bytes | longer values spill to the var-heap; at most 1 MiB, `OutOfRange` past it |
| `varchar(N)` | one tagged cell of **N** bytes | `N` is this column's `inline_cell_width`, `16 ≤ N ≤ 4096`; a value longer than `N − 3` spills — `N` is a width, **not** a length cap |
| `char` | 1 byte | `char` alone is `char(1)` |
| `char(N)` | N bytes | zero-padded; a longer value is refused, and a value containing a NUL byte is refused |
| `date` | int32, days since 1970-01-01 | literal: `'2026-08-09'` |
| `timestamp` | int64, microseconds since the epoch, UTC | literal: `'2026-08-09 12:00:00'` |
| `uuid` | 16 bytes, in the order the text writes them | literal: `'123e4567-e89b-12d3-a456-426614174000'`, exactly this 36-character form in either case, shown in lower case; ordered by its bytes, which is the text's order; any key but a tuple key, a foreign key's or a transition's; no function makes one |
| `float64` | 8 bytes, IEEE 754 binary64 | literal: `12.5`, `'12.5'`, `3`, or with an exponent in quotes, `'1e-3'`; finite values only, `-0` stored as `0`; `SUM` and `AVG` refused; any key but a tuple key, a foreign key's or a transition's |
| `interval` | 16 bytes: months, and microseconds | literal: `'1 day'`, `'-1 month 2 hours'`, `'2.5 seconds'`; equal or not, never ordered, so no key of any kind, no `ORDER BY`, `MIN` or `MAX` |
| `bytea`, `bytea(N)` | one tagged cell, as `varchar`'s | any bytes; literal: hexadecimal digit pairs in quotes, `'00ff'`, shown in lower case; ordered by its bytes; any key but a tuple key, a foreign key's or a transition's |
| `vector(N)`, `vector(N) OUT OF ROW`, `vector(N) IN ROW` | N `float32`, 1 ≤ N ≤ 4096, outside the row or in it | literal: `'[0.1, -2, 3e-4]'`, exactly N finite numbers; equal or not, never ordered, and no key of any kind; three distances are functions |
| `decimal(p,s)`, p ≤ 18 | int64 unscaled + scale | TY01-TY11; both arguments **mandatory** |
| `decimal(p,s)`, 19 ≤ p ≤ 38 (DESCRIBE shows it as `decimal128(p,s)`, a name only: declare it as `decimal(p,s)`) | int128 | a separate type, never a widening of the 8-byte one |

- **A bare `decimal` is refused, never defaulted** — a default scale is a
  silent decision about someone's money, and only the parser can still tell
  "said nothing" from "said zero". A bare `char` and a bare `varchar` are
  *not* refused: `char` is the standard's `char(1)`, and a bare `varchar`
  takes the instance's `inline_cell_width` — neither decides what a stored
  value means.
- **`varchar(N)` declares a cell width, not a maximum length.** This is a
  deliberate divergence from standard SQL. `N` is the number of bytes the
  column's cell occupies in every row; a value longer than `N − 3` is stored
  out of line in the var-heap rather than refused, and reads back
  identically either way. The only length refusal is 1 MiB. Choose `N` to keep your common values inline, not to
  constrain what may be stored. **A wider `N` costs page space, and little
  log**: the cell occupies `N` bytes in every row on its page, but a row's
  log record leaves out its zero bytes wherever that makes the record
  shorter (it did for every row record measured), so the unused part of a
  cell is not logged. Measured with a 12-byte value in `varchar(16)`, `varchar(64)` and
  `varchar(256)`: an `UPDATE` of another column logged 247, 249 and 254
  bytes a row, and an `INSERT` 274, 303 and 440 - the insert's growth is
  the leaf splits a wider row brings sooner, not the row's own record.
- **`char(N)` pads with zeros, not spaces**, and compares byte-wise over the
  unpadded value — so `'ab'` and `'ab '` are different values. There is no
  `PAD SPACE` collation. A `char` value may not contain a NUL byte, because
  the type reads back to the first one; use `bytea` for arbitrary bytes.
- **A value longer than a page (8144 bytes) is stored in pieces**, for
  `varchar` and `bytea` alike, up to 1 MiB.
  - Reading a row's long value reads a page for each 8 KB of it, and writing
    one logs about twice its bytes: name the columns a query needs, not `*`.
  - **An `UPDATE` that assigns a value stored outside the row gives the old
    one's space back** once no transaction can read it, and the table's next
    values use it: a value of the same length its place, any value a page on
    which nothing else is left. The file does not shrink, and an open
    transaction holds every value superseded since it began. Kept until the
    table is dropped: the values superseded before the server had this, those
    still waiting when it stops, and all of them under `varheap_reuse = off`.
    An `UPDATE` that assigns other columns copies no long value, except a
    tuple key's, which writes the row again.
  - A result row must fit one 16 MiB frame: a longer one is refused
    (`RESOURCE_EXHAUSTED`).
  - `sort_max_rows` and `join_build_max_rows` count rows, not bytes: an
    `ORDER BY` or a join holding long values is bounded by neither.
  - Writing a row takes 64 free buffer-pool frames, one more for each
    value stored outside the row and one for each 8 KB of a long one, 193 for a value of 1 MiB; a pool that cannot give them refuses the statement.
- **Widening is refused in every spelling.** `ALTER TABLE … TYPE
  varchar(M)` over a `varchar` would rewrite every row of the relation, since a row's size is
  a schema constant (invariant 13).
- **`float64` is an approximation, and money is a `decimal`.** A literal is
  rounded to the nearest double, and a value is shown in the fewest digits
  that read back to it (`0.1`, `100000`, `1e+16`). A NaN, an infinity and a
  number past the type's range are refused.
  - **`SUM` and `AVG` over it are refused** (`NOT_IMPLEMENTED`): their last
    digits would depend on the order the plan reads the rows in. Sum
    `CAST(f AS decimal(p, s))`, which is exact, or let the client add.
  - In a `SET` value it takes `+ - * /` with another `float64` or a number
    literal, and `CAST` to and from integers, decimals and text. The cast to a
    decimal or an integer rounds the stored value half away from zero:
    `1.005` is stored just below 1.005 and is `1.00` at two places.
  - **Beside a `float64`, `1/2` is 0.5** wherever an expression is read. An
    `UPDATE`'s or `DELETE`'s `WHERE f > 1/2` is refused (`NOT_IMPLEMENTED`),
    since a `WHERE` there computes in integers: write `f > 0.5`.
    `CAST(1/4 AS float64)` is `0`, the integers' quotient, converted.
  - `float` is refused, naming `float64`; there is no `real` or `double
    precision`.
- **`bytea` holds bytes and is no text.** Its literal is `'00ff'`: no `\x`, no
  `0x`, no blanks, an even number of digits, `''` for no bytes. A client binds the raw bytes as
  a parameter. `N` is its cell's width, as `varchar(N)`'s is, and the longest
  value is 1 MiB.
  - `LENGTH` counts its bytes; of a parameter, write `LENGTH(CAST(? AS bytea))`,
    since a bare one is still its hexadecimal string. `||`, `LIKE` and the other text functions refuse
    it, and it is compared with another `bytea` or a literal only.
  - `CAST` to and from text is hexadecimal: `CAST('41' AS bytea)` is one byte,
    0x41. Text's own bytes are not reached by a cast.
- **`interval` is an amount of time, in months and microseconds.** Its literal
  is a string of `<number> <unit>` items - years, months, days, hours, minutes,
  seconds, singular or plural, each at most once, a fraction on seconds
  only. In an expression, where no column says the type, write
  `CAST('1 day' AS interval)`; there is no `INTERVAL '1 day'`.
  - A timestamp or a date plus or minus an interval is a timestamp; a
    timestamp minus a timestamp is an interval; two intervals add and
    subtract. The timestamp or the date comes first.
  - Months move by the calendar, before the days and hours, and a day the
    month has not is its last: `2026-01-31` plus one month is `2026-02-28`.
  - **Two intervals are equal or they are not.** One month is not 30 days,
    and neither is the greater: `<`, `ORDER BY`, `MIN`, `GREATEST` and an index over
    one are refused (`UNSUPPORTED`).
  - `ts >= NOW() - CAST('1 day' AS interval)` in a `WHERE` is computed once, when
    the statement starts, and uses an index on `ts` as a literal does, in a
    `SELECT`, an `UPDATE` and a `DELETE`. The other side is the column alone:
    an `UPDATE` or a `DELETE` refuses `ts + CAST(...) > NOW()`, and a `SELECT`
    answers it without the index.
- **`vector(N)` holds N `float32` numbers.** `N` is always written. Its literal is
  `'[0.1, -2, 3e-4]'`; each number is rounded to the nearest `float32` and shown in the fewest
  digits that read back to it, so `3e-4` is shown as `3e-04`. Another count of numbers, a NaN, an infinity and a number past the type's range are
  refused. A client binds the 4N bytes as a parameter.
  - **Say `IN ROW` for a table you search by distance, and nothing otherwise.** Without it
    the vector is stored outside the row: an `UPDATE` of another column then costs nothing for it. In
    the row that `UPDATE` ran at 0.93 of its throughput at 64 dimensions, 0.85 at 128 and 0.59 at 384, since the vector is logged with the row, and
    the table takes more pages in memory. But a search of 100 scattered rows was 1.1 to 1.2 times as fast with its pages in memory and about twice as
    fast (1.9 to 2.2) with them on the drive, at 128 and 384 dimensions. `IN ROW` takes at most 1,023 dimensions, and the whole row must fit
    a page. The place cannot be changed later; `DESCRIBE` shows it.
  - **Two vectors are equal or they are not**: `<`, `ORDER BY` the column, `MIN` and `MAX` are refused (`UNSUPPORTED`), and
    so are an index, a key, a Cabin, a Transition, an assertion's column, `GROUP BY`, `DISTINCT` and every set operation but `UNION ALL` over one.
    `=`, `!=`, `IN`, `IS NULL` and `COUNT` answer. Vectors of two dimension counts are never compared.
  - **The distances**: `l2_distance(a, b)`; `cosine_distance(a, b)`, from 0 for one direction to 2 for
    opposite ones; `inner_product(a, b)`, where larger is nearer, so order by it `DESC`. Each answers a `float64`, the same bits on every CPU.
    Both arguments have one `N`; where neither is a column, write one as `CAST('[1, 2]' AS vector(2))`.

    ```sql
    SELECT id, l2_distance(v, '[0.1, -2, 3e-4]') AS dist
      FROM doc WHERE tenant_id = 7 ORDER BY dist LIMIT 10;
    ```

  - **Narrow such a search by an indexed column.** No index finds a near vector: every row the `WHERE` keeps is
    read and its distance computed. Written as above, a column beside a vector as text with a `LIMIT`, it holds the rows the `LIMIT` asks for and
    gives its core back as any long read does. Rows at one distance then come in the order of their tuple key, which
    any other form leaves open: write it after the distance there. `ANALYZE` shows such a search's
    `examined=` rows, `distances=` computed, `vector_pages=` read and `sorted=` rows held. Any other form - a `CAST`, two columns in the list or the `ORDER BY`, a distance inside an
    expression - holds all of them in memory (at most `sort_max_rows` rows, whatever their size) and its core until it ends, so other sessions on that core wait.
  - **How many rows such a search can read in a given time**, vectors outside the row, one session on one core with nobody beside it: the largest
    number the `WHERE` may keep with 99 of 100 searches under the time, on one desktop machine (2027-01). Measure on yours.

    | dimensions | 1 ms, in memory | 5 ms | 10 ms | 1 ms, on the drive | 5 ms | 10 ms |
    |---|---|---|---|---|---|---|
    | 384 | 900 | 5,000 | 11,000 | 20 | 160 | 360 |
    | 768 | 700 | 4,000 | 6,000 | 10 | 100 | 290 |
    | 1,536 | 400 | 3,000 | 7,000 | 10 | 100 | 310 |

    Past that a row in memory costs some 0.6 to 1.1 µs more: 100,000 rows of 768 dimensions took 63 ms.
  - **A NULL vector sorts as any NULL, largest**: last under an ascending distance, and **first** under `ORDER BY inner_product(...) DESC`. Add
    `AND v IS NOT NULL` where the column is nullable.
  - In an `UPDATE`'s or a `DELETE`'s `WHERE` a distance is between two columns, or a column and a vector written as text (`'[1, 2]'`, not a `CAST`).
  - `cosine_distance` of a vector of zeros is refused (`InvalidArgument`) and ends the statement, since zeros have no direction: keep them out of the table or out of the `WHERE`.
    So is one of elements so small that their squares vanish, under about 1e-19 (`OutOfRange`), and any distance whose sum passes `float32`'s range.
  - `CAST` takes a vector to text and text to `vector(N)`. Nothing else converts to one or from one, and no vector is cut or padded to another `N`.
  - Reading a row whole, and deleting it, reads its vector's page: name the columns a query needs, not `*`.
- No cross-scale or cross-width decimal
  comparison (refused at compile, never rescaled — rescaling either drops
  digits or invents them).
- Literal coercion is a **compile-time** act through one function
  (`exec::CoerceLiteralToColumn`): `WHERE d = '2026-02-30'` fails with a
  positioned compile error, not row-by-row.
- A bare numeric literal (`12.34`) is sugar for the quoted string of its
  spelling — same AST, same fingerprint.

---

## 3. DML

### INSERT (verified; multi-row built 2026-08-10, bulkinsert.md T1)

```sql
-- Omit the tuple key and the engine issues one
INSERT INTO accounts VALUES ('alice', 120.50);
INSERT INTO accounts VALUES ('bob', 10), ('carol', 20), ('dave', 30);

-- Or name it: the tuple key comes first, any key not already bound, in any order
INSERT INTO trades VALUES (5000, 'AAPL', 10);
INSERT INTO trades VALUES (5100, 'MSFT', 3), (6200, 'NVDA', 7);

-- And one statement may do both. Row 2's key is issued above 7000
INSERT INTO trades VALUES (7000, 'AMD', 1), ('INTC', 2);

-- Or name the columns, in any order: a nullable column left out is NULL,
-- the key left out (or NULL) is issued
INSERT INTO trades (qty, sym) VALUES (4, 'TSLA'), (9, 'ORCL');
INSERT INTO trades (sym, id, qty) VALUES ('IBM', 8000, 2);
```

- Grammar: `INSERT INTO <table> [(<col> [, ...])] VALUES (<val> [, ...]) [, (<val> [, ...])]*`
  — up to `max_insert_rows` rows per statement (config key, default 1024, a
  refusal never a truncation).
- **With a column list, each value goes to the column it names** (BW-S6),
  so no `ALTER TABLE` can shift it. Each row has exactly one value per
  listed name. Names match ignoring case (`A` is `a`, so `(a, A)` lists
  one column twice); an unknown or dropped name, and a name listed twice,
  are refused at its byte. The tuple key may be listed anywhere or left out: left out, or
  `NULL`, it is issued. A column declared `NULL` that the list leaves out
  is written NULL; a `NOT NULL` one left out refuses the statement at the
  list's `(` - there is no `DEFAULT`. Every column `ADD COLUMN` creates is
  nullable, so a list written before an `ADD` stays valid after it.
  Everything below about a named key, the refusals, atomicity and the
  pipeline holds for a listed row unchanged; the arity rules below are the
  positional form's.
- **The arity is per row, and there are two of them.** Supply `n` values on
  an `n`-column relation and the first is the tuple key; supply `n - 1` and
  the engine issues one. Both are legal on every relation whose tuple key is a column, and a statement may
  mix them. The two counts cannot be confused — a positional `INSERT` omits
  no body column individually — so a wrong
  length is refused naming both:
  `ERR expected 3 value(s) including tuple key column 'id', or 2 to have it issued; got 4 (byte <n>)`.
- **A relation with a hidden key has one arity**: one value per
  declared column. A `HEAP`'s is issued; a `BTREE`'s, its primary key
  embedded, is made from the row's key columns. Any other length is refused:
  `ERR expected 2 value(s), one per column; got 3 (byte <n>)`.
- **A `NULL` tuple key asks for an issued one** (as a KWP load row's
  does): `INSERT INTO trades VALUES (NULL, 'AMD', 1)` is the issued-key row
  at full width.
- **After `ALTER TABLE ... ADD`, `DROP COLUMN` or a type conversion, every row
  is full width.**
  On a relation whose column set has changed, `n - 1` values are refused,
  because after an `ADD` that is the length of a row written for the old
  columns with its key named, and admitting it would put every value one
  column over. Name the key, or write `NULL` for it:
  `ERR expected 3 value(s), one per column, with tuple key column 'id' NULL to have it issued; got 2 (byte <n>). The relation's columns were changed by ALTER TABLE, ...`.
  The count does not catch every stale statement: after a `DROP`, a row
  written for the old columns with its key left out has the new full
  length and is admitted with its first value as the key. Re-read a
  positional `INSERT` written before an `ALTER` - or write it with a column
  list, which no column change can shift.
- **A named tuple key must be an integer literal** in `[1, 2^52 - 1]` — 0 is
  reserved for "unset". A non-integer is `InvalidArgument`; an integer
  outside the range is `OutOfRange` (exhausted). Both carry the offending
  token's byte and are checked before anything is placed, so a refused row
  burns no id (BI9).
- **A named tuple key is refused as a duplicate when its key is bound** (see the
  Keystone contract): on a `BTREE` relation the clustered descent lands on
  the only leaf that could hold the key and names a used one `AlreadyExists`.
  A `DELETE`d row's key is free once the delete has committed, as is a
  key whose insert rolled back, so either can be supplied again.
- Replies: `INSERTED oid=<o> id=<n> page=<p> slot=<s>` for one row, where
  `slot` is the slot at placement — a later insert into the same page can
  move it; `INSERTED oid=<o> rows=<n> first_id=<f> last_id=<l>` for
  several (no id contiguity promised). `first_id`/`last_id` are the
  **first and last rows in statement order**, not the lowest and highest.
- **A statement may name its keys in any order** on a `BTREE` relation;
  each row is placed where its key sorts. A row naming a key an earlier row
  of the statement placed is a duplicate, refused with its ordinal, and the
  statement fails atomically (below).
- **Every bulk row runs the full single-row pipeline, in order** (BI2):
  FK check, assertion admission (row k sees rows 1..k-1's reservations),
  id, encode, placement, Cabin witness, index maintenance, WAL. Bulk
  amortizes parse and round trips, never authority.
- **Atomic** (BI4): any per-row refusal fails the whole statement with the
  row ordinal appended to the message — ` (row 3)` — and inserts nothing.
  A pre-id refusal burns no id; an aborted statement burns exactly its
  placed rows' ids (BI9, accepted and documented).
- Row count is not part of the pattern (BI5): a 500-row insert
  fingerprints as the 1-row insert on the same relation. A column list is
  part of it: two orders of one list are two patterns in
  `sys.statement_stats`.
- Values are integers, strings (`'...'`, no quote escaping), bare numerics
  and `NULL` — which stores only into a column declared `NULL` and is
  refused by name (with the byte) for the default `NOT NULL`. A stored
  NULL is distinct from `0` and from `''`, renders as the token `NULL`,
  is skipped by aggregates, satisfies a foreign key vacuously, and is
  found by `IS NULL`, never by `=`.
- INSERT is the one fully WAL-logged statement path; durability class comes
  from the `durability` config key (see §5). For bulk load, `relaxed` is
  the documented recommendation (BI8).

### UPDATE (verified)

```sql
UPDATE accounts SET balance = 99.00 WHERE id = 42;
```

- Grammar: `UPDATE <table> SET <col> = <value expression> [, ...] [WHERE ...]`,
  and `SET (<col>, ...) = (<value>, ...)`.
- The WHERE is SELECT's native WHERE, subqueries included: a column compared
  with a value, `BETWEEN`, `IS [NOT] NULL`, `IN`/`LIKE`, a function comparison,
  `AND`/`OR`/`NOT`, a predicate subquery. **An expression operand is not
  there**: `WHERE n + 1 = 3` and `WHERE 1 = 0` are refused `NOT_IMPLEMENTED`
  with the byte, though a SELECT answers both - its query layer reads an
  expression, and no layer stands behind an UPDATE's WHERE. Write the
  comparison against the column (`WHERE n = 2`).
- **A SET value is an expression** (BJ). `UPDATE accounts SET balance =
  balance + 25.00 WHERE id = 42` is one statement and one lost-update-free
  step, where a client used to `SELECT`, add and `UPDATE`. What a value may
  be, and how each is typed, is `docs/spec/types.md` §3.2b; in short:
  - **Operators**: `+ - * / %` over numbers, `||` over text, unary `+ -`;
    `date + n`, `date - n`, `date - date`; the comparisons `= != < <= > >=`,
    `AND`, `OR`, `NOT` and `IS [NOT] NULL`, which give a `bool` a `bool` column
    takes. Precedence is PostgreSQL's. Write inequality `!=`; `<>` is not
    lexed.
  - **Forms**: `CASE` (simple and searched), `COALESCE`, `NULLIF`,
    `GREATEST`, `LEAST`, `CAST(x AS t)` and `x::t`.
  - **Functions**: `L2_DISTANCE COSINE_DISTANCE INNER_PRODUCT`, `ABS SIGN CEIL FLOOR ROUND TRUNC MOD`, `UPPER LOWER LENGTH
    SUBSTRING TRIM LTRIM RTRIM POSITION(a IN b) REPLACE LPAD RPAD CONCAT`,
    `NOW()`, `CURRENT_DATE`, `DATE(ts)`. Strings are bytes.
  - **A scalar subquery**, `SET v = v + (SELECT SUM(v) FROM t)`: run once,
    before the first row, so every row is raised by the sum the table had
    before the statement. Unlike a WHERE subquery it does not see the rows
    the statement has already written. One column, at most one row (more is
    an error even when the WHERE matches nothing), no row is NULL, and one
    that reads the row being updated is refused.
  - **Every SET expression reads the row as it was before the statement**:
    `SET a = b, b = a` swaps. A column named twice is refused.
  - **No implicit conversion**: an operator's operands, a `CASE`'s results
    and the value assigned are each one exact type, and a literal takes the
    type its neighbour or its column has. `int32 + int64` needs a `CAST`.
    A decimal result of another scale is narrowed by `ROUND(x, s)` or `CAST`,
    which round half away from zero; a quotient is `decimal` with the
    dividend's scale and up to 16 more places. An integer literal divided
    by a decimal takes the decimal's type: `2 / price` is `2.00 / price`.
  - **Arithmetic is checked in its own type at every step**: a result
    outside it is `OutOfRange` at that row, naming the operator's byte, the
    expression's first byte and the row's key, and a division by zero is
    `InvalidArgument`. NULL propagates (`SET n = n + 1` over a NULL leaves
    it NULL and counts the row); a NULL into a `NOT NULL` column is refused
    at the row.
  - **What is not there**: `IN`, `BETWEEN`, `LIKE`, `EXISTS`, `IS TRUE`,
    boolean literals, a correlated or catalog-view subquery, and an
    expression that reads a column assigned to a foreign-key column (a
    constant one is checked).
- **Assigning the tuple key moves the row to its new key**, on a table
  that declares its key and is not a `HEAP`: `UPDATE t SET id = 12 WHERE
  id = 9`, or a column of an embedded primary key. The statement names
  **exactly one row, by the key whole with `=`**; a list, a range, a walk
  or no `WHERE` is `NotImplemented` with the assignment's byte.
  - The new key is judged as an `INSERT`'s named key is: a live row there
    is `AlreadyExists`, and a deleted key is free. The old key is free
    once the statement commits.
  - The row keeps every other value. Every index and every lookup finds it
    at the new key; a reader that began before the commit still reads it
    at the old one.
  - **A row a foreign key references does not move**: refused as its
    `DELETE` would be. Under a Transition the row's state must be one a
    `DELETE` may leave from, and no initial-state check is made at the new
    key.
  - `RETURNING` reads the row at its new key.
  - An assignment that leaves the key as it is (`SET id = 9 WHERE id =
    9`) is an ordinary UPDATE.
  - Refused with the byte: `keyidentity` on a table whose tuple key is
    hidden (`Unsupported`), the tuple key of a `HEAP` (`NotImplemented`),
    and `ON CONFLICT DO UPDATE` assigning it (`NotImplemented`). An unknown
    SET target is `InvalidArgument`. Each is decided before any storage is
    touched, so a refused UPDATE writes nothing.
- An UPDATE that assigns no tuple key never migrates a tuple.
- **How its rows are found.** By the first of these its `WHERE` names,
  each row then tested against the whole `WHERE` where it is found, so
  the rows written are the same whichever it is:
  - the key itself, `id = 42`, or a list of keys, `id IN (1, 7, 42)`;
  - a unique key named whole, `branch = 1 AND no = 100`;
  - on a `BTREE` table, a range of the key with both ends inclusive, `id
    BETWEEN 10 AND 20`, or the leading columns of a primary key that is
    the row's key (`branch = 1`): only the part of the table that range
    covers is read;
  - an index, entered by equalities on its leading columns, by one `IN`
    list among them, or by a `BETWEEN` on the column after them
    (`owner = 7`, `owner IN (1, 9)`, `grp = 1 AND owner BETWEEN 2 AND 4`):
    the index is read for the rows, then each is written by its key;
  - any other bound on the key - one-sided or strict, `id > 5000`, and
    every bound on a `HEAP` table - where no index stands;
  - an `OR` whose every branch has one of these for itself, `owner = 7 OR
    id = 42`: each branch's rows are read by its own, then each row is
    written once (WHERE, below);
  - otherwise the whole table is read.

  This is the order a `SELECT` with the same `WHERE` chooses in, but for a
  bound with an open or a strict end, which a `SELECT` also reads as a range
  where it would otherwise read the whole table, and a write does not; and
  `ANALYZE UPDATE ...` shows which was taken (ANALYZE, below). Two things
  follow from "the index is read for the rows". **A very large update
  through an index can cost more than reading the whole table would**:
  past 65,536 index entries (`max_locks_per_txn`) the statement goes on
  to the next way in the list - a bound on the key, else the whole table - and below that an administrator can pin the statement's
  shape to the table read with `CREATE PLAN ... FOR UPDATE ... ACCESS
  <table> SCAN` (CREATE PLAN, under SELECT). And **on a `HEAP` table rows
  found by key or index are written in key order**, not in the order the
  table stores them, which matters only to a statement whose rows are
  checked against each other as it goes: `SET code = code + 1` over a
  unique `code` can be refused in one order and accepted in the other. A
  `WHERE` holding a subquery always reads the whole table.
- A statement whose expression does not type is refused at compile whether or
  not a row matches, naming both types and the byte. A bare literal keeps its
  per-row check, so `SET int_col = 'abc'` over a WHERE that matches nothing
  still answers `UPDATED 0`.
- **A long UPDATE shares its core** (DT, v3.2.0). An UPDATE that walks its
  relation gives its core to other sessions every 64 leaves, and one
  driven by a list on the tuple key every 64 rows (16 for an `ANALYTIC`
  session); it then carries on under the snapshot it began with and
  writes each row once. A cancel - `C_CANCEL`, or the connection closing
  - is taken there and answers `CANCELLED`: in autocommit nothing the
  statement wrote stays, and inside a transaction the transaction is
  failed and `ROLLBACK` undoes it. An UPDATE that needs no pause - one
  key, or a walk under 64 leaves - runs to its end and takes no cancel.
  While it is paused it holds its relation against `DROP TABLE` and every
  other statement that takes the relation exclusively.
- Reply: `UPDATED <n>`.

### The DML forms of BU-S8

```sql
-- An expression in VALUES, typed for its column and folded once
INSERT INTO w VALUES (30, 'h' || 'al', 'US', 1 + 1);

-- INSERT ... SELECT: the source is read whole before a row is placed
INSERT INTO w SELECT id + 100, name, region, tier FROM cust WHERE region = 'US';

-- ON CONFLICT DO NOTHING: a row whose tuple key is placed is skipped
INSERT INTO w VALUES (1, 'alice', 'EU', 1) ON CONFLICT DO NOTHING;

-- UPDATE ... FROM and DELETE ... USING: one more relation the WHERE reads
UPDATE w SET tier = 7 FROM ord WHERE ord.cust_id = w.id AND ord.amount >= 500;
DELETE FROM w USING ord WHERE ord.cust_id = w.id AND ord.status = 'cancel';

-- RETURNING: the rows written, then the tag
UPDATE w SET tier = 5 WHERE id = 1 RETURNING id, tier;
```

- **A VALUES value** is a SET value's expression (`types.md` §3.2b), typed for
  the column its position reaches, with no implicit conversion. It reads no
  column - a VALUES row has none to read - and a subquery in it is refused
  `NOT_IMPLEMENTED`.
- **`INSERT ... SELECT`** takes any query of the query layer as its source,
  run at the statement's snapshot and read whole before the first row is
  placed, so a statement reading the relation it writes reads only what was
  there. Each source column must be of its target's type - two text types
  meet, a decimal at the target's scale, its every value checked against the
  target's precision - and the source is typed before its target is known, so
  a bare literal takes its natural type (an integer `int64`, a lone `NULL`
  `varchar`): `CAST` it for an `int32` or a non-text NULL. `max_insert_rows`
  bounds the rows, as for `VALUES`.
- **`ON CONFLICT [(tuple key)] DO NOTHING`** skips a row whose tuple key is
  placed - by a live row, or named by an earlier row of the statement; a
  deleted row's key is no conflict, and the row is inserted - and decides it before the row
  is admitted, so a skipped row takes no foreign-key check, no assertion
  reservation and no id. The reply counts the rows placed (`rows=0` when
  every row was skipped). **`ON CONFLICT (<col>, ...)` may also name the
  columns of a unique index**, in any order - all of its key, and nothing
  else: a row whose key is held is skipped, decided row by row - its
  foreign keys are still checked first, so a skipped row can wait for a
  parent. On a heap with a hidden key, `ON CONFLICT (keyidentity)` is
  refused.
- **`ON CONFLICT [(<col>)] DO UPDATE SET ...`** updates the row holding the
  conflicting tuple key, or unique value, instead of skipping, and inserts
  a row with no conflict. The SET list is an `UPDATE`'s: a bare column is
  the existing row's value, `EXCLUDED.<col>` the proposed row's, and every
  check an `UPDATE` makes runs (foreign keys, assertions, Transitions,
  unique indexes). On a heap with a hidden key, name the unique column. A key whose row is deleted is no conflict: the row is inserted, never
  a deleted one revived. Refused: two rows naming one key
  (`CARDINALITY_VIOLATION`), `DO UPDATE ... WHERE` (`NOT_IMPLEMENTED`), and
  a conflicting row this statement's view cannot see (`TXN_CONFLICT`,
  retry). The reply's `rows=` counts inserted and updated rows together, and
  `RETURNING` returns both.

  ```sql
  INSERT INTO acct (name, bal) VALUES ('alice', 10)
    ON CONFLICT (name) DO UPDATE SET bal = bal + EXCLUDED.bal;
  ```
- **`UPDATE ... FROM` and `DELETE ... USING`** name one more relation, which
  the statement's relation and the WHERE share one name space with: a bare
  column both relations have is refused as ambiguous - qualify it. **A row
  matching two or more `FROM` rows refuses the `UPDATE`**
  (`CARDINALITY_VIOLATION`) and nothing is written, where PostgreSQL would
  apply one of them; a `DELETE` deletes a row once however many rows it
  matches. One relation only; a SET value and a RETURNING item read the
  updated relation's columns, never the FROM relation's.
- **`RETURNING <items>`** on `INSERT`, `UPDATE` and `DELETE`: the items - `*`,
  columns, value expressions, each with an optional alias - over each row
  the statement wrote, its after-image (a `DELETE`'s before-image), in the
  order written. Over KWP the rows arrive as a `SELECT`'s and the
  completion carries the write's own tag and count; the debug text surface
  prints the rows, then the tag. A RETURNING that fails fails the
  statement.

### DELETE (verified — it exists)

```sql
DELETE FROM accounts WHERE balance = 0;
```

A prior finding that KDS had no SQL DELETE is **no longer true**: `DELETE
FROM <table> [WHERE ...]` parses (`ParseDelete`, `DeleteStmt` in the AST)
and executes. It arrived with the transaction work (T01-T14). Semantics:

- A DELETE is a **delete-mark**, never a physical removal — the tuple's
  bytes stay for readers whose snapshot predates the deleter. Its key is
  free once the `DELETE` commits (INSERT, above).
- **The engine retires a deleted row by itself**, once the `DELETE` has
  committed and no open snapshot predates it: in the background, a few
  leaves every 50 ms; when an `INSERT` finds the row's leaf full, in
  place of splitting it; and when an `INSERT` names the row's key. A
  retired row's spilled values are released, and its room is taken back
  when its leaf is next compacted by an insert that fills it. No setting
  turns this on or off, and no result changes by it.
  `sys.relation_stats.purged` counts the rows retired. The background
  retire visits the leaves `DELETE`s noted since the server started: a
  row deleted before a restart is retired when an insert fills its leaf
  or names its key. No statement retires a deleted row (below).
- No column list, nothing to assign; the WHERE is UPDATE's (above), which
  nests subqueries exactly as SELECT's does and takes no expression operand.
  An empty WHERE marks every row. Its rows are found as UPDATE's are - by
  key, by a range of the key, through an index, by an `OR`'s branches - and
  `ANALYZE DELETE ...` shows how.
- DELETE deliberately does not touch Cabins or secondary indexes (removal is
  forbidden — an older snapshot may still match), and has no assertion
  check (upper bounds only make DELETE check-free), though it does write the
  departure entry that keeps assertion group headers truthful.
- A long DELETE shares its core and takes a cancel as a long UPDATE does
  (above). A parent row's foreign-key check walks its child relations
  without a pause.

---

### PURGE DROPPED COLUMNS (built 2026-10-19, CD)

```sql
ALTER TABLE t DROP COLUMN note;
PURGE DROPPED COLUMNS FROM t;   -- PURGED DROPPED COLUMNS t: 1 column(s) clean, 3 row(s) cleaned, 2 spill(s) released
ALTER TABLE t ADD COLUMN tag int64 NULL;   -- if an ADD placed note and no slot is vacant:
                                           -- takes note's slot; every row reads tag as NULL
```

`PURGE DROPPED COLUMNS FROM <table>` erases what the relation's dropped
columns still hold - each row's bytes zeroed and marked NULL, a long value's
var-heap space released - and marks those columns clean. A clean column
that `ADD COLUMN` placed in a slot frees that slot for the next `ADD`.

- **Online.** Reads and writes of the relation go on, and so does a plain
  `CREATE INDEX`, which builds online. `ALTER TABLE`, `DROP TABLE`, a
  `CREATE INDEX` that takes the relation whole (`UNIQUE`, `REINDEX`, inside
  `BEGIN`) and assertion DDL wait - for the whole statement, and one that
  waits a second is refused `TXN_CONFLICT retryable=1`. It cleans 16 leaves
  at a time and gives its core back in between, so other statements on the
  core run inside it. Running it again cleans nothing twice.
- **It waits for older work.** A row is cleaned only once every open
  snapshot sees its last writer, and only after every statement that began
  before the most recent DDL - the `DROP COLUMN` or any later one - has
  ended. It polls for up to 1 s, then is refused `TXN_CONFLICT retryable=1`,
  naming the row and how many it cleaned when a row held it - those stay
  clean, and running it again finishes the rest.
- **Autocommit only, admin only.** Inside `BEGIN` it is refused
  `NOT_IMPLEMENTED`; so is a relation with no dropped column, and a `WHERE`.
  Heap, Transition-governed and foreign-key child relations are admitted.
- **What it does not do.** Rows never shrink, so a `CREATE TABLE`'d
  column's dropped bytes stay in the row size, and a table created without
  `SPARE` gains no room for `ADD`.

### A deleted row's retire

No statement retires a deleted row: the engine does it by itself (DELETE,
above). `PURGE` is followed by `INDEX` or `DROPPED COLUMNS`, and anything
else - `PURGE FROM <table> ...` included - is refused as an unknown
statement is, in a `READ WRITE` transaction as outside one.

- **What a retire leaves.** Secondary indexes, Cabins and Waystone trails keep
  their entries for the retired row's key; every read re-checks them against the
  row now there, so a deleted and re-inserted key reads as the new row,
  once. Assertion counts are already right: `DELETE` removed the row's
  contribution, and its retire adds no second removal. The engine never
  issues a deleted key on its own; only an `INSERT` that names it takes it.
- **An identity note.** A system that recorded a key from outside the
  engine must treat a deleted key that is inserted again as a new identity.
- **A relation used as a queue.** A `BTREE` table whose rows are inserted at
  ascending keys and deleted oldest first (an order queue, an outbox) keeps
  every leaf it ever filled: the engine retires the deleted rows (DELETE,
  above), and a leaf with no live row stays in the leaf chain. A read of
  the oldest live row (`WHERE id >= <low> ORDER BY id
  LIMIT 1`) descends to `<low>`'s leaf and walks every leaf from there to
  the first live row, so its cost grows with every row deleted above
  `<low>`. **Retiring the rows does not bound that walk**: an emptied leaf stays in the leaf
  chain until an insert fills it, and with ascending keys none does. What bounds the read is `<low>`: the
  application keeps the key the last such read returned and passes it as
  the next read's `<low>`, so the read passes none of the leaves below
  it. That is safe only where no key below a returned one can still
  commit: producers whose inserts commit in key order (one producer, or
  keys assigned under the same lock that orders the commits); with
  concurrent producers an insert of a lower key committing late is never
  read. The engine retires the deleted rows and releases their spilled
  values by itself. A row deleted before a restart is not visited by the
  background retire, and with ascending keys no insert fills its leaf or
  names its key: it keeps its slot and its long values' space.

## 4. SELECT

```sql
SELECT a.owner, o.amount
FROM accounts AS a JOIN orders AS o ON o.account_id = a.id
WHERE a.balance > 100 AND o.amount BETWEEN 10 AND 500;
```

### Projection

- `SELECT *` — every column of the relations, in written order; `rel.*`
  is one relation's columns.
- Explicit lists: `SELECT x, a.y FROM ...` — columns, qualified or bare.
- **Value expressions** (since BU-S4): `SELECT id, amount * 2, name || '@'
  || region AS addr, CASE WHEN amount >= 250 THEN 'big' ELSE 'small' END,
  COALESCE(tier, 0), CAST(amount AS varchar), UPPER(name) FROM ...` -
  the value expressions of an `UPDATE ... SET` (arithmetic, `||`, the
  comparisons and `AND`/`OR`/`NOT`/`IS NULL` as bool values, `CASE`,
  `COALESCE`/`NULLIF`/`GREATEST`/`LEAST`, `CAST` and `::`, the scalar
  functions of types.md §3.2b, date +/- days) over any column of the `FROM`
  list, each optionally `AS alias`. **Typed at compile with no implicit
  conversion** (`name + 1` is refused whether or not a row matches); a
  literal with nothing to type it takes its natural type - an integer
  `int64`, a string `varchar`, `1.50` `decimal(3,2)`, a lone `NULL`
  `varchar`. `CAST(x AS varchar(N))` is refused: `N` is a column's cell
  width, not a length (types.md §3.2b). A column without an alias is
  headed as written (`o.id`), anything else by its text as written
  (`amount * 2`).
- `SELECT DISTINCT <list>` keeps one row per distinct value of the list;
  NULLs are one value.
- `SELECT 1 + 1` - a select list with no `FROM` - is one row.
- Every form in this list that a plain column list is not runs on the
  **query layer** (below).

### FROM and joins

- `FROM <table> [AS <alias>]` — the bare-alias form (`FROM t a`) is
  deliberately not accepted (a typo'd keyword would read as an alias).
- `sys.<name>` reaches the catalog views (`sys.tables` etc.). `sys` is the
  only schema; `public.t` is not accepted.
- Joins: `JOIN <table> [AS <alias>] ON <rel.col> = <rel.col>` chains.
  Inner equi-join only, one equality per ON, both sides qualified.
  **The engine chooses the join order, and by default it chooses once**
  (`join_order = fixed`, the default). The choice is made from the
  statement's shape, the catalog - which steps are tuple key lookups, which
  columns carry an index or a Cabin, which literals restrict which relation
  - and the engine's plan statistics: each relation's approximate size,
  read from its tree, and a running average of the row counts the same
  statement's joins produced on its past runs. Under `fixed` the order
  chosen the first time every relation of the join has a published size is
  **captured** for the statement's shape - the statement without its
  literals - and every later run of the shape uses it, whatever the
  statistics do after: no plan changes on its own. Until then the engine
  chooses at each run. A captured order is written to `sys.plans` within
  about a second - never by the statement itself - and is in force again
  after a restart. It survives a crash once the log has next been synced:
  by the next commit, or the next checkpoint on a server that only reads;
  one lost that way is simply captured again. A new index still changes
  how a captured shape reads each relation, never the order. `SHOW PLANS` (or `SELECT ...
  FROM sys.plans`) lists them: each plan's name, the statement with its
  literals written `?`, its relations as written and in the order the plan
  runs them. `DROP PLAN <name>` (admin or the `plan` capability, outside a transaction) removes
  one; the shape's next run then chooses again and that choice is
  captured. Dropping a table removes the plans that name it. **A table that
  is empty or nearly so has a published size too**: a join first run before
  its tables are loaded - by a deployment's smoke test, say - is captured in
  the order chosen for those sizes, and keeps it after the load. Drop such
  plans once the data is in.
  `join_order = planned` chooses at every run instead: the statistics move
  in steps (each about +-30 %) published at most once a second, so a
  statement keeps its plan until its data has moved well past that.
  `join_order = written` runs the relations in the order written. An
  administrator changes the value for the running server with
  `SET JOIN_ORDER planned | fixed | written`; it applies to every session
  from its next statement and lasts until a restart, and the captured
  orders are kept across a switch. `ANALYZE` prints the choice on a
  `planned` line: `order=captured` for a captured order, the estimates and
  the statistics generation where the engine chose at this run, with
  `capture=first` when that choice was captured and `capture=deferred` when
  a relation's size was not yet published. A statement carrying a subquery
  predicate runs in written order under every value.
- **Who may write a plan.** `CREATE PLAN`, `ALTER PLAN`, `DROP PLAN` and
  `ADVISE PLAN` need the `admin` role or the **`plan` capability**, which a
  user holds beside its role (`readonly+plan` or `readwrite+plan` in the
  users file; `kds_server --add-user <name> --role readonly+plan`). The
  capability admits those four statements and nothing else: its holder
  drops no table, changes no server setting and, at `readonly`, writes no
  row. It is the grant for a client that tunes plans, an AI agent's session
  included; do not run such a client against a server with `auth = off`,
  where every connection is `admin`. **A plan made under the capability
  belongs to the user that made it**: `sys.plans` shows it with `origin`
  `holder` and that user as `creator`, and its holder may `ALTER PLAN` and
  `DROP PLAN` that plan and no other - not another user's, not an
  administrator's, not a captured one (`ERR permission: DROP PLAN of plan
  '<name>' needs admin or the plan's creator; ...`). An administrator may
  alter, disable or drop any plan. **An administrator's plan stands over a
  holder's**: a statement shape that has an administrator's plan, enabled
  or disabled, runs nothing of a holder's, and `CREATE PLAN` under the
  capability for such a shape is refused naming the administrator's plan;
  an administrator may still make a plan for a shape a holder's plan
  covers, and the holder's plan runs again once the administrator's is
  dropped. A holder's plan never blocks a `DROP TABLE` or a `DROP INDEX`:
  the drop goes through, and the plan then reads `invalid` or its pin is
  skipped. **A holder is bounded**: it may own `plan_holder_max_plans`
  plans (64 by default) and issue `plan_holder_ddl_per_minute` plan
  statements a minute (60), and is refused past either with the setting's
  name; an administrator ends all of one holder's plans with
  `DROP PLANS OF <user>` (admin, outside a transaction), answered
  `DROPPED PLANS user=<user> plans=<n>`. **What a holder did is in
  `SELECT * FROM sys.lever_log`**: one row for each plan statement it ran -
  when, which user, which statement up to its `FOR` (the plan's name, never
  the example's values), and whether it was `ok`, refused for `permission`,
  refused as `resource_exhausted`, or otherwise `refused`. The view holds
  the last 1,024 rows since the server started; the server's log carries
  the same lines at `info`. Everything else below reads the same for
  either.
- **An administrator can set a join's order by hand**, under every
  `join_order`, and that plan outranks everything above:

  ```
  CREATE PLAN p_loans FOR
    SELECT u.name, l.amount FROM users AS u JOIN loans AS l ON l.user_id = u.id
    WHERE u.id BETWEEN 100 AND 164
  VARIANT narrow WHEN ARG(2) - ARG(1) <= 64 ORDER (u, l)
  VARIANT wide ELSE ORDER (l, u);
  ```

  The plan belongs to the statement's shape - the statement without its
  literals - and applies to every later statement of that shape, whether
  its values are written in the text or bound. Write the statement with
  literals (a `?` is refused): each variant's order is checked by compiling
  it for the statement as written. The literals are not kept.
  - **A variant** is a join order, naming each relation once by its alias
    (or its table name where it has none). The variants are tried in the
    order written and the first whose `WHEN` holds is used; the last must
    be `ELSE`. A plan with one variant is just `VARIANT <name> ELSE ORDER
    (...)`.
  - **A `WHEN` rule** reads the statement's values: `ARG(k)` is its k-th
    literal, counted from 1 in the order written (a `LIMIT`'s number is one
    too; `NULL` is not). A `SELECT`'s literals are counted from its `FROM`
    on: one in the select list, as the vector of `l2_distance(v, '[1, 2]')`,
    is not counted, since the select list is no part of what a plan is
    attached to. A rule is comparisons (`=`, `!=`, `<`, `<=`, `>`,
    `>=`) joined by `AND`. Integers can be added and subtracted
    (`ARG(2) - ARG(1) <= 64`); a string can only be compared with `=` or
    `!=` (`ARG(1) = 'gold'`), and a number with a decimal point is compared
    as the text written. A comparison that makes no sense for a statement's
    values - text where a number is needed, a number too large - simply does
    not hold, and the statement goes on to the next variant. `OR`, `IS
    NULL` and `<` on strings are refused.
  - A plan chooses the order, and may **pin how a relation is read**. By
    default each relation's access (tuple key, index, Cabin, walk) is
    chosen from the catalog at every run. After a variant's `ORDER`,
    `ACCESS <relation> <pin>, ...` restricts that choice for the relations
    it names:

    ```
    VARIANT wide ELSE ORDER (l, u) ACCESS l SCAN, u TUPLE_KEY
    VARIANT narrow WHEN ARG(2) - ARG(1) <= 64
      ORDER (u, l) ACCESS l INDEX loans_user_idx
    ```

    A pin is `TUPLE_KEY`, `INDEX` (any index) or `INDEX <name>`, `CABIN`
    (any Cabin you declared) or `CABIN (<column>)` (the Cabin on that
    column), or `SCAN` (walk the relation); `NOT TUPLE_KEY`, `NOT INDEX`
    and `NOT CABIN` rule one kind out and leave the rest to the engine. A
    pin never forces an access the statement cannot use: `CREATE PLAN`
    refuses a pin nothing can satisfy, and the rows returned are the same
    under every variant and every pin. `ANALYZE` marks a pinned step
    `arm=plan`. An index or a Cabin a plan pins by name cannot be dropped
    while the plan is enabled.
  - **`CAP <n>` after an index pin says when to give the index up**: at most
    `n` rows are looked up through it, and where it names more the table is
    walked instead, with the same rows in the reply. It is for a statement
    that wants all its rows and whose values are sometimes rare and sometimes
    common:

    ```
    CREATE PLAN p_status FOR SELECT * FROM orders WHERE status = 'open'
    VARIANT v ELSE ORDER (orders) ACCESS orders INDEX orders_status CAP 5000;

    SELECT * FROM orders WHERE status = ? PLAN (ACCESS orders INDEX orders_status CAP 5000);
    ```

    What a wrong bound costs is what was read of the index before it was
    passed. The number is written in the plan, from 1 to 4,294,967,295, never
    a `?`; after a form it follows the form, `INDEX orders_status (PROBE) CAP
    5000`. `ANALYZE` shows `cap=5000` on the step and `cap_declined=1` where
    the table was walked, and `sys.statement_stats` counts those runs in
    `cap_declined`, a row for each bound you try, so you can tell a good
    bound from a bad one. Index entries your other conditions rule out are
    not counted by the bound, and are still read. It applies to the first
    table read, not to an inner one of a join; not on a `HEAP` table under a
    `LIMIT` or an `OFFSET`; and not beside `ORDERED`. A plan asking for it there is
    not applied, as any pin nothing can satisfy, and a statement that stops at
    its `LIMIT` anyway ignores it. A write takes none.
  - **`INDEX <name> (SKIP)` uses an index whose first column your statement
    says nothing about.** With an index on `(status, created_at)`, a condition on
    `created_at` alone cannot enter it and the table is walked. Where you know
    that `status` holds few values, ask for one short read for each of them:

    ```
    CREATE INDEX orders_status_created ON orders (status, created_at);

    SELECT * FROM orders WHERE created_at BETWEEN 5000 AND 5099
    PLAN (ACCESS orders INDEX orders_status_created (SKIP));
    ```

    The values are read from the index as the statement runs, so a sixth status
    added tomorrow is found; `status IN (<every value>)`, the other way to
    enter this index, would leave its rows out. The condition may be an equality
    or a range on the columns right after the first, with one end or two. It is
    worth it while the values are few: past 1,024 of them the table is walked
    instead, with the same rows. `(SKIP) CAP <n>` sets that bound yourself, each value
    found and each row looked up counting one. `ANALYZE` shows `skip_values=`, how
    many values were found, and `cap_declined=1` where the table was walked.
    The engine never does this by itself. It applies where `CAP` does, and
    not where the statement does bind the first column: there the index is
    entered as it is, and the plan is not applied.
  - A plan may also choose **how a join reads its inner table**. After
    `ACCESS` (or right after `ORDER`), `BUILD <table> ON` reads the inner
    table once and keeps its rows in memory for the rest of the statement,
    instead of looking it up again for every row of the outer table;
    `BUILD <table> OFF` never does that for it - and on a table whose join
    column carries a Cabin, it also stops the in-memory copy from answering
    the values the Cabin has not seen yet:

    ```
    VARIANT wide ELSE ORDER (u, l) BUILD l ON
    ```

    `ON` works only where exactly one condition ties the inner table to
    the tables before it in the order - an `=` between one of its columns
    other than its tuple key and a column of the same type - and not where
    the `WHERE` also compares one of the inner table's unindexed columns
    with `=` to a constant, or holds a condition on the inner table with
    an `OR` left in it once its `NOT`s are read ("What `OR` and `NOT` cost",
    WHERE below), an `IN` list, `LIKE` or `NOT BETWEEN`, or
    calling `DATE()` or `NOW()`; `CREATE PLAN` refuses it otherwise, and
    refuses it beside an `ACCESS` pin that names a key, an index or a
    Cabin. The in-memory copy is still bounded by `join_build_max_rows`:
    past it, or with it set to `0`, the statement reads the inner table
    again for every row of the outer table - not through a key, an index
    or a Cabin, which `ON` set aside - and `ANALYZE` shows
    `inner_built=0`.
  - **A statement over one table can be given a plan too.** It has no
    order to choose, so its variants each say `ORDER (<the table>)` and
    pin how the table is read:

    ```
    CREATE PLAN p_open FOR SELECT * FROM orders WHERE state = 'open'
    VARIANT v ELSE ORDER (orders) ACCESS orders CABIN (state);
    ```

    `AS SEARCHED` is refused for it (there is no order to search), and so
    is a statement with a subquery in its `WHERE`.
  - **A Cabin the Cabin controller created is used only by a plan that
    names it.** With `cabin_optimizer` on, the engine builds Cabins for
    columns it sees filtered often, and no statement reads through one on
    its own: `ACCESS <table> CABIN (<column>)` is what puts it to use
    (`CABIN` without a column never does). `SHOW CABIN_OPTIMIZER` and `SHOW
    CABINS` (`origin = auto`) list what the controller has built. While an
    enabled plan names a Cabin, neither `DROP CABIN` nor the controller
    drops it. A Cabin you declared yourself is used as before, with or
    without a plan.
  - A variant that cannot be used for a particular statement - one that
    would need a sort the statement's `LIMIT` no longer bounds, or whose
    pin that statement cannot satisfy - is skipped for that statement,
    which runs in written order with the engine's own access choices;
    `ANALYZE` and `SHOW META` (`plan_declined`) say so.
  - `CREATE PLAN <name> FOR <select> AS SEARCHED` stores the order the
    engine would choose right now as a plan of one variant, and prints it.
    Use it to fix a statement that is not captured.
  - **An `UPDATE` or a `DELETE` takes a plan too, for how it finds its
    rows** (DU). It names one table, so there is no order to choose, only
    an access to pin:

    ```
    CREATE PLAN p_close_batch FOR
      UPDATE orders SET status = 'closed' WHERE batch = 7
    VARIANT wide WHEN ARG(2) = 0 ORDER (orders) ACCESS orders SCAN
    VARIANT rest ELSE ORDER (orders)
    ```

    `ARG(k)` counts every literal of the write in written order, the
    `SET` list's first: above, `ARG(1)` is `'closed'` and `ARG(2)` the
    batch. The pins are a `SELECT`'s: `TUPLE_KEY` (the key, a list of
    keys, and on a `BTREE` table a range of the key), `INDEX [<name>]` (on
    a `HEAP` table a range of the key is here too, read through
    `$keystone_<oid>`), `SCAN` (the whole table) and `NOT <one of them>`. A pin never forces an access the statement
    cannot use - `CREATE PLAN` refuses one the example cannot run, and a
    statement whose values leave the pin nothing is run unpinned and
    counted in `plan_declined`. `BUILD` and a `CABIN` pin are refused: a
    write has no join and reads through no Cabin. `AS SEARCHED`, `ADVISE PLAN`
    and a statement whose `WHERE` holds a subquery do not apply to a
    write. Everything else is as for a `SELECT`'s plan: one plan a
    statement shape, `ALTER PLAN`, `DROP PLAN`, and the plan keeps its
    table and a pinned index from being dropped while it is enabled.
    `ANALYZE UPDATE ...` shows the plan and the access it left.
  - **`ADVISE PLAN FOR <select>` asks the engine what it would choose now,
    without changing anything.** It is written with literals, as `CREATE
    PLAN` is, and answers with the join order the engine's cost model
    picks from the current statistics, what that order costs compared
    with the plan the statement actually runs (`cost_ratio`; below 1 means
    the proposal is cheaper), and a ready `CREATE PLAN` statement that
    adopts it:

    ```
    ADVISE PLAN FOR
      SELECT u.name, l.amount FROM users AS u JOIN loans AS l ON l.user_id = u.id
      WHERE u.id BETWEEN 100 AND 164;
    ```

    `in_force` says which plan it was compared with: your own plan
    (`admin:<plan>/<variant>`), the order fixed at the statement's first
    run (`captured`), or the order as written. Nothing is applied until
    you run the `CREATE PLAN` it gives you; a statement has one plan, so if
    it already has one of yours, `DROP PLAN` that first. Each statement shape's latest
    advice is in `SELECT * FROM sys.plan_advice` until the server
    restarts. Where the engine would not reorder a join at all, the reply
    says why (`why=`), and for a join with a subquery in its `WHERE` -
    which `CREATE PLAN` does not take - it gives no `CREATE PLAN` text.
  - **Over one table, the advice is how the table is read.** The engine
    always takes an index that serves the statement, even for a value most
    rows have, where reading the whole table is faster. `ADVISE PLAN`
    prices both from the column's statistic and proposes the walk for
    the values it is cheaper for, the rest keeping the index:

    ```
    ADVISE PLAN FOR SELECT id, v FROM orders WHERE status = 1;

    ADVISED PLAN fetch_id=... in_force=written searched=0 cost_ratio=0.248 generation=12
      order=(orders)
      arms=(INDEX orders_status rows=95000 price=30224 src=stat, SCAN rows=100000 price=7486 src=stat)
      statistics=(orders.status origin=engine version=3 age_s=840 leaves=200/901)
      plan=CREATE PLAN advised_... FOR SELECT id, v FROM orders WHERE status = 1
        VARIANT value1 WHEN ARG(1) = 1 ORDER (orders) ACCESS orders SCAN
        VARIANT advised ELSE ORDER (orders)
    ```

    `rows` is what each access would read, `price` a figure to compare the
    two by and not a time, `src` what the rows were estimated from, and
    `statistics` how old the column's statistic is and how much of the
    table it read. Without one (`src=const`) nothing is proposed: `GATHER
    STATISTICS ON orders (status)` first. At most three values are named,
    integers and strings only. Nothing is proposed where a `LIMIT` lets a
    read stop early, or for a range or a value list (put `PLAN (ACCESS
    orders SCAN)` in the statement if `why=` says the walk is cheaper).
    Whether another index would do better is not weighed.
  - **A join is advised by value too** where a column it compares has a
    statistic: a value that wants an order of its own gets a `WHEN` variant,
    and the `ELSE` is the order for the average value.
  - `ALTER PLAN <name> DISABLE` stops using a plan without removing it;
    `ENABLE` uses it again. `ALTER PLAN <name> REPLACE VARIANT <v> WHEN
    <rule> ORDER (...)` (or `... ELSE ORDER (...)`) changes one variant.
    `DROP PLAN <name>` removes the plan; the statement then runs its
    captured order if it has one. All are admin statements, outside a
    transaction; if two are issued at once the second is refused and can be
    retried.
  - One statement shape has at most one such plan. A table cannot be
    dropped while an enabled plan names it; a disabled plan whose table was
    dropped shows `invalid` in `sys.plans` and can only be dropped.
  - **Renaming a table, or a column the plan's statement writes with
    its table's name or alias in front (`o.total`), puts the plan out of
    reach**: the statement in its old spelling no longer runs, and in its
    new spelling it is another shape. `sys.plans` then shows the plan - an
    administrator's or a captured one - `invalid`, whether it was enabled
    or disabled, and it no longer stops the table's `DROP TABLE`. Rename
    back and it reads as it did; otherwise `DROP PLAN` and create one for
    the new spelling. Not detected, so the plan still reads as before: a
    rename of a column the statement writes bare, a statement with a `LIKE`,
    and a dropped column.
  - `ANALYZE` prints `planned order=plan plan=<name>/<variant>`;
    `sys.plans` lists each plan with its variants; `sys.statement_stats`
    shows, per statement shape, where its order last came from
    (`plan_source`) and the plan and variant that chose it.
- Every relation's binding must be distinct; `FROM t JOIN t` is refused, and
  `FROM t AS a JOIN t AS b` is how a self-join is spelled.
- A join keyed on a relation's **tuple key** executes as a tuple key probe
  (lookup class). Any other equi-join is *not refused* — it compiles to a
  scan (or index/Cabin/filter scan) of that relation with the ON equality
  evaluated as a residual filter per row (verified in the step compiler's
  access-kind assignment). Slow is legal; wrong is not.

### WHERE

`WHERE` takes conditions combined with `AND`, `OR` and `NOT`, grouped by
parentheses (since BU-S1). `OR` binds loosest, then `AND`, then `NOT`:
`a = 1 OR b = 2 AND c = 3` is `a = 1 OR (b = 2 AND c = 3)`. Each condition
is one of (verified — the `PredicateKind` enum):

| Form | Kind | Notes |
|---|---|---|
| `col op value` | kCompareValue | `op` ∈ `=`, `!=`, `<`, `<=`, `>`, `>=` |
| `col op other.col` | kCompareValue (column RHS) | how correlation is written |
| `col op (SELECT ...)` | kCompareSubquery | scalar; >1 row is a runtime `CardinalityViolation` |
| `col IN (SELECT ...)` | kInSubquery | |
| `col NOT IN (SELECT ...)` | kNotInSubquery | tri-state, not `!IN`: a NULL in the result with no match, or a NULL probe against a non-empty result, is unknown and admits no row; against an empty result it is true |
| `EXISTS (SELECT ...)` | kExists | no column on the left |
| `NOT EXISTS (SELECT ...)` | kNotExists | |
| `col BETWEEN low AND high` | kBetween | inclusive both ends; lowers to `>= low AND <= high`, the range on the step is only a hint |
| `col IS NULL` / `col IS NOT NULL` | kCompareValue | the one spelling that finds NULLs — answered from the stored bitmap |
| `col IN (v, ...)` | kBoolTree (one item: kCompareValue) | since BU-S2: `col = v1 OR col = v2 ...`; at most 4,096 items. On the tuple key (CU-S1), on a column of an index's prefix and on a cabined column (CU-S2) it is a key set: one descent per value. An `UPDATE` or `DELETE` whose `WHERE` holds a list on the tuple key writes by one descent per value (CU-S3), beside any other condition but a subquery (CU-S3b) |
| `col NOT IN (v, ...)` | kCompareValue `!=`, one per item | since BU-S2: `col != v1 AND col != v2 ...`, flattened into the AND-list where it stands at the top; a NULL item is unknown, so `NOT IN (1, NULL)` keeps no row |
| `col NOT BETWEEN low AND high` | kBoolTree | since BU-S2: `NOT (col BETWEEN low AND high)` |
| `col [NOT] LIKE 'pattern'` | kBoolTree | since BU-S2: `char`/`varchar` only; `%` any run, `_` one byte, case-sensitive bytes; no `ESCAPE` |
| `value IS NULL` / `value IS NOT NULL` | none (folded) | a literal, or a bound value: decided before the plan is chosen, in the `WHERE` of a `SELECT` (`FOR UPDATE` included), a subquery, a view's body, an `UPDATE` or a `DELETE`, and of a statement the query layer answers (an outer join, an expression in the select list). `(? IS NULL OR col = ?) AND ...`, both `?` bound to one value, is the statement without the first condition when the value is NULL and `col = ? AND ...`, with `col`'s index usable, when it is a value; a `WHERE` this makes false reads no relation, and writes and locks no row; one it makes true is no `WHERE`, so `DELETE FROM t WHERE ? IS NULL` deletes every row when the value is NULL. The conditions decided away are still checked - an unknown column in one is refused - and never evaluated. Refused: `CREATE PLAN`, `ADVISE PLAN` and `WAYSTONE ON` for a `WHERE` it makes false, and a template's carrying statement (`INTO`) or `UPDATE` of the tuple key that tests a `$name` |
| `value op col` | kCompareValue | since BU-S2: a literal on the left is the mirrored comparison, `100 < amount` is `amount > 100` |

- **A statement can state its own plan** with a `PLAN` clause, the last
  clause of a `SELECT` (after `LIMIT`/`OFFSET`) or of an `UPDATE` or
  `DELETE` (before `RETURNING`). It is SQL - read, checked and refused like
  any clause, never a comment - and it speaks the `CREATE PLAN` variant's
  words:

  ```
  SELECT u.name, l.amount FROM users AS u JOIN loans AS l ON l.user_id = u.id
  WHERE u.id BETWEEN 100 AND 164
  PLAN (ORDER (u, l) ACCESS l INDEX loans_user_idx BUILD l OFF);

  UPDATE orders SET status = 'closed' WHERE batch = 7 PLAN STRICT (ACCESS orders SCAN);
  ```

  The clause outranks an administrator's plan for the same statement and
  touches no shared object: it governs that execution alone and captures
  nothing. A pin restricts the engine's choice and never forces an access
  the statement cannot use, so the rows are the same with or without it. A
  name the statement does not bind, an index the table lacks, or an item
  written twice is refused at its byte. Where these values leave the
  clause nothing to run, the statement runs as it would without it and
  `ANALYZE` says `clause_declined=1`; with `PLAN STRICT` it is refused
  `PLAN_UNMET`. `ANALYZE` prints the plan a statement ran as a
  `plan_clause=PLAN (...)` line you can paste back onto it. A pin may name
  the arm too: `TUPLE_KEY (POINT | SET | RANGE)`, `INDEX [name] (PROBE |
  RANGE | ORDERED | SKIP) [CAP n]` (`ORDERED`, the walk in index order that a `LIMIT` stops,
  with no sort where there is an `ORDER BY`; `SKIP`, an index entered without its first
  column); `ORDER (o, *)` fixes only the first table; `TRAIL
  ON | OFF` lets an opted-in statement use its Waystone trail, which a
  statement with a clause otherwise does not.

  **Trying plans with an agent or a script** is the same loop a person
  runs, all in SQL: `ANALYZE <statement>` prints the plan as a clause;
  `ADVISE PLAN FOR <statement> PLAN (...)` prices the engine's own search
  against that clause (`in_force=clause`) and proposes a `CREATE PLAN` for
  the statement without it; running the statement under each candidate
  clause touches nothing shared; and `sys.statement_stats` keeps one row
  per clause (`plan_id`) to compare. `tools/fo_plan_loop.py` runs those
  steps for one statement and prints the cheapest clause; it adopts
  nothing. Not available
  in a subquery, on a statement whose `WHERE` holds a subquery, with
  `FOR UPDATE`, on a `sys` view, or on a query the engine answers through
  its general query layer (`DISTINCT`, outer joins, expressions in the
  select list, ...): each is refused `NotImplemented`.
- **What `OR` and `NOT` cost and what they cannot hold.** A top-level
  `AND` - with or without parentheses - is executed exactly as it always
  was, so `WHERE id = 5 AND (a = 1 OR b = 2)` is still a keyed descent on
  `id`. **A `NOT` is read as the condition it means**, before a plan is
  chosen (PLAN-AC-001): `NOT (v < 20 OR v > 40)` is `v >= 20 AND v <= 40`
  and uses an index on `v`, `NOT (id != 3)` is `id = 3`, and `NOT NOT a`
  is `a`. It stays a `NOT` over `BETWEEN`, `LIKE` and a subquery. A group
  that still holds `OR` or `NOT` is a filter on the rows something
  else found and **never a key, an index range or a Cabin probe**, but for
  a value list (below), **an `OR` whose every branch has an index or the key**
  (below) and **what every branch of an `OR` holds**:
  `(v = 5 AND k = 0) OR (v = 5 AND k = 1)` is found by `v = 5`, in a
  `SELECT`, an `UPDATE` and a `DELETE`, and may give a join its key, where
  no other condition gives the relation an index or a bounded range. `ANALYZE`
  marks that condition `derived`. The column, the operator and the value must
  be the same in each branch; `v = 1 OR v > 5` gives nothing. It is three-valued like
  every comparison: `NOT (a = 1)` does not keep a row whose `a` is NULL,
  and `a = 1 OR a != 1` does not either. A subquery predicate under `OR`
  or `NOT` is answered since BU-S3, in the same three-valued logic - `NOT
  (k IN (SELECT ...))` keeps no row the subquery's NULL leaves unknown -
  and is never run once ahead of the statement the way a top-level
  uncorrelated `EXISTS` is: `EXISTS (SELECT ...) OR a = 1` keeps the
  `a = 1` rows when the subquery is empty. `OR` over a `sys.*` view
  answers `NOT_IMPLEMENTED` with its byte; a tree nested deeper than 64 levels or holding more than
  4,096 conditions answers `UNSUPPORTED`. `NOT EXISTS (...)` and
  `col NOT IN (SELECT ...)` are the forms above and keep their meaning.
- **A `WHERE` that no row can pass reads nothing** (PLAN-AC-001): `v = NULL`,
  `id IS NULL` on a `NOT NULL` column, `id >= 9 AND id <= 1`,
  `k = 1 AND k = 2`. A `SELECT` answers its heading, an aggregate its one
  row, an `UPDATE` or a `DELETE` 0 rows with no row or range locked. Values
  bound into the statement count, and each execution is judged by its own.
  Not seen, and walked to the same answer: a contradiction of an `OR`'s
  branches (`v = 1 AND (v = 2 OR v = 3)`),
  `v = 1 AND v != 1`, `v > 5 AND v < 6`.
- Subqueries are **predicate-position only**, correlated included, nested to
  at most `kMaxSubqueryDepth = 4` below the outermost block. The fifth level
  is refused with a position.
- `IN (1, 2, 3)` — a value list — exists since BU-S2. Each item is coerced
  to the column's type at compile, with its byte. `IN` of one item is `=`,
  keys and all. **A list on the tuple key is a key set since CU-S1**:
  `WHERE id IN (1, 7, 42)` and `WHERE id = 1 OR id = 7` descend once per
  distinct value instead of walking the relation, `ANALYZE` shows `Lookup
  ... key_set=<n>`, `ORDER BY id` over it costs no sort, and the answer is
  the walk's: the list is still checked on every row found. **A list on an indexed or cabined column is a key
  set since CU-S2.** `WHERE owner IN (1, 9)` enters an index on `owner`
  once per value, and the list may be any one column of the index's
  equality prefix: `owner = 2 AND qty IN (0, 7)` on an index over `(owner,
  qty)`, or a list followed by a `BETWEEN` on the next key column;
  `ANALYZE` shows `IndexProbe ... key_set=<n>`. One list an index: a
  second is a filter. A list never moves a statement off an index that a
  plain equality already entered unless it reaches a longer run of
  equality columns, and in a join it is not read on a relation the join's
  own key enters by an index or a Cabin - there it is a filter, as before.
  On a column with a Cabin (`CREATE CABIN ON t(sym)`), `sym IN ('a', 'b')`
  is answered from the Cabin once each of its values has been observed by
  a single-value statement (`sym = 'a'`); until then, and whenever one
  value is unobserved, it walks - a list observes nothing itself. A Cabin
  is asked by list only where the statement would otherwise walk the whole
  relation: any other Cabin form the statement matches, and a two-sided
  tuple key range, keep it. The shape is
  exact - one `OR` whose every term is `<that column> = <literal>`. A list
  on a column with no such structure is a filter and walks the relation.
  **An `OR` across columns reads each branch by its own index**
  (PLAN-AD-001): with an index on `email` and one on
  `phone`, `WHERE email = 'a@b' OR phone = '555' OR id = 7` reads the two
  indexes and the key and no other row, each row once. Every branch needs a
  structure: `=`, a list or a range with both ends given, on the tuple key or
  on an index's leading columns (on a table created `HEAP` a range on the
  tuple key is read through the key's own index); a branch may hold more conditions beside it (`owner = 2
  AND note LIKE 'x%'`). One branch without one, more than 8 branches or a
  subquery in the `OR` walks the relation, as does an `OR` on a joined table
  read after the first, or inside a subquery. It is taken only where nothing
  else in the `WHERE` gives the table a key or an index, and past 4,096
  entries read it gives up and walks. `ANALYZE` shows `IndexUnion` with a line
  a branch, and `union_declined=1` where it gave up; `PLAN (ACCESS t SCAN)`
  keeps a statement off it. Where the branches match many rows and a `LIMIT`
  wants few, the walk can be the faster; so too where the table's pages are
  not in memory and the branches match many scattered rows (measured: from
  about 500 rows of 200,000, and 2,000 of 1,000,000). A template registered before
  this version keeps its walk until `ALTER TEMPLATE ... REPLAN`. An `UPDATE`,
  a `DELETE` and a `SELECT ... FOR UPDATE` with such a `WHERE` find their rows
  the same way, but that a range needs both ends inclusive (`BETWEEN`) and that
  they give up past 65,536 entries (`max_locks_per_txn`).
  **A write by a list of tuple keys descends once per value
  since CU-S3**: `UPDATE t SET ... WHERE id IN (1, 7, 42)` and `DELETE FROM
  t WHERE id = 1 OR id = 7` write the rows they name without walking the
  relation, in key order, each row locked as it is written. **Other
  conditions may stand beside the key since CU-S3b**: `id IN (1, 7) AND
  status = 'open'` and `id = 1 AND status = 'open'` descend to the rows
  their keys name and write those the other conditions keep. A range on
  the tuple key beside a list (`id IN (1, 7) AND id < 100`) still
  descends, and the rows are written under the range's lock window
  instead of a lock each. A `WHERE` that holds a subquery is the
  exception: `id = 1 AND status IN (SELECT ...)` walks the relation. A
  write keyed only by a range (`id BETWEEN 10 AND 20`) reads the part of
  the relation the range covers, and a write whose `WHERE` enters an
  index finds its rows through it (UPDATE, above); a write reads through
  no Cabin. (A
  list on a relation a write only reads - `UPDATE ... FROM`, `DELETE ...
  USING`, a subquery, `INSERT ... SELECT` - is a read and is keyed.) `LIKE`, `NOT BETWEEN` and `NOT IN` (a list of `!=`)
  key nothing. A relation of a few dozen rows is read faster by its walk
  than by a long list's descents; the engine takes the set at every size.
  A `SELECT` driven by a list runs to its end without yielding its core,
  taking a cancel or sending rows early, as one driven by `id = <v>` does;
  an `UPDATE` or `DELETE` driven by one, or finding its rows through an
  index, gives its core back every 64 rows and takes a cancel there
  (UPDATE, above).
- **No type is converted implicitly** (types.md §3.1a). A literal must be
  written in the compared column's own spelling, and a statement that
  breaks the rule is refused at compile with the literal's byte - whether
  or not a row would have matched, and before an `UPDATE` or `DELETE`
  touches anything:
  - an integer column takes an integer literal: `n = 20`, never `n = '20'`
    or `n = 20.0`;
  - `char` and `varchar` take a string literal: `s = '5'`, never `s = 5`;
  - `bool` takes `0` or `1`;
  - a `date`, `timestamp` or `decimal` is written as a string (`'2026-10-01'`,
    `'12.34'`); a date or timestamp also takes its epoch integer, and a
    decimal an integer, which are those types' own forms and not
    conversions;
  - a `uuid` takes its 36-character string and nothing else;
  - a `float64` takes a number, or a string that spells one;
  - an `interval` takes its string, a `bytea` its hexadecimal one, and a `vector(N)` its N numbers in brackets.

  Two columns - in a `WHERE`, an `ON`, or an outer column against the value
  of `IN (SELECT ...)` or a scalar subquery - compare only inside one
  family: integers of any width and signedness, compared by value (an
  `int32` -1 is less than a `uint64` 5); decimals of the same width and
  scale; `char` and `varchar`, as the text they hold; a date with a date;
  a timestamp with a timestamp; a `uuid` with a `uuid`; a `float64` with a `float64`; an `interval` with an `interval`, under `=` and `!=` only; a `bytea` with a `bytea`; a `vector` with a `vector` of the same N, under `=` and `!=` only. Any other pair is refused: `date = timestamp`
  would compare epoch days with epoch microseconds.
- **Comparisons are three-valued** (null.md §4): a relational operator
  with a NULL operand is unknown, and `WHERE` keeps only true — so
  `col = NULL` matches nothing, ever (the standard's trap, kept on
  purpose); `IS NULL` is the spelling that finds them.
- A tuple key equality (`WHERE id = 42`) executes as a keyed descent; a tuple key
  window bounded at both ends (`BETWEEN`, `>=`/`<=`) as a range walk that stops
  past its high bound and, on a btree, seeks to its low one. A window with a strict end
  (`id >= a AND id < b`) is the same walk, but only when no other access path
  (an index, a Cabin, a filter scan, a join build) applies; then an index
  window with a strict end (`k > 2 AND k < 9`, a `HEAP`'s `keyidentity`
  too); and last a tuple key bounded at a single end (`id >= a`, `id < b`),
  a walk from the bound to the table's end - so `WHERE id < ? ORDER BY id
  DESC LIMIT 20` reads only its page. Under `ORDER BY` an index's column
  and a `LIMIT`, a single bound on that column seeds an ordered walk of the
  index where nothing else filters the rows; a `HEAP`'s `ORDER BY
  keyidentity LIMIT n` walks its key index. A non-tuple-key equality is served
  by a secondary index, then a Cabin, then a filter scan, in that fixed
  preference order — selection is a function of shape and catalog, never of
  data statistics.

### The query layer (since BU-S4)

A `SELECT` the step chain cannot carry - a value expression in the select
list, `DISTINCT`, an expression in `WHERE` (`amount * 2 > 400`,
`UPPER(name) = 'BOB'`), `ORDER BY` an expression, an alias or a position, a
select list with no `FROM` - is answered by the query layer
(`exec/query_layer.hpp`, workorder BU-Q8). What changes for the client:

- **Every statement the chain answered before answers exactly as before**
  (BU-Q9): the layer is tried only when the native grammar or compiler
  declines a statement, and the native refusal stands when the layer's
  grammar declines it too.
- **Each relation is still walked by the engine**, under the statement's
  one snapshot, carrying every top-level `WHERE` term that names it alone
  and that a plain `WHERE` could have held - so `WHERE id = 12 AND amount %
  100 = 0` is still a keyed descent on `id`, the expression filtering what
  the descent found. Joins, the remaining terms, the select list and the
  ordering are evaluated over the rows the walks returned, a join hashing
  on its `ON` equalities.
- **It holds rows**: every row set it keeps - a relation's walk, a join's
  output, a sort - is bounded by `sort_max_rows`, and a statement that
  would pass it fails with `RESOURCE_EXHAUSTED` naming the setting, never a
  partial answer.
- **Grouped statements on the layer** (since BU-S5): `HAVING` (any
  condition over the keys and aggregates, three-valued - a group whose
  condition is unknown is dropped), `ORDER BY` / `LIMIT` / `OFFSET` over
  groups, an aggregate under an alias, an aggregate over an expression
  (`SUM(amount * 2)`), an expression over aggregates (`COUNT(*) + 1`),
  `GROUP BY` an expression, and an aggregate inside a subquery. The fold's
  rules hold unchanged: NULLs per §3.1 of `aggregate.md`, `SUM` checked
  int64 at every row, `AVG` over a decimal only, `aggregate_max_groups`
  and `aggregate_max_distinct` refusing past their caps.
- **Joins on the layer** (since BU-S6): `LEFT`, `RIGHT` and `FULL [OUTER]
  JOIN`, `CROSS JOIN` and comma joins, `ON` with several conditions or a
  non-equality, and `USING (col, ...)` (not under `FULL`, and `SELECT *`
  over a `USING` join is refused: name the columns). An outer join extends
  the missing side with NULLs; a condition in `ON` decides the match and
  never removes a preserved row, while a `WHERE` term filters after the
  join - and is never applied early to a nullable side, where it would
  null-extend rows instead of removing them. A join hashes on the column
  equalities among its `ON`'s top-level `AND` terms and tests the rest per
  pair; its output counts against `sort_max_rows`. Join order is the
  written order, as everywhere. A comma binds looser than `JOIN`, so a
  `RIGHT` or `FULL` join after a comma is refused: name the comma-joined
  relation after the outer join.
- **Set operations, derived tables and subqueries as values on the layer**
  (since BU-S7): `UNION`, `INTERSECT` and `EXCEPT`, with or without `ALL`
  (`INTERSECT` binds tighter; NULLs are one value; the sides' columns must
  have one type each, two text types meeting as `varchar`); a derived
  table `FROM (SELECT ...) AS x`, joinable like a relation, not correlated
  with anything outside it; a subquery as a value anywhere an expression
  stands - `SELECT id, (SELECT COUNT(*) FROM ord AS o WHERE o.cust_id =
  c.id) AS n FROM cust AS c` - returning one column and at most one row.
- No Waystone trail is recorded or replayed for a layer statement, and
  `ANALYZE` does not describe one: `ANALYZE` of a layer statement answers
  the native refusal.

### Aggregation (built, AG01-AG10)

```sql
SELECT flight_no, COUNT(*), SUM(amount) FROM bookings GROUP BY flight_no;
SELECT COUNT(DISTINCT owner) FROM accounts;
SELECT AVG(balance) FROM accounts;
```

- Functions: `COUNT`, `SUM`, `MIN`, `MAX`, `AVG`; `DISTINCT` accepted inside
  any of them (`MIN`/`MAX` treat it as the standard's no-op). `COUNT(*)` is
  the one star form; `COUNT(DISTINCT *)` is refused.
- `GROUP BY <col> [, ...]` — column references on the native path,
  unparenthesized (the assertion grammar's parenthesized list is a
  different production); `GROUP BY` an expression is the query layer's.
- `SELECT b FROM t GROUP BY b` is aggregated (one row per group) even with
  no function.
- `HAVING`, `ORDER BY`/`LIMIT` over aggregated output and an aggregate
  inside a subquery are answered by the query layer since BU-S5.
- Refused with a position: a bare column not in `GROUP BY` (there is no
  "any row" mode); `SELECT *` with `GROUP BY`; aggregation over `sys.*`
  views (AG12).
- `SUM` is checked int64 — overflow fails the statement, never wraps.
  `AVG` over an integer column is refused at compile (it would invent
  digits); `AVG(DECIMAL(p,s))` answers at exactly scale `s`, half-even.
- Caps fail the statement rather than truncate (`aggregate_max_groups`,
  ratified at 65,536).

### Ordering and pagination (V09 2026-08-10; general `ORDER BY` 2026-08-11)

```sql
SELECT <list> FROM ... [WHERE ...]
    [ORDER BY <col> [ASC|DESC] [, <col> [ASC|DESC]]...]
    [LIMIT <n>] [OFFSET <m>]
```

Each clause is independently optional, in that order (`OFFSET 5 LIMIT 10`
is trailing garbage — dialect compatibility is a non-goal). **Without
`ORDER BY` the order rows arrive in is not a contract**, as in general SQL:
the join order is the engine's, so `LIMIT n` without `ORDER BY` returns
some `n` rows of the reply. Write `ORDER BY` for a defined slice.

- The counts are non-negative integer literals; a value past uint64
  refuses rather than wraps; `LIMIT 0` is legal and answers no rows.
- The counts are **slots**: `LIMIT 10` and `LIMIT 20` are one pattern,
  two instances, so a limited statement fingerprints like any other.
- **NULLs sort largest** (null.md D3): `ASC` puts them last, `DESC`
  first — PostgreSQL's rule, one fixed default per direction. There is no
  `NULLS FIRST` / `NULLS LAST` grammar to override it.
- `ORDER BY` takes **any column or columns**, of any relation the
  statement names, each `ASC` (the default) or `DESC`, up to eight keys.
  Since BU-S4 a key may also be an expression (`ORDER BY amount * -1`), an
  output column's alias (`SELECT amount AS a ... ORDER BY a`) or its
  position (`ORDER BY 2, 1`), answered on the query layer; under `SELECT
  DISTINCT` an expression key must be one of the select list's.
  Earlier keys decide; later keys break their ties. A key need not be
  projected: `SELECT a FROM t ORDER BY b` is legal.
- **Rows the clause does not distinguish keep the order they would have
  had without it** — ordering refines the emission contract rather than
  replacing it, so a tie is never resolved arbitrarily and never varies
  between runs. One exception, below: a descending order an index serves
  returns its ties by descending tuple key.
- **Ordering by the tuple key ascending is free**: it names the order the
  engine already emits, so the compiler drops the clause and the statement
  pays nothing. `ANALYZE` shows this as the absence of a `sort` line.
- **Ordering by the tuple key descending is free under a `LIMIT`**, when
  the first relation is walked or read by a tuple key range: the engine
  reads it from its high end down and stops at `offset + limit` rows, so
  `SELECT * FROM t ORDER BY id DESC LIMIT 20` reads about 20 rows, not the
  relation. `ANALYZE` shows `order=tuple_key_desc` on the step and no
  `sort` line. Without a `LIMIT` it is an output sort.
- **Ordering by an index's columns is free under a `LIMIT`**, where the
  index begins with the columns your `WHERE` fixes by equality and goes on
  with exactly the `ORDER BY` columns, all ascending or all descending:
  with an index on
  `(user_id, created_at)`, `SELECT * FROM events WHERE user_id = 7 ORDER BY
  created_at LIMIT 20` reads that user's entries in `created_at` order and
  stops at the twentieth row, where without it every row of the user is
  read and sorted. With no `WHERE` at all, an index whose columns are the
  `ORDER BY` columns serves `ORDER BY` alone. `ANALYZE` shows
  `order=index_asc` on the step and no `sort` line. A `varchar` or `char`
  column is never served this way (an index keeps only a prefix of a
  string). **Ties**: rows that tie on every `ORDER BY` column come back in
  ascending tuple key order under an ascending order, as a sort returns
  them, and in **descending** tuple key order under a descending one
  (`order=index_desc`), where a sort would return them ascending. Write
  the tuple key last - `ORDER BY created_at DESC, id DESC` - when the tie
  order matters; that statement is served the same way.
- **Ordering by the tuple key alone is free under a `LIMIT` when your
  `WHERE` fixes every column of a non-unique index by equality**: with an
  index on `(customer_id)`, `SELECT * FROM orders WHERE customer_id = 7
  ORDER BY id DESC LIMIT 1` reads the customer's latest order and stops,
  where without it every order of the customer is read. Ascending is
  served the same way. `ANALYZE` shows `order=index_desc` (or
  `order=index_asc`) on the step and no `sort` line. An index the `WHERE`
  fixes only in part, a range on the index and an `IN` list are not served
  this way.
- **A `LIMIT` with no `ORDER BY` stops the read too, when your `WHERE` fixes
  every column of a non-unique index by equality**: `SELECT * FROM orders
  WHERE status = 1 LIMIT 10` reads about ten index entries, however many
  orders hold that status. It returns the rows it returned before, and
  `ANALYZE` shows `order=index_asc` on the step. A template registered before
  this version stored the form `(PROBE)` for such a statement and still reads
  every entry until `ALTER TEMPLATE ... REPLAN`. `EXISTS`, `NOT EXISTS`, `IN`
  and `NOT IN` over a subquery stop in the same way, over an index fixed in
  part or by a range as well.
- Every other order is an output sort, which is not free; see the two
  notes below.
- **That order holds on every `BTREE` page, at any number of cores.** A
  row is placed at the position its key sorts to, whatever order keys
  arrive in (see the Keystone contract), so every page's rows sit in key
  order and the clause has nothing to do. A volume an older engine wrote,
  whose pages need not, does not mount (format version 20 refuses 19).
- **A sorted statement's `LIMIT` bounds what you receive, not what the
  engine reads.** The sort must see every qualifying row before it knows
  which comes first, so unlike an unsorted or a tuple-key-ordered `LIMIT`
  (either direction), it cannot stop the scan early; `ANALYZE`'s `examined=` shows the full
  count. What the `LIMIT` does bound is memory — only `offset + limit`
  rows are held. For deep pagination over an ordered column, prefer keyset
  form.
- A planned join may sort an `ORDER BY` that the written order would have
  served for free (the driving relation's tuple key, ascending): it does so
  only under a `LIMIT` within `sort_max_rows`, a top-N that cannot fail.
- A sort holding more than `sort_max_rows` rows **fails the statement**
  naming the key. It never returns a partial ordering, and it never
  spills to disk. Adding a `LIMIT` is usually the answer: it caps what is
  held at `offset + limit` regardless of the relation's size.
- Ordering and the tail over aggregated output (`GROUP BY`) are the query
  layer's since BU-S5: the groups are sorted where the statement says, and
  without an `ORDER BY` a `LIMIT` takes a prefix of fold order, which is
  not a contract.
- The tail is refused inside a subquery, with a byte position.
- **Over a catalog view (`sys.*`), `LIMIT` and `OFFSET` apply and
  `ORDER BY` is refused with a byte position.** A view's rows are
  materialized by the catalog's readers rather than walked out of pages,
  so the quota applies to them unchanged — `LIMIT n OFFSET m` is rows
  `[m, m+n)` of the view's unlimited reply, as everywhere else — but the
  output sort resolves its keys against a schema a view does not have.
  **Neither clause saves any reading there**: the view is built in full
  before the quota sees a row, so a view's `LIMIT` bounds what you receive
  and what gets rendered, and the `O(offset)` note below is a statement
  about relations, not about `sys.*`.
- `OFFSET` costs what it skips — qualifying rows are examined and
  discarded, O(offset), since no head seek exists. For deep pagination
  prefer keyset form: `WHERE id > <last seen> ORDER BY id LIMIT n`. **Write
  the `ORDER BY`, and page on a key unique in the reply.** Over a join the
  engine chooses the order rows arrive in, and that choice can change
  between two pages; and a 1:N join repeats the driving key, so a page
  ending inside one key's group would skip the rest of it on the next
  page. Order by the driving key and the joined relation's tuple key, and
  page with `a.id > x OR (a.id = x AND b.id > y)`. *[quiet-wrong] if
  ignored: rows are skipped or repeated with no error.* It walks from the
  head of the relation until it passes `<last seen>`; bounding the window
  above too (`WHERE id > <last seen> AND id <= <last seen + span>`) seeks to it
  when nothing else serves the statement (see the access-path note under WHERE).
- Nothing is reserved: columns and tables may still be named `limit`,
  `offset`, `order`, `asc`, `desc`.

KWP/1's portal suspension (`docs/spec/protocol.md` §7) is the
protocol-level pagination surface: an `EXECUTE` with `max_rows` answers
`S_PORTAL_SUSPENDED` at its quota and `C_CONTINUE` resumes it.

### FOR UPDATE - a read that claims its rows (DC, v3.2.0)

```sql
BEGIN;
SELECT balance FROM accounts WHERE id = 7 FOR UPDATE;   -- returns the row, and holds it
UPDATE accounts SET balance = 90 WHERE id = 7;           -- computed from what was read
COMMIT;                                                  -- the claim ends here
```

Verified in `HandleLockingRead` / `RunLockingRead` and
`tests/locking_read_test.cpp`; the contract is `docs/spec/txn.md` §5 ("A
locking read").

`SELECT <* or plain columns> FROM <one relation> [WHERE ...] FOR UPDATE`
returns the rows an `UPDATE` with the same `WHERE` would write, and holds
each one until the transaction commits or rolls back. While it is held,
another transaction's `UPDATE`, `DELETE` or `SELECT ... FOR UPDATE` of that
row **waits**, then runs against what the holder left. It is the tool for a
read-modify-write under `READ COMMITTED`: without it, two sessions that each
read a value in one statement and write a value computed from it in the next
lose one of the two writes, and nothing refuses either.

- **Inside a transaction only, and a `READ WRITE` one.** In autocommit it is
  refused `NOT_IMPLEMENTED` - the claim would end with the statement - and
  inside `BEGIN READ ONLY` it is refused `READ_ONLY_TRANSACTION`, the
  transaction left usable. It needs the `readwrite` role.
- **What it holds is this engine's `UPDATE` claim, which is PostgreSQL's
  `FOR NO KEY UPDATE`, not its `FOR UPDATE`.** Other writers of the row
  wait. **A foreign key child's `INSERT` naming the row does not**: it
  proceeds and commits while the row is held. So do not lock a parent row
  to keep new children out and then count its children: *[quiet-wrong] if
  assumed - the count is stale with no error.* And a `DELETE` of the locked
  row later in the same transaction can be refused by a child that
  committed meanwhile.
- **The rows are the plain statement's**, same columns, same values, in
  tuple key order - but they are sent only once every one of them is
  claimed, not while the statement runs, and the server holds the whole
  reply in memory until then. Nothing bounds that reply: a
  `SELECT ... FOR UPDATE` with no `WHERE` returns, and fences, the whole
  relation.
- **A row whose newest version your snapshot does not see is refused, never
  returned stale**: `TXN_CONFLICT retryable=1`, as an `UPDATE` of it would
  be. Under `REPEATABLE READ` that is any row committed since your
  `BEGIN`; under `READ COMMITTED` only one committed in the instant between
  the statement's start and its claim. **That refusal fails the
  transaction**: `ROLLBACK` and run the transaction again. A row held by a
  transaction that has not decided is waited for instead (a
  `REPEATABLE READ` reader waits only if the holder has not written the
  row).
- **Two transactions that lock rows in opposite orders deadlock**, and one
  of them is refused naming deadlock - lock in one order, lowest key first.
- **Cost.** The rows are found as an `UPDATE` with the same `WHERE` finds
  them (UPDATE, above): by the key or a list of keys, by a range of the
  key, through an index its `WHERE` enters, by each branch of an `OR` that
  has a way in on every one. **Any other predicate walks
  the whole relation without yielding its core**, and a range on the tuple
  key also fences every key of the range against inserts until the
  decide. On a `HEAP` relation the
  key is its declared `int64` `PRIMARY KEY` or `keyidentity`, found through its
  key's index.
  One transaction holds at most 65,536 row claims; a read that needs more
  is refused `RESOURCE_EXHAUSTED` (a range or a `WHERE`-less read takes one).
- **The first rows of a key range** (TMPL-AA-001, v3.6):
  `SELECT ... FROM <table> WHERE <key range> ORDER BY <key> LIMIT n
  FOR UPDATE` claims and returns the range's first `n` rows in key order,
  and only those: a row of the range past them, and an insert into the
  range, are not held (but a row a run that waited claimed first stays
  held until you decide). A second transaction's same statement waits for the
  first's decide and then takes what is left - the next row once the first
  deleted its own. Only `ORDER BY <tuple key> [ASC] LIMIT n` over a
  table named directly, `BTREE` or `HEAP`, is taken; with no `WHERE` the range is the table.
- **Refused by name, at the byte**: a join, an aggregate or `GROUP BY`,
  any other `ORDER BY` or `LIMIT`, `OFFSET`, expressions or `DISTINCT` in the select
  list, a set operation, a clause inside a subquery or an `INSERT`'s
  source, `ANALYZE`, `WAYSTONE ON` and a plan over it; `FOR SHARE`,
  `FOR KEY SHARE`, `FOR NO KEY UPDATE`, `OF`, `NOWAIT` and `SKIP LOCKED`.
  A `sys` view is `UNSUPPORTED`: it has no row to hold. None of these
  refusals fails the transaction.
- There is no unlock statement and no lock timeout setting; a holder that
  never decides is rolled back at `txn_lifetime_ceiling_ms`.
- Nothing is reserved: columns may still be named `for` and `update`.

### ANALYZE

`ANALYZE <select>` is a dispatcher prefix, not a parser keyword: the
remainder runs the ordinary SELECT path with statistics collection on — same
parse, same compile, same fingerprint — and reports the run that actually
happened (per-step access kinds, rows touched, pages fetched,
`index_filtered`, etc.).

A `WHERE` condition that was decided before the plan was chosen - `5 IS NULL`,
or `? IS NULL` with its value bound - is on no step. The second line accounts
for it, for a `SELECT`, an `UPDATE` and a `DELETE`: `folded
null_tests=31:false` is the test whose literal stands at byte 31, and its
truth; several are separated by commas. Where they make the whole `WHERE`
false, a `SELECT` shows `reads_nothing=1` with no `plan_clause`, and a write
`range=empty`.

A `WHERE` whose values no row can pass shows `empty=` on the plan's first line
and the bytes of the conditions that say so: `empty=29,41` for the two bounds
of `SELECT id FROM t WHERE id >= 9 AND id <= 1`, one byte for `v = NULL`. The
steps are printed as planned and none is opened. A write shows
`write Nothing <table> empty=...`.

**`ANALYZE UPDATE ...` and `ANALYZE DELETE ...` run the write and report how
it found its rows** (DU). The statement is the write it is - it needs the
role a write needs, is refused in a `READ ONLY` transaction, waits for a row
another transaction holds, and **its rows are written**; inside `BEGIN` a
`ROLLBACK` takes them back. The reply is three or four lines, and the
`folded` line above where there is one:

```
analyze rows=12 class=Update
write IndexProbe orders index=orders_owner keys=12
examined rows=12 pages=9
```

The last line is what the write's row walk judged - every row it read and
tested, by every arm it took - and the pages those rows were on.

- `write Lookup <table>`: by the key; `key_set=<n>` for a list of keys.
- `write Range <table> range=[lo, hi]`: the part of the table a range of
  the key covers (`range=empty` where no key can be in it).
- `write IndexProbe` / `IndexRange <table> index=<name> keys=<n>`: through
  an index - `keys` is how many rows the index named and the statement
  then looked at, which can be more than it wrote; `key_set=<n>` for a
  list. On a `HEAP` table a range of the key reads `index=$keystone_<oid>`.
- `write IndexUnion <table> branches=<...> keys=<n>`: an `OR` read by each
  branch's own way in - an index by its name, `tuple_key`, `tuple_key_range`,
  or `empty` for a branch no row can pass.
- `write Scan <table>`: the whole table.
- `past_cap=<index>` at the end of the line says that index named more
  than `max_locks_per_txn` entries and was not written from; the line
  names what answered instead. `past_cap=union` says it of an `OR`'s branches
  together.
- `arm=plan`, and a third line `planned plan=<name>/<variant>`, where an
  administrator's plan chose; `plan_declined=1` where the plan's pin did
  not fit this statement and it ran as if unpinned.

`RETURNING` under `ANALYZE` is refused before anything is written. A byte
position in a refusal is counted from the statement's own first word, not
from `ANALYZE`, for a write as for a `SELECT`. `INSERT` cannot be wrapped,
nor can `SELECT ... FOR UPDATE`.

`examined=` counts every row a step filtered, including the rows a scan
rejected on their stored bytes before building them: a simple
`column <op> literal` condition is tested on the row as stored first, and
only a row that passes is decoded and checked in full. The rows returned,
their order, `examined=` and `sel=` are the same either way; the server's
`scan_kernel = off` turns the early test off, for comparison
(`docs/spec/parser-v2.md` §7).

**DB time.** When the statement runs inside a task of the session that asked,
`ANALYZE` ends with one more line, `DB time 4.21 ms = CPU 1.02 + commit.wal_flush
2.95 + ...`: the statement's CPU and every timed wait, each rounded to 10 us, the
total their sum (`docs/spec/wait-events.md` names the events). A statement run
with no such task prints no line rather than a false 0.

### WAYSTONE ON / WAYSTONE OFF (built 2026-10-21, CF-S1b)

**Waystone records and replays only for the query shapes you opt in.** For
an opted shape, the engine remembers where the last execution of each
instance (the shape with its literal values) found its rows by tuple key,
and the next execution reads those locations instead of descending the
tree. A wrong or missing trail costs time, never a result. A shape nobody
opted never records or writes. While nothing on the instance is opted it
pays one memory load per `SELECT`; once any shape is opted, a `SELECT` with
a tuple key lookup or probe also pays a hash miss, and a share of a
`sys.patterns` rescan after each catalog change.

```sql
WAYSTONE ON  SELECT o.id, l.qty FROM orders AS o JOIN lines AS l ON l.id = o.line_id WHERE o.region = 'EU'
WAYSTONE OFF SELECT o.id, l.qty FROM orders AS o JOIN lines AS l ON l.id = o.line_id WHERE o.region = 'EU'
WAYSTONE OFF 12345678901234567890
WAYSTONE OFF 0xab54a98ceb1f0ad2
```

- **By example.** `ON` takes a `SELECT`, parses and compiles it under your
  session's namespace, and **does not run it**. It records the statement's
  `fetch_id` - its shape with the select list left out and every literal
  replaced by a marker - and discards the text. So the example's literal
  values do not matter: `WHERE o.region = 'EU'` opts in every region, and
  `SELECT a ...` and `SELECT COUNT(*) ...` over the same `FROM ... WHERE`
  are one opt-in.
- **`OFF` takes the example or the number.** `OFF <select>` resolves the
  example's tables under your session's namespace, as `ON` does, and turns
  off the opt-in of exactly those tables (it accepts a `?`). An example
  whose tables no longer exist names no opt-in and answers ` unchanged` -
  dropping a table already ended its opt-ins. `OFF <fetch_id>` takes the
  number in decimal (as `SHOW PATTERNS` prints it) or as `0x` and 1 to 16
  hex digits (as `ANALYZE` prints it) and turns the shape off for **every**
  set of tables it was opted in over. `OFF` clears the rows of every
  fingerprint version and keeps them.
- **Admin only, autocommit only.** It is the admin role's. Inside `BEGIN`
  it is refused before anything is read, and the transaction is not
  affected.
- **Replies.** `OK WAYSTONE ON fetch_id=<n> waystone_recording=<on|off>
  waystone_replay=<on|off>` - the server's two Waystone keys, because an
  opt-in under an `off` key is accepted and does nothing until the key is
  on - and `OK WAYSTONE OFF fetch_id=<n>`. Either ends ` unchanged` when
  nothing was written: `ON` of a shape already opted, or `OFF` of a shape
  that was not.
- **Durable by the session's durability class** (`SET DURABILITY`, else the
  server's `durability`). Under `strict` and `group` the reply waits until
  the opt-in is on disk, `unchanged` included. Under `relaxed` it answers at
  once and the opt-in is durable within the relaxed interval, as a relaxed
  commit is; a crash inside it can lose the opt-in, which costs speed only.
  A refusal from the log after the change was made does not undo it: the
  change stands on every core until the next restart, and may be lost at
  it. A failure to start the sync is refused with text saying so; a sync
  that fails afterwards is refused as a failed commit is, with the log's
  own error, and the change is still in effect for the run.
- **The opt-in is the statement over its tables, not the text.** A
  `fetch_id` names no namespace and no table, so `ON` records, beside it,
  the tables the example resolved to under your session's namespace. The
  same text run under another `USE`, where the names mean other tables, is
  not opted - opt it in there too, and the two keep separate trails.
  `SHOW PATTERNS` shows each row's `namespace` and `relations`.
  **`DROP TABLE` ends the opt-ins over the table**: a table created again
  under the name starts not opted. A rename ends nothing, but the renamed
  table's statements are a new text - opt them in under the new name. A
  statement over more than 16 tables cannot be opted in.
- **Once durable, it survives a restart, a crash and a restore; the trails
  do not.** Every
  start discards every trail, so after a restart an opted instance records
  again on its second execution and replays from its third.
- **After a `kFingerprintVersion` change** (a new server build that changes
  how statements fingerprint), opt-ins made under the old version lapse:
  `SHOW PATTERNS` shows the row with `waystone` 0 and its old
  `fingerprint_version`, and at `log_level = info` the server logs `INFO
  [waystone] <n> opt-ins lapsed at fingerprint version <v>` at start. Issue
  `WAYSTONE ON` again.

**Refusals.** Each names the offending token's byte; nothing is written.

| Statement | Answer |
|---|---|
| a session below the admin role | `ERR permission: WAYSTONE needs admin; ...` |
| the WAL archive is failing and the WAL disk is low (`manual/server/backup-restore.md` §4) | `ResourceExhausted`, byte 0 |
| inside a transaction that already failed | that transaction's own refusal |
| inside `BEGIN` | `NotImplemented`, byte 0 |
| `WAYSTONE`, `WAYSTONE MAYBE ...`, or `ON`/`OFF` with nothing after | `InvalidArgument` at the word, or the end |
| `WAYSTONE ON 1234` | `InvalidArgument` at the number: `ON` takes an example only |
| `WAYSTONE OFF 0xZZ`, or a number past 64 bits | `InvalidArgument` at the number |
| `INSERT`, `UPDATE`, `DELETE` | `NotImplemented` at the word: only a `SELECT` records |
| `WITH ...` (`ON` and `OFF`) | `NotImplemented` at the word: Waystone records only a native step chain |
| `WAYSTONE ON` over a `SELECT` only the query layer answers (`SELECT` §"The query layer") | `NotImplemented`: Waystone records only a native step chain. `WAYSTONE OFF` over one gets the parser's own refusal, or, where the native grammar parses it, clears it by fingerprint |
| any other statement, `ANALYZE` included | `InvalidArgument` at the word |
| `WAYSTONE ON ... WHERE id = ?` | `NotImplemented` at the `?`: write the example with a literal |
| an example that does not parse or compile | the parser's or compiler's own refusal, at its byte |
| `WAYSTONE ON` over a statement calling a row-volatile function (none ships today; `DATE` and `NOW()` are not) | `Unsupported` at the call: such a statement never records |
| `WAYSTONE ON` over a `SELECT` with **no tuple key equality** - no `=` that compares a relation's tuple key with a literal, another relation's column or an outer row | `Unsupported` at `SELECT`: a trail replaces only a tuple key lookup or probe, never a search, so this shape can never use one |
| no buffer pool frame for the shape's directory | `ResourceExhausted`, byte 0 |

A shape that admits a tuple key lookup is accepted even when its current
plan has none (for example `WHERE id = -1`, which compiles to a scan): it
simply records nothing on the executions that scan.

**Finding candidates.** `ANALYZE <select>` prints `pattern_id=0x...
fetch_id=0x...` for any statement, opted or not; the second is what `OFF`
takes and what `SHOW PATTERNS` lists (in decimal). Once a shape is opted,
`ANALYZE` of a repeated instance prints `replays=<n>` on the steps a trail
served. The engine's own measurement (`bench/v3.3.0/results-cf-s0-premise-v3.3.0-97-g3d628df4.md`,
at `v3.3.0-97-g3d628df4`, one core) found:
- **replay pays on a scan-driven chain with many tuple-key probes** - a
  filtered scan whose every row probes another relation by tuple key (200
  probes per statement: +5.7 % throughput, 7.2 % less server CPU);
- **it pays nothing on point reads and short tuple-key joins**, where
  recording cost 2.7-3.9 % of server CPU per statement.

So opt in the statements whose `ANALYZE` shows a scan step followed by many
probe rows, and leave point reads alone.

**`SHOW PATTERNS`** (`SELECT * FROM sys.patterns`) lists every shape ever
opted, one row each: `oid`, `fetch_id` (decimal), `fingerprint_version`,
`stmt_class`, **`waystone`** (1 while opted, 0 after `OFF`, a lapse or a
`DROP TABLE` of a table it names), `use_count` and `last_seen` (always 0),
`waystone_root`/`dir_depth` (the shape's trail directory; NULL when it has
none, as under `waystone_recording = off`), and the tables the opt-in is
over: `namespace`, `relation_oids` and `relations`. `SHOW META`'s `waystone` section prints the
two keys and `waystone_opted`, how many shapes are opted now.

### GATHER, LOCK, PUBLISH, RESTORE, EXPORT, IMPORT, DELETE STATISTICS (built 2026-11-18, CY-S1b, CY-S4)

The join planner prices a relation's size from a sampled estimate the engine
keeps by itself. A **relation's statistics object** is the operator's own
count, which the planner reads in its place while it is published. The
engine makes none on its own, and changes one only in one case: under
`statistics_update = auto`, the default, a gathered one that has gone stale is replaced
by the engine's estimate (`origin` reads `engine`) when it gathers the table's columns. Lock
the table's statistics to keep yours. (A column's statistics are the next section's.)

```sql
GATHER STATISTICS ON loans;                 -- count every leaf; published at once
GATHER STATISTICS ON loans PENDING;         -- stored, not read by the planner yet
PUBLISH STATISTICS ON loans;                -- the pending version becomes the published one
DISCARD PENDING STATISTICS ON loans;
LOCK STATISTICS ON loans;                   -- no act replaces the published version ...
GATHER STATISTICS ON loans FORCE;           -- ... unless FORCE is written
UNLOCK STATISTICS ON loans;
RESTORE STATISTICS ON loans TO VERSION 3;   -- an earlier version, published again as a new one
DELETE STATISTICS ON loans;                 -- the planner goes back to its own estimate
EXPORT STATISTICS ON loans;                 -- one row: the document below
IMPORT STATISTICS ON loans_copy FROM 'KDS-STATISTICS 1 RELATION rows=120000 leaves=610';
```

- **Admin only, autocommit only.** Each statement is refused inside `BEGIN`
  (`NOT_IMPLEMENTED`): none is logged, so a `ROLLBACK` could not undo it. A
  `sys` relation is refused `UNSUPPORTED`.
- **With a column list or `ALL COLUMNS`** each statement is about columns, the
  next section's. `GROUP` and `SAMPLE` are refused `NOT_IMPLEMENTED`.
- **`GATHER`** reads every leaf of the relation's tree and counts the live
  rows and the leaves. It does not hold a snapshot, so the count is of a
  table that may change while it is read. It gives its core away every 16
  leaves and holds the table only one slice at a time, so a `DROP TABLE` or
  an `ALTER TABLE` waiting on the table runs between two slices. Answers
  `GATHERED STATISTICS relation=<t> version=<n> rows=<n> leaves=<n>
  state=published|pending`.
- **A lock** stops every statement that would change the published version -
  `GATHER` and `IMPORT` without `PENDING`, `PUBLISH`, `RESTORE`, `DELETE` -
  until `FORCE` is written. A pending `GATHER` is allowed. It covers the
  table's columns too, and stops the engine's own updates.
- **Versions only grow**, `DELETE STATISTICS` included. The last 8 replaced
  versions are kept for `RESTORE`; one the engine made is not.
- **The document** is one line: `KDS-STATISTICS 1 RELATION rows=<n>
  leaves=<n> origin=<o> version=<n> made_at=<us> relation=<ns.t>`. `IMPORT`
  needs `rows=`, takes `leaves=`, and refuses a field it does not know.
- **`sys.statistics`** shows, per table, the `published` and `pending`
  versions and the engine's own estimate as an `observed` row; `used = 1`
  marks the row the planner reads. **`sys.statistics_history`** lists the
  replaced versions.
- **Kept across a clean shutdown only.** After a crash or a restore every
  object is gone; export before, import after. `DROP TABLE` removes the
  table's objects.
- Under `join_order = fixed` (the default) a plan already captured does not
  change when statistics do; a shape captured after the publish is priced
  from them.

### GATHER STATISTICS of columns, CANCEL GATHER, SET STATISTICS_UPDATE (built 2026-12-30, PLAN-AE-002)

```sql
GATHER STATISTICS ON loans (status, branch_id);   -- QUEUED GATHER id=7 relation=loans columns=2
GATHER STATISTICS ON loans ALL COLUMNS;
CANCEL GATHER 7;                                  -- queued or running
SET STATISTICS_UPDATE = manual;                   -- or auto, the default
SELECT * FROM sys.statistics_gathers;             -- what is queued, running and finished
SELECT name, column, rows, distinct_values, common_values FROM sys.column_statistics;

GATHER STATISTICS ON loans (status) PENDING;      -- stored beside the published one
PUBLISH STATISTICS ON loans (status);
LOCK STATISTICS ON loans (status, branch_id);     -- the engine leaves them, and so does GATHER ...
GATHER STATISTICS ON loans (status) FORCE;        -- ... unless FORCE is written
UNLOCK STATISTICS ON loans ALL COLUMNS;
RESTORE STATISTICS ON loans (status) TO VERSION 3;
DELETE STATISTICS ON loans (status);
EXPORT STATISTICS ON loans (status);              -- one row: a KDS-STATISTICS 1 COLUMN document
IMPORT STATISTICS ON loans_copy (status) FROM 'KDS-STATISTICS 1 COLUMN type=varchar(16) rows=120000 distinct=3 rows_read=9000 common=DONE=8100,OPEN=700,LATE=200';
```

- **They choose the order of a join's relations and nothing else**: which rows a
  statement returns, and which index it uses for a relation, do not depend on them. Under
  `join_order = planned` the value written is priced; under `fixed`, the default, a
  captured order is priced for the column's average value and stays as captured.
  `ANALYZE` names what each relation's estimate came from on its `planned` line, `src=`: `stat` is
  a column statistic, `const` a constant, `prior` the tables' sizes, `bound` a
  transition's states, `obs` a count from an earlier run.
- **The statement answers at once** and the gather runs later, one page at a
  time, only while the instance is quiet. It may take long, or end
  `no_quiet_time` with nothing published after 10 minutes with no quiet
  moment. No statement waits for one.
- **It reads a sample**: 200 pages spread evenly over the table, or all of a smaller
  one. The counts of NULLs and of common values are the sample's; the rows and the distinct
  values are estimates for the table, the distinct count the less reliable.
- **Under `auto` nobody has to ask.** The engine gathers the columns an
  index or a foreign key names, and those gathered before, once and again after a tenth
  of the table's rows (at least 1000) were written, at most once in 10 minutes a table.
- **Admin only, autocommit only.** Up to 64 gathers may wait.
- **`PUBLISH`, `DISCARD PENDING`, `LOCK`, `UNLOCK`, `RESTORE`, `DELETE`, `EXPORT` and
  `IMPORT`** work as on a table, a version and a lock to each column. A list is
  done whole or refused; `ALL COLUMNS` passes by the columns with nothing to act on.
  `RESTORE` and `IMPORT` take one column, `EXPORT` one or `ALL COLUMNS`.
- **The engine replaces what a user gathered once it is stale**, and keeps the
  replaced version for `RESTORE`. It never replaces an imported or a locked one.
- **A column whose type is changed has no statistics** until it is gathered again.
- **The document** names the column's type, and `IMPORT` refuses another type's. In a
  value a space, `%`, `,` and `=` are written `%20`, `%25`, `%2c` and `%3d`. `sys.column_statistics`
  carries it as `document`, a row for each version by its `state`.
- **Kept across a clean shutdown only**, as a table's.
- Refused `NOT_IMPLEMENTED` where the server runs with
  `wal_drain_interval_us = 0`.

---

### WARM - a row's pages asked for ahead of its statement (IO-AE-001; an option, off by default)

```sql
WARM stock WHERE id = 42
WARM stock WHERE id IN (42, 97, 1310)        -- a list of keys, up to 128
WARM line WHERE order_no = 7 AND line_no = 3 -- an embedded primary key, whole
```

`WARM <relation> WHERE <keys>` asks the server to have the pages of these rows
in its buffer pool, **on a best effort**, and is answered `WARM` before any page is
read. The statement that uses the rows is sent after it, on any connection.

**It does nothing until the server's `warm_keys_per_second` is set above 0**
(`manual/server/server.md`; `0` by default): a `WARM` is then still checked and
answered, and every key of it is let go.

Verified in `HandleWarm` / `RunWarm`, `tests/warm_test.cpp`,
`tests/warm_rig_test.cpp` and the simulator's `--warm`; the contract is
`docs/spec/page.md` §12.3.

- **No answer depends on it.** It locks nothing, reads no row and writes nothing,
  and a later statement answers the same with it or without.
- **The reply says nothing of the outcome**: not whether the keys exist, not whether
  a page was read. A key may be let go at any time - the server's keys a second
  spent, the table being altered or dropped, more than 128 keys - and that is never an error. `SHOW META`'s `warm`
  block counts what was brought in, what was used and what was let go, by cause.
- **Keys only**: the tuple key with `=` or `IN`, or every column of a `BTREE`'s embedded
  primary key with `=`. Any other condition, a subquery, a view and a `HEAP` table are
  `NOT_IMPLEMENTED`. An index's entries, a value stored outside its row and a row's older
  versions are not warmed.
- **Who and where**: any user who may `SELECT`, in autocommit or in any transaction
  but a failed one; not in a template's body. Keys may be bound (`?`).

**When to use it, and what was measured.** On the development host, one NVMe drive, 4
cores, 900,000 rows of 1 GiB over a 128 MiB pool, `relaxed` durability, keys drawn at random so that nearly
every page came from the device (`bench/v3.7.11/`, `results-io-ae-001-s1-*` and `-s4-*`; the last two rows from `-s6-*`, its own shape):

| what was read | figure |
|---|---|
| a writer of 64 cold keys, asked 0.46 ms ahead: its p50 after one `WARM`, over its p50 after one `SELECT` of the same keys | 0.30, 0.34 and 0.34 in three rounds (1.2 to 1.6 ms against 4.0 to 4.7) |
| the same with 8.9 ms ahead | 0.89 to 1.03 in five rounds of six: **one `SELECT` sent early enough does as well** |
| page reads left on a core by that `WARM`, over those one `SELECT` leaves | 0.49, 0.59 and 0.68 |
| a writer's p50 at 1 and at 8 keys, back to back, asked ahead over not asked | 0.14 to 0.41 |
| the same asked by `SELECT`s over eight connections, 100 device reads ahead: the writer's p50, medians of three | 829 to 347 µs at 8 keys, 5,216 to 1,294 at 64 |
| and the point reads beside it, 8 keys back to back, their p50 | 2.0 and 5.3 ms against 0.7 |
| throughput, asked ahead over not asked, back to back | **no gain shown**: 0.80 to 21 at 8 keys and 0.88 to 3.1 at 1, a round under 1 at each |
| **point reads of other sessions on the writer's core, p50, asked ahead over not asked, 8 keys back to back** | **worse in every valid round: 1.1, 13 and 36 times** |
| the same with a `WARM` and a write of 8 keys 255 times a second | 0.97 and 2.5 in two valid rounds; 0.69 to 0.95 in six of a run whose drive was not rested |
| **what asks for keys nobody uses cost the others, at `warm_keys_per_second = 1000`**: the C02 order-entry load, one session sending 64 keys every 2 ms | throughput +0.07 % in the last and longest of three readings, no loss repeated across them; New-Order's p50 about 1 % worse |
| the same with no rate, before the setting was one | **-14 %, and -22 % on the C01 load**, which is why the rate has a ceiling |

**The figures but the last two were read before the setting existed, with nothing holding the rate.** The server
now lets through at most 1,000 keys a second for all sessions together (`warm_keys_per_second`'s
ceiling), less than the cell of 8 keys 255 times a second asked for and less than keys sent back to back
can: under the setting a part of their keys would be let go, so neither their gains nor their losses are to be
expected whole. They were not read again with it.

So: send it where the keys are known at least a device read (some 50 µs here) before the statement, and
more for a long list; where the table does not fit the pool; and not back to back beside sessions whose
point reads matter. Where a page is in the pool already, or in the operating
system's cache, there is little to gain. Measure it on the workload with `SHOW META`:
`warm_pages_used` near `warm_pages_read` says the asks were right.

## 5. Transactions

```
BEGIN [TRANSACTION | WORK] [ISOLATION LEVEL {READ COMMITTED | REPEATABLE READ}]
      [DURABILITY <class>] [READ ONLY | READ WRITE]
COMMIT [TRANSACTION | WORK]
ROLLBACK [TRANSACTION | WORK]   (ABORT is a synonym)
SET ISOLATION LEVEL <name>
```

Verified in `HandleBegin` / `HandleCommit` / `HandleRollback` /
`HandleSetIsolation`:

- `START` is accepted for `BEGIN`; `TRANSACTION` / `WORK` are noise words.
- Replies: `BEGIN trx_id=<n> isolation=<level> durability=<class>`,
  `COMMIT trx_id=<n>`, `ROLLBACK trx_id=<n>`, `SET isolation=<level>`,
  `SET durability=<class>`.
- **`SET DURABILITY {STRICT|GROUP|RELAXED}`** (also `D1`/`D2`/`D3`) binds
  this connection's *next* transaction, never the open one — a transaction
  that has already logged writes under D3's window cannot be given D1's
  promise retroactively, because the window it spent is spent.
  `BEGIN [TRANSACTION] [ISOLATION LEVEL <level>] [DURABILITY <class>]`
  overrides for one transaction, and the two clauses may be written in
  either order, each once (a clause written twice is refused). Three rungs: the server's configured class, then the
  session's, then the transaction's.
- **`RESET SESSION`** (verified in `HandleReset`; reply `RESET SESSION`)
  returns the connection to what a new one has: `SET ISOLATION LEVEL`,
  `USE`, `SET DURABILITY` and `SET PRIORITY` are undone together - the
  server's `isolation`, the `public` namespace, no durability class of the
  session's own, `NORMAL` - and over KWP every prepared statement and
  portal is dropped. It is what a connection pool sends before it lends a
  connection again, so that one borrower's `USE` or `SET DURABILITY
  RELAXED` is not the next borrower's. Refused inside a transaction, with
  nothing changed, the transaction included, which stays open - `COMMIT`
  or `ROLLBACK` first. `RESET` takes `SESSION` and
  nothing else: `RESET ALL` and `RESET <setting>` are refused with the byte
  of the word. Any role may run it. A KWP client that offered the
  `SESSION_DEFAULTS` capability is told in every `S_READY` whether the
  session stands at its defaults (`docs/spec/protocol.md` §3).
- **`SET PRIORITY {TRANSACTIONAL|NORMAL|ANALYTIC|BACKGROUND}`** (verified
  in `HandleSetPriority`; reply `SET priority=<level>`) declares the work
  this session does, `NORMAL` until it declares one, from its next
  statement - admitted inside a transaction, which stays on its core. Above
  one core, while any session is `ANALYTIC` or `BACKGROUND`, those two run
  on the batch cores (`max(1, cores / 4)`: core 0, then the
  highest-numbered) and the others on the rest, so a bulk load or a report
  that says so stays off the cores serving short transactions; with none
  declared, every core serves every session. An `ANALYTIC` scan yields its
  core every 16 pages instead of 64, and so does an `ANALYTIC` session's
  walked `UPDATE` or `DELETE`. `TRANSACTIONAL` needs the `admin`
  role and is placed like `NORMAL`; a level never limits access (an
  `ANALYTIC` session may write) and touches no buffer, log or lock order.
  `sys.meta` prints `batch_sessions`, `batch_cores` and each core's
  `load_c<k>_partition_moves_out`.
- Exactly two isolation levels: `READ COMMITTED` (default, read view per
  statement) and `REPEATABLE READ` (read view per transaction).
  `SERIALIZABLE` is refused as out of scope, not open, and `READ UNCOMMITTED`
  is refused as not supported - both by name, with their reasons. The precedence chain
  is config key → `SET ISOLATION LEVEL` (session, next transaction) →
  `BEGIN ISOLATION LEVEL` (this transaction).
- **`READ ONLY` / `READ WRITE`** (CS, verified in `HandleBegin` and
  `BeginReadOnly`) is one more order-free clause; unwritten it is
  `READ WRITE`, except on a `readonly` connection, whose `BEGIN` is
  `READ ONLY` and whose `BEGIN READ WRITE` is refused
  `ERR permission: BEGIN READ WRITE needs readwrite; this connection is readonly`.
  A `READ ONLY` transaction draws no id, logs nothing and waits for no
  sync at `COMMIT`; it replies `BEGIN trx_id=none isolation=<level>
  access=read only`, then `COMMIT trx_id=none` / `ROLLBACK trx_id=none`. A
  `DURABILITY` clause is accepted and binds nothing. Inside it, `SELECT`,
  `WITH`, `ANALYZE SELECT`, `WARM`, `SHOW`, `DESCRIBE`, `USE`, `SET`, `PING`, `SYNC`,
  `STOP`, `BACKUP STATUS` and transaction control run, and every other
  statement is refused `ERR READ_ONLY_TRANSACTION retryable=0 <verb> is not
  admitted in a READ ONLY transaction (byte <n>); ...` **without poisoning
  it**. **A `SELECT ... FOR UPDATE` is a write here** and is refused the
  same way, at the byte of `FOR`. Its snapshot holds one of the core's 256
  reader slots until it ends; the 257th holder is refused `OutOfSpace`.
- No nested transactions, no savepoints: a second `BEGIN` is an error.
  `SET ISOLATION LEVEL` inside an open transaction is an error.
- **A transaction commits or rolls back whole.** `SAVEPOINT`, `RELEASE`,
  `ROLLBACK TO ...`, `COMMIT AND CHAIN` and any other word after `COMMIT`,
  `ROLLBACK` or `ABORT` (beyond `TRANSACTION`/`WORK`) are refused
  `UNSUPPORTED` with the word's byte. A refused `ROLLBACK ...` inside a
  transaction rolls nothing back and leaves the transaction failed, so
  the work it meant to undo cannot be committed: only `ROLLBACK` ends it.
  A refused `COMMIT ...` commits nothing and leaves the transaction open.
- Write conflicts are first-updater-wins, and a writer meeting an
  undecided holder **waits for it** rather than being refused
  (`docs/spec/txn.md` §5):
  `ERR TXN_CONFLICT retryable=1 row id=<n> was written by transaction <n>`.
  An `UPDATE` or `DELETE` selects rows by the version its snapshot sees:
  a row another transaction has changed but not committed is waited for
  when the version this statement sees matches the `WHERE`, even if the
  uncommitted change does not match. Under `READ COMMITTED` a row whose
  newer committed version fails the `WHERE` is skipped. Under
  `REPEATABLE READ` that row is refused, because the statement's own
  state says it matches.
- A failed statement inside an explicit transaction **poisons the session**:
  only `ROLLBACK`/`ABORT`/`SYNC`/`STOP`/`PING` are admitted (a whitelist)
  until the client rolls back. An autocommit statement is its own
  transaction and unwinds fully. **The exception is a statement-owned DDL
  lock**: a `TXN_CONFLICT` refusing `CREATE ASSERTION`, `CREATE TRANSITION`
  or an `ALTER TABLE` rename its relation fails nothing; when the session's
  own transaction holds that relation, end the transaction, then re-issue.
  So does a `LOCK ADVISORY` refused before it asks for its key (below).
- Closing a connection with a transaction open rolls it back.
- **`CREATE TABLE`, `DROP TABLE` and `CREATE INDEX` are transactional**
  (2026-08-16): inside an explicit transaction they are rolled back by
  `ROLLBACK`. For `CREATE TABLE` and `CREATE INDEX`, nothing is visible
  to another session until it commits — by any route: `SELECT`,
  `INSERT`, `UPDATE`, `DELETE`, `DESCRIBE`, `SHOW TABLES` or
  `SHOW INDEXES`.
- **`DROP TABLE` rolls back, but is *not* isolated**: other sessions see
  it before it commits (see its own entry). Since 2026-09-09 it does wait
  for a statement already reading the relation, and for an open writer of
  it - a narrower promise than isolation, and its own entry says so.
- **`DROP INDEX` is transactional too** (2026-08-18): inside an explicit
  transaction it is rolled back, and it is isolated — index maintenance
  keeps writing entries for an index whose drop has not committed, so a
  `ROLLBACK` leaves the index whole. Since AT-S5e a `DROP INDEX` or a
  `CREATE INDEX` that does not build online holds the relation while it is undecided, so a write to
  it from any core waits for the DDL to commit or roll back and then runs
  against the index list it left. It was refused inside a transaction
  between 2026-08-16 and 2026-08-18, for the wrong result that fix
  closes. Two limits on all of the above, both deliberate:
  - **Not crash-durable.** Catalog writes are still unlogged and the
    catalog is not recovered, so a committed `CREATE TABLE` survives a
    crash only if its page reached the device. "Transactional" here means
    atomic and isolated, not durable.
  - **A second transaction cannot create the same name** while the first
    is open: it is refused with `EXISTS`, even though it cannot see the
    relation. The refusal is deliberate — the alternative is two
    relations claiming one name — and it can be spurious if the first
    transaction rolls back.
- `ALTER TABLE ... ADD COLUMN` and `DROP COLUMN` are transactional too
  (above). Other DDL (`ALTER TABLE`'s renames, cabins, patterns,
  assertions) is **not** transactional and is not rolled back.

### LOCK ADVISORY - a lock on a key the application names (TXN-AC-001, v3.7)

```sql
BEGIN
LOCK ADVISORY 1001, 42                      -- exclusive; waits the default bound
-- LOCK ADVISORY 1001, 42 SHARED
-- LOCK ADVISORY 1001, 42 WAIT 3000 MS      -- waits 3 s at most
-- LOCK ADVISORY 1001, 42 IF AVAILABLE      -- does not wait for the key; answers busy
...
COMMIT
```

`LOCK ADVISORY <class>, <id> [SHARED | EXCLUSIVE] [WAIT <n> MS | IF AVAILABLE]`

Verified in `HandleAdvisoryLock` / `AwaitAdvisoryLock`,
`tests/advisory_lock_test.cpp` and `tests/advisory_lock_rig_test.cpp`; the
contract is `docs/spec/txn.md` §5a, and what an application owes for the lock to
mean anything is `manual/client/client.md` §5.

**The key names no row, and nothing stored is protected by it**: a write made
without the lock is not refused. The engine promises that two transactions never
hold one key at once unless both hold it `SHARED`, and that the statement after a
grant sees what every earlier holder of the key committed.

- **The key** is a class (`int32`, the kind of work) and an id (`int64`, the thing
  locked), each an integer literal with its sign or a bound `?`. Two keys are one
  lock only if both numbers are equal. **Keys belong to the instance, not to a
  namespace**: applications that share a server divide the classes between them.
- **It is held until the transaction ends** - `COMMIT`, `ROLLBACK`, the
  connection's close, or the server's rollback at `txn_lifetime_ceiling_ms`. There
  is no unlock, and a failed transaction keeps its locks until its `ROLLBACK`.
  Asking again for a key the transaction already covers is granted and changes
  nothing. A `SHARED` holder may ask for `EXCLUSIVE`; two that both do are a
  deadlock, and one is refused.
- **What it answers**: `LOCK ADVISORY`, one row affected, once granted. **`IF
  AVAILABLE` on a key another transaction holds answers `LOCK ADVISORY BUSY`,
  zero rows affected: a success, not an error, and the lock is not held.** The
  transaction goes on.
- **How long it waits**: `WAIT <n> MS`, from 1 to `txn_lifetime_ceiling_ms`
  (60,000 by default), else the server's `advisory_lock_wait_ms` (1,000 by
  default). The unit is written. A key asked for by more sessions than the bound
  has room for, or held `SHARED` without a break, leaves some asks refused time after time: `manual/client/client.md`
  §5. The bound reached, or a deadlock, is
  `TXN_CONFLICT retryable=1`; a cancel is `CANCELLED`; the transaction's
  `max_locks_per_txn` (65,536 locks of every kind) reached is
  `RESOURCE_EXHAUSTED`. Each **fails the transaction**.
- **Where**: inside a `READ WRITE` transaction, by the `readwrite` role. In
  autocommit it is `NOT_IMPLEMENTED`, in a `READ ONLY` transaction
  `READ_ONLY_TRANSACTION`, and a template's body does not take it. These refusals,
  and a malformed statement's, leave the transaction as it was.
- **Under `REPEATABLE READ` it comes before the transaction's first read or
  write.** The grant takes the transaction's view again, so that it is not older
  than the lock; once a statement has used the view, a new key, or `EXCLUSIVE`
  on a key held `SHARED`, is refused `InvalidArgument`, the transaction
  unchanged. That grant, `IF AVAILABLE`'s too, can wait for commits in progress,
  which `WAIT` does not bound.
- It writes nothing, and no restart keeps one. `sys.advisory_locks` shows who
  holds a key now, and `sys.lock_waits` the waits that ended (§6).

### Write skew: what both levels admit, and what closes it today

**Neither level is serializable.** `REPEATABLE READ` is a snapshot with
first-updater-wins: two transactions that write the *same* row do not both
commit, but two that each read a condition and then write *different* rows
do, and the condition both checked can be false afterwards. `READ
COMMITTED` admits the same. No statement is refused and nothing is
reported. Four shapes of it, each shape run on the engine at both levels
(`tests/write_skew_census_test.cpp`; work order EK,
`instructions/v3.6.0/workorder-ek-write-skew-outside-named-units.md` §7):

| Shape | Example | What closes it today |
|---|---|---|
| A lower bound on a group | "At least one doctor of the ward stays on call": two transactions each see two on call and each take a different one off. Both commit; nobody is on call | Where the group's size is fixed, declare the complement as an upper bound: `CREATE ASSERTION ward_off_cap ON oncall GROUP BY (ward) CHECK SUM(off) <= 1`. The second departure is refused `ASSERTION_VIOLATION` at its statement. **Its limit**: the one literal bound applies to every group, so a ward of three is held to the bound written for a ward of two. Otherwise, the recipe of the next row |
| A condition over two relations, or over a filtered group | Two accounts in two relations must sum to no less than zero: each transaction reads both and debits a different one. Both commit; the sum is negative | Both transactions read one row they both depend on with `FOR UPDATE` before they check - the same row, whichever they then write. The second waits for the first's decide |
| A check on absence | "No booking overlaps mine, so insert one": both see none, both insert. Both commit; the bookings overlap | **`FOR UPDATE` over the predicate does not close it**: the clause claims the rows it returns, and it returned none. Three things do: a unique index, where the condition is an equality on its columns (`docs/spec/index.md` §10.2; not run by the census); a window on the tuple key (`WHERE id BETWEEN a AND b FOR UPDATE` claims every key of the window, present or absent); or a row that stands for the condition - the room's row - read `FOR UPDATE` by both, as in the row above |
| A row read and not written | Each transaction reads the other's row and writes its own | The read asks `FOR UPDATE`: the other transaction's write of that row waits, and where the two would wait for each other one is refused naming the deadlock. **Its cost**: `FOR UPDATE` is the only strength, so two transactions that only read the row also wait for each other; `FOR SHARE` is refused by name |

**An advisory lock closes all four, at both levels**, where every transaction
that reads the condition to decide a write, or writes a row the condition
depends on, first takes the same key `EXCLUSIVE` (`LOCK ADVISORY`, above; not
run by the census). `SHARED` does not close them: two sharers run side by side.
A path that does not take the key is not held by it.

A statement that waits for a row runs on at the holder's decide; at
`REPEATABLE READ` it is then refused if the holder wrote the row it waited
for (first-updater-wins). The transaction that would close a wait cycle is
refused `TXN_CONFLICT` naming the deadlock, and a row wait that reaches the lock
family's 1 s fault net is refused `TXN_CONFLICT` as a stuck holder, not a
busy row (`docs/spec/txn.md` §5); each is retryable.

**Not available**: `ISOLATION LEVEL SERIALIZABLE` (refused, above); a
lower bound on an assertion (`CHECK COUNT(*) >= n` is refused); an
assertion over two relations or with a `WHERE`; `FOR SHARE`; a lock on a
range of a secondary index. A declared invariant - an assertion, a unique
index, a foreign key, a Transition - is enforced on every write whoever
wrote the transaction; every recipe in the table that uses `FOR UPDATE`
holds only if **every** writer of the rows involved follows it.

**Durability class.** Three classes exist — `strict` (D1, fsync per commit),
`group` (D2, default), `relaxed` (D3) — but the class is set by the
`durability` **config key**, instance-wide. The per-transaction durability
field is a KWP/1 protocol feature (`docs/spec/protocol.md`), and KWP is not
wired: **no SQL or text-protocol spelling selects a durability class per
transaction today.** Specified, not built.

---

## 6. Introspection (verified — the complete list)

**Everything the engine reports about itself is a `sys` view, read with
`SELECT`** (`docs/spec/sys-views.md`) - all but `ANALYZE`'s plan and
`BACKUP STATUS`'s line. A `SHOW` and `DESCRIBE` are only
shorter spellings: each is rewritten into one `SELECT` over one view and
answers exactly what that `SELECT` answers - the same rows, columns and
values, and the same refusal at the same byte. A view answers as an
ordinary table: typed columns over KWP, a header line and rows on the
newline protocol.

| Spelling | The `SELECT` it stands for |
|---|---|
| `SHOW META` | `SELECT * FROM sys.meta` - one row per field, `(section, field, value)`, every value text: superblock and configuration, the WAL's counters, what the last mount's recovery did (with `catalog_recovered=1`: DDL is logged and recovered), the contention census, the statistics stores' counts, and the `waystone` section (`waystone_recording`, `waystone_replay`, `waystone_opted`). The fields are the session's core's (`docs/spec/client-manual.md` describes the recycling, segment-roll and contention blocks) |
| `SHOW TABLES` | `SELECT * FROM sys.tables` |
| `SHOW NAMESPACES` | `SELECT * FROM sys.namespaces`, `sys` and `public` first, in their SQL spellings |
| `SHOW PAGE <id>` / `SHOW PAGE <id> VALUES` | `sys.page_slots WHERE page_id = <id>`: a header row, then one row per slot (an internal node: its leftmost child, then one row per entry); `VALUES` adds `value`, each payload in hex |
| `SHOW PATTERNS` | `SELECT * FROM sys.patterns`: one row per shape ever opted in with `WAYSTONE ON`, with a `waystone` column (1 while opted, 0 after `OFF` or a fingerprint-version lapse) |
| `SHOW ACCESS` | `SELECT * FROM sys.access_stats`, one row per access shape |
| `SHOW BUDGET` | `sys.relation_stats`' `oid`, `namespace`, `name` and its budget columns: `next_id`, `ids_issued`, `ids_remaining`, `budget_used_ppm`, `budget_warning`, `budget_exhausted` |
| `SHOW CABINS` | `SELECT * FROM sys.cabins` |
| `SHOW INDEXES` | `SELECT * FROM sys.indexes`, with a `unique` column (1 or 0) |
| `SHOW FKEYS` | `SELECT * FROM sys.fkeys` |
| `SHOW ASSERTIONS` | `SELECT * FROM sys.assertions`, with `enforcing` and the live counters |
| `SHOW TRANSITIONS` | `SELECT * FROM sys.transitions`, the declaration verbatim |
| `SHOW VIEWS` | `SELECT * FROM sys.views`: each view's `namespace`, `name`, `absorbable`, `columns`, `reads` (the oids it reads) and `source_text` |
| `SHOW CABIN_OPTIMIZER` | `SELECT * FROM sys.cabin_optimizer`; refused where the instance runs no controller |
| `DESCRIBE <t>` (`DESC`) | `SELECT * FROM sys.columns WHERE rel_name = '<t>'`; an unknown name is refused, never answered with no rows; a view's columns are named as the view names them and typed as its body returns them |
| `PING` | `PONG` |
| `SYNC` | forces log + store durability: `OK synced` |
| `STOP` | answers `OK bye` and shuts the whole server down; admin's, and over KWP an ordinary statement (`docs/spec/client-manual.md`) |

**Six statistics reports have no `SHOW` spelling** - read them with
`SELECT` (nor do `sys.types` and `sys.objects`):

- `sys.statement_stats`: what each statement shape costs, one row per
  `(fetch_id, kind)` and per **binding** - a `SELECT`, an `INSERT`, an
  `UPDATE` and a `DELETE` each have a shape, every other kind is one row.
  A `fetch_id` is the statement's text, so the same text run under two
  namespaces (`USE`), or over a table dropped and created again, is two
  statements and two rows: `relations` names the relations the statement
  resolved to (`relation_oids` their oids, the columns to group and join
  by) and `namespace` the namespace its unqualified names meant; `binding`
  is `bound`, `none` (it resolved no relation - a refusal before that, for
  one) or `over` (more than 16 relations, not told apart). `calls`, `refused`,
  `total_us`, `max_us`, `first_seen`, `last_seen`, where its join order
  came from, and the first statement seen; and what the shape cost:
  `conflicts` (the calls refused `TXN_CONFLICT`), `rows` (answered or
  affected), `rows_examined`, `pages` and `cap_declined` (what a `SELECT`'s own step chain,
  or a write's or a locking read's row walk, read), `compile_us`, and - over `timed_calls`, the calls a connection
  ran - `cpu_us`, the wait time by class (`sched_us`, `commit_us`, `io_us`,
  `net_us`, `app_us`, `other_us`), `page_reads` (the statement's own
  blocking reads), `log_bytes` and `log_records`. **A column that could not
  be counted for a shape is NULL, not 0**: an `INSERT` has no
  `rows_examined` or `pages`.
- `sys.statement_histogram`: a shape's latency distribution, one row per
  `sys.statement_stats` row (`fetch_id`, `kind`, `binding`, `namespace`,
  `relation_oids`) and non-empty bucket - bucket k counts the calls that
  took `[2^k, 2^(k+1))` microseconds; a shape's counts sum to its `calls`.
- `sys.refusal_stats`: how statements were refused - one row per core and
  error code (`TXN_CONFLICT`, `ALREADY_EXISTS`, ...), its `count` and
  `last_seen`.
- `sys.txn_histogram`: how long explicit transactions live, `BEGIN` to
  their end - one row per core, `access` (`read write` or `read only`) and
  non-empty bucket, in the same buckets. An autocommit statement is not a
  row here; it is in `sys.statement_histogram`.
- `sys.commit_wait_spans` and `sys.commit_wait_span_histogram`: where a
  commit's wait for its log record went. A `group` commit (and a `strict`
  one above one core) waits until its record is durable - as a `COMMIT`
  that wrote nothing waits for what it read, and a `WAYSTONE ON`/`OFF` for
  its record; these views cut
  that wait into five spans per core - `w1_drain` (until the core turns to
  the log), `w2_flush` (until the record is written to the device),
  `w3_sync_wait` (until the device sync that covers it starts), `w4_sync`
  (that sync) and `w5_resume` (until the statement runs again) - each with
  its `count`, `total_us` and `max_us`, and in the histogram view one row
  per non-empty bucket, in the same buckets. `commits` is the commits the
  spans are over and `releasing_syncs` the device syncs that released
  them. The rows `device_write` and `device_sync`, under a NULL `core`,
  are every write and every sync of the log, whoever waited; `data_sync`
  is every sync of the data file, and `device_sync_beside_data` the log's
  syncs that began while one was running or within 16.384 ms after one
  ended. In the histogram view `bytes` is the log's bytes the bucket's
  writes wrote or its syncs newly covered, NULL on every other row. A long
  `w4_sync` is the device; the other four are the engine and the host.
- `sys.run_queue_waits` and `sys.run_queue_histogram`: what the
  `sched.run_queue` wait was, per core. `submitted` is a statement's wait
  from its arrival on the core to its first turn, `yielded` a long
  statement's wait between two of its turns; the two add up to
  `sched.run_queue`. `resumed` is a statement's wait for its turn after
  what it waited for (a commit's sync, a row lock) was done, counted from
  the start of the turn round that ran it - a part of that other wait, not
  of `sched.run_queue`. `poll.foreground`, `poll.maintenance` and
  `poll.system` are how long each turn of each kind of work took. Each row
  has `count`, `total_us` and `max_us`; the histogram view has one row per
  non-empty bucket, in `sys.wait_histogram`'s buckets.
- `sys.relation_stats`' activity columns: `inserts`, `updates`, `deletes`,
  `purged` - the rows each relation's write statements reported since the
  instance started (a statement counts when it answers, so rows a
  transaction later rolls back stay counted), `purged` being the deleted
  rows the engine retired on a `BTREE` - with `key_rebinds`, the
  rows inserted at a deleted row's key on a `BTREE`, and `rebind_spills`,
  the long values of those deleted rows, released as a superseded value is -
  and its lock columns:
  `lock_waits`, `lock_wait_us`, `lock_deadlocks`, `lock_fault_nets`, the
  lock waits on the relation since the instance started, which keep
  counting after `sys.lock_waits` has overwritten the rows.
- `sys.relation_stats`' space columns: `est_delete_marked`, an estimate
  of the rows a `DELETE` marked and nothing has retired yet - sampled, ten
  seconds old or more (the more relations the engine samples, the older),
  and NULL for a relation no join has made the engine sample;
  and `leaf_divisions` and `leaf_compactions`, how often the relation's
  leaves divided or were compacted in place since the server process
  started. A
  table loaded in rising key order grows by appending leaves and reads 0
  divisions; keys arriving inside full leaves divide them. `sys.indexes`
  has `leaf_divisions` too.
- `sys.indexes`' usage columns: `probes` and `ranges` (the times an
  equality or a range read walked the index), `entries_scanned`,
  `rows_resolved` and `last_used` (NULL while no read has used it). An
  index that stays at 0 is one no `SELECT` has read through - though a
  unique index is still checked by every write, and a foreign key's checks
  and a write's own maintenance are not counted either. `REINDEX` starts an
  index's counts again.
- `sys.lock_waits`: one row per lock wait, with what waited on what, for
  how long, and how it ended (`granted`, `deadlock`, `fault_net`,
  `cancelled`, `timeout`).
- `sys.advisory_locks`: one row per holder of an advisory key, now - `class`,
  `id`, `mode`, `holder_trx`, and how many statements wait on the key.
- `sys.checkpoints`: one row per checkpoint run - `duration_us`, `steps`,
  `pages_flushed`, the waits on the log and on the data file, `resumed`,
  `outcome` (`completed`, `failed`), and what the instance's log did over
  the run's length: the log syncs begun beside a data-file sync
  (`log_syncs_beside_data`, `log_sync_beside_data_us`) and every core's
  commits with the time they waited on a log sync (`commits`,
  `commit_sync_us`), then the time the run parked to spread its writes
  (`pace_wait_us`).
- `sys.volume_census`: what the startup count found, where the server was
  started with `volume_census_at_mount = on` (`manual/server/server.md`):
  a first row `allocated` with the data file's allocated pages, then one
  row per `page_class` and `owner_oid` of the pages allocated and reached
  by nothing, with `pages` and `complete` (0: a structure could not be
  walked, and the count proves nothing). Empty where the key is off; the
  one `allocated` row where nothing is unreached. It is the count taken at
  startup, not at the read.

All of these but `sys.advisory_locks`, which is read live, and
`sys.volume_census` are kept in memory: a restart or a restore empties them. Each is
bounded per core, and the rows it gives up are counted in `sys.meta`
(`statement_stats_dropped`, `relation_stats_dropped`, `index_stats_dropped`,
`leaf_stats_dropped`, `lock_waits_*`,
`checkpoints_*`). **Recording never makes a statement wait**: where a view
is being read at the instant a statement would record into it, that one
record is skipped and counted instead (`statement_stats_busy`,
`lock_waits_busy`, `checkpoints_busy`, and `ash_busy` for `sys.ash`); `sys.refusal_stats` is bounded by the error codes,
`sys.txn_histogram` by its buckets, and neither gives up any.

**How transactions ended, and what holds the read horizon**, are fields of
`sys.meta`'s `txn` section:

- Six counts of the answering core's read-write transactions since the
  instance started: `commits`; `rollbacks` (your `ROLLBACK`);
  `ceiling_rollbacks` (rolled back at `txn_lifetime_ceiling_ms`);
  `close_rollbacks` (the connection went away); `aborts` (the engine rolled
  it back because a statement or a commit failed); and `wait_aborts` (an
  autocommit write that had written nothing gave its transaction up to wait
  for a lock or to run again - one statement can make several, and it is
  not a failure). A `READ ONLY` transaction is in none of them.
- `read_horizon_lsn`, `read_horizon_core` and `read_horizon_age_us`: the
  oldest snapshot any open read view holds on the instance, the core it is
  held on, and how long ago that view was taken. An old horizon is what
  keeps deleted rows and the undo log from being reclaimed. The statement that reads
  them holds a view of its own while it runs, so with nothing older open
  you read your own: your core, and an age near 0.

To find the session holding the horizon, read `sys.session_state`:
`txn_age_us` is how long its explicit transaction has been open and
`view_age_us` how old the read view it holds is - NULL when it holds none.
Under READ COMMITTED a transaction takes a new view at each statement, so
an idle one holds its last statement's; under REPEATABLE READ it holds the
view its `BEGIN` took, or the one its last `LOCK ADVISORY` grant took.

`SELECT ... FROM sys.<view>` admits a projection, `*`, a qualified column,
`WHERE column op literal` and `column BETWEEN literal AND literal`,
`ORDER BY` and `LIMIT`/`OFFSET`. A view is not
aggregatable (AG12) and not joinable, and a subquery predicate, `OR`/
`IN`/`LIKE`, a `NOT` that does not come to plain comparisons (`NOT (name !=
't')` does), a function call and a column-to-column comparison over one are
refused. Each column is typed (`uint64`, `varchar`, `timestamp`, or `int64`
for `sys.lock_waits`' `key` and `advisory_class` and `sys.advisory_locks`'
`class` and `id`), and a `WHERE` literal must
fit it: `name = 5`, `oid = 'x'`, and against a `uint64` a negative integer and
one past 2^64 - 1 are refused with the literal's byte, before any row is
read. A `uint64` compares unsigned. NULL is a value a row does not have - an
unreadable index's height, a counter where nothing runs - never a 0.

**The schema-object views read under your transaction's view**:
`sys.tables`, `sys.objects`, `sys.columns`, `sys.namespaces`,
`sys.indexes` and `sys.fkeys` (so `SHOW TABLES`, `SHOW NAMESPACES`,
`SHOW INDEXES`, `SHOW FKEYS` and `DESCRIBE`) do not show a relation another
transaction created and has not committed. The others report engine state
and show what the instance holds.

**A view that names a relation names its namespace beside it**, because a
relation's name is unique only within its namespace: `namespace` next to the
relation's name in `sys.tables`, `sys.objects`, `sys.columns` (so
`DESCRIBE`), `sys.indexes`, `sys.access_stats`, `sys.relation_stats`,
`sys.cabins`, `sys.assertions`, `sys.transitions` and
`sys.cabin_optimizer`, `child_namespace` / `parent_namespace` in
`sys.fkeys`, and `references_namespace` beside `sys.columns.references`.
Each is the SQL spelling (`sys`, `public`, or the name a `CREATE NAMESPACE`
gave), and NULL where the relation's name is. A view read by a relation
name (`sys.columns`' `rel_name`) takes a bare name's namespace from a
`namespace = '<name>'` condition when there is one, else from the session:
`WHERE namespace = 'ledger' AND rel_name = 't'` is `ledger.t`.

An unknown `SHOW` target is refused at its byte. `SHOW TRACES`,
`SHOW TRACE` and `TRACE ON` no longer exist.

There is also a legacy non-SQL form: `CREATE TABLE <name>` with **no column
list** routes to a pre-SQL handler (the dispatcher routes on the presence
of `(`). It answers `EXISTS oid=<n>` if the name is taken; otherwise the
catalog refuses the empty schema — `ERR relation has no columns; the first
column is the mandatory Keystone tuple key` — so the form can no longer
create anything.

---

## 7. What KDS refuses, and why

Every refusal below is deliberate — understood and declined, with the byte
position of the offending token, not a syntax error. `InvalidArgument` means
"simply wrong"; "understood and declined" is **two** codes since 2026-08-31,
and a client reads which one to learn whether waiting for a newer server is
worth anything:

- **`ERR NOT_IMPLEMENTED retryable=0 …`** — the design admits this form and
  this release has not built it. Feature-detect and try again against a later
  server. Most of this section is this one: CTEs, a write through a view,
  `CREATE OR REPLACE VIEW`, a materialized view,
  and `ALTER TABLE`'s row-rewriting forms (a type change or an `ADD` with no free slot).
- **`ERR UNSUPPORTED retryable=0 …`** — this engine's architecture cannot
  admit the form, so no later server answers it and the statement must be
  rewritten: updating `keyidentity`, a `float` column, comparing decimals of different
  width or scale, one relation named twice in a `FROM` list without distinct
  aliases, a `$name` parameter on this protocol.

Neither is retryable, and the message and its byte position are the same as
they were before the split.

- **`FOR UPDATE` is the one locking clause, on one shape.** `FOR SHARE`,
  `FOR KEY SHARE`, `FOR NO KEY UPDATE`, `OF`, `NOWAIT`, `SKIP LOCKED`, and the
  clause over a join, an aggregate, `ORDER BY`, `LIMIT`, `OFFSET`, a
  query-layer form or inside a subquery are `NOT_IMPLEMENTED`, each by
  name; over a `sys` view it is `UNSUPPORTED` (§4, "FOR UPDATE"). *`FOR
  SHARE` is refused rather than served by a weaker lock: the engine's
  shared row lock admits another writer's claim, so the spelling would be
  accepted and something else enforced.*
- **No CTEs.** `WITH` is answered by name at the statement head: a CTE is
  table-position nesting, and the inner result would have to become a
  relation with a schema. *"common table expressions (WITH) are not
  supported; subqueries are allowed in predicate position only."*
- **Derived tables are the query layer's.** The native grammar refuses
  `FROM (SELECT ...)` at the relation reference: materializing an inner
  result breaks tuple-key-direct probing into the next step. Since BU-S7 the
  query layer answers it over the rows it holds, never as a step.
- **No window functions.** `OVER`, `FILTER`, `WINDOW` and `QUALIFY` are
  refused with their position; a window call in the select list answers
  the native parse's error (`expected 'FROM', got 'OVER'`). Value expressions stand in the
  select list, in `WHERE` and in `ORDER BY` since BU-S4 (the query layer,
  §4); an expression in `WHERE` filters rows a walk found and never becomes
  a key, an index range or a Cabin probe, as a function comparison never
  has. `DATE(timestamp)` and `NOW()` in a plain `WHERE` comparison remain
  the native forms they were.
- **Outer joins are the query layer's.** `LEFT`/`RIGHT`/`FULL`/`OUTER`
  stay reserved and refused by the native grammar; since BU-S6 the query
  layer answers them (above), as it does a cross, comma or `USING` join and
  an `ON` beyond one column equality.
- **The join rule.** On the native path KDS supports inner equi-join chains,
  in the order the join planner chooses (`join_order`, above), probing by
  tuple key where the ON allows it and building a statement-local map of the
  inner side where it does not. There is no merge join. The planner reads no
  statistic, so a statement's plan changes only when the catalog does - which
  is what lets `pattern_id` name a plan and Waystone trust it. Decorrelation
  rewrites are forbidden, not merely unimplemented.

  Since 2026-08-20 one join *does* hash, and the distinction is worth
  stating precisely because the sentence above used to deny it outright.
  When a join's inner side has no index, no Cabin, and no filter of its
  own that already narrows it - or has a Cabin, for the values the Cabin
  has not seen yet - the executor builds an in-memory map of
  the inner rows the statement's own filters admit — **once per
  statement**, on the first outer row's read — and every later outer row
  looks its key up instead of reading again. That is a hash build in
  mechanism. It is **not** a plan choice: which relation drives, which
  joins what, and the order rows come back in are all exactly what they
  were, the map is discarded when the statement ends, and nothing is
  declared, persisted or reused. `ANALYZE` marks the step `build` and
  reports `inner_built`, and `join_build_max_rows = 0` turns it off
  without changing a single reply. What stays forbidden is what the rule
  was always about: no algorithm gets *chosen*, and no statement is
  rewritten.
- **`HAVING` and `ORDER BY` over aggregated output are answered off the
  step chain.** Since BU-S5 both run on the query layer, over the groups
  it holds; the native fold still emits groups in first-seen order and
  never sorts them.
- **No cross-dialect shims.** No `SERIAL`, no `AUTO_INCREMENT` (every tuple key is
  already both when the `INSERT` omits it, and deliberately neither when the
  `INSERT` names it), no `IF NOT EXISTS`, no `public.` schema
  qualifier, no
  bare-alias `FROM t a`, no quote-escaping in string literals. Each would be
  a second spelling of something that already has one, and every spelling
  must fingerprint identically forever.
- **No `CREATE INDEX`-by-another-name.** There is exactly one index DDL and
  it is honest about its class: an index is "a Cabin that observed
  everything", append-only, verified at read. `CREATE UNIQUE INDEX` adds
  a write check to the same index.
- **No file shrinking, and no data-moving `ALTER`.** A dropped relation's
  pages are reclaimed and reused (DT1), but the file never shrinks and no
  `VACUUM` moves live rows. `ALTER TABLE` renames, and adds, drops or
  converts a column in place; it never changes a row's size or place (AL1,
  AL12), and neither does `PURGE DROPPED COLUMNS`. The
  RESTRICT predicates (assertions, referencing fkeys) now have their
  callers in both.
- **No `SELECT *` across a join**, no duplicate FROM bindings, no
  aggregates in subqueries, no subquery nesting past depth 4 — each refused
  with the exact byte.

---

## 8. Error surfaces

Reply shape (verified, `server::ErrorReply` — a compatibility surface, not a
diagnostic): `ERR <TOKEN> retryable=<b> <message>` for the eight codes a client
library switches on, `ERR <message>` for everything else. The eight are
`TXN_CONFLICT`, `FK_VIOLATION`, `ASSERTION_VIOLATION`, `UNKNOWN_OUTCOME`,
`TRANSITION_VIOLATION` (since BV, 2026-10-14), `READ_ONLY_TRANSACTION` (since CS, 2026-11-15), `CHECK_VIOLATION` (since GB, 2026-12-02; a templated transaction's `CHECK`), and — since 2026-08-31 —
`UNSUPPORTED` and `NOT_IMPLEMENTED`, which every refusal
in §7 below now carries and which both used to reach a client as a bare
`ERR <message>`.

| Situation | Exact surface |
|---|---|
| Write conflict (first-updater-wins), FK check meets in-flight writer, CREATE ASSERTION on unsettled relation, a name (table, namespace, index) held by another transaction's uncommitted DROP, an `ALTER TABLE` rename whose relation another holder kept, silent, for 1 s or the session's own transaction holds (not exclusively) | `ERR TXN_CONFLICT retryable=1 row id=<n> was written by transaction <n>` (message varies; the token and `retryable=1` do not) |
| FK violation (missing parent on INSERT/UPDATE; live child on parent DELETE) | `ERR FK_VIOLATION retryable=0 <message>` |
| Assertion ceiling exceeded | `ERR ASSERTION_VIOLATION retryable=0 <message naming the group and the enforced ceiling>` (`CHECK COUNT(*) < 5` refuses at 5 saying "would exceed bound 4") |
| A Transition broken: an INSERT outside `ON INSERT`, an UPDATE along no declared edge, a DELETE outside `ON DELETE FROM` | `ERR TRANSITION_VIOLATION retryable=0 transition '<name>' on column '<c>': <what>, row id <n> (byte <b>)` |
| A templated transaction's `CHECK` false or unknown | `ERR CHECK_VIOLATION retryable=0 CHECK (<predicate>) does not hold (byte <b> of the template's source); template '<name>' statement <n> (at byte <b> of its source); the call is rolled back` |
| Statement in a poisoned transaction | `ERR current transaction is aborted; commands are ignored until ROLLBACK` |
| A write (`INSERT`, `UPDATE`, `DELETE`, `PURGE`, any DDL, `WAYSTONE`, ...) inside `BEGIN READ ONLY` | `ERR READ_ONLY_TRANSACTION retryable=0 <verb> is not admitted in a READ ONLY transaction (byte <n>); the transaction is unchanged - ...`; the transaction stays open and usable |
| `SELECT ... FOR UPDATE` outside a transaction | `ERR NOT_IMPLEMENTED retryable=0 SELECT ... FOR UPDATE outside a transaction is not supported (byte <n of FOR>): ...; BEGIN first` |
| `SELECT ... FOR UPDATE` of a row whose newest version the statement's snapshot does not see | `ERR TXN_CONFLICT retryable=1 row id=<k> was written by transaction <id>`; the transaction is failed - `ROLLBACK` and run it again |
| `LOCK ADVISORY` not granted within its bound | `ERR TXN_CONFLICT retryable=1 advisory lock <class>, <id> was not granted within <n> ms; it is held by transaction <id>`; the transaction is failed |
| `LOCK ADVISORY` whose wait closes a cycle | `ERR TXN_CONFLICT retryable=1 deadlock: this transaction waited for advisory lock <class>, <id>, ...`; the transaction is failed |
| `LOCK ADVISORY` for a new key, or for `EXCLUSIVE` on a key held `SHARED`, after a read or write under `REPEATABLE READ` | `InvalidArgument` — `ERR under REPEATABLE READ an advisory lock is taken before the transaction's first read or write, and this transaction has run one (byte 0): ...`; the transaction is unchanged |
| `LOCK ADVISORY` outside a transaction; `UNLOCK ADVISORY` | `ERR NOT_IMPLEMENTED retryable=0 LOCK ADVISORY outside a transaction is not supported (byte 0): ...; BEGIN first`; `... UNLOCK ADVISORY is not supported (byte 0): ...` |
| `BEGIN` inside a transaction | `ERR a transaction is already open; COMMIT or ROLLBACK first` |
| `COMMIT`/`ROLLBACK` with none open | `ERR no transaction is open` |
| A row that is neither `n` nor `n - 1` values long, on a relation whose tuple key is a column (a hidden key's takes `n` alone) | `ERR expected <n> value(s) including tuple key column '<name>', or <n-1> to have it issued; got <k> (byte <b>)` |
| A row that is not `n` values long, on a relation `ALTER TABLE ... ADD`/`DROP COLUMN` or a type conversion changed | `ERR expected <n> value(s), one per column, with tuple key column '<name>' NULL to have it issued; got <k> (byte <b>). The relation's columns were changed by ALTER TABLE, ...` |
| An `INSERT` column list naming no live column (unknown or dropped; matched ignoring case) | `InvalidArgument` — `ERR unknown column '<name>' at byte <n>` |
| A column name in `CREATE TABLE` equal, ignoring case, to an earlier one | `InvalidArgument` — `ERR column '<name>' repeats column '<earlier>' (names are unique ignoring case) (byte <n>)` (the later name's byte; nothing is created) |
| `ADD COLUMN` or `RENAME COLUMN` to a name equal, ignoring case, to a live column's | `AlreadyExists` — `ERR the relation already has a column named '<existing>' (names are unique ignoring case)`, with the new name's byte |
| Any statement - a read, a `SET` target, an `INSERT` column list, `DROP COLUMN`, `RENAME COLUMN`'s old name, `CREATE INDEX`, `CABIN`, `ASSERTION` or `TRANSITION` - naming a column that matches two or more columns ignoring case (only a relation created before names were unique ignoring case can hold them) | `InvalidArgument` — `ERR column name '<name>' is ambiguous: it matches '<a>' (position <i>) and '<b>' (position <j>) ignoring case (byte <n>)`; no statement can name either column of such a pair |
| A column name longer than 63 bytes in `CREATE TABLE`, `ADD COLUMN` or `RENAME COLUMN` | `InvalidArgument` at the name's byte |
| A table name longer than 63 bytes in `CREATE TABLE`, or an index name longer than 63 bytes in `CREATE INDEX` | `InvalidArgument` — `ERR table name '<name>' is longer than 63 bytes (byte <n>)` (`index name` for an index); nothing is created |
| A column named twice in an `INSERT` column list | `InvalidArgument` — `ERR column '<name>' is listed twice in the column list at byte <n>` (the second occurrence's byte) |
| An `INSERT` column list that leaves out a `NOT NULL` column | `InvalidArgument` — `ERR column '<name>' is NOT NULL and the column list leaves it out (byte <n>); there is no DEFAULT` (the list's `(`; nothing is written) |
| A row whose length is not the `INSERT` column list's | `InvalidArgument` — `ERR expected <n> value(s), one per listed column; got <k> at byte <b>`, with ` (row <r>)` on a multi-row statement |
| A non-integer supplied tuple key | `InvalidArgument` — `ERR tuple key column '<name>' needs an integer literal (byte <n>)` |
| A supplied tuple key outside `[1, 2^52 - 1]` (zero, negative, too large, or past 64 bits) — *exhausted* | `OutOfRange` — `ERR tuple key <k> is outside the Keystone id space [1, 4503599627370495] (byte <n>)` |
| A supplied tuple key already bound — *duplicate* | `AlreadyExists` — `ERR duplicate tuple key <k> already present at page <p> slot <s> (byte <n>)`, or for a deleted row's key that is not free yet, `ERR duplicate tuple key <k>: held by a deleted row whose key is not free yet (page <p> slot <s>) (byte <n>)` |
| An omitted tuple key whose issued id met a concurrently named key 8 times in a row | `AlreadyExists` — `ERR duplicate tuple key <k> already present at page <p> slot <s>` (no byte: the key was issued, not written) |
| `ASSIGNED` in CREATE TABLE | `Unsupported` — `ERR UNSUPPORTED retryable=0 the ASSIGNED key mode no longer exists (byte <n>) - ...` (removed 2026-08-25 and not coming back, which is why it is the permanent half; `EXPLICIT` is accepted and does nothing) |
| Assigning the tuple key in UPDATE without naming one row by its key whole with `=` | `NotImplemented` — `ERR NOT_IMPLEMENTED retryable=0 an UPDATE that assigns tuple key column '<name>' names exactly one row: ... (byte <n>)` (refused at compile, so nothing is written) |
| Assigning `keyidentity` in UPDATE | `Unsupported` — `ERR UNSUPPORTED retryable=0 tuple key column 'keyidentity' cannot be updated at byte <n>; it is the engine's id for the row, and the relation's key is a column over it` |
| Assigning a `HEAP`'s tuple key in UPDATE | `NotImplemented` — `ERR NOT_IMPLEMENTED retryable=0 tuple key column '<name>' cannot be updated on a heap yet (byte <n>): ...` |
| Unknown SET target in UPDATE | `InvalidArgument` — `ERR unknown column '<name>' at byte <n>` |
| A column assigned twice in one UPDATE's SET list | `InvalidArgument` — `ERR column '<name>' is assigned more than once at byte <n>` (the second name's byte; refused at compile, so nothing is written) |
| Unknown statement head | `InvalidArgument` — `ERR unknown SQL keyword '<w>' (supported: CREATE, DROP, ALTER, INSERT, SELECT, UPDATE, DELETE, PURGE, REINDEX) (byte <n>)` |
| `PURGE` followed by anything but `INDEX` or `DROPPED COLUMNS` (`PURGE FROM ...` included) | `InvalidArgument` — `ERR unknown statement 'PURGE <token>' (PURGE is followed by INDEX or DROPPED COLUMNS; a deleted row is retired by the engine, and no statement asks for it) (byte <n>)`, `<n>` the byte of `PURGE`; inside a `READ WRITE` transaction it is the same refusal, and the transaction is not poisoned |
| `PURGE INDEX` or `PURGE DROPPED COLUMNS` inside a transaction | `NotImplemented` — `ERR NOT_IMPLEMENTED retryable=0 PURGE inside a transaction is not implemented; run it in autocommit (byte 0)`; the transaction is not poisoned |
| Anything after a complete statement (e.g. `OFFSET 5 LIMIT 10`'s reversed tail) | `ERR unexpected token '<t>' after end of statement (byte <n>)` |
| An expression operand in an UPDATE's or DELETE's WHERE (`WHERE n + 1 = 3`, `WHERE 1 = 0`) | `NotImplemented` — `ERR NOT_IMPLEMENTED retryable=0 an expression in an UPDATE's or DELETE's WHERE is not supported - only a SELECT's WHERE reads one; this WHERE compares a column with a value (<the native refusal> (byte <n>))` |
| Bare `decimal` | `ERR column '<c>' needs a precision and a scale - decimal(p, s) - at byte <n>; there is no default scale, ...` |
| `float` column | `Unsupported`, naming `float64`, the one spelling |
| `SUM` or `AVG` over a `float64` | `NotImplemented` at the call's byte |
| An order between two `interval` (`<`, `ORDER BY`, `MIN`, an index key) | `Unsupported`, naming the use |
| An order between two `vector`, or a `vector` as any key, in `GROUP BY` or under `DISTINCT` | `Unsupported`, naming the use |
| Vectors of two dimension counts in one comparison or distance; a value of another count than its column's | `InvalidArgument`, naming both |
| `cosine_distance` of a vector of zeros | `InvalidArgument`, at run time |
| Scalar subquery returns >1 row | runtime `CardinalityViolation`, non-retryable — never a first-row pick |
| Statement touches more than `max_rows_touched` tuples (default 100M) | `ResourceExhausted`, non-retryable |
| Keystone id space exhausted | `OutOfRange` — ids are never wrapped |
| `varchar` or `bytea` value longer than 1 MiB | `OutOfRange`, naming both lengths |
| Result row longer than one 16 MiB frame | `ResourceExhausted`, naming both lengths |
| Cross-scale / cross-width decimal comparison, `SUM(uint64)`, `AVG(int)` | positioned compile-time refusal |

Retryability is one bit wide on purpose: `TXN_CONFLICT` is the only
retryable token. `retryable=0` means retrying the same statement will fail
the same way.

---

## Appendix: reserved words

Exactly eleven words are reserved (verified, `kKeywords` in `lexer.cpp`):
`JOIN`, `ON`, `AS`, `IN`, `EXISTS`, `NOT`, `BETWEEN`, `LEFT`, `RIGHT`,
`FULL`, `OUTER`. Everything else — including `SELECT`, `WHERE`, `GROUP`,
`COUNT`, `CABIN`, `CHECK`, `INDEX`, `REFERENCES` — is an ordinary
identifier matched by text where the grammar expects it, so a column may be
named `values`, `count` or `check`. Consequence: `WAYSTONE ON` works although
`ON` is reserved, because the word is matched by text there; and a keyword hashes exactly
as an identifier does, so reserving a word never moves a fingerprint.
