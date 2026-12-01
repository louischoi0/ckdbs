# Templated transactions

Current contract only (`CLAUDE.md`). The work order is
`instructions/v3.2.0/workorder-fq-templated-transaction.md`; the concept is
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
  `DELETE` or a `SELECT`. Refused, each at its byte:
  - `BEGIN`, `START`, `COMMIT`, `ROLLBACK`, `ABORT`, `SAVEPOINT`, `RELEASE`,
    `SET`, `USE`, `RESET`, every DDL, `PURGE`, `REINDEX` and `CALL`:
    `Unsupported` (one call is one transaction, begun and ended by the call);
  - a `SELECT` that is not the body's last statement: `NotImplemented` (its
    rows would reach nobody);
  - `RETURNING` on a body's write: `NotImplemented` (a call answers one
    result at most, its last `SELECT`'s);
  - `CHECK` and `WITH`: `NotImplemented`.
- **What registration proves of the body**: its shape, as above; that every
  `$name` is a declared parameter; and, for each write, that it parses with
  a literal of each parameter's class in its holes and that its target
  relation resolves. **A statement's bind and compile are the call's**: a
  column that does not exist, a mistyped expression and everything a
  `SELECT` can be refused for are refused at the call (§4), not here. A
  statement's plan clause (`PLAN (...)`, FO) is the statement's and is read
  at the call.
- The row holds the `CREATE TEMPLATE` statement verbatim; a source longer
  than one var-heap value is refused `NotImplemented`.

`DROP TEMPLATE <name>` removes the row: admin, autocommit only, `NotFound`
where there is none.

## 3. What a template holds in place

A relation or a view a template's body **names** is refused its `DROP
TABLE` / `DROP VIEW`, its `ALTER TABLE ... RENAME TO`, and its columns'
`RENAME COLUMN` and `DROP COLUMN`, naming the template (RESTRICT, CN-11 O9).
`ADD COLUMN` is admitted.

**"Names" is decided by the body's text**, since a body is not bound at
registration: a body names a relation where it writes the relation's name as
an identifier - as a relation or as anything else, a column of that name
included - and the template was created in the relation's namespace or
writes that namespace's name too. The rule errs toward refusing.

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
2. for a template that does not exist - `NotFound`;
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
one count per statement - rows affected for a write, rows returned for the
`SELECT` - preceded by the last statement's rows where it is a `SELECT`.
`rows_affected` is the writes' sum.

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

## 5. `sys.templates`

The sixth declaration relation (oid 176, root page 21, superblock 43),
logged; a version-42 volume does not mount. The view `sys.templates`
(`sys-views.md` §4) answers one row per template: `name`, `namespace`,
`parameters`, `statements`, `state` (`registered`, or `invalid` for a row
this build cannot read, with `problem`), `kept` and `kept_parses` (§6),
`source`.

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
- No plan fixed at registration and no `ALTER TEMPLATE ... REPLAN`: a body
  statement's plan is chosen at each call as an unregistered statement's is
  (`join_order`, an administrator's plan, its own clause).
- No `CHECK`, no value carried from one statement into the next, no control
  flow.
- No per-template privilege: registering is `admin`'s, and a call needs the
  rank its body's statements need.

The gaps are listed in `docs/inflight/known-gaps.md`, "Templated
transactions (FQ)".
