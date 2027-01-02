# KDS Client Manual

How to talk to `kds_server` from client code: the wire protocol, reply
shapes, error handling and retry rules, and the bundled client tools.
Verified against `docs/spec/client-manual.md`, `include/kds/server/tcp_server.hpp`,
`src/server/command_dispatcher.cpp` and `tools/ckdbs_cli.py` as of
2026-08-10. For what you can *say*, see `manual/sql/sql.md`; for running
the server, `manual/server/server.md`.

> **The wire is KWP/1 since 2026-08-31** (`docs/spec/protocol.md`, milestone
> KW): the default port speaks binary length-prefixed frames, and the
> newline protocol described below survives only on `debug_text_port`,
> which defaults to 0 — no socket at all.
>
> **What that changes for a client author** is the framing and nothing
> else: the reply *shapes* in §3, the error tokens in §4 and every retry
> rule below are the engine's own semantics, and they are the same over
> frames. `tools/ckdbs_cli.py` speaks KWP and renders those same strings
> client-side, which is why the tools in §6 are unchanged. Write a new
> client against `docs/spec/client-manual.md` §2 and §5, and read this file
> for the semantics.

---

## 1. Connecting

Plain TCP, **loopback only**, port `15432` by default, speaking KWP/1.
TLS and SCRAM are available and off by default.

```sh
python3 tools/ckdbs_cli.py                  # interactive REPL, over KWP/1
python3 tools/ckdbs_cli.py PING             # → PONG
```

The `printf 'PING\n' | nc` one-liner that used to work here needs the
newline debug surface, so it needs a server started with
`debug_text_port` set and `--text` on the CLI. **`STOP` is still a
newline command**, so an instance with no debug port open cannot be
stopped that way; sending `STOP` as an ordinary statement over KWP does
work.

Multiple clients may connect at once; they are served **concurrently but
cooperatively on one thread** — no client blocks another, and no two
requests are ever handled in parallel (`tcp_server.hpp`). A note in older
docs that only one connection is served at a time is stale.

## 2. Wire protocol

**KWP/1 is normative** — `docs/spec/client-manual.md` §2 describes the
frames and §5 says how to write a client. What follows is the **newline
debug surface**, kept because the reply shapes below are what
`ckdbs_cli.py` renders on either protocol and what the rest of this file
parses.

- One command per line in, terminated `\n` (a trailing `\r` is tolerated,
  so CRLF clients work).
- **Exactly one reply line back per command**, `\n`-terminated, never
  containing a raw newline byte.
- ASCII/UTF-8; keywords case-insensitive.
- Strictly serial per connection: send a line, read one reply, then send
  the next. No pipelining contract beyond that, no request ids, no
  out-of-order replies.
- Errors are ordinary reply lines prefixed `ERR ` — there is no separate
  error channel, and a malformed line never closes the connection.

