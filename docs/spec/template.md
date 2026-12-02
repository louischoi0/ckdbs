# Templated transactions

Current contract only (`CLAUDE.md`). The work orders are
`instructions/v3.2.0/workorder-fq-templated-transaction.md` and
`instructions/v3.2.0/workorder-gb-template-read-modify-write.md`; the concept is
`docs/conceptnotes/cn11-templated-transaction.md`; the SQL is
`manual/sql/sql.md`.

## 1. What a template is

A templated transaction is a **body of statements registered once under a
name and called as one transaction** (FQ-R1): the call begins the
transaction, the body's end commits it, and any failure aborts it whole. No
transaction outlives a call.

A template is statements, not a second pattern model (FQ-R2): each body
statement runs as the statement it is - its own fingerprint, its own plan
sources, its own access statistics, its own Waystone and Cabin use. A
template adds a name and nothing else.

**The instance keeps each template's definition and each statement's parse,
and nothing compiled** (§6). A call binds its arguments' values into each
statement's kept parse - or, where a statement keeps none, into its text,
which it then parses - and compiles each statement, as an unregistered
statement is compiled. The stored source is the authority (FQ-R3).

## 2. Registration

```sql
CREATE TEMPLATE <name> ( [<parameter> <type>, ...] ) AS
  <statement>;
  ...
END
```

- **Admin, autocommit only** - refused `NotImplemented` inside a
  transaction. The row is a declaration (`declaration_relation.hpp`): it
  commits at its statement and is answered once durable at the session's
  rung.
- **The name is unique in the instance**, case-insensitively
  (`AlreadyExists`), and the template **belongs to the namespace of the
  session that created it**: its body's unqualified names mean that
  namespace.
- **Parameters**: at most 16 (`exec::kMaxTemplateParameters`), each a name
  and one of `int8`, `int16`, `int32`, `int64`, `decimal`, `decimal128`,
  `char`, `varchar`, `date`, `timestamp`, `bool`, with the type's arguments
  as written. A parameter is named in the body as `$name`; `?` is refused.
- **The body**: 1 to 64 statements (`exec::kMaxTemplateStatements`), each
  ended by `;`, then `END`. A statement is an `INSERT`, an `UPDATE`, a
  `DELETE`, a `SELECT` or a `CHECK` (§4a). Refused, each at its byte:
  - `BEGIN`, `START`, `COMMIT`, `ROLLBACK`, `ABORT`, `SAVEPOINT`, `RELEASE`,
    `SET`, `USE`, `RESET`, every DDL, `PURGE`, `REINDEX` and `CALL`:
    `Unsupported` (one call is one transaction, begun and ended by the call);
  - a `SELECT` that is not the body's last statement and carries nothing
    (§4a): `NotImplemented` (its rows would reach nobody);
  - `RETURNING` on a body's write with no `INTO` (§4a): `NotImplemented` (a
    call answers one result at most, its last `SELECT`'s);
  - `WITH`: `NotImplemented`.
- **What registration proves of the body** (GB-S1): its shape, as above;
  that every `$name` is a declared parameter or a name an earlier statement
  carried (§4a); and that **every statement
  binds and compiles, nothing run**, with a literal of each parameter's
  declared type in its holes (`CommandDispatcher::CompileTemplateStatement`).
  What it proves of a carrying statement and of a `CHECK` is §4a's.
  A relation or a column that does not exist, a mistyped expression, a
  column list that does not fit and a view that cannot be read are refused
  at `CREATE TEMPLATE`, each with its own code and words and its byte in the
  statement:
  - an `UPDATE` and a `DELETE`: the target, the `SET` list, the `WHERE`;
  - an `INSERT ... VALUES`: the target, the column list and the rows'
    shape, and each value expression typed against its column - typed, not
    evaluated, so a division by zero or an overflow of the placeholder's
    value refuses nothing;
  - a `SELECT` the native grammar reads: its chain in the written order,
    through the views it reads; a `SELECT ... FOR UPDATE`: its `WHERE` as an
    `UPDATE`'s and its select list.
- **A parameter is what it was declared**: the placeholder of a `date` or a
  `timestamp` parameter is a date or a timestamp, of every other string
  type a one-character string, of an integer type `1`, of a decimal the
  integer literal `0` (which a decimal of every scale takes, as it takes
  the integer a call may give), of a `bool` `TRUE`. A body that reads a `varchar` parameter where a date
  is typed is refused here; declare it `date`.
