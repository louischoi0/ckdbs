<p align="center">
  <a href="https://kdbs.dev">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="assets/brand/kdbs-logo-dark.svg">
      <img src="assets/brand/kdbs-logo-light.svg" alt="KDBS" width="240">
    </picture>
  </a>
</p>

<h3 align="center">An OLTP engine for short transactions:<br>fast, correct, and with plans that never change behind your back.</h3>

<p align="center">
  <a href="https://kdbs.dev"><b>Homepage</b></a> ·
  <a href="#quick-start"><b>Quick start</b></a> ·
  <a href="manual/README.md"><b>Manual</b></a> ·
  <a href="manual/sql/sql.md"><b>SQL reference</b></a> ·
  <a href="docs/README.md"><b>Design docs</b></a>
</p>

<p align="center">
  <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-E8380D">
  <img alt="Linux" src="https://img.shields.io/badge/platform-Linux-14213D">
  <img alt="Docker" src="https://img.shields.io/badge/docker-compose-14213D">
  <img alt="Status" src="https://img.shields.io/badge/status-active%20development-14213D">
</p>

---

**KDBS** is a userspace relational database engine written in C++20, built for one kind of work: **short, keyed transactions** — read a balance, debit it, write a ledger row, commit — run at high rate and never wrong. Ledgers, order books, payments, inventory and e-commerce checkouts are the workloads it is shaped around.

It is deliberately narrow. What a general-purpose database spends on breadth, KDBS spends on four things:

| | |
|---|---|
| **Short transactions, fast** | A transaction runs whole on its session's core over one write-ahead log with group commit; a templated transaction is one round trip. |
| **Correct, or refused** | Snapshot reads, durability the caller chooses, and rules on the data enforced by the engine on every write. A statement that cannot be answered correctly is refused, by name and byte. |
| **Templated transactions** | A whole transaction registered once, checked and planned at registration, and called by name. |
| **Deterministic plans, managed as data** | The engine never changes a statement's plan on its own. A plan is an object in the catalog — created, versioned by variant, altered, owned, audited and dropped — like a row. |

## Built for short transactions

An OLTP transaction touches a handful of rows by key and is over in microseconds; anything the engine does that is not that work is overhead. KDBS is organised so that a short transaction pays for little else.

- **One core, whole.** Every statement runs on its session's core, and a transaction belongs to one core from `BEGIN` to `COMMIT`. There is no cross-core commit protocol and no hand-off between threads inside a transaction; the one cross-core path is write-then-kick.
- **Thread-per-core, cooperative.** One reactor per core over C++20 stackless coroutines, a shared buffer pool and one write-ahead log for the instance. A `SELECT`'s page read that would wait is handed to the disk queue and its statement parked, instead of blocking the core.
- **Keyed access is the fast path.** Every row carries a 48-bit tuple key (the *Keystone*), so a point read or write is one descent of a clustered B+ tree. A write that names a unique key whole descends by it; a list of keys is one descent per key.
- **Fixed-length rows.** An `UPDATE` rewrites its row in place; long values spill to an immutable side store.
- **A lean log.** Row records and undo are logged packed, a commit syncs only the log segments written since their last sync, and durability is chosen per transaction — `strict`, `group` or `relaxed` — with the loss window stated.
- **One round trip per transaction.** Over the KWP/1 binary protocol a named statement's parse is kept, rows stream while a `SELECT` runs, and a [templated transaction](#templated-transactions) runs a whole multi-statement body from a single `CALL`.

## Templated transactions

A service or an AI agent rarely needs free-form SQL: it runs the same few transactions with different values — check a balance and debit it, reserve stock and record the order. A **templated transaction** registers such a body once, under a name; the caller sends only the name and its arguments.

```sql
CREATE TEMPLATE transfer (src int64, dst int64, amt decimal(18,2)) AS
  SELECT balance INTO $bal FROM accounts WHERE id = $src FOR UPDATE;
  CHECK ($bal >= $amt);
  UPDATE accounts SET balance = balance - $amt WHERE id = $src;
  UPDATE accounts SET balance = balance + $amt WHERE id = $dst;
  INSERT INTO transfers (src, dst, amt) VALUES ($src, $dst, $amt);
END;

CALL transfer(41, 7, 100.00);   -- one round trip, one transaction
```

- **One call is one transaction.** The engine begins it, runs every statement and commits. If any statement is refused, the whole call is rolled back, and the error names the template, the statement and the byte. No transaction outlives a call, and the caller keeps no session state between statements.
- **Read-modify-write without a race.** A carried value (`INTO $bal`) comes from a row the call holds with `FOR UPDATE`, and a guard (`CHECK`) reads only the call's own values, so no other writer changes that row between the read and the write.
- **Checked before the first call.** `CREATE TEMPLATE` binds and compiles every statement without running any. An unknown table or column, or a mistyped expression, is refused at registration rather than in production. While the template exists, the tables and columns it is bound to cannot be dropped or renamed.
- **The plan is fixed at registration.** Each `UPDATE`, `DELETE` and plain `SELECT` runs under a plan stored with the template — its own `PLAN` clause, or the key, index or chain the engine finds at registration, proved by a compile. Statistics never move it; only `ALTER TEMPLATE ... REPLAN` does.

