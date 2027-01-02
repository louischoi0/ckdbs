# Templated transactions

Current contract only (`CLAUDE.md`). The work orders are
`instructions/v3.6.0/workorder-fq-templated-transaction.md` and
`instructions/v3.6.0/workorder-gb-template-read-modify-write.md`; the concept is
`docs/conceptnotes/cn11-templated-transaction.md`; the SQL is
`manual/sql/sql.md`.

## 1. What a template is

A templated transaction is a **body of statements registered once under a
name and called as one transaction** (FQ-R1): the call begins the
transaction, the body's end commits it, and any failure aborts it whole. No
transaction outlives a call.

A template is statements, not a second pattern model (FQ-R2): each body
statement runs as the statement it is - its own fingerprint, its own access
statistics, its own Waystone and Cabin use - **under the plan the template
stores for it** (§4b), which stands in the statement as its own `PLAN`
clause would.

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
- **Template DDL is one at a time for the instance, and not beside a
  plan's** (GB-S3): `CREATE TEMPLATE`, `ALTER TEMPLATE` and `DROP TEMPLATE`
  take the claim `CREATE PLAN`, `ALTER PLAN` and `DROP PLAN` take
  (`exec::PlanDdlClaim`), from the row's read to its write, and one that
  finds it held is refused `TxnConflict` - "another template or plan DDL is
  running; retry" - with nothing written. It does not wait. A `CALL` takes
  no claim.
- **The name is unique in the instance**, case-insensitively
  (`AlreadyExists`), and the template **belongs to the namespace of the
  session that created it**: its body's unqualified names mean that
  namespace.
- **Parameters**: at most 16 (`exec::kMaxTemplateParameters`), each a name
  and one of `int8`, `int16`, `int32`, `int64`, `decimal`, `decimal128`,
  `char`, `varchar`, `date`, `timestamp`, `uuid`, `float64`, `interval`, `bytea`, `vector(N)`, `bool`, with the type's
  arguments as written (a `vector` needs its N, and a call's value is held to it). A parameter is named in the body as `$name`; `?` is refused.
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
- **A parameter is what it was declared**: the placeholder of a `date`, a
  `timestamp`, a `uuid`, an `interval`, a `bytea` or a `vector(N)` parameter is a value of that type, of every other string
  type a one-character string, of an integer type `1`, of a decimal the
  integer literal `0` (which a decimal of every scale takes, as it takes
  the integer a call may give), of a `bool` `TRUE`, of a `float64` a number
  of more places than any decimal takes, so an expression or a `WHERE` that
  reads one as a decimal or an integer is refused here; `CAST($p AS decimal(p,s))`
  is among them, and `CAST(CAST($p AS float64) AS decimal(p,s))` is its form. A body that reads a `varchar` parameter where a date
  is typed is refused here; declare it `date`.
- **The `LENGTH` of a `bytea` parameter or carried name is written
  `LENGTH(CAST($p AS bytea))`** in a statement: bare, it counts the hexadecimal
  digits (`types.md` §2f). A `CHECK` types the name and counts the bytes.
- **An `interval` parameter under arithmetic is written `CAST($p AS interval)`**:
  a parameter is the literal it spells, and a string beside a timestamp has no
  one type (`types.md` §2e), so `NOW() - $p` is refused here.
- **What is still the call's** (§4, `known-gaps.md` KG-484): a bare
  literal's type against its column, which is the row's encode (`SET n =
  $s`, a `VALUES` value - a `float64` parameter there reaches a decimal
  column as its digits, refused where the scale cannot hold them, and a
  string column, there or in a `WHERE`, as its text); a `SELECT` the native grammar or compile hands to
  the query layer; an `INSERT ... SELECT`'s read; the `SET` list of an
  `UPDATE` that holds a subquery; an `ON CONFLICT` clause, its arbiter and
  its `DO UPDATE SET` list; a `SELECT` from a `sys` view; a write that
  names a view; a `PLAN STRICT` clause no arm meets for a call's values;
  and every refusal that is a value's or a row's. **A statement's own
  `PLAN` clause is registration's** (GB-S3): a pin no write takes, a
  relation the statement does not name, an index its relation does not
  have are refused at `CREATE TEMPLATE`, at the clause's byte; and so is a
  locking read whose text the native grammar refuses, `FOR UPDATE` being
  that grammar's alone. **A clause names no parameter**: a `$name` inside a
  statement's `PLAN` clause is refused `InvalidArgument` at its byte (a
  clause holds no argument, its `CAP` an integer of its own, FO-R7). **A `SELECT` left to the
  call takes no clause**: one the query layer answers, or one from a `sys`
  view, that carries a `PLAN` clause is refused `NotImplemented` at the
  clause's byte - neither reads one, so every call of it would be refused.