- **What is still the call's** (§4, `known-gaps.md` KG-484): a bare
  literal's type against its column, which is the row's encode (`SET n =
  $s`, a `VALUES` value); a `SELECT` the native grammar or compile hands to
  the query layer; an `INSERT ... SELECT`'s read; the `SET` list of an
  `UPDATE` that holds a subquery; an `ON CONFLICT` clause, its arbiter and
  its `DO UPDATE SET` list; a `SELECT` from a `sys` view; a write that
  names a view; a statement's plan clause (`PLAN (...)`, FO),
  which is the statement's and is read at the call; and every refusal that
  is a value's or a row's.
- **The row holds a head line and the `CREATE TEMPLATE` statement
  verbatim.** The head is what registration bound: `v1 oids=<o>,<o>
  unbound=<n>` - each relation and view a compile bound, once, and the
  count of statements with a part left to the call. Every byte a refusal
  names is the statement's, never the head's. At most 16 relations and
  views a body (`NotImplemented` past it); a head and source longer than
  one var-heap value are refused `NotImplemented`. **No superblock version
  moved for the head**: the relation's row is unchanged, and a build that
  does not know the head cannot parse the text and refuses the template's
  calls. A row with no head is one registered before GB-S1.
- **Registration holds every relation it bound in `IS` until its row is
  installed**: a `DROP TABLE` or `DROP VIEW` that asked its dependants
  before the row existed waits for the hold and asks again under its `X`.
  A registration that cannot take a hold, or finds a bound relation gone
  under it, is refused `TxnConflict`.

`DROP TEMPLATE <name>` removes the row: admin, autocommit only, `NotFound`
where there is none.

## 3. What a template holds in place

A relation or a view a template **is bound to** is refused its `DROP
TABLE` / `DROP VIEW`, its `ALTER TABLE ... RENAME TO`, and its columns'
`RENAME COLUMN` and `DROP COLUMN`, naming the template (RESTRICT, CN-11 O9).
`ADD COLUMN` is admitted.

**Bound is by oid** (GB-S1): the relations and views in the row's head (§2),
a view's base relations among them. A column or an alias spelled like
another relation holds nothing.

**A body registration did not bind whole is also held by its text**: a row
with no head, and a row whose head counts an unbound statement, name a
relation where the body writes the relation's name as an identifier - as a
relation or as anything else, a column of that name included - and the
template was created in the relation's namespace or writes that namespace's
name too. The text rule errs toward refusing.

A namespace a template was created in is refused its `DROP NAMESPACE`,
naming the template.

## 4. A call

```sql
CALL <name> ( [<literal>, ...] )
```

One statement. Over KWP it is parsed, bound and executed as any statement
is; a bound value reaches the server as the literal the bind substitutes.

Before anything begins, in this order, a call is refused:

1. inside an explicit transaction - `Unsupported` (CN-11 O2); the
   transaction stands, unpoisoned;
2. for a template that does not exist - `NotFound`; for one that is
   `invalid` (§5) - `Unsupported`, naming it, or `Corruption` where its row
   does not read;
3. from a session whose namespace is not the template's -
   `NotImplemented`, naming the `USE`;
4. for an argument count that is not the parameter count, or an argument
   that is not a literal of its parameter's class (an integer literal for
   the integer types; an integer or numeric literal for the decimals; a
   string literal for `char`, `varchar`, `date` and `timestamp`; `TRUE` or
   `FALSE` for `bool`; `NULL` for any) - `InvalidArgument` at the
   argument's byte. The class is lexical: the statement the value lands in
   types it against its column with no implicit conversion, as it types a
   literal a client wrote;
5. for a role below what the body needs: `readwrite` where the body holds a
   write, else `readonly`.

Then the call **begins a transaction** at the session's isolation level and
durability - `READ WRITE` where the body holds a write or a `SELECT ... FOR
UPDATE`, else `READ ONLY` (no id, no record; `txn.md` §1) - **runs each
statement in order** with every `$name` replaced by its argument's literal,
and **commits**. A body's `SELECT` is read whole before the commit, on the
call's own stack: its walk is not handed on and does not yield.