**Where this is going:** templates are the unit KDBS optimises for — near native-code execution of registered transactions, with an agent tuning each operation's plan and the engine caching its compiled form. Today the engine keeps each template's definition and statement parses in memory and still compiles each statement at a call; no compiled body is kept yet ([`docs/spec/template.md`](docs/spec/template.md) §7).

## The engine does not change your plan

Most databases re-plan a statement whenever their statistics drift, so a query that was fast yesterday can pick a different join order or access path today, with no change to the query, the schema or the application. For a payment path that is an outage with no diff.

**In KDBS, a plan changes only when someone changes it.**

- **Chosen once, then kept.** Under the default `join_order = fixed`, the order the engine chooses for a statement shape (the statement without its literals) is captured the first time it has the statistics to choose, written to `sys.plans`, and reused at every later run and after a restart — whatever the statistics do afterwards.
- **Statistics move only when an operator moves them.** A relation's managed statistics are gathered, locked, published, restored, exported and imported by statements; nothing publishes them on its own. Exported from one instance and imported into another, a statistics object gives the planner the same figures on both.
- **Every override is explicit and ranked.** From strongest to weakest: a statement's own `PLAN` clause or a template's stored plan; an administrator's plan; a plan made by a holder of the `plan` capability; the captured order; the engine's search. Each run's source is visible (`ANALYZE`, `sys.statement_stats.plan_source`).
- **Advice is advice.** `ADVISE PLAN` reports what the cost model would choose now and what it would save (`cost_ratio`), and hands back a ready `CREATE PLAN`. Nothing is applied until someone runs it.
- **A plan never changes a result.** A plan chooses order and access; it never forces an access the statement cannot use, and the rows are the same under every variant and every pin. A plan that cannot serve a particular call is declined for that call, visibly — or refused, under `PLAN STRICT`.

If you want the engine to keep choosing, say so: `SET JOIN_ORDER planned` re-plans at every run, and `written` runs relations in the order written.

## Plans are managed objects

A plan in KDBS is not a hint in a comment or an internal cache entry. It is a named object in the catalog with a lifecycle, the same way a row or an index is — so a DBA, a deployment script or an AI agent can manage it as data.

```sql
-- One statement shape, two plans, chosen by the call's own values.
CREATE PLAN p_loans FOR
  SELECT u.name, l.amount FROM users u JOIN loans l ON l.user_id = u.id
  WHERE u.id BETWEEN 100 AND 164
VARIANT narrow WHEN ARG(2) - ARG(1) <= 64
  ORDER (u, l) ACCESS l INDEX loans_user_idx
VARIANT wide ELSE
  ORDER (l, u) ACCESS l SCAN, u TUPLE_KEY;

ALTER PLAN p_loans REPLACE VARIANT wide ELSE ORDER (u, l) BUILD l ON;
ALTER PLAN p_loans DISABLE;
SHOW PLANS;
```

| A plan is | Which means |
|---|---|
| **Keyed by statement shape** | It applies to every statement of that shape, literal or bound — one plan per shape. |
| **Variant by argument** | `WHEN` rules over the call's values (`ARG(k)`) pick a variant, so a narrow range and a wide one can run differently under one plan. |
| **Precise** | It fixes the join order, and may pin how each relation is read (`TUPLE_KEY`, `INDEX <name>`, `CABIN (<column>)`, `SCAN`, or `NOT` one of them) and whether a join builds its inner side (`BUILD ... ON/OFF`). `UPDATE` and `DELETE` take plans for how they find their rows. |
| **Durable** | A plan is a logged row of `sys.plans`; `CREATE PLAN` is answered once durable, and plans are in force again after a restart. |
| **Owned and bounded** | `CREATE`/`ALTER`/`DROP PLAN` need `admin` or the `plan` capability — a grant for a tuning client or an agent that writes no row and changes no setting. A holder's plans are its own, capped in number and rate, and an administrator's plan stands over them. |
| **Recorded** | Every plan statement a holder runs is a row in `sys.lever_log` (memory-resident) and a line in the server's log: who, when, which plan, and whether it was refused. |
| **Dependency-tracked** | An administrator's enabled plan keeps its tables and the indexes and Cabins it names from being dropped; a rename that puts a plan out of reach shows it `invalid` instead of letting it silently misapply. |

Statistics are managed the same way: a relation's statistics object has a published version the planner reads, a pending one it does not, the last replaced versions to restore, and a lock — moved only by `GATHER`, `PUBLISH`, `RESTORE`, `LOCK`, `EXPORT` and `IMPORT STATISTICS`. See the [SQL reference](manual/sql/sql.md) and [`docs/spec/plan-stats.md`](docs/spec/plan-stats.md).

## Correctness

Fast is worthless if it is wrong. Every reader in KDBS is a commit-LSN snapshot; a commit whose log write was appended but whose sync failed is reported `UNKNOWN_OUTCOME`, never as success; and recovery at mount replays the log and heals a torn page from its logged image. The storage, log, recovery and statement paths run under a deterministic crash-simulation harness, reconciled against an oracle.

