<p align="center">
  <a href="https://kdbs.dev">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="assets/brand/kdbs-logo-dark.svg">
      <img src="assets/brand/kdbs-logo-light.svg" alt="KDBS" width="240">
    </picture>
  </a>
</p>

<h3 align="center">An OLTP database engine that keeps the invariants<br>so the application does not have to.</h3>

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

**KDBS** is a userspace database engine written in C++20 for online transaction processing: keyed reads and writes, short transactions, joins along key chains, and durability the caller chooses. It keeps its feature surface narrow and spends what that saves on two things: **the rules the data must obey**, declared in the schema and enforced by the engine on every write, and **acceleration that can never change a result** — structures the engine consults for speed, any of which can be deleted without a query returning a different row.

## Why KDBS

Every application keeps a list of things it must never get wrong: no duplicate ids, no group over its limit, no state change that skips a step. Usually each rule is re-checked in every service that writes. KDBS puts these rules **in the schema, enforced by the engine**, so nothing that writes to the database — a service, a script, an agent — can break them.

```sql
-- No flight is sold past 180 seats, whoever writes and on whatever core.
CREATE TABLE bookings (id int64, flight_no int64, passenger varchar);
CREATE ASSERTION seat_cap ON bookings GROUP BY (flight_no) CHECK COUNT(*) <= 180;

-- An order is finalized only after it was checked.
CREATE TABLE orders (id int64, status varchar(16));
CREATE TRANSITION order_status ON orders(status)
  ON INSERT ('NEW')
  ON UPDATE ('NEW' => 'CHECKED', 'CHECKED' => 'FINALIZED');

INSERT INTO orders (status) VALUES ('NEW');
UPDATE orders SET status = 'FINALIZED' WHERE status = 'NEW';
-- ERR TRANSITION_VIOLATION retryable=0 transition 'order_status' on column 'status':
--     'NEW' => 'FINALIZED' is not a declared edge, row id 1 (byte 27)
```

| The engine guarantees | So the application no longer has to |
|---|---|
| **Group bounds** — `CREATE ASSERTION` on per-group `COUNT(*)` / `SUM(col)` limits, checked in O(1) per write | count and compare before every write, and reconcile races |
| **Transition constraints** — `CREATE TRANSITION` declares a column's legal state changes | check `old → new` in every writer |
| **One row per key at a time** — a tuple key names at most one live row at any instant; a deleted value of a declared key is free to be named again, a key `UPDATE` moves its row on a `BTREE` relation that declares the key, every rebind is in the log, and the engine issues no id twice | guard against a stale id pointing at the wrong row |
| **Referential integrity and unique indexes** | confirm a parent exists, or that a value is not taken |
| **Chosen durability** — `strict`, `group` or `relaxed` per transaction, with the loss window stated | guess what an acknowledgment meant |

Errors are built to be acted on: a refusal caused by a token names that token's byte position, and every refusal says whether the statement was simply wrong (`InvalidArgument`), understood but not built (`NotImplemented`), or outside what the architecture admits (`Unsupported`).

## Templated transactions

A service or an AI agent rarely needs free-form SQL: it runs the same few transactions with different values. A **templated transaction** registers such a body once, under a name, and the caller sends only the name and its arguments. `CALL` is one statement that is one transaction: the engine begins it, runs every statement, and commits. If any statement is refused, the whole call is rolled back, and the error names the template, the statement and the byte.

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

- **Easy for agents.** The caller does not compose SQL text, open a transaction, keep a session's state between statements, or clean up after a half-done write. A carried value (`INTO $bal`) comes from a row the call holds with `FOR UPDATE`, and a guard (`CHECK`) reads only the call's own values, so no other writer can change that row between the read and the write.
- **Checked before the first call.** `CREATE TEMPLATE` binds and compiles every statement without running any. An unknown table or column, or a mistyped expression, is refused at registration rather than at the call; what depends on a call's values is still the call's. While the template exists, the tables and views it is bound to cannot be dropped or renamed, nor their columns.
- **The plan is stored.** An `UPDATE` or `DELETE` that names its row by key, and a `SELECT` that neither locks nor carries, run under a plan fixed at registration: the statement's own `PLAN` clause, or the key or chain the server finds then, proved by a compile. At every call it comes ahead of an administrator's plan. Statistics never move it; only `ALTER TEMPLATE ... REPLAN` does. Other statements are planned at each call.