**A literal is placed between two spaces** (`[quiet-wrong]`): pasted bare,
`v -$d` called with `-5` would read `v --5`, a comment that takes the
statement's `WHERE` with it. Registration parses every write bound the same
way, so a body the spaces break (`$a$b`) is refused there.

**A body statement waits, pauses and is run again exactly as a statement of
a client's explicit transaction is** (`sched.md` §3, `txn.md` §5): a row an
undecided writer holds parks the call, a walked write's slice boundary
yields the core, and the call goes on from that statement. What the call has
done is kept on the session across those dispatches
(`Session::TemplateCallRun`) and never past the statement's end. **A call's
lock waits share one fault net** (`lock_wait_fault_net_ms`, 1 s): the
deadline is the dispatched statement's, which is the call, so three body
statements that each wait 0.4 s are refused where three statements of a
client's transaction would not be.

**The reply** (CN-11 O7): `CALLED <name> statements=<n> rows=<r1>,<r2>,...`,
one count per statement - rows affected for a write, rows returned for a
`SELECT`, 0 for a `CHECK` - preceded by the last statement's rows where it
is a `SELECT` that carries nothing. `rows_affected` is the writes' sum. **A
carrying statement's row reaches no client** (§4a): it is counted, and it
is the call's own.

**A refusal** (FQ-R8). A body statement refused inside a call is refused
with its own code and its own words, its byte rewritten to **the byte in the
stored source**, followed by `; template '<name>' statement <ordinal> (at
byte <b> of its source); the call is rolled back`. The call's transaction is
rolled back at the end of the dispatched statement, after every wait and
re-run the statement was owed, so the session is never left in a failed
transaction. A refused commit names the template and `at its commit`. A
`TxnConflict` is retryable and the call is the unit of retry; the server
retries no call (CN-11 O8). A commit whose durability was refused is
`UNKNOWN_OUTCOME` as any commit's is (`txn.md` §6).

`txn_lifetime_ceiling_ms` bounds a call as it bounds any explicit
transaction.

## 4a. Carriage and the guard

```sql
CREATE TEMPLATE transfer (src int64, dst int64, amt decimal(18,2)) AS
  SELECT balance INTO $bal FROM accounts WHERE id = $src FOR UPDATE;
  CHECK ($bal >= $amt);
  UPDATE accounts SET balance = balance - $amt WHERE id = $src
    RETURNING balance INTO $src_after;
  UPDATE accounts SET balance = balance + $amt WHERE id = $dst
    RETURNING balance INTO $dst_after;
  INSERT INTO ledger (account, delta, balance_after) VALUES ($src, 0 - $amt, $src_after);
  INSERT INTO ledger (account, delta, balance_after) VALUES ($dst, $amt, $dst_after);
END
```

**A statement binds names from the one row it holds, and later statements
read them** (GB-S2). `INTO $a, $b, ...` stands after a `SELECT`'s list and
before its `FROM`, or after a write's `RETURNING` list, where it ends the
statement. Each name is new - a parameter's name and a name bound already
are refused - and is bound by that one statement (GB-R3); the statements
after it read it as `$name` wherever a parameter stands: a `SET` value, a
`VALUES` value, a `WHERE` key or residual, a `CHECK`. The parameters and
the carried names are one name space. At most 32 carried names a body
(`exec::kMaxTemplateCarried`). The clause is the template's and not the
statement's: it is blanked out of the statement's text byte for byte, so
the statement is the one its own grammar reads and every byte a refusal
names is still the source's.

**The three sources**, each over one relation that is not a view:

- `SELECT <columns> INTO ... FROM <relation> WHERE ... FOR UPDATE`, a
  statement the native grammar reads;
- `UPDATE ... RETURNING <columns> INTO ...`;
- `INSERT ... VALUES (<one row>) RETURNING <columns> INTO ...`.

**What registration proves of a carrying statement**, each refused at its
byte:

- **GB-R1, `[quiet-wrong]`: the value is of a row the call holds.** A
  `SELECT ... INTO` without `FOR UPDATE` is refused `Unsupported`: a value
  read under a snapshot alone is one another transaction may have written
  over before the call writes from it. A locking read's row is under the
  claim an `UPDATE`'s is (`txn.md` §5), a written row is the call's own
  version, so **a writer of the row waits for the call's decide** and what
  the call writes from the value is what it commits over. Pinned on two
  cores, one cell a source: `tests/template_carriage_rig_test.cpp`.