**The `\n` escape convention.** Multi-section replies (SELECT rows,
`SHOW ...` listings, `DESCRIBE` columns) keep the one-line contract by
joining sections with the **literal two characters `\` `n`**, not a real
newline byte. A client that renders for humans unescapes them
(`ckdbs_cli.py`'s `format_reply()` does); a client that does not will see
the literal `\n` inline, which is still parseable. Binary-capable payloads
(`SHOW PAGE ... VALUES`) are hex-encoded for the same reason — a tuple can
contain a raw newline byte.

## 3. Reply shapes

The full per-command table is `docs/spec/client-manual.md` §2 (wire protocol) and Appendix A (debug surface); the shapes a
client parses:

| Statement | Success reply |
|---|---|
| `PING` | `PONG` |
| `INSERT` (one row) | `INSERTED oid=<n> id=<n> page=<n> slot=<n>` — the engine-assigned tuple key comes back as `id=` |
| `INSERT` (multi-row `VALUES (...), (...)`) | `INSERTED oid=<n> rows=<n> first_id=<n> last_id=<n>` — the id range, with no contiguity promise; over `max_insert_rows` (1024) refuses whole |
| `DROP TABLE` | `DROPPED TABLE <name> oid=<n>` — catalog-scoped; RESTRICTs on assertions and referencing FKs |
| `ALTER TABLE ... RENAME ...` | `RENAMED TABLE <t> TO <new>` / `RENAMED COLUMN <t>.<old> TO <new>` — catalog-only |
| `ALTER TABLE ... ADD COLUMN ...` / `DROP COLUMN ...` | `ADDED COLUMN <t>.<col>` / `DROPPED COLUMN <t>.<col>` — catalog-only, transactional |
| `ALTER TABLE ... ALTER COLUMN ... TYPE ...` | `ALTERED COLUMN <t>.<col> TYPE <type>`, and for a conversion `: <n> row(s) converted, now column <i> of <m>`, then any Cabin it dropped |
| `UPDATE` / `DELETE` | `UPDATED <n>` / `DELETED <n>` (rows affected) |
| `SELECT` | header line, then one `\n`-escaped comma row per match (per group when aggregated; groups in first-seen order) |
| `CREATE TABLE` (SQL form) | `CREATED oid=<n> ...` |
| `CREATE INDEX` / `CABIN` / `PATTERN` / `ASSERTION` | `CREATED <KIND> name=... ...`, possibly with `\n`-escaped `WARN ...` sections |
| `BEGIN` / `COMMIT` / `ROLLBACK` | `BEGIN trx_id=<n> isolation=<s> durability=<c>` / `COMMIT trx_id=<n>` / `ROLLBACK trx_id=<n>`; a `READ ONLY` transaction answers `BEGIN trx_id=none isolation=<s> access=read only` / `COMMIT trx_id=none` / `ROLLBACK trx_id=none` |
| `LOCK ADVISORY` | `LOCK ADVISORY`, one row affected, or `LOCK ADVISORY BUSY`, none: `IF AVAILABLE` met a holder and **the lock is not held** (§5). The first is a prefix of the second: compare the whole line |
| `WARM` | `WARM`, no row affected, before any page is read, whether or not the server has the option on |
| `SET ISOLATION LEVEL` | `SET isolation=<s>` |
| `SET DURABILITY` | `SET durability=<c>` |
| `SET PRIORITY` | `SET priority=<level>` |
| `SHOW <X>` | a count line (`tables=<n>`, `indexes=<n>`, ...) then one `\n`-escaped section per row |
| `DESCRIBE <t>` | summary line (`oid= root_page_id= clustered_type= next_id= ... budget_used=`), then one section per column |
| `SYNC` | `OK synced` |
| `STOP` | `OK bye`, then the server closes the socket |

A `WARN` section on a successful CREATE is advice, not failure — e.g. a
pattern body with no replayable step, or an index superseding a Cabin.

## 4. Errors and retries

Error grammar (`server::ErrorReply` — a compatibility surface; the token
spellings will not change):

```
ERR <TOKEN> retryable=<0|1> <message>     for the coded errors
ERR <message>                             for everything else
```

**`ERR TXN_CONFLICT retryable=1 ...` is the one error worth
special-casing.** It means another transaction wrote a row this one
wanted — first-updater-wins, and no partial recovery — or that a wait for a
lock closed a cycle or reached its bound (`LOCK ADVISORY`, §5). A writer that meets
an undecided holder waits for its decide rather than being refused
(`docs/spec/txn.md` §5), so a conflict reaching a client is one no wait
could resolve; a read-committed session that loses four statements in a
row to a row committed after their view has its next such statement run
again by the engine with the row claimed first - after waiting, where
another core's commit still hides the one it lost to, until a new view
can see it - so a retry loop cannot lose the row without bound. Inside
an explicit `READ COMMITTED` transaction that re-run is taken at the first
such loss, so the transaction's earlier writes stand and it is not
failed; a loss after the statement's re-run has claimed its row, a
statement that had already written a row, or a wait that reached the lock
fault net is still answered. When a conflict does reach you, the correct response is always:
`ROLLBACK`, then retry the whole transaction.
After a conflict inside an explicit transaction the session is **failed**
and answers only `ROLLBACK`/`ABORT`/`SYNC`/`STOP`/`PING` until rolled
back - except a statement-owned DDL lock's refusal: a `TXN_CONFLICT`
refusing `CREATE ASSERTION`, `CREATE TRANSITION` or an `ALTER TABLE`
rename its relation fails nothing, and when the session's own transaction
holds that relation, the response is to end the transaction, then re-issue
the statement. The same token (retryable) is used for constraint checks that met
an in-flight writer.

Not retryable — retrying will fail identically:

- `ERR FK_VIOLATION retryable=0 ...` — missing parent, or a live child on
  parent DELETE.
- `ERR ASSERTION_VIOLATION retryable=0 ...` — the write would exceed a
  declared ceiling; the message names the group and the *enforced* bound.
- Every plain `ERR <message>`: parse refusals (with byte positions),
  unknown names, `CardinalityViolation` (scalar subquery returned >1 row),
  `ResourceExhausted` (the `max_rows_touched` budget), and the rest of
  `manual/sql/sql.md` §8.

A client retry loop should key on the literal token `retryable=1` and
nothing else.

## 5. Sessions and transactions, client view

- **Autocommit by default**: each statement is its own transaction and its
  reply means the configured durability class was honored.
- Explicit transactions are per connection (`BEGIN` ... `COMMIT`); two
  clients never share one. No nesting, no savepoints.
- A failed statement inside an explicit transaction poisons it (see §4); a
  failed autocommit statement unwinds fully by itself.
- Closing the connection with a transaction open **rolls it back** — do
  not use disconnect as commit.
- Isolation: `READ COMMITTED` default, `REPEATABLE READ` available per
  session (`SET ISOLATION LEVEL`, takes effect next transaction) or per
  transaction (`BEGIN ISOLATION LEVEL ...`).
- **For several reads from one snapshot, say so: `BEGIN READ ONLY
  ISOLATION LEVEL REPEATABLE READ`.** A plain `BEGIN` draws a transaction
  id and logs a begin and an end record even when it writes nothing; if it
  also took no `FOR UPDATE` lock, its `COMMIT` logs no commit record. A `READ
  ONLY` one holds only its snapshot: no id and no record. Under `group` or
  `strict` either `COMMIT` waits, asking for a sync, only where what it read is
  not yet durable; under `relaxed` it does not wait. Every write inside a `READ ONLY` one is refused
  `ERR READ_ONLY_TRANSACTION retryable=0 ...` and the transaction stays
  usable. A `readonly` connection's `BEGIN` is `READ ONLY` without saying
  so. An open one holds the server's undo history like any transaction
  and is ended at the same lifetime ceiling, so keep it short. Over KWP,
  send `BEGIN READ ONLY` as a statement: `C_TXN_BEGIN` has no access
  byte.
- **To write a value computed from one you read, read it with `FOR
  UPDATE`** (`manual/sql/sql.md` §4). Under `READ COMMITTED` every
  statement takes its own snapshot, so `SELECT balance ...` followed by
  `UPDATE ... SET balance = <computed>` overwrites a commit that landed
  between the two, with no error. `BEGIN; SELECT ... WHERE id = k FOR
  UPDATE; UPDATE ...; COMMIT` holds the row from the read: another
  session's locking read or write of it waits for your `COMMIT`, and then
  sees your value. Where the new value is an expression over the old
  (`SET balance = balance - 10`), one `UPDATE` needs no read at all and is
  cheaper. What the locking read costs a client:
  - **It can be refused `TXN_CONFLICT` with `retryable = 1`** (§4), which
    fails the transaction: `ROLLBACK` and run the whole transaction again,
    the read included.
  - **It holds what it read until `COMMIT`**, so read the shared row
    last, as you would write it last (below), and do not wait on a user
    while holding it.
  - **Lock by a key**: the tuple key (`WHERE id = k` or `IN (...)`), a
    range of it, or an indexed column. Any other predicate walks the
    whole relation.
  - It is a `SELECT` on the wire - a description, rows, `SELECT` as the
    completion - but its rows arrive together at the end, not as the
    statement runs.
  - It does not keep a foreign key's children out of the row it holds.
- **To let one transaction at a time do a piece of work that no single row
  stands for, take an advisory lock**: `LOCK ADVISORY <class>, <id>`
  (`manual/sql/sql.md` §5). The engine keeps two transactions from holding one
  key at once, unless both hold it `SHARED`; everything else is the
  application's to keep:
  - **Every code path that does the work takes the same key**, and a path that
    writes takes it `EXCLUSIVE`, the default. The engine refuses no write made
    without it, so one path that skips the lock undoes it for all of them, with
    no error. Give each kind of work its own class, in one place in the code.
  - **Take it first, right after `BEGIN`**, before the reads the work decides
    from: what was read before the grant can be older than the previous holder's
    commit. Under `REPEATABLE READ` the engine refuses a new key after the first
    read or write; under `READ COMMITTED` it does not, and the order is yours.
  - **Do the work's reads and writes in the transaction that holds the lock**, on
    its connection. If the server takes the lock away, those writes are rolled
    back with it; writes made on another connection stand.
  - **Take several keys in one order everywhere**, lowest first. Two
    transactions that take them in opposite orders deadlock, and one is refused.
  - **Give the wait room for the whole queue**: a `WAIT` longer than the work under
    the lock times the sessions that may ask at once, wait and work together inside
    `txn_lifetime_ceiling_ms`. That is room and no promise of a turn: a new ask can
    be granted ahead of a waiting one, and `SHARED` holders that overlap can keep an
    `EXCLUSIVE` ask waiting past any bound. A refused ask gives up its
    turn, and its next one usually stands behind the others. Measured with 50 ms of work and
    32 sessions on one key (`bench/v3.7.11/results-txn-ac-001-close-v3.7.11-75-g9243e9461.md`):
    under the default 1,000 ms the key served as many transactions as under
    `WAIT 10000 MS`, but in each round at least 6 of the 32 sessions finished none in
    10 s, where under the longer wait each finished 7 or 8.
  - **Where the thing locked is one row, `SELECT ... FOR UPDATE` is cheaper**
    (`manual/sql/sql.md` §4): it locks and reads in one round trip, and an
    advisory lock is held for one more.
  - **Read the answer of `IF AVAILABLE`.** A busy key is a success with zero rows
    affected and the tag `LOCK ADVISORY BUSY`. *[quiet-wrong] if unread: the
    client goes on without the lock and nothing says so.* Go on only where the
    count is 1.
  - **On `retryable = 1`** - the bound reached, or a deadlock - send `ROLLBACK`,
    pause, and run the whole transaction again from `BEGIN`. The pause, longer
    each time and partly random, keeps waiters from meeting again at once. After
    any other error that fails the transaction, send `ROLLBACK` too.
  - **Hold it briefly.** The transaction's age counts from `BEGIN`, the wait for
    the lock included, and past `txn_lifetime_ceiling_ms` (60 s by default) the
    server rolls the transaction back and **the lock goes with it**, as it does
    when the connection closes. Another client may hold the key before this one
    learns. Its next statement, `COMMIT` included, is refused as past the ceiling
    (`RESOURCE_EXHAUSTED`, `retryable = 0`), while `PING` and `SYNC` still
    answer. Nothing was committed: `ROLLBACK`, and run it again only if it can
    finish in time.
  - **So the lock alone does not guard work outside the database** - a file, a
    call to another service: a holder that stalls and loses the lock can still
    act after its successor. **The transaction id is not a fencing token**: each
    core hands ids out of its own range, so a later holder's id can be the
    smaller. Where the outside system can refuse an old token, make one in three
    steps:
    1. with the lock held, raise a count in a row on a second connection, read it
       in the same transaction, and commit it `strict` or `group`;
    2. send the same `LOCK ADVISORY` again on the first connection;
    3. use the count only if that is granted. A holder that lost the lock is
       refused there.

    A count raised in the lock's own transaction does not serve: its rollback
    undoes it, and the next holder gets the same number.
- A `recv()` of zero bytes means the server closed the socket (after
  `STOP`, or a crash) — reconnect, do not spin.
- **Write the row many transactions share last.** An `UPDATE` holds its
  row from the statement to the transaction's end, so a transaction that
  debits a shared row - an account, a counter, a stock level - and then
  does other work keeps every other writer of that row waiting for all of
  it. Put that `UPDATE` last. Measured on one host at `cores = 4`, 8
  sessions each debiting one shared row and writing eight rows of its
  own, `group` durability, 6 s cells, the median of three
  (`bench/v3.4.7/results-cq-s0-premise-v3.4.7-13-g92449e65.md`):
  `1,571 tps` with the debit first, `4,447 tps` with it last, against
  `4,402 tps` for sessions that share no row. What it does not do:
  - **It trades waiting for retries.** `2.5 %` of those transactions were
    refused `TXN_CONFLICT` with `retryable = 1` (§4) with the debit last,
    against `1.4 %` with it first. Those figures predate the engine's
    re-run of a read-committed statement (§4) and are not re-measured.
  - Under `strict` durability above one core the row is held across the
    commit's sync, and the last-written form reaches about a third of
    the unshared figure (`1,300 tps` against `3,827 tps`).
  - Sending the debit and `COMMIT` in one write over KWP (`EXECUTE`,
    `C_SYNC`, `C_TXN_COMMIT`, then both answers read) saves a round trip
    and no more: `4,437 tps`, with `3.3 %` refused.
  - A transaction that must know the debit's outcome before its other
    work, or that waits on its user after the debit, cannot reorder and
    pays the wait.
  - A transaction that writes two shared rows writes them in one fixed
    order, or the deadlock detector refuses one of two that meet.

## 6. Data rules a client must know

- **An `INSERT` names a row's tuple key or leaves it out**, row by row; the
  engine issues one left out, and the reply's `id=<n>` is the key either way. It
  is 1 to 2^52 - 1, so a language whose numbers are doubles holds it exactly.
  Where the table's primary key is not one `int64` first column, `id=` is the
  row's `keyidentity`, which is what a child's foreign key column holds
  (`manual/sql/sql.md`, Choosing a primary key).
- **A column is `NOT NULL` unless declared `NULL`.**
- **Ordering and pagination is
  `[ORDER BY <col> [ASC|DESC] [, ...]] [LIMIT <n>] [OFFSET <m>]`**
  (V09 2026-08-10; general ordering 2026-08-11), each clause optional, in
  that order, on non-aggregated top-level SELECTs. `ORDER BY` takes any
  columns, up to eight keys, each with its own direction; ties keep the
  order the engine would have emitted anyway, so a paged client sees a
  stable order across requests. Two costs worth designing around:
  ordering by the tuple key ascending is free, every other order is a
  real sort; and a *sorted* `LIMIT` bounds what you receive but not what
  the engine reads. No cursors: a reply still streams whole, so prefer
  keyset form (`WHERE id > <last seen> LIMIT n`) over a growing `OFFSET`.
  Groups come back in first-seen order; ordering them is still refused.
- **Decimals render at declared scale, always** — a client that parses
  `avg(amt)` at scale 2 can rely on scale 2 forever. `DATE` renders
  `YYYY-MM-DD`, `TIMESTAMP` as UTC.
- Statements are one line: a multi-line SQL string must be flattened
  before sending (the bundled tools do this).

## 7. Bundled clients

**`tools/ckdbs_cli.py`** — the reference client and REPL:

```sh
ckdbs_cli.py                                  # REPL
ckdbs_cli.py "SELECT * FROM accounts WHERE id = 1"   # one-shot
ckdbs_cli.py -f schema.sql -f load.sql > out.txt     # scripts; ';'-separated
cat report.sql | ckdbs_cli.py -f -            # from stdin
ckdbs_cli.py --host 127.0.0.1 --port 15432 SHOW TABLES
```

It ships lines verbatim and unescapes `\n` sections for display; SELECT
replies render as a table (pandas when installed). A script file with no
`;` is read one-statement-per-line.

**`tools/run_sql.py`** — script runner with inline expectations, the
ad-hoc test harness:

```
-- expect: <text>     next statement's reply must contain <text>
-- reject: <text>     ... must NOT contain <text>
-- error: <text>      ... must be an ERR containing <text>
-- rows: <n>          ... must hold exactly <n> data rows
```

## 8. Writing your own client

Minimum viable client in any language: open a TCP socket to
`127.0.0.1:15432`; per command, write `<line>\n`, then read and buffer
until a `\n` arrives — everything before it is the whole reply.
`ckdbs_cli.py`'s `ServerConnection` class is a ~15-line reference
implementation. A robust client additionally handles: zero-byte reads
(server gone), the `retryable=1` retry loop of §4, unescaping `\n`
sections, and flattening multi-line statements.