**The goal is near native-code performance** for these registered transactions: all parsing, binding and planning done once at registration, so a call does little more than fill its arguments into prepared work. Today the engine keeps template definitions and statement parses in memory, so a call whose definition is kept reads no template row and parses no statement whose parse is kept. Each call still compiles every statement; no compiled body is kept yet ([`docs/spec/template.md`](docs/spec/template.md) §7).

## Key ideas

| | |
|---|---|
| **Step chains and a join planner** | A statement the native grammar reads compiles at parse time into a *step chain* — lookups, probes, ranges, scans, sub-chains — with no general plan search; the rest of the supported SQL is answered by a query layer over native single-relation walks. The one choice the engine makes is the order of an inner-join block's relations, priced by a cost model; by default (`join_order = fixed`) a statement shape's order is chosen once and kept in `sys.plans`, so no plan changes on its own, and an administrator's plan (`CREATE PLAN`) outranks it. Without `ORDER BY`, the order rows arrive in is not a contract. |
| **Keystone** | Every row carries a 48-bit tuple key — its identity for the life of the relation, never updated — so any structure can name a row by value instead of by address. A relation is a clustered B+ tree on that key, or a heap (`CREATE TABLE ... HEAP`): rows in data pages at a rowid, found by key through a Keystone index. |
| **Waystone** | For a query shape an operator opts in (`WAYSTONE ON <select>`), the engine records where the last execution found its rows and looks there first. A wrong or missing trail costs time, never a result; a shape nobody opted never records or writes, and pays one memory load per `SELECT` while nothing is opted. |
| **Cabin** | A lookup structure on a column or an expression such as `DATE(ts)`, covering only the values queries actually asked for — complete for each value it observed (a superset the reader filters), with no index-style write cost for the rest. Dropping a value's set returns its queries to the tree walk, so no result changes. A secondary index is a Cabin that has observed everything. |
| **Cabin controller** | On columns declared `CABIN AUTO`, an opt-in controller (`cabin_optimizer`, off by default, experimental) can create Cabins from the executions it observes and drop the ones it created; a statement reads through one only where an administrator's plan names it. It never moves a row. |
| **Fixed-length tuples** | An `UPDATE` rewrites a row in place; long values spill to an immutable side store. |
| **Thread-per-core** | One cooperative reactor per core over a shared buffer pool and one write-ahead log. Recovery runs at mount. The storage, WAL, recovery and statement paths run under a deterministic crash-simulation harness: one instance on in-memory devices, driven through the command dispatcher. |

Everything the engine learns — Waystone trails, Cabin entries, plan statistics — can be deleted without changing a result: delete any of it and every query returns the same rows. Waystone trails only choose where to look; a Cabin is authoritative for the values it observed, and dropping a set returns those queries to the tree; plan statistics steer the join order alone.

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
SELECT * FROM accounts WHERE owner = 'alice';
```

Configuration, operation and backup are in the [server manual](manual/server/server.md).

## Documentation

| For | Read |
|---|---|
| Writing SQL | [SQL reference](manual/sql/sql.md) |
| Running and configuring the server | [Server manual](manual/server/server.md), [Backup and restore](manual/server/backup-restore.md) |
| Writing a client (KWP/1 wire protocol) | [Client manual](manual/client/client.md) |
| The Cabin controller | [Cabin controller manual](manual/cabin-controller/cabin-controller.md) |
| How the engine works inside | [Design specifications](docs/spec/), starting with [`heap-and-tuple.md`](docs/spec/heap-and-tuple.md) |
| What is missing, and what a restart loses | [Known gaps](docs/inflight/known-gaps.md) |
| Ideas not yet built | [Concept notes](docs/conceptnotes/) |

## What KDBS is not

Not a data warehouse, not a general-purpose SQL database and not a dialect-compatibility layer. If the workload is analytical scans over wide history, use a column store; if it is high-rate transactional access to living data with rules the data must obey, KDBS is built for that.

## Status

Under active development. Read the [known gaps](docs/inflight/known-gaps.md) before relying on any behaviour; the [manual](manual/README.md) is maintained against the code, and the known gaps list what it does not yet cover. Binaries and settings use the `kds` prefix (`kds_server`, `kds.conf`).

**Terminology.** The 48-bit row identity is called the **tuple key**, never the *primary key*: it is a row's identity, not a business key. On a heap a single `int64 PRIMARY KEY` declared first is the tuple key, and any other primary key is a unique index beside it.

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