- **GB-R2: the statement names one row.** A `SELECT`'s or an `UPDATE`'s
  `WHERE` pins the tuple key, or every column of one unique index, by
  equality - the test a keyed write's descent is chosen by
  (`exec::WriteKeyOf`, `exec::WriteIndexKeyOf`) - and an `INSERT` writes
  one `VALUES` row; anything else is `Unsupported`.
- **A carried item is a column, by name, that always has a value of a kind
  a later statement can take**: `NOT NULL`, and `int8`, `int16`, `int32`,
  `int64`, `decimal`, `decimal128`, `char`, `varchar`, `date` or
  `timestamp`. A nullable column, a `bool` and a `uint64` are refused
  `NotImplemented`; `*`, an expression, and a list and names that do not
  count the same are refused.
- **A carried name is typed at registration as every call will bind it**:
  the placeholder compiled into the statements that read it is of its
  column's type, a decimal's spelled at the column's scale, so a carried
  `decimal(18,2)` read where an integer is typed is refused at `CREATE
  TEMPLATE` (a scale of 0 is `known-gaps.md` KG-491's).
- **GB-R4, `[quiet-wrong]`: a carried value is a typed value, never text.**
  The cell is taken as its statement emitted it and bound into the reading
  statement's kept parse (§6) as a value of the column's type; nothing is
  spelled into a statement's text and read back. So a statement that reads
  a carried name must be one that keeps a parse - refused `NotImplemented`
  at registration where it does not - and at a call it takes no `NULL`,
  `TRUE` or `FALSE` argument (§6: those send a statement to its text, and
  it has none to go to): `NotImplemented`, the call rolled back.
- **Not carried, refused by name**: a `DELETE ... RETURNING ... INTO`,
  carriage through a view, an `INSERT ... ON CONFLICT`, an `INSERT ...
  SELECT` and a write holding a subquery (`NotImplemented`, but the view and
  the `INSERT ... SELECT`, which are `Unsupported`).

**At the call** a carrying statement runs as the statement it is, its row
taken by the call instead of sent. **No row refuses the call** (GB-Q6):
`NotFound`, "the statement found no row", rolled back - a name is never
`NULL` for want of a row. More than one row - a unique index dropped since
the registration - is refused `Unsupported`, rolled back. A call that
waits, pauses or is run again (§4) goes on with the values it has carried:
they are kept beside its arguments (`Session::TemplateCallRun`) and each
name is bound once.

**`CHECK (<predicate>)` is a statement of the body: a predicate over the
call's own values that must hold for the call to go on** (GB-R3, GB-Q5).

- **It reads its template's parameters and the names carried before it,
  and no row**: a column is refused `InvalidArgument`, a subquery
  `Unsupported`. It takes no lock and writes no record.
- **It is written as a `SET` value is** (`types.md` §3.2b) and **typed at
  registration with no implicit conversion**: a parameter is of its
  declared type (`char` and `varchar` both a string), a carried name of its
  column's. A predicate that is not a comparison or a boolean expression is
  refused `InvalidArgument`; a `bool` parameter is read by no `CHECK`
  (`NotImplemented`).
- **At the call it is evaluated where it stands.** True, the call goes on.
  **False or unknown, the call is refused `CHECK_VIOLATION retryable=0`**
  (`StatusCode::kCheckViolation`, wire category 21; unknown fails, CN-11
  O4) - `CHECK (...) does not hold`, or `is unknown, which does not hold`
  where an argument was `NULL` - with §4's suffix naming the template, the
  statement's ordinal and its byte, and **everything the call wrote before
  it is rolled back**.

## 5. `sys.templates`

The sixth declaration relation (oid 176, root page 21, superblock 43),
logged; a version-42 volume does not mount. The view `sys.templates`
(`sys-views.md` §4) answers one row per template: `name`, `namespace`,
`parameters`, `statements`, `state`, `problem`, `kept` and `kept_parses`
(§6), `source` (the statement, without the head). `state` is **`bound`** (a
row with a head, every relation and view in it there), **`registered`** (a
row with no head: nothing of it was bound) or **`invalid`**, with `problem`
saying why: a row this build cannot read, or a bound relation or view that
is gone. **`invalid` is derived at each read, never stored.** RESTRICT lets
no bound relation go, so a gone one is a row a crash or an older rule left;
its call is refused before any statement of the body is bound to another
relation of that name, and `DROP TEMPLATE` removes it.

## 6. The instance's table

One table for the instance (`exec/template_table.hpp`) keeps each template's
**definition** - its name, namespace, parameters and each statement with its
holes, as its row's source parses - so a call after a template's first reads
no `sys.templates` page and parses no source. `sys.templates`' `kept` says
whether the table holds a template's definition as the instance stands.

- **A cache, never the authority** (FQ-R3). The row is. The table is memory:
  empty at a mount, filled by a template's first call, at most 1,024
  definitions (64 in each of 16 partitions; a template past its partition's
  share is read from its row at each call). Emptying it changes no result.
- **A stale definition is never served** (FQ-R4, `[quiet-wrong]`). An entry
  carries the instance's schema word as it stood before its row was read
  and is served only to a call that reads the same word; `CREATE TEMPLATE`
  and `DROP TEMPLATE` move the word after their row's write. So a name
  dropped, or dropped and registered again with another body, is answered
  from its row on every core once the DDL is answered. Any DDL moves the
  word, so any DDL empties the table, an entry at a time: coarser than a
  template's own row, never wrong.
- **A call holds its definition for its length**: a template dropped while
  a call of it runs does not disturb that call, which began before the drop
  was answered.
- **A statement's parse is kept with the definition** (FQ-S3). Where the
  definition is read, each body statement is parsed once with every `$name`
  a hole (`parser/kept_parse.hpp`, the kept parse a named statement has,
  `protocol.md` §5), and a call fills the holes with its arguments' values:
  the statement's AST is a copy of the kept one and the statement lexes and
  parses nothing. **What a kept parse answers is what the statement's bound
  text parses to, value for value** (`[quiet-wrong]`, EA-R1; pinned by
  `TemplateTest.AStatementRunFromItsKeptParseAnswersWhatItsBoundTextDoes`,
  which runs one series of calls both ways and compares every reply, the
  refusals' bytes included). A statement keeps none, and runs its bound
  text as before, where the kept parse's own rules keep none - a form the
  query grammar reads, a hole its bind does not reach - and a call sends a
  statement to its text where an argument is no value a hole takes (`NULL`,
  `TRUE`, `FALSE`). `sys.templates`' `kept_parses` counts the statements a
  kept definition holds a parse for.
- **A kept parse holds no catalog state**: a statement's names are resolved
  at every compile, so a DDL on a relation a body names changes what the
  next call binds, never what the table serves.
- **A refusal's byte is the stored source's either way** (FQ-R8): a
  statement run from its kept parse names a byte of the text that parse is
  of, and one the query layer answers - which reads the bound text again -
  a byte of that text; each is mapped back from the text it is of.
- **Not kept**: the relations a statement borrows and its compiled form.
  **No chain is kept for a body's `SELECT` either**: the kept parse is every
  core's, and the kept chain's slot on a parse is one session's
  (`exec/kept_chain.hpp`), so a call's point read compiles where the same
  statement prepared by name on one session would not (`protocol.md` §5).

## 7. What is not built

- No compiled body: a call costs its statements' compiles, a point read's
  included (§6).
- Registration compiles and keeps nothing: the compile proves the body
  and names what it bound, and each call compiles again. What registration
  leaves to the call is §2's list.
- No plan fixed at registration and no `ALTER TEMPLATE ... REPLAN`: a body
  statement's plan is chosen at each call as an unregistered statement's is
  (`join_order`, an administrator's plan, its own clause).
- No control flow. Carriage and the guard are §4a's, with what they do not
  take named there: a nullable or `bool` carried column, a carried
  expression, a carrying `DELETE`, carriage through a view or beside `ON
  CONFLICT`, a `CHECK` that reads a row.
- A write's `RETURNING ... INTO` reads its row back by key after the write
  (`WithReturning`), as a client's `RETURNING` does: the statement is
  parsed, bound and described again and the row descended to once more.
- No per-template privilege: registering is `admin`'s, and a call needs the
  rank its body's statements need.

The gaps are listed in `docs/inflight/known-gaps.md`, "Templated
transactions (FQ)".