- **Each statement's plan is fixed** (§4b): its own clause where it wrote
  one, else what the sources give at registration, stored in the row.
- **The row holds a head and the `CREATE TEMPLATE` statement verbatim.**
  The head is what registration bound and fixed: the line `v2
  oids=<o>,<o> unbound=<n> rev=<r> plans=<k> indexes=<name>,<name>` - each
  relation and view a compile bound, once; the count of statements with a
  part left to the call; the row's revision (§4b); the indexes the row
  holds in place (§3) - and then `k` lines, one a stored plan: `<ordinal>
  <setter> <clause>`. Every byte a refusal names is the statement's, never
  the head's. At most 16 relations and views a body (`NotImplemented` past
  it); a head and source longer than one var-heap value are refused
  `NotImplemented`. **No superblock version moved for the head**: the
  relation's row is unchanged, and a build that does not know a head cannot
  parse the text and refuses the template's calls. A `v1` head - `v1
  oids=<o>,<o> unbound=<n>`, GB-S1's - reads as it did, with no plan,
  revision 0 and no index held; a row with no head is one registered before
  GB-S1.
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
`RENAME COLUMN`, `DROP COLUMN` and `ALTER COLUMN ... TYPE`, naming the template (RESTRICT, CN-11 O9).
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

**An index a template holds is refused its `DROP INDEX`**, naming the
template (GB-S3; asked under the relation's `X`, after an enabled
administrator's plan's pin). A template holds, by relation oid and index
name: every index a statement's plan in force pins by name (`ACCESS
<relation> INDEX <name>` - a stored plan's or the statement's own clause's),
and the unique index a carrying statement's one row is proved by (§4a,
GB-R2) where the proof is not the tuple key. `REINDEX INDEX` keeps the name
and the hold. A pin is given up by `ALTER TEMPLATE ... REPLAN`; a proof's
index only by `DROP TEMPLATE`.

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
   string literal for `char`, `varchar`, `date`, `timestamp`, `uuid`, `interval`, `bytea` and `vector`; an
   integer, numeric or string literal for `float64`, read as one at the call; `TRUE` or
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
call's own stack: its walk is not handed on and does not yield, and **its
rows leave after the commit** `[quiet-wrong]`, none at a slice boundary
(`protocol.md` §7) - sent earlier they would be the call's own uncommitted
rows, and a client slow to read them would stop a walk that cannot park.
What the server holds meanwhile is bounded as any reply sent whole is:
under a capped portal by `kMaxPortalHeldBytes`, under an uncapped one by no
byte count, only by the statement's `LIMIT` and by `max_rows_touched`.

**Each body statement settles the catalog memo as a client's statement
does at its head** `[quiet-wrong]` (`catalog.md` CT2): a DDL another core
committed since the call's last statement - a `REINDEX`, a child table
declared on a parent the body deletes from - is in this statement's view,
and is in what it binds.

**A literal is placed between two spaces** (`[quiet-wrong]`): pasted bare,
`v -$d` called with `-5` would read `v --5`, a comment that takes the
statement's `WHERE` with it. Registration parses every write bound the same
way, so a body the spaces break (`$a$b`) is refused there.

**A body statement waits, pauses and is run again exactly as a statement of
a client's explicit transaction is** (`sched.md` §3, `txn.md` §5): a row an
undecided writer holds parks the call, a walked write's slice boundary
yields the core, and the call goes on from that statement. What the call has
done is kept on the session across those dispatches
(`Session::TemplateCallRun`) and never past the statement's end. Each body
statement has a claim-first re-run of its own (`txn.md` §5). **A call's
lock waits share one fault net** (`lock_wait_fault_net_ms`, 1 s): the
deadline is the dispatched statement's, which is the call, so three body
statements that each wait 0.4 s are refused where three statements of a
client's transaction would not be.

**Under `call_yields_to_durable_commit` a body gives its core one turn for
a commit that is ready to be answered** (SCHED-AA-001-S4; a boot key, **on
by default**, and off a body runs in one poll but for the waits above). A
commit parked on its durability point is resumed by its core's reactor, and
on a core that is running a body it waits for that poll's end. With the key
on, before each body statement the call asks whether a commit of its core
is parked on a point the durable mark already covers (or the log has
stopped, which ends every such wait); where one is, the body returns as a
walked write does at a slice boundary (`sched.md` §3), the tasks queued
ahead of it on its core are polled - the parked commit among them, every
session's statement being a `foreground` task and a task that suspends
going to the back of its queue (`sched.md` §4) - and the call is dispatched
again and goes on from that statement.

- **What the call holds across the turn is what a client's transaction
  holds between two statements**: its transaction, so its lock units, its
  snapshot and what it has carried (§4a). No statement is open: no page,
  pin, latch, borrow or cursor. A body statement that stopped inside its
  own walk - at a slice boundary, or on a row another writer holds - is
  resumed when the call is dispatched again, and no turn is given before
  it.
- **Once a boundary**: the statement a call gave the core before is run
  before the call gives it again, so a call takes at most one turn a body
  statement however often the mark moves. No turn is taken after the last
  statement - the commit is not held back - and none with rows staged for
  the reply, a `SELECT` that carries nothing being the body's last
  statement (§2).
- **Only a commit's park is asked about, and only this core's**: a
  checkpoint's wait on the log, a lock's wake and an arrival do not make a
  body yield. A dispatch with no reactor to give (`Dispatch`, the
  synchronous entry) never does, and the question is not asked in front of
  a statement's re-run that claims its row first (`txn.md` §5), which is
  that statement's one such re-run.
- **A cancel is taken at the turn** as at a write's pause (`protocol.md`
  §10): the call is refused `Cancelled` and rolled back, named as a refused
  body statement is. The call's lock waits still share the one fault net,
  and `txn_lifetime_ceiling_ms` counts the turns as it counts any wait.
- **No answer changes**: the body's statements, their order, their rows and
  the call's one transaction are the same; what moves is when a commit of
  the same core is answered, and how long the call holds its rows (one
  round of its core's queue a turn). `sys.meta`'s
  `contention_call_commit_yields` counts the turns, and is 0 with the key
  off.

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
`UNKNOWN_OUTCOME` as any commit's is (`txn.md` §6), and its text names the
template and claims no rollback, since the commit may be durable.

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
  one `VALUES` row; anything else is `Unsupported`. **A locking read of a
  window's first row** - `ORDER BY <tuple key> LIMIT 1 FOR UPDATE`
  (TMPL-AA-001-S1, `parser-v2.md` I11a) - names at most one row and is
  admitted, proved by the tuple key and holding no index; `LIMIT` of any
  other count is `Unsupported`. Registration asks a locking read's
  pagination as `SELECT ... FOR UPDATE` does, carrying or not.
  **An equality every branch of an `OR` holds names the row too**
  `[quiet-wrong]` (PLAN-AC-001-S3, `parser-v2.md` §5), and at registration,
  for this proof and a stored plan alike, a name is equal to itself alone:
  `(id = $a AND ..) OR (id = $a AND ..)` is one row's, and `$a` against `$b`,
  against a literal or against a value computed from either is not, whatever
  their placeholders are. A call compares its own values.
  **A null test of a name** (`$a IS NULL`, `parser-v2.md` I10) in a carrying
  statement is refused `NotImplemented` `[quiet-wrong]`: registration folds it
  by the placeholder, a value, so `($a IS NULL OR id = $a)` would be proved
  one row and name every row under a NULL. So is one in an `UPDATE` that
  assigns the tuple key (KEY-AA-001 KU-9, `heap-and-tuple.md` §4.1f), whose
  one-row shape registration checks: `$a IS NULL AND v = 3` is FALSE under
  the placeholder and a walk under a NULL. A literal's null test is every
  call's and is admitted.
- **A carried item is a column, by name, that always has a value of a kind
  a later statement can take**: `NOT NULL`, and `int8`, `int16`, `int32`,
  `int64`, `decimal`, `decimal128`, `char`, `varchar`, `date`,
  `timestamp`, `uuid`, `float64`, `interval`, `bytea` or `vector`. A nullable column, a `bool` and a `uint64` are refused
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
- **An `UPDATE`'s sum** (TMPL-AA-001-S4): `RETURNING SUM(<column>) INTO
  $x`, the whole list, binds `$x` to the sum of an integer column (`int8`
  to `int64`, else `NotImplemented`) over the rows the statement wrote -
  their own versions, read back as any `RETURNING` reads them (R1). It is
  the one carrying statement that names any number of rows, so no GB-R2
  proof is asked; the name is `int64` at registration and at the call, an
  overflow `OutOfRange`. No row written is §4a's no row (GB-Q6): `NotFound`,
  or unbound under `OPTIONAL`. Any other aggregate, an expression in it, or
  `SUM` in a client's `RETURNING` is refused.
- **A compared value may be computed** from the call's integers
  (TMPL-AA-001-S3, `parser-v2.md` I10a): folded once at the call, a
  carried name's at its statement's bind. Registration's placeholders fold
  to anything, so a fold they overflow or divide by zero is left to the
  call (KG-491).
- **Not carried, refused by name**: a `DELETE ... RETURNING ... INTO`,
  carriage through a view, an `INSERT ... ON CONFLICT`, an `INSERT ...
  SELECT` and a write holding a subquery (`NotImplemented`, but the view and
  the `INSERT ... SELECT`, which are `Unsupported`).

**At the call** a carrying statement runs as the statement it is, its row
taken by the call instead of sent. **No row refuses the call** (GB-Q6):
`NotFound`, "the statement found no row", rolled back - a name is never
`NULL` for want of a row. **Unless the statement is written `INTO $a, ...
OPTIONAL`** (TMPL-AA-001-S2): no row then leaves its names unbound and the
call goes on; **each later statement that reads an unbound name is
skipped** - it runs nothing, its count in the reply is 0, and the reply
ends ` skipped=<k>` - while a statement that reads none runs as written.
`OPTIONAL` is taken by a locking read and an `UPDATE ... RETURNING`, never
an `INSERT`'s (`InvalidArgument`), which always writes its row. Refused
`NotImplemented` at registration: a `CHECK` that reads a name an
`OPTIONAL` may leave unbound - a skipped guard would let the writes after
it run unguarded - and a body's answering last `SELECT` that reads one.
More than one row - a unique index dropped since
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

## 4b. The plan fixed and stored (GB-S3)

**Each statement that takes a `PLAN` clause runs under one clause, fixed
when the template is registered and changed only by `ALTER TEMPLATE ...
REPLAN`.** A statement takes a clause where FO's grammar reads one: an
`UPDATE`, a `DELETE`, and a `SELECT` that neither locks nor carries. An
`INSERT`, a `CHECK` and a locking read take none, and their arm is the
call's.

- **The statement's own clause is its plan** (setter `written`), checked at
  registration (§2).
- **A statement that wrote none is given what the sources give at
  registration** (setter `registration`), stored as a clause in the row's
  head:
  - an `UPDATE` or `DELETE` whose `WHERE` names one tuple key or a list on
    the tuple key stores `PLAN (ACCESS <relation> TUPLE_KEY)`; one that
    names a unique key whole stores `PLAN (ACCESS <relation> INDEX
    <name>)`. A write found by a tuple key window, an index's run or the
    walk, and one holding a subquery, stores none: those arms are chosen by
    rules the call's values enter;
  - a statement holding a null test of a name stores none: the plan would be
    that of the calls that give a value (§4a). Its arm is the call's;
  - a native `SELECT` is searched once under the statistics of that moment
    - no memo, no captured order and no administrator's plan between the
    search and its answer, nothing captured from it - and the chain it gave
    is stored as `ANALYZE` would write it (`ORDER`, each relation's
    `ACCESS` with its form, `BUILD`). Under `join_order = written` the
    chain is the written order's. A chain that reads through a Cabin the
    controller made stores none, a name being the administrator's to state;
    a `SELECT` the query layer answers stores none.
- **What is stored is proved**: the body is compiled again under every
  clause in force before the row is written, and a derived clause its
  statement does not compile under is not stored (a primary key's index
  that is not the Keystone carries a name the plan grammar does not read,
  so a write found by it stores none).
- **At a call the clause stands in the statement** where its own stands or
  would - before a write's `RETURNING`, at a `SELECT`'s end - so it is the
  statement's first plan source, FO's: **ahead of an administrator's plan
  for the statement's shape and of a captured order** (GB-Q8 (a)). A clause
  restricts the arms a statement may take and changes no row it reads or
  writes; one that is not `STRICT` and that no arm meets for a call's
  values is declined for that execution, as a statement's own is.
- **The source is the statement as written**: a stored plan is the row's,
  `sys.templates`' `source` never shows it, and a byte a refusal names
  inside a stored clause is the place it stands at.

`ALTER TEMPLATE <name> REPLAN [STATEMENT <n>] [PLAN [STRICT] (<items>)]` -
`admin`'s, autocommit only, from the template's namespace - changes plans
and no statement (GB-R7):

| form | effect |
|---|---|
| `REPLAN` | every stored plan is dropped and every statement that wrote no clause is derived again (setter `replan`) |
| `REPLAN STATEMENT <n>` | statement `n`'s stored plan is dropped and derived again; every other statement's stands. A statement that wrote a clause of its own runs under it again |
| `REPLAN STATEMENT <n> PLAN (...)` | statement `n` runs under the clause given (setter `admin`), in place of a stored plan or of its own clause; every other statement's stands |

The body is compiled whole under the plans that would stand, as at
registration, and the statement is refused where that compile is: a clause
the statement cannot take is refused at its byte in the `ALTER` - a clause
set on a `SELECT` the query layer or a `sys` view answers among them
(`NotImplemented`, §2); `STATEMENT
<n>` past the body's end is `InvalidArgument`, and a statement that takes
no clause `NotImplemented`, each at the ordinal's byte. The statement takes
the template DDL's claim (§2) and is refused `TxnConflict` where it is
held. A template with no
head, or one bound to a relation that is gone, is not replanned. The reply
is `ALTERED TEMPLATE name=<name> revision=<r> plans=<k>`.

**The row is replaced, not rewritten**: the new row is written under a
revision one higher (1 at `CREATE TEMPLATE`) and the older rows of the name
then removed - an administrator's plan's order - so a crash between the two
leaves both, **the newest row of a name is the template**, and a mount
comes up with the plans before or the plans after. A replace whose row is
no longer the name's newest - a `DROP`, or a `DROP` and a `CREATE`, came
between its read and its write - writes nothing and is refused
`TxnConflict`; the claim above is what keeps that from happening between
two statements of one instance. The schema word moves,
so no definition kept under the older plans is served on any core (§6); a
call in flight ends under the plans it began with.

## 5. `sys.templates`

The sixth declaration relation (oid 176, root page 21, superblock 43),
logged; a version-42 volume does not mount. The view `sys.templates`
(`sys-views.md` §4) answers one row per template: `name`, `namespace`,
`parameters`, `statements`, `state`, `problem`, `kept` and `kept_parses`
(§6), `revision` and `plans` (§4b), `source` (the statement, without the
head). `revision` is the row's - 0 for a `v1` head, NULL with none.
`plans` lists each statement that runs under a clause, `; ` between two:
its ordinal, the setter - `written`, `registration`, `replan`, `admin` - and
the clause; empty where every statement's arm is the call's. `state` is
**`bound`** (a
row with a head, every relation and view in it there), **`registered`** (a
row with no head: nothing of it was bound) or **`invalid`**, with `problem`
saying why: a row this build cannot read - a head naming a plan for a
statement that takes none among them - or a bound relation or view that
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
  the statement lexes and parses nothing. Its AST is a copy of the kept one,
  but for a write's expressions, which are read from the kept parse in place:
  an `UPDATE`'s SET expressions and an `INSERT`'s statement (one with `ON
  CONFLICT DO UPDATE` is copied) are typed with each hole answered from the
  bound values, and nothing is written into the kept AST. **What a kept
  parse answers is what the statement's bound text parses to, value for
  value** (`[quiet-wrong]`, EA-R1; pinned by
  `TemplateTest.AStatementRunFromItsKeptParseAnswersWhatItsBoundTextDoes`,
  which runs one series of calls both ways and compares every reply, the
  refusals' bytes included, and for a write's expressions by
  `AWritesExpressionsReadTheirHolesInPlaceAsItsTextReadsThem`). A statement
  keeps none, and runs its bound text as before, where the kept parse's own rules keep none - a form the
  query grammar reads, a hole its bind does not reach - and a call sends a
  statement to its text where an argument is no value a hole takes (`NULL`,
  `TRUE`, `FALSE`). `sys.templates`' `kept_parses` counts the statements a
  kept definition holds a parse for.
- **A kept parse holds no catalog state**: a statement's names are resolved
  at every compile, so a DDL on a relation a body names changes what the
  next call binds, never what the table serves.
- **A write's expressions are typed once a core** (`exec/kept_write.hpp`,
  `[quiet-wrong]`). Beside the parse, each core keeps an `UPDATE`'s compiled
  SET list and an `INSERT`'s typed expressions; a later call on that core
  gives their literals its values and runs each one's coercion again. They
  are served only over the very cached schema they were typed against, which
  every DDL replaces, and only to values of the same kinds; a value its type
  refuses is typed whole, so a refusal, its byte and its order are the
  text's. A statement whose SET or VALUES holds a subquery, or a hole whose
  value is part of a type (`ROUND(x, $p)`, a `CAST` of a bare numeric), is
  typed at every call. An `UPDATE`'s filled copy of its statement is kept
  there too, and each call writes its holes' values again, unless its
  `WHERE` holds time arithmetic, a boolean tree (`OR`, `LIKE`, an `IN` list)
  or a subquery; an `INSERT`'s filled rows are kept the same way, but for
  `ON CONFLICT DO UPDATE`. Kept under the same schema: a write's `RETURNING`
  list, which holds no value of a call, and an `UPDATE`'s compiled `WHERE`
  where it is comparisons with literals alone and each name in it is an
  integer compared with an `int64` column. A compared value computed from the
  call's integers (I10a) is a value of the call there, as a name is.
  One constant - a `SUBSTRING` of an
  argument, say - written in several of a statement's expressions is worked
  out once a run, by the first that reads it. A core holds the last call's
  values of a statement, strings included, until its next call or the
  definition's drop. Pinned by
  `TemplateTest.AWriteTypedOnceAnswersEachCallAsTypedAnew`,
  `TemplateTest.AConstantSharedByAStatementsExpressionsIsEachCallsOwn`,
  `TemplateTest.AWhereAndAPointReadCompiledOnceAnswerAsTheirText`,
  `TemplateTest.TwoSessionsShareACoresSlotAndEachCallAnswersItsOwn`,
  `SetExprTypingTest.AReboundTreeIsWhatTypingWithItsValuesGives` and
  `KeptParseTest.AnUpdateFilledAgainIsItsBindsOwnCopy`.
- **A refusal's byte is the stored source's either way** (FQ-R8): a
  statement run from its kept parse names a byte of the text that parse is
  of, and one the query layer answers - which reads the bound text again -
  a byte of that text; each is mapped back from the text it is of.
- **A body's `SELECT` of tuple key descents alone keeps its chain, once a
  core**, under the rules a named statement's is kept by (`protocol.md` §5,
  `exec/kept_chain.hpp`).
- **Not kept**: the relations a statement borrows, any other `SELECT`'s
  chain, a `DELETE`'s compiled form, and any other `WHERE` than the one
  above.

## 7. What is not built

- No compiled body: a call costs its statements' compiles, but for what §6
  keeps.
- Registration compiles and keeps nothing: the compile proves the body
  and names what it bound, and each call compiles again. What registration
  leaves to the call is §2's list.
- A stored plan is a clause, not a compiled form: a call still compiles
  each statement §6 keeps nothing of, under its clause. What stores no plan is §4b's list - an `INSERT`, a
  locking or carrying read, a write found by a window, an index's run or
  the walk, a `SELECT` the query layer answers - and those are planned at
  each call as an unregistered statement is.
- A derived plan is the search's answer at one moment: nothing derives it
  again when the statistics, the indexes or `join_order` change. `ALTER
  TEMPLATE ... REPLAN` is the only mover.
- No control flow but `OPTIONAL`'s skip (§4a), which follows the names a
  statement reads and nothing else. Carriage and the guard are §4a's, with what they do not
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