Rules the data must obey are declared in the schema and enforced by the engine on every write, whoever writes — a service, a script or an agent:

```sql
-- No flight is sold past 180 seats.
CREATE ASSERTION seat_cap ON bookings GROUP BY (flight_no) CHECK COUNT(*) <= 180;

-- An order is finalized only after it was checked.
CREATE TRANSITION order_status ON orders(status)
  ON INSERT ('NEW')
  ON UPDATE ('NEW' => 'CHECKED', 'CHECKED' => 'FINALIZED');
```

Group bounds (`CREATE ASSERTION`), legal state changes (`CREATE TRANSITION`), foreign keys, unique indexes, and one live row per tuple key at a time are all enforced in the engine. Refusals are built to be acted on: one caused by a token names that token's byte position, and every refusal says whether the statement was wrong (`InvalidArgument`), understood but not built (`NotImplemented`), or outside what the architecture admits (`Unsupported`).

## Inside the engine

| | |
|---|---|
| **Keystone** | Every row's 48-bit tuple key. A relation is a clustered B+ tree on it, or a heap (`CREATE TABLE ... HEAP`) whose rows are found by key through a Keystone index. |
| **Cabin** | A lookup structure on a column or expression such as `DATE(ts)`, covering only the values queries actually asked for, with no index-style write cost for the rest. Dropping a value's set changes no result. |
| **Waystone** | For a query shape an operator opts in, the engine remembers where the last run found its rows and looks there first. A wrong or missing trail costs time, never a result. |
| **Step chains** | A statement compiles to a chain of lookups, probes, ranges and scans; the one search the engine makes is an inner-join block's order, and that choice is captured as above. |
| **Recovery and backup** | One WAL stream, recovery at mount, server-side or snapshot backups, WAL archive and point-in-time restore. |

## Quick start

### Try it with Docker

```sh
git clone https://github.com/louischoi0/ckdbs && cd ckdbs
docker compose run --rm cli
```

This builds the image, starts the server and opens a SQL prompt. To run the server alone, use `docker compose up -d kds`; it listens on `127.0.0.1:15432` and keeps its data in the `kds-data` volume.

### Build from source

Requirements: Linux, CMake ≥ 3.20, a C++20 compiler and OpenSSL 3.

```sh
scripts/build.sh                                # build into ./build
scripts/test.sh                                 # build and run the test suite
./build/kds_server --config kds.conf.sample     # data file kds.db, port 15432
python3 tools/ckdbs_cli.py                      # interactive SQL client
```

### First statements

```sql
CREATE TABLE accounts (id int64, owner varchar, balance decimal(10,2));
INSERT INTO accounts (owner, balance) VALUES ('alice', 100.00);   -- the tuple key is issued
SELECT * FROM accounts WHERE id = 1;
```

Configuration, operation and backup are in the [server manual](manual/server/server.md).

## Documentation

| For | Read |
|---|---|
| Writing SQL, templates and plans | [SQL reference](manual/sql/sql.md) |
| Running and configuring the server | [Server manual](manual/server/server.md), [Backup and restore](manual/server/backup-restore.md) |
| Writing a client (KWP/1 wire protocol) | [Client manual](manual/client/client.md) |
| Templated transactions, in depth | [`docs/spec/template.md`](docs/spec/template.md) |
| Plans and statistics, in depth | [`docs/spec/plan-stats.md`](docs/spec/plan-stats.md) |
| The Cabin controller | [Cabin controller manual](manual/cabin-controller/cabin-controller.md) |
| How the engine works inside | [Design specifications](docs/spec/), starting with [`heap-and-tuple.md`](docs/spec/heap-and-tuple.md) |
| What is missing, and what a restart loses | [Known gaps](docs/inflight/known-gaps.md) |
| Ideas not yet built | [Concept notes](docs/conceptnotes/) |

## What KDBS is not

Not a data warehouse, not a general-purpose SQL database and not a dialect-compatibility layer. If the workload is analytical scans over wide history, use a column store. If it is a high rate of short transactions over living data that must never be wrong — and whose plans must not move on their own — KDBS is built for that.

## Status

Under active development. Read the [known gaps](docs/inflight/known-gaps.md) before relying on any behaviour; the [manual](manual/README.md) is maintained against the code, and the known gaps list what it does not yet cover. Binaries and settings use the `kds` prefix (`kds_server`, `kds.conf`).

**Terminology.** The 48-bit row identity is called the **tuple key**, never the *primary key*: it is a row's identity, not a business key. A single `int64 PRIMARY KEY` declared first is the tuple key; any other primary key is a key over it.

---

<p align="center">
  <a href="https://kdbs.dev">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="assets/brand/kdbs-symbol-dark.svg">
      <img src="assets/brand/kdbs-symbol-light.svg" alt="KDBS" width="28">
    </picture>
  </a><br>
  <sub><a href="https://kdbs.dev">kdbs.dev</a></sub>
</p>
