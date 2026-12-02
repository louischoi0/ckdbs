# CLAUDE.md — KDS Storage Engine

Working guide for AI development agents. **This file is a guideline and a
milestone map, not a detail store**: every subsystem's decisions live in
the `docs/` file that owns them, and this file links there.
`docs/spec/heap-and-tuple.md` is the authoritative design spec; when this
file and a spec conflict, the spec wins — flag the conflict instead of
guessing.

**This file and every document under `docs/` state the current contract
only**: what is built and how it behaves. History, measurements and plans
are in `instructions/`, `bench/` and git:

- the trees as they stood before the 2026-09-02 compaction: `1769487`;
- the uncompacted docs: `7f0193b`;
- this file before its 2026-11-18 compaction, with each milestone row's
  history: `git show abe870fc:CLAUDE.md`.

## What This Project Is

KDS is a **userspace OLTP-specialized database storage engine written in
C++**, targeting financial systems. Its purpose is fast and *correct* OLTP,
where correctness is declared and the engine enforces it:

1. **Declared invariants, enforced on every write** — assertions,
   transitions, foreign keys (D9(a)), unique indexes, and a tuple identity
   that is never rebound (Keystone).
2. **Acceleration that can be dropped without changing a result** — Cabin
   value sets, authoritative for the values they observed and droppable
   per value or wholesale (`cabin.md` C1); and Waystone trails for the
   shapes an operator opts in, which are advisory (invariants 8 and 9).

This purpose was settled as CF-Q6 (b)
(`instructions/v3.2.0/raft-marks-2026-10-21.md` §10).

Feature scope is deliberately narrow; do not add general-purpose DBMS
features unasked. **KDS is userspace software** — no kernel-module code,
kernel headers, or kernel-only APIs.

## Milestones

One line per subsystem: what is built and enforcing, then the owning docs.
Read the owning spec before touching a subsystem — each carries rules that
are correctness statements, not style. What a subsystem does *not* do is
stated in its spec as a fact, and nowhere here as a plan. A row carries no
history: which stage built a behaviour, the superblock it moved and what it
replaced are in the owning docs and the work orders named beside them.

| Subsystem | Built | Owning docs |
|---|---|---|
| Pages, heap pages, Keystone, fixed-length tuples, var-heap | Built. An `UPDATE` carries every cell it does not assign, so versions of one row share a spilled value, and a value may be released only once the newest version naming it is reclaimed. A var-heap append starts at the chain's last tail. The var-heap, loser-undo, leaf, version-chain and Bound Cabin walks are bounded by a cycle check, not a length (`base/cycle_guard.hpp`) | `docs/spec/heap-and-tuple.md` (authoritative), `docs/rules/rule-fixed-length-tuple.md`, `docs/spec/page.md`, `instructions/v3.0.0/workorder-bn-opt-read-update-path.md` |
| Heap relations | Built (DN, superblock 39): **a heap is `kHeapData` pages in no key order, each row at a rowid (`page << 16 \| slot`) it keeps for life, found by key only through its Keystone index**, every index entry carrying the rowid and checked at the slot (DN-R3); a full scan reads the pages. A single `int64 PRIMARY KEY` declared first is the Keystone; otherwise the engine adds a hidden one (`keyidentity` reads either, `*` shows neither hidden), and another declared primary key is a unique index beside it. **A slot is reused only once no entry of any index names it** - an unasked release on core 0's tick (DD-S4's driver). A hidden Keystone refuses a named key below its mark; a declared one is `PURGE`d by key; either is an FK parent. Only system relations are catalog chains | `docs/spec/heap-and-tuple.md` §3.1b, `instructions/v3.2.0/workorder-dn-heap-rowid.md` |
| Primary keys | Built (DR, superblock 41). **A declared primary key is a key over the Keystone, never a second identity**: a single `int64` first column is the Keystone itself, on either kind and with or without the keyword; a btree's key of `int8`/`int16`/`int32`/`date`/`bool` columns of 48 bits or less is **embedded** - the Keystone id is the key's code, no index, rows in key order, the key never assigned and bound until `PURGE`; any other key is the unique index `$pkey_<oid>` beside a hidden Keystone, its value free to move, **and on a btree its row is placed at the key's hashed home** (`exec/hashed_key.hpp`, `key_form` 2): a `SELECT` pinning the whole key under a view that is a commit point (autocommit, `READ ONLY`) descends there first and reads the index only where the home does not answer, the index stays the authority (uniqueness, every other read, every write), and a row whose home is bound is issued an id above every home. The form is fixed at `CREATE TABLE`. **A write that names a unique key whole descends by it** (`UPDATE`, `DELETE`, `FOR UPDATE`; any unique index). **The key forms reach the executor** (EB): a join on every column of an embedded key is a descent by the id the outer row's values encode to, and `ON CONFLICT` arbitrates by an embedded key or by any unique index's columns, in any order; a heap's hidden Keystone is named by no conflict target. | `docs/spec/heap-and-tuple.md` §3.1b, §3.1c, `instructions/v3.2.0/workorder-dr-primary-key-over-keystone.md`, `instructions/v3.2.0/workorder-eb-key-forms-in-the-executor.md` |
| Multi-page free map | Region-based, ceiling 2^31 pages / 16 TiB. The map is unlogged; recovery repairs it. One primitive frees a page: it discards the frame and clears the bit in one hold, and a freed id returns through an in-memory free list ahead of the cursor. A map flush carries a write barrier. **What is allocated and reached by no root is counted, not swept** (DV): a mount asked by `volume_census_at_mount` marks from every root the catalog names and reports the rest by class in `sys.volume_census` and its log line, freeing nothing | `docs/spec/page.md` §5, `docs/spec/sys-views.md` §6.4a, `instructions/v3.2.0/workorder-dv-unreachable-page-reclaim.md` |
| Clustered B+ tree | Built. **A leaf is in key order by placement**: a row takes the slot its key sorts to. An append-split publishes the separator before the sibling link. **A split finds and holds every parent it writes before it writes anything**, is one `BTREE_SPLIT` record replayed whole or not at all, and a path that cannot be revalidated is refused `TxnConflict` with nothing written. A full leaf with a retired slot is compacted in place before it splits. **A write descent takes its leaf exclusive at once below a level-1 node, and a leaf that no longer covers its key hands the descent its right sibling** (DK: up to 8 hops, then the restart; never a write from the named root). A root a level grows over is marked, so a core whose memo names a stale root is refused; **an insert's restart that finds its root marked re-reads the root from the relation's anchor** (FX-S1), a write lookup still refused. **A stale descent's `TxnConflict` is re-run, not answered**, for a statement that wrote nothing before it, after a yield and under its deadline; the index tree's refusals still reach the client | `docs/spec/heap-and-tuple.md` §5, `docs/spec/wal.md` |
| WAL | **One stream for the instance**: core 0 holds the log and every other core appends under its latch. The superblock's `log_topology` is the word `Decode` refuses a volume on — **a pre-M0 volume does not mount** (D14), and no branch below the door asks the question. Every data mutation is logged except the free map — its `ALLOC`/`FREE` kinds reserved and refused; a dropped relation's page is freed with no record once the durable redo start is past the drop — and the advisory Waystone classes invariant 8 exempts. A page carries no stream stamp and the record envelope no core byte; `TXN_PREPARE` and `PAGE_HANDOFF` are refused `Corruption`. **A mount's log open zeroes an unsealed tail past its end and syncs what it scanned before claiming it durable** (`wal.md` §4.2). Recovery runs at mount, once per log (analysis, redo, high-water, undo, a completion checkpoint). **A torn page of a logged class is healed** (DB): a frame owes an image from its fault-in and each writeback copy and its first write fetch logs it - **packed** (DH: record kind 35, `PACKED_PAGE_IMAGE`, the page less its zero bytes, rebuilt byte for byte) where the page shrinks and a `FULL_PAGE_IMAGE` where it does not, no version moved for the kind and an older build refusing it at redo; **a split's pages are packed the same way where they pack** (FY: kind 37, `PACKED_BTREE_SPLIT`, one record replayed whole or not at all, decoded whole before a page is laid, kind 30 where no page packs, an older build refusing it at redo) - a `PAGE_INIT` heals as an image does, and images are off through the mount; page 0, the maps, headerless and unlogged pages still refuse the mount torn (`wal.md` §10, `known-gaps.md`). **Every core checkpoints its own active transactions, one run at a time for the instance, and one cadence run a `checkpoint_interval_ms` at any `cores`, the cores in turn** (`wal::CheckpointGate`; DH: a core's own run comes every `cores` intervals, so the replay range and the log kept are up to about `cores + 1` intervals). **An insert logs under the holds that placed it**; the paths that still log after release are in `records-appended-after-their-page-is-released.md` (closed; `git show d83bd502^:docs/inflight/bugs/<name>`). **The log is recycled** below the redo start of an anchor a sync made durable — the fold never decreases and redo never starts below the scan start; no archive gates it and no retention setting exists. **A device sync `fdatasync`s only the segments written since their last sync** (ET: a segment's record counts its returned writes and what a completed `fdatasync` covered; never the tail alone; every adopted segment dirty at a mount). **A failed log write or sync fail-stops the log** (either syncing thread, or a ring-full refusal once its drains are spent): every later write is refused and no page is written back until a restart. **A `group` commit's sync is the WAL writer's above one core, and at one core once the device is slow** (FA: there the drain keeps the sync while it takes 5 ms or less and gives the writer, which kicks core 0, the syncs that follow one that did not), and above one core a `strict` commit leaves its reactor as well - it parks and publishes after its sync, `CommitDeferred`, a failed sync aborting it - but a DDL's, which syncs on its statement's stack; **at one core a `strict` commit syncs there too** (`wal.md` §6). An append's I/O is off the stream latch, **but a segment roll syncs the segment it leaves under the latch** (`wal.md` §6); **the cadence checkpoint tries that latch at its begin and end records, its log park's flush and its recycle, and parks instead of waiting a roll out on its reactor** - a skipped flush asks the writer for nothing above what is flushed, to 16 busy answers a site a run (`wal.md` §11, CZ). A transaction-id carve persists page 0 alone, which hands the pool's writeback to the checkpoint. The cadence's checkpoint is a `system` task: every data-file sync on the instance's one data-sync thread (sticky: a failed one stops the instance), the anchor's page written after a sync of every page; **since DZ no poll of it passed 10 ms at 1 Mi dirty frames in the close's census** - its dirty-table walks in slices it yields between, the begin record's transactions taken after the walk (DZ-R1), its `pwrite`s on a writer thread beside the sync's, the map halves tried - and the transaction-id ceiling is kept durable ahead of the cores' windows by core 0's tick, its sync asked of that thread (FA: a window is a cut from that lead, and a `BEGIN` persists the ceiling itself only where the lead has no room) (`wal.md` §11, `page.md` §8, `txn.md` §4.2; what is left, `known-gaps.md`) | `docs/spec/wal.md` §8, §11, `docs/spec/sched.md` §4, `instructions/v3.0.0/workorder-bq-wal-segment-roll.md`, `instructions/v3.2.0/workorder-cz-checkpoint-roll-wait.md`, `instructions/v3.2.0/workorder-dh-page-image-volume.md`, `instructions/v3.2.0/workorder-dz-checkpoint-reactor-residue.md`, `instructions/v3.2.0/workorder-et-sync-only-what-was-written.md`, `instructions/v3.2.0/workorder-fy-packed-split.md` |
| Transactions & MVCC | Built. **Every reader is a commit-LSN snapshot over the instance read view**; no view is a bound on trx ids, and `SnapshotTooOld` is never raised. **A version walk asks its cycle guard only of a link it follows** (EP): a link whose writer the view sees may name a recycled undo page, even its own record, and is never read (`txn.md` §3.7). **A version walk refuses a record of another tuple key** (EX): `ResolveThroughUndo` compares each record's `tuple_key` with the row's Keystone id before it takes the record's image and answers `Corruption`; a record of another relation's row with the same id is not told apart (`txn.md` §3.7, `known-gaps.md`). Live views and reader leases bound the purges instance-wide (`ReadHorizon()`); a previous run's undo pages are not reclaimed at mount. **`BEGIN ... READ ONLY`** holds a view and a reader lease across statements — no id, no record, no in-flight slot — every write refused `READ_ONLY_TRANSACTION`, and a `readonly` connection's `BEGIN` is read-only by default. **A `READ WRITE` transaction that wrote nothing ends with no commit record and no sync of its own** (EQ): an unsynced `TXN_ABORT`, answered `COMMIT`, and its `COMMIT` - a `READ ONLY` one's too - waits until the log is durable up to its views' `snapshot_lsn` at `group` and `strict` (`txn.md` §1, "The end of a transaction that wrote nothing"). **`SELECT ... FOR UPDATE`** (DC), inside an explicit `READ WRITE` transaction, returns the rows an `UPDATE` with the same `WHERE` would write, each under that `UPDATE`'s `U` claim held to the decide - PostgreSQL's `FOR NO KEY UPDATE`, a foreign key child's share passing it - by the write's row walk with its leaves fetched for read: no row leaves before every row is claimed, a row newer than the view is refused and never returned, nothing is written or logged, and its rows are found by the arms an `UPDATE`'s are, less a plan's pin (`txn.md` §5, "A locking read"). **A commit whose record was appended and whose sync failed is answered `UNKNOWN_OUTCOME retryable=0`** (EL), a `COMMIT` that wrote nothing keeping the device's error (`txn.md` §6); a client makes its work at-most-once with a token row of its own (`client-manual.md` §3). **An explicit transaction is rolled back at `txn_lifetime_ceiling_ms`** (60 s, no off-switch): a running statement is never cut short, and the client is told at its next statement (`COMMIT` refused); autocommit is not bounded and a KWP load session is exempt (`txn.md` §1). **The lock family**: units (relation, range, tuple, index key), modes (`IS`, `IX`, `S`, `X`, and `U`, an `UPDATE`'s version claim that a foreign key's share admits), a wait-for graph and a deadlock detector, one table for the instance in 64 partitions, nothing of it persisted. **A `READ COMMITTED` statement refused because its row's writer committed after its view, having written nothing, is re-run once, claiming the row before it mints its new view and waiting first for the snapshot ceiling to cover that commit** within the statement's fault net, past which the refusal stands (EN, CR, `txn.md` §5): inside an explicit transaction at the statement's first such loss, the transaction not failed by it; in autocommit only after a session's 4 in a row, below which the refusal stands and the client's retry barges; `REPEATABLE READ` keeps the refusal. A writer meeting an undecided holder waits for its decide, on any core (the in-flight table holds 1,024 ids per core; a `BEGIN` or an autocommit write past it waits for a slot under `res.txn_slot`, refused at the fault net (DJ-S3)), and a waiter that would close a cycle is refused naming deadlock; what still polls is in `known-gaps.md` (Locks). **A read takes a borrow too**: every relation a statement names is declared at the bind and held for the statement, it is what a `DROP TABLE` waits for, and nothing finer is taken; the defence it gives is one-directional, and `txn.md` §5 says why | `docs/spec/txn.md` §3.7, §5, `docs/rules/rules.md` §3, `instructions/v3.2.0/workorder-ep-undo-chain-revisit.md`, `instructions/v3.2.0/workorder-cs-read-only-transaction.md`, `instructions/v3.2.0/workorder-dc-select-for-update.md`, `instructions/v3.2.0/workorder-eq-commit-that-wrote-nothing.md`, `instructions/v3.2.0/workorder-en-two-core-cells.md`, `instructions/v3.2.0/workorder-cr-read-committed-rerun.md` |
| Transactional DDL | Built and durable: catalog writes logged, DDL under a real transaction, losers rolled back at mount. `CREATE TABLE` is atomic, isolated and consistent. `CREATE INDEX`/`DROP INDEX` are atomic and isolated on every core and take the relation `X` — but a plain autocommit `CREATE INDEX` builds online under `IS` (`index.md` §10.3) — waiting for open writers and positioned readers, a wait at the 1 s fault net refused `TxnConflict`; `DROP INDEX` is admitted inside an explicit transaction. **`DROP TABLE` is atomic but not isolated** (§5a). No catalog page budget: a catalog chain grows from the general page supply (`catalog.md` CT5). **One name, one row on every core** (`catalog.md` CT7): the check refuses a name another core's open drop has freed, and no relation lands in a dropped namespace. **A DDL runs where the session is, and no core is told of one**: every core's catalog asks the instance's schema version word at its task boundaries, and the relation `IS` — not the word — is what keeps a stale parse from executing | `docs/spec/ddl-transactional.md`, `docs/spec/catalog.md` |
| Namespaces | A namespace is a name-collision domain and **declares the affinity** of the relations created in it, which nothing reads (D18: a weight-0 hint with no consumer until AS-E); the `placement` key is refused by name. `CREATE NAMESPACE` / `DROP NAMESPACE` (RESTRICT), `SHOW NAMESPACES`, `ns.table` everywhere a relation is named. **A relation's name is unique within its namespace, and an unqualified name means the session's namespace only** - `public` until `USE <namespace>`, no search path, `sys` read only as `sys.<view>` (NS5, NS6, NS8); identity stays the oid. **A qualifier's namespace is read from the memo only while the memo is the instance word's** (EM's C4, `catalog.md` CT3), else scanned | `docs/spec/namespace.md`, `docs/spec/catalog.md` CT3, `instructions/v3.2.0/workorder-em-front-end-reuse-without-quiet-wrong.md` |
| Query language, parser, step chains, joins, subqueries | Built. **The engine chooses an inner-join block's order**: every order up to four relations, greedy above, priced by a cost model (`exec/join_order.hpp`) over the join planner's statistics, so one catalog and one statistics generation give one plan; a step's id is its written position and a block with a subquery predicate is not reordered. **`join_order` says who may change that order, and a server's default, `fixed`, lets nothing** (`parser-v2.md` I12, `instructions/v3.2.0/workorder-cx-managed-plans.md`): a searched shape's order is captured - keyed by fetch id and every relation oid, no literal - once every relation of the block has a published prior (a heap's is its Keystone index's entries, and a prior a planned run wants is seeded within about 10 ms, ER: `plan-stats.md` PS1, PS4a), and every later compile of the shape runs it whatever the statistics do, from one instance table whose captures core 0's `system` task writes to the logged `sys.plans` (superblock 37, CX-S1a) and a mount loads back, so a restart, a crash or a restore searches no captured shape again; `DROP PLAN` re-arms one; `planned` searches at every compile, `written` keeps the written order, an admin's `SET JOIN_ORDER` flips the instance's one value for the run, and a dispatcher with no instance behind it runs `planned`. **An administrator's plan outranks every value** (CX-S1b): `CREATE PLAN <name> FOR <select> VARIANT ... WHEN <rule> ORDER (...) ... ELSE ORDER (...)`, or `AS SEARCHED`, attaches join orders to a shape - by example, with literals - as a logged `sys.plans` row; the variant is chosen at every compile by a total rule over the statement's arguments (`ARG(k)`, integers with `+ -`, strings by `=`/`!=`, `ELSE` mandatory), a variant may pin one access arm a relation (`ACCESS <relation> TUPLE_KEY | INDEX [<name>] | CABIN [(<column>)] | SCAN`, or `NOT` one), which restricts the ladder and never forces an arm (CX-S3a), a statement over one relation takes a plan for its arm (`ORDER (<the relation>) ACCESS ...`, CX-S3b), a variant may pin a relation's join method (`BUILD <relation> ON | OFF`: the statement-local build held to, or taken away; CX-S5), `ADVISE PLAN FOR <select>` runs the search once and proposes its order as `CREATE PLAN` text priced against the plan in force, applying nothing (memory-only `sys.plan_advice`, CX-S7), no compiled-chain cache is built (CX-S6), a variant that does not fit a statement is declined for it, a `SELECT`'s variant is chosen from arguments its own parse collected (EM's C3; a write still lexes for them), `ALTER PLAN` enables, disables or replaces a variant, and an enabled plan RESTRICTs its relations' `DROP TABLE`, a pinned index's `DROP INDEX` and a named Cabin's drop. **A plan a rename put out of reach reads `invalid` and restricts no `DROP TABLE`** (DI): a renamed relation, or a column the statement writes by its binding, established from the plan's row alone, for a captured order as for an administrator's. A captured or administrator's order never refuses a statement its written order answers, and **without `ORDER BY` emission order is no contract**. The statistics are memory-resident but for a relation's prior, which outlives a clean shutdown (unlogged `sys.statistics`, `plan-stats.md` §8; a crash or a restore keeps none). Range bounds cross a join-key equality class as derived conjuncts. **In a WHERE**, `OR`, `NOT` and parentheses: a group holding `OR` or `NOT` is one three-valued conjunct (`Step::bool_residual`), a subquery predicate under it included, never a key, bound, probe or propagation source; `IN`/`NOT IN` lists, `NOT BETWEEN`, `LIKE` and a literal on the left are boolean conjuncts each. **A bound with an open or a strict end ranks last** (EB, `index.md` IX9): it replaces a bare walk and nothing else - a btree's tuple key bounded at one end is a range to the key space's end, an index window with a strict end the index's range - and the write ladder reads none of it. **A correlated index probe takes every prefix column an equality pins**, literal or outer (IX17), so a join on a composite key descends by the whole key. **A value list is a key set**: `col IN (...)` on the tuple key, on one column of an index's equality prefix or on a column with a column Cabin is served by one descent per distinct value, the list kept in the residual and checked on every row found, a Cabin set only once every value is observed; an `UPDATE` or `DELETE` whose list is on the tuple key writes the same way, under the units the walk of its `WHERE` takes, and so does one that names a unique key whole (DR). **A write finds its rows by a key in two more ways** (DU, `index.md` §9a): a bound on the tuple key is the leaves its walk visits - a heap's, a range of its Keystone index - and an index the `WHERE` enters by an equality prefix, a list or a range after it is read for the tuple keys it names, each then written by the point arm and asked the whole `WHERE`, in the read ladder's rank and under the units the walk takes; a first collection past `max_locks_per_txn` entries is not written from and the next arm in rank answers, a heap's keyed write is in key order, and a write whose `WHERE` holds a subquery is walked. `ANALYZE UPDATE` and `ANALYZE DELETE` run the write and name its arm, and an administrator's plan pins that arm (`CREATE PLAN ... FOR <update | delete>`). **A query layer** (`parser-v2.md` I19) answers a SELECT the native parse or compile declines over native single-relation walks at the statement's snapshot — expressions, `DISTINCT`, grouping and `HAVING` (folded by `aggregate.md`'s rules), outer, cross, comma, `USING` and condition joins, set operations, derived tables, subqueries as values — typed at compile with no implicit conversion, bounded by `sort_max_rows`, recording no Waystone trail; no `WHERE` term is carried by a walk on a nullable side (BU-Q7 `[quiet-wrong]`). **The DML forms** (`parser-v2.md` I20): expressions in `VALUES`, `INSERT ... SELECT` read whole before a row is placed, `ON CONFLICT ... DO NOTHING` on the tuple key and `DO UPDATE SET` on the tuple key or the one column of a unique index, `UPDATE ... FROM` refusing a row that matches two `FROM` rows (BU-Q16 `[quiet-wrong]`), `DELETE ... USING`, `RETURNING`. **`FOR UPDATE` is the one locking clause** (`parser-v2.md` I11a), read after the pagination tail of a `SELECT` of `*` or plain columns over one relation, nothing reserved; every other strength, option and shape is refused by name at its byte, and no chain, trail, plan, Cabin or query-layer walk answers a statement carrying it. A scan kernel rejects on the cell's bytes before any decode, and an `UPDATE`'s or `DELETE`'s `WHERE` is checked once (`parser-v2.md` §7). `WITH (...)` table options are refused `NotImplemented`; `SET DURABILITY` sets the session rung (`protocol.md` §9). Two scalar functions, `DATE(timestamp)` and `NOW()`, in a WHERE comparison only and on either side, a residual never a key, bound, index, join, build or Cabin probe; a D2 statement records no trail (`exec/functions.hpp`) | `docs/spec/parser-v2.md` I10, `docs/spec/types.md` §3.2a, `docs/spec/plan-stats.md`, `docs/pending/keyed-write-beside-a-subquery.md`, `instructions/v3.0.0/workorder-bu-basic-query-surface.md`, `instructions/v3.0.0/workorder-bt-accept-tuple-row.md`, `instructions/v3.2.0/workorder-cb-join-planner.md`, `instructions/v3.2.0/workorder-cc-plan-statistics.md`, `instructions/v3.2.0/workorder-cg-on-conflict-do-update.md`, `instructions/v3.2.0/workorder-cu-key-set-access.md`, `instructions/v3.2.0/workorder-du-keyed-write.md`, `instructions/v3.2.0/workorder-eb-key-forms-in-the-executor.md`, `instructions/v3.2.0/workorder-er-grouped-join-over-a-walked-heap.md` |
| `UPDATE ... SET` expressions | Built. A SET value is an expression: arithmetic, `||`, the comparisons and `AND`/`OR`/`NOT`/`IS NULL` as bool values, `CASE`, `COALESCE`/`NULLIF`/`GREATEST`/`LEAST`, `CAST` and `::`, the scalar functions of `types.md` §3.2b, date +/- days, and a scalar subquery run once before the walk. **Every expression is typed at compile with no implicit conversion** (a mistyped one is refused whether or not a row matches) and **evaluated per row against the before-image** (`SET a = b, b = a` swaps). A foreign-key column takes a constant expression only. NULL propagates; a division by zero, an overflow and a NULL into a NOT NULL column are the row's refusals. Not built, refused by name: `IN`, `BETWEEN`, `LIKE`, a correlated subquery, boolean literals, timestamp arithmetic | `docs/spec/types.md` §3.2b, `instructions/v3.0.0/workorder-bj-expression-update.md` |
| `ORDER BY` | Any columns in a non-aggregated statement, each `ASC`/`DESC`, up to 8 keys, `sort_max_rows`-capped, a top-N heap under `LIMIT`. **An order a structure already holds is read in it under a `LIMIT`, no sort** (CV): `<tuple key> DESC` by a reverse walk, and an index's keys after the ladder's equality prefix by an ordered index walk either way, a descending one returning ties by descending tuple key; an open or strict bound on the order key seeds either, and a heap's `ORDER BY keyidentity` walks its Keystone index (EB). **An embedded key's columns in key order are the tuple key's order** (EB): all ascending, whole or a prefix, not sorted; the whole key descending, the reverse walk. Refused over aggregated output | `docs/spec/parser-v2.md` I11, I12, `docs/spec/index.md` IX8c, `instructions/v3.2.0/workorder-cv-ordered-index-walk.md` |
| Aggregation (GROUP BY, COUNT/SUM/MIN/MAX/AVG) | Built. **A global fold over one relation with no predicate, no `DISTINCT` and no `varchar` argument takes its rows from the page's bytes under the leaf's hold** (EH); every other fold takes them through the frame. **An aggregated walk yields** as a plain one does, on an aggregator of its own (`sched.md` §3) | `docs/spec/aggregate.md` §1, §7, `instructions/v3.2.0/workorder-eh-native-fold-per-row.md` |
| Types | DATE, TIMESTAMP, DECIMAL, DECIMAL128, `char(N)`, `varchar(N)`; `float` refused. `varchar(N)`'s N is that column's `kds.inline_cell_width` — a width in `[16, 4096]`, not a length cap; a longer value spills. A bare `varchar` reads as the instance width | `docs/spec/types.md`, `docs/rules/rule-fixed-length-tuple.md` §4 |
| NULL | A tail bitmap sized to nullable columns; an all-`NOT NULL` relation keeps a byte-identical layout. **NOT NULL is the default and `NULL` is opt-in**; nullable index keys refused; NULLs sort largest; the bitmap is sole authority; WHERE is three-valued | `docs/spec/null.md` |
| Waystone | Recording and replay on every core, keyed by `{fetch_id, arg_hash}` — the statement's shape without its select list — **for opted patterns only**: `WAYSTONE ON <select>` opts a shape in by example — compiled, never run, refused `Unsupported` where the shape admits no tuple key lookup or probe under any plan — and `WAYSTONE OFF <select>` or `<fetch_id>` opts it out, autocommit only, answered once durable at the session's rung. **An opt-in is the shape under the relations its example bound** (DI-S3, superblock 38): the same text under another namespace is another shape with its own trails, and a committed `DROP TABLE` ends the opt-ins naming the relation. No `SELECT` registers a row, claims a directory or writes the log. Trails are unlogged: every mount renews an opted row's directory empty after recovery and before the listener (`RenewPatternDirectories`) and keeps the opt-in, taking the stale directory's pages back first - trails freed, its root reused (DV; a directory an `OFF` or a `DROP TABLE`'s end of an opt-in clears stays allocated). `waystone_recording`/`waystone_replay` are the ceilings over opted patterns. Trails are never retired or decayed | `docs/spec/waystone-concpets.md`, `instructions/v3.2.0/workorder-cf-waystone-premise.md` §8 |
| CREATE PATTERN | Withdrawn and removed; `$name` parameters refused everywhere. `SysPatternRow`'s `flags` bit 0 is the Waystone opt-in (`kPatternWaystone`) and its `origin` byte is reserved, written 0 | `docs/spec/create-pattern-user-defined-patterns-v1.md` (withdrawn) |
| Cabin | Built, **one store for the instance**, partitioned by `cabin_id`: every core observes into it and serves from it, through a `CabinSet` handle. A set is authoritative for the observed value whole. A build installs an unservable empty set first (§6's announce), so a write on any core during the walk is in it; what the announce cannot cover the banking gate asks of the instance (§6a), and a Cabin therefore builds rarely while anything is unresolved anywhere (`known-gaps.md`). Entry sets are memory-resident. `CABIN AUTO` is the instance's one controller's. **A Cabin is a key function `F`**: a column, an immutable expression (`DATE(ts)`) or a conjunction of literal comparisons, its canonical text its identity (`sys.cabin_exprs`); witnessed on INSERT and on an UPDATE that moves an input, a predicate served only on an exact match of every conjunct, and a two-sided range served from `DATE`'s observed days (cover). **A join's miss falls to the build** (DQ): a correlated probe carries the build's annotation, and a miss that records nothing is answered from the statement's map (a sub-chain's, the prefix form), within `join_build_max_rows`; a recording walk neither reads nor fills the map, and nothing is banked from it | `docs/spec/cabin.md`, `docs/spec/join-inner-build.md` §5a, `instructions/v3.0.0/workorder-aq-expression-cabins.md`, `instructions/v3.2.0/workorder-dq-cabin-miss-build.md` |
| Secondary indexes (multi-column, covering, unique) | Built. No index-only scan. A write reads the index its `WHERE` enters to find its rows (IX9a, DU). **A plain autocommit `CREATE INDEX` builds online** under the relation `IS` (`index.md` §10.3), its row flagged `kIndexFlagBuilding` — maintained by every write, chosen by no read; `UNIQUE`, `REINDEX`, a create inside `BEGIN` and a dispatcher that cannot park or has no lock table, transaction manager or clock keep the `X` build. **A unique index** refuses a write giving two live rows one key value, checked per row at latest state under a `kIndexKey` lock unit (`index.md` §10.2). An insert re-checks its leaf's coverage (a stale descent moves right, then restarts, bounded, then `TxnConflict`), on the premise that no leaf's first entry is removed (IX2c); a divide finds and holds every parent it writes before it writes, as the clustered tree's does. **An entry's sort key is the whole entry, covered bytes included** (IX4b), so no two entries share one; a covering probe keeps a row if any of its entries passes the filter. **`REINDEX INDEX`** is a drop and a create of one name in one autocommit transaction under the relation `X`, under a new oid; a dropped, rolled-back or rebuilt tree's pages are freed by an index job past the redo start and every older statement. **`PURGE INDEX <name>`** (DD) takes out of a live tree, under the relation `IX`, the entries a rebuild would not append and a deleted row's once every reader sees the delete, each row judged by the rebuild's own walk under its tuple `U` asked try-only, a leaf's first entry never removed, each rewritten leaf one `FULL_PAGE_IMAGE` at `kNoTxnId`, in 16-leaf slices that yield their core and hold nothing across a yield, no transaction held; a heap's indexes are purged by its slot release for the rows it deleted. **Where `index_purge_driver` is on (DW; off by default) core 0's tick runs the same pass unasked** over a relation's indexes, btree or heap, chosen by its counts of deletes and of updates that appended an index entry, one 16-leaf slice a 50 ms tick with nothing held between two; off, nothing purges a btree's indexes or a moved key's entry unasked (`index.md` §2, §2.2, §2.3) | `docs/spec/index.md`, `instructions/v3.2.0/workorder-bx-unique-index.md`, `instructions/v3.2.0/workorder-by-reindex-drop-index-reclaim.md`, `instructions/v3.2.0/workorder-ci-online-index-build.md`, `instructions/v3.2.0/workorder-dd-index-entry-purge.md`, `instructions/v3.2.0/workorder-dw-btree-purge-driver.md` |
| Statement-local inner build | The walked-join shape takes a `BuildKey` annotation and buckets rows into a statement-scoped map; `join_build_max_rows` is the cap, `0` the off-switch; `ANALYZE` reports `inner_built=`/`build_rows=`/`build_probes=`. The annotation is also a correlated Cabin probe's miss fallback (`join-inner-build.md` §5a; `BUILD OFF` takes it, a Cabin pin keeps it). A built join owns no `sys.patterns` row and feeds no Waystone trail | `docs/spec/join-inner-build.md`, `instructions/v3.2.0/workorder-dq-cabin-miss-build.md` |
| Foreign keys | Declared and enforced **where the statement runs**: the forward check descends every parent there and the reverse check walks every child whole there. The forward check is hoisted, so its wait happens before any row is written. **D9(a)**: the forward check takes `IS` on the parent relation and `S` on the parent row **before it descends**, held to the decide, so a parent `DELETE` waits for every open child writer on whichever core either runs; a failed check gives the `S` back. A parent `DELETE` meeting an undecided child whose writer holds no `S` parks on that writer and re-checks at its decide. A parent `UPDATE` proceeds past open child writers (its `U` admits their `S`); the deadlock class that leaves (a parent updater passes a child's share, then waits on that child writer, which writes the parent) is accepted (CP-Q10 (a), `txn.md` §5). A Cabin set finds a child and, drained, clears a parent — sound because D9(a)'s `S` keeps every writer that sets the fk off the set while it is read and the banking gate declines a set banked over an open child insert; a moved-off undecided row gives the set up and the walk answers. The costs are stated in `foreign-keys.md` §2c. A parent whose Keystone is hidden is referenced by its `keyidentity`, so its primary key may move under its children. Refused: a self-referencing key (`NotImplemented`, so no parent is written by the statement it checks), a reference by a primary key's value, CASCADE/SET NULL | `docs/spec/foreign-keys.md` |
| Assertions | Enforcing on every core, including immediately after a restart. **One registry for the instance**: every core's writes check and reserve into the one directory each assertion has, under the registry's latch, and an admission holds its contribution until its reservation is logged. An assertion the registry cannot enforce refuses the relation's writes on every core. A build holds the relation `X` under a transaction of its own (a wait at the 1 s fault net refused `TxnConflict`), and a create is adopted with its base under one hold, before its row, so every core-0 checkpoint after it names the assertion. A partial or torn snapshot run is discarded, never adopted, and an assertion left with no whole run comes up unenforcing until `DROP` and `CREATE ASSERTION`. A crash loser's reservations are given back at the mount | `docs/spec/assertion.md` §6.1, §6.2, §7, §8.1, `instructions/v3.2.0/workorder-cl-assertion-reservations-of-an-undecided-transaction.md` |
| Transitions | Built. `CREATE TRANSITION <name> ON <table>(<column>) ON INSERT (...) ON UPDATE (a => b, ...) [ON DELETE FROM (...)]`: a column's initial states, `old => new` edges and deletable states, checked per row from the row alone - no registry, no derived state, no record kind - so a path property follows by induction and no history is stored. One row per Transition in `sys.transitions`, the declaration verbatim; the fence is the relation `X` and the memo check (`TransitionMemoFenceTest`). A violation is `TRANSITION_VIOLATION`. `PURGE` is refused on a governed relation, so its keys stay bound for life; `DROP TABLE` takes its Transitions in autocommit and is refused inside an explicit transaction while one stands | `docs/spec/transition.md`, `instructions/v3.2.0/workorder-bv-transition-constraints.md` |
| Views | Built (DP, superblock 40). **A view is a name in its namespace's relation name space and its text, columns and dependencies in `sys.views`, created and dropped transactionally; its body never changes under its oid** (no `CREATE OR REPLACE`, a new body a new oid). **An absorbable body - one native block of inner equi-joins and conjuncts - is spliced into the reading block before the bind** (`exec/view_absorb.hpp`, a class (a) item with no `PlanOptions`), so every plan source, the ladder, Waystone and Cabin apply as to its hand-written expansion; each body's names carry their own lens, so a reader never reaches a view's base columns nor a body the reader's relations. Any other body is a query-layer derived table with nothing pushed in. The `fetch_id` is the written text's; the binding declares the view, then its relations; a plan key carries the views beside its base relations, a plan names an inner relation by its view's path (`v.o`), and an enabled plan RESTRICTs `DROP VIEW`. Nesting to depth 8; `FOR UPDATE` through a one-relation view; no write names a view (`NotImplemented`); what a view's text names RESTRICTs drops, renames and column changes | `docs/spec/view.md`, `instructions/v3.2.0/workorder-dp-view.md` |
| Scalar functions and extensions (FP) | **One function catalog** (FP-S1): every scalar function is one `FunctionEntry` found by one `FindFunction`, declaring its purity, with a row form (`DATE`, `NOW`: a native WHERE comparison, a Cabin's key) or a value form (a `SET` value, the query layer) or both; a position admits an entry by its form. **An extension module** (FP-S2, superblock 42) is C++ under `contrib/<name>/`, built against `kds/ext/extension.hpp` and linked into `kds` by `KDS_EXTENSIONS` (default `bucket`, the reference module), from trusted suppliers only (`contrib/SUPPLIERS.md`); it is inactive until an admin's autocommit `CREATE EXTENSION`, recorded in `sys.extensions` (the fifth declaration relation, logged), and its functions are written qualified, `<extension>.<function>(...)`, in a native WHERE comparison only; `DROP EXTENSION` is RESTRICTed by every stored text naming it; `sys.extensions`, `sys.functions`. **A recorded extension whose module is absent, invalid or at another interface version is `unavailable`** (FP-S3, computed at every read): a call naming it is refused by name, a plan naming it reads `invalid`. **An extension's `kImmutable` function may key an expression Cabin** (FP-S4); while its extension is unavailable the Cabin is not served and every write to its relation is refused. Every linked module's functions are pinned by the extension contract suite (FP-S6). No package (FP-S5 waits for FQ-S1); no `SET` or query-layer position for an extension function | `docs/spec/extension.md`, `docs/spec/types.md` §3.2a, `instructions/v3.2.0/workorder-fp-extension-interface.md` |
| Templated transactions | Built as registered and called (FQ-S1, superblock 43), **the instance keeping each template's definition and each statement's parse, and nothing compiled** (FQ-S2, FQ-S3: one table, an entry served only under the schema word it was read under, so a dropped or replaced template is never answered from it; a statement's parse is kept with its `$name` holes and a call fills them with its arguments' values, answering what the bound text parses to). `CREATE TEMPLATE <name> (<parameters>) AS <statement>; ... END` registers a body of `INSERT`, `UPDATE`, `DELETE`, `CHECK` and a last `SELECT` as a `sys.templates` row - a declaration, admin and autocommit only - **binding and compiling every statement, nothing run, and recording the relations and views it bound** (GB-S1: an unknown column or a mistyped expression is the registration's refusal; what stays the call's is `template.md` §2's list) - and **`CALL <name>(<literals>)` is one statement that is one transaction**: it begins it, runs each statement with `$name` its argument's value, and commits; a refused statement rolls the whole call back and names the template, the statement's ordinal and its byte in the stored source. A body statement waits, pauses and is run again as a statement of an explicit transaction is, the call going on from it. **A statement carries values from the one row it holds to the statements after it** (GB-S2, `template.md` §4a): `SELECT ... INTO $a FROM ... FOR UPDATE` and an `UPDATE`'s or `INSERT`'s `RETURNING ... INTO $a` bind names later statements read as typed values, never as text, one row proved at registration by the `WHERE`'s key and a `NOT NULL` column of a class a hole takes; `CHECK (<predicate>)` over the parameters and the carried names, reading no row, refuses the call `CHECK_VIOLATION` (wire category 21) where false or unknown, the whole call rolled back; a carrying statement that finds no row refuses the call. **Each statement's plan is fixed and stored** (GB-S3, `template.md` §4b): an `UPDATE`, a `DELETE` and a `SELECT` that neither locks nor carries run under one `PLAN` clause - the statement's own, else what the sources give at registration (the tuple key or unique index a write's `WHERE` names, the chain a `SELECT`'s search gives), proved by a compile of the body under it and kept in the row's head - which stands in the statement as its own would, so it is the first plan source at every call, ahead of an administrator's plan (GB-Q8 (a)); `ALTER TEMPLATE <name> REPLAN [STATEMENT <n>] [PLAN (...)]` sets one statement's plan or derives them again, changes no statement, and replaces the row under a revision one higher (the newest row of a name is the template); an index a plan pins, and the unique index a carrying statement's one row is proved by, RESTRICT their `DROP INDEX`. A `CALL` inside a transaction is refused `Unsupported`; a relation or view a body is bound to is RESTRICTed, by oid (by the body's text too where a statement was left to the call), and a template whose bound relation is gone reads `invalid` and is not called; a template is called from the namespace it was created in. Each call compiles its statements - a body's point read too, no chain being kept for it - under its stored clause; a statement that stores none is planned at the call | `docs/spec/template.md`, `instructions/v3.2.0/workorder-fq-templated-transaction.md`, `instructions/v3.2.0/workorder-gb-template-read-modify-write.md` |
| Managed statistics (CY) | **Built since CY-S1b (2026-11-18)**: an operator's relation statistics object - published, pending, the last 8 replaced, a lock, a growing version - outranks the steward's sampled prior while published; `GATHER STATISTICS` (a leaf count sliced and paced to 16 leaves per 2 ms, under a per-slice `IS`), `LOCK`/`UNLOCK`/`PUBLISH`/`DISCARD PENDING`/`RESTORE`/`EXPORT`/`IMPORT`/`DELETE STATISTICS`, `sys.statistics`, `sys.statistics_history`; unlogged, kept across a clean shutdown only (CY-S1a's `sys.statistics`, superblock 36); nothing gathers on its own; no column statistics (the operator's ruling W13) | `docs/spec/plan-stats.md` §8, §9, `instructions/v3.2.0/workorder-cy-managed-statistics.md` |
| Access statistics | `SHOW ACCESS`. **Written where the statement ran, into memory** (DA): the instance's store, one part per core - a flat table sized by `access_stats_bytes_per_core`, 4,096 shapes a core by default - merged when read, emptied by a restart; no catalog page is written. The relation's dead bootstrap left at superblock 38 (DA-S3): oid 130 is retired and page 11 reserved and unused | `docs/spec/heap-and-tuple.md` §7, `docs/spec/sys-views.md` §6.2d, `instructions/v3.2.0/workorder-da-access-stats-memory-resident.md` |
| ALTER TABLE | Catalog-only: RENAME TO / RENAME COLUMN; assertions RESTRICT. **`ADD COLUMN` / `DROP COLUMN` write no row**: `CREATE TABLE ... SPARE n` reserves 16-byte slots in the fixed row size, `ADD` places a nullable column (cell <= 16 bytes) in a free or clean slot, older rows reading NULL, and `DROP` flags the column and leaves its bytes; both under the relation `X`, transactional, readers not isolated; dependants RESTRICT. **`PURGE DROPPED COLUMNS`** zeroes a dropped column's cells in place and releases their spills, row by row under the leaf hold once the writer is resolved for every reader and after a statement-epoch gate, **as a run that yields every 16 leaves, its relation's `IX` a slice** (FA, FX-S2: given back at every yield, the memo revalidated and the column-set digest compared under each new grant, a column DDL between two slices stopping it `TxnConflict`); an `ADD` with no vacant slot then reuses a clean one at its own position (oid kept, `generation` + 1; a KWP load checks a column-set digest). An `INSERT` column list is shifted by no column change; on a changed relation a positional `INSERT` is full width, and a stale key-omitted positional row after a `DROP` is a `[quiet-wrong]` known gap. Rows are never resized; type changes and an `ADD` without a free or clean slot are refused | `docs/spec/alter.md` AL11, `instructions/v3.2.0/workorder-bw-instant-add-drop-column.md`, `instructions/v3.2.0/workorder-cd-dropped-column-cleaning.md` |
| DROP TABLE | Catalog-scoped: oid tombstoned and never reissued; fkeys/assertions RESTRICT, asked again under the `X`. **The drop takes the relation in `X`**: it waits for a positioned reader and for an open writer, bounded by the lock family's 1 s fault net, so under a continuous stream of readers it can be refused `TxnConflict`. **Its pages are reclaimed** once the durable redo start is past the drop and no statement that could have bound it still runs; a crash mid-reclaim is re-driven, and pages no root reaches stay leaked (`known-gaps.md`). **A `CREATE TABLE` that does not stand is reclaimed the same way** (DV): one rolled back or failed in the run is queued at its transaction's end, a crash loser's is found by the mount's undo. Atomic, not isolated | `docs/spec/drop-table.md` |
| Bulk insert | Multi-row VALUES, the full pipeline per row. **The KWP load stream carries every column, the tuple key first, and every storable type** (BI15, BI16): a NULL tuple key field takes an issued id and a value names one, per row. On a heap the load's field 0 is the Keystone, hidden or declared. There is no sorted fill | `docs/spec/bulkinsert.md` |
| Page epoch and decay score | The page epoch (R4) is a page-header word moved only by a leaf division or an in-place compaction, compared by Waystone replay and Cabin hints; the lazy-decay score (R1) is the one time-weighting, read by the Cabin controller. **No mover exists**: `SHOW RELAYOUT`, `sys.relayout` and the `physical_optimizer` key (refused at boot by name) are deleted | `docs/spec/heap-and-tuple.md` §3.1a, §7.1, `docs/spec/decay.md` |
| Cabin controller | Built, with `SHOW CABIN_OPTIMIZER`; managed state is memory-resident. **An execution signal is a fingerprint's and its candidate's together** (PO7c, DI): one text over two relations prices each relation's Cabin with its own executions. **One surface for the instance** (`OptimizerSurface`): every core's `SET CABIN_OPTIMIZER` flips the one switch; **a core notes into its own part of the collector, which the tick folds, and nothing at all while the switch is off** (DL: no identity built, no note); `SHOW CABIN_OPTIMIZER` reads the copy the tick last published. **It builds and chooses no statement's arm** (PO11, CX-Q6 (a)): a Cabin it made is read through only by a statement whose administrator's plan names it (`ACCESS <relation> CABIN (<column>)`), and a Cabin so named is not dropped by it | `docs/spec/cabin-controller.md`, `instructions/v3.2.0/workorder-cx-managed-plans.md` §8 (CX-S3b) |
| Buffer-pool eviction | Every accessor returns a pinned `PageRef`. **One pool for the instance**: `buffer_pool_frames` is required, an undivided total and the pool's hard ceiling; a missing key, `0`, or a value below the volume's floor (resident-class pages plus 256) is refused at boot, and resident frames never exceed it. **Frames are slots** in chunks that never move, with a free list and a CLOCK hand; a miss or a creation reserves its slot first. A full pool refuses `ResourceExhausted`, only outside a mutation's no-refuse window, since a refusal after a page write would leave it half done (recovery, rollback and the assertion loops drain instead, **a drain that needs no page of the caller's**, and every abort is entered holding no pin, checked in every build; DX). **A write refused before it wrote a row drains the dirty queue holding nothing and runs again** (DX), on a dispatcher that can park and inside its deadline; one that wrote a row, a read, an explicit transaction holding an assertion reservation and a synchronous dispatcher keep the refusal. Writeback stamps the checksum into its copy, never the frame. A `SELECT`'s outermost walk faults cold. A freed page's frame is discarded, dirty or not. Writeback copies each page under its page latch and cleans only what the copy covered. **The structure latch's holds** (DO): a read hit is two, a write hit three, the hit asking no free-map bit; the table never rehashes; and above one core the checkpoint's dirty tables are walked 1,024 slots a hold, handing the latch to a waiter between chunks, so the table is fuzzy - correct by the DO order's §5a, the operator's mark - and no hold passes about 0.3 ms at 1 Mi frames, while the walking core stalls for the whole walk (`page.md` §8, `known-gaps.md`). **A miss is a blocking read on its reactor for every reader but three**: a top-level `SELECT`'s descent, a `SELECT`'s walk awaited on a reactor and (FA) its reverse walk's descent ask the device first without waiting, and a read that would wait is handed to the page reader's threads while the statement parks under `io.page_read` (`page.md` §12) | `docs/spec/eviction.md`, `docs/spec/page.md` §3, §12, `instructions/v3.0.0/workorder-be-bounded-pool.md`, `instructions/v3.2.0/workorder-de-page-read-off-the-reactor.md`, `instructions/v3.2.0/workorder-dx-pool-under-pressure.md` |
| Cross-core execution | **Every statement runs on the core its session is on**, and a transaction is one core's, whole. **A session's core is re-decided at every transaction's head** (`server/load_placer.hpp`): with no transaction open it may move whole to the least-busy core; a transaction never crosses. **`SET PRIORITY <level>`**: while an `analytic` or `background` session lives, those levels run on `max(1, cores / 4)` batch cores - core 0 first - and every other level off them (`server/priority.hpp`). The lock family's fault net is 1 s (`lock_wait_fault_net_ms`). Every core carves its own transaction-id window and bumps a relation's row-id mark in place, and **the one cross-core path is write-then-kick through the wake registry**, and **no kick is lost** (EN): kicker and reactor meet in one idle word by read-modify-write, so a kick landing before its destination blocks keeps it from blocking (`sched.md` §5, §7). **A `SELECT`'s outermost walk yields every 64 pages** (16 for an `analytic` session; FA: its outermost index step every 1,024 descents, 256 for `analytic`, and **a slice, a write's too, ends at its count or once it is 2 ms old, asked every 8 pages**), holding its view, its borrow, its core's statement epoch at its word and a pin on the catalog memo (`server::SelectRun`, `sched.md` §3). **A walked `UPDATE` or `DELETE` yields on the same slice, and one that finds its rows by keys - a list on the tuple key, a unique key named whole, an index its `WHERE` enters, a heap's tuple key window - every as many descents** (DT; a loop that collected its keys through an index takes them across the pause): it stops between two leaves, parks its transaction, snapshot and cursor on the session as a row held by an undecided writer parks it, holds its relation's `IX` across the pause, and is dispatched again to resume, each row written once (`sched.md` §3). Nothing else running yields - an `INSERT`, a write by one key, the read pass of a write whose `WHERE` holds a subquery, a tuple key descent - but at a page read that would wait for the device, where a top-level `SELECT`'s descent is discarded and run again after a park, and its walk parks and fetches the leaf again (`page.md` §12, `sched.md` §3) | `docs/spec/crosscore.md`, `docs/spec/sched.md`, `instructions/v3.0.0/workorder-bl-session-balancer-priority-affinity.md` §6 (closed with §5.2's bar (v) not met), `instructions/v3.2.0/workorder-dt-write-path-yield.md`, `instructions/v3.2.0/workorder-en-two-core-cells.md` |
| Task representation | C++20 stackless coroutines | `docs/spec/sched.md` §3 |
| Keystone id issue-once contract | A tuple key `UPDATE` is refused at compile; `sys.tables.next_id`'s bump logs and replays with every catalog write. **K1 has one named exception, `PURGE`** (`heap-and-tuple.md` §4.1c): `PURGE FROM t WHERE <tuple key comparisons>` - autocommit, a declared tuple key, admin - retires keyless every committed delete-marked row of its window once every reader is past its deleter, logging `SLOT_RETIRE` and `VARHEAP_RELEASE` at `kNoTxnId`, taking the relation's `IX` and no row unit, and waiting on older readers and undecided writers up to `kPurgeHorizonWaitNs` (1 s) per attempt; a named `INSERT` then places the key. Its horizon gate is `[quiet-wrong]`: every read view that can see a superseded user row must stay registered with the horizon | `docs/rules/keystoneid-invariant.md`, `docs/rules/keystoneid-k0-findings.md`, `docs/spec/heap-and-tuple.md` §4.1c |
| Caller-supplied tuple key | Per row, an `INSERT` names the tuple key or the engine issues one (on a hashed primary key's btree, places it at the key's home where free; Primary keys). **A btree leaf places a row at the slot its key sorts to**, whatever order keys arrive in. **A named key is refused because of its tuple key for exactly two reasons**, and on a hidden-Keystone heap a third: a slot keyed `k` - live or delete-marked, on a heap a Keystone index entry - is `AlreadyExists`, a key outside `[1, 2^48 - 1]` is `OutOfRange`, and on a hidden-Keystone heap a key below `sys.tables.next_id` is `OutOfRange` (DN-Q14 (a)). A rolled-back key is free, a committed key stays bound until a `PURGE` frees it, and a named key meeting an undecided insert of the same key waits for its decide. `sys.tables.next_id` is the issue cursor for omitted keys and K4's budget, and gates nothing else. There is no key mode and no key-order state; the `sys.tables` byte that held one is the key form since superblock 41 (Primary keys) | `docs/spec/heap-and-tuple.md` §3.1b, §4.1, `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`, `instructions/v3.0.0/workorder-bk-keystone-48.md` |
| Wire protocol KWP/1 | **Every core accepts on the default port** (SO_REUSEPORT above one core, one TLS/SCRAM/limits setup; `peer_listeners` is refused by name; where the platform refuses SO_REUSEPORT, core 0 accepts and hands each connection to a core, `include/kds/server/connection_handoff.hpp`). The default port speaks length-prefixed binary frames: handshake with capability intersection, SCRAM, PARSE/BIND/EXECUTE over statement and portal handles, typed row batches, portal suspension, transaction and durability frames, a pinned error registry. `kMaxFrame` 16 MiB, 64 KiB batch target, 60 s portal-idle timeout, 64 statements and 64 portals per session; `max_rows` bounds delivery, not execution; `C_DESCRIBE` of an unexecuted statement is refused. **A named statement's parse is kept** (EA): its `C_BIND` fills the parse's `?` holes with values and the statement parses nothing, the answer and the fingerprint its substituted text's (`protocol.md` §5); the unnamed statement and a bind carrying a NULL substitute and parse as before, and a text value holding a quote binds only into a kept parse. **A named `SELECT` of tuple key descents alone keeps its compiled chain** (EU P3-K): later executions rebind its `int64` holes into a copy and compile nothing, under no open DDL, no view, no administrator's plan and an unmoved schema word and core catalog version (`protocol.md` §5); every other shape compiles at every execution. The newline protocol is `debug_text_port`'s loopback debug surface, off unless configured; `STOP` as a line command is reachable only there, and over KWP it is an admin-classed statement. TLS 1.3 and the statement-class roles are off by default; the `COMPRESSION` bit is reserved and never offered. A pipelined statement's reply leaves in one write. **A plain `SELECT`'s rows leave while it runs**: rows followed by `S_ERROR` are no result, a statement whose rows have left is not re-run, and a client that stops reading parks the walk (`protocol.md` §7). **`C_CANCEL` is answered, and `CANCEL` offered, only where a listener has an unguessable identity source and the instance's `CancelRegistry`**: it is taken at a walking `SELECT`'s next slice boundary, ending it `CANCELLED` and failing its transaction, at a walked `UPDATE`'s or `DELETE`'s pause, ending it `CANCELLED` with an autocommit statement's rows undone and an explicit transaction failed (DT), or else at the next frame. **Connections and sessions** (DJ, `protocol.md` §7, §10): `max_connections` caps the instance's sessions - a connection from the end of its handshake, so a `C_CANCEL` is never refused - with `reserved_admin_connections` for `admin`; `idle_session_timeout_s` closes a session holding no statement, transaction or live portal, told why; both off unless set, and an `admin`'s `SET MAX_CONNECTIONS` changes the cap for the run (FB). **`statement_ceiling_ms`** (FB, off unless set) sets a running statement's cancel once it has run for the ceiling, taken where a cancel is; **a cancel's hit kicks every core**, so a parked walk takes it at once; and `C_TXN_BEGIN` carries an optional access byte (`TXN_ACCESS`, bit 5). `RESET SESSION` returns a session's settings, statements and portals to a new connection's, and `S_READY` says so behind `SESSION_DEFAULTS`. A walk parked on a client that takes no byte for `txn_lifetime_ceiling_ms` is cancelled, and a capped portal past 16 MiB is refused by name | `docs/spec/protocol.md`, `docs/spec/client-manual.md`, `instructions/v3.2.0/workorder-ce-streaming-reply.md`, `instructions/v3.2.0/workorder-dj-connections-sessions-cursors.md`, `instructions/v3.2.0/workorder-ea-prepared-statement-reuse.md`, `instructions/v3.2.0/workorder-eu-prepared-chain-reuse.md` |
| Backup and restore | Built. Two paths over one restore: **B**, `BACKUP START` / `COPY` / `STOP`, the server copying its data file through a device write fence; **D**, an atomic snapshot between START and STOP. Either backup carries its own log `[start, stop]` and a checksummed manifest. **Restore is mount recovery from the backup's start, never the copied anchor, and does not open short of the stop**; unlogged state is discarded at the restore's mount. The start is pinned against the recycler and the dropped-relation reclaim; a WAL archive (`archive_dir` / `archive_command`) holds recycling and fails closed, and `archive_command_timeout_s` ends a command still running at the bound, its segment left unarchived and retried (`0`, the default: no bound); PITR to an LSN or **a time**, resolved to the last checkpoint mark at or before it - `CHECKPOINT_END` carries a wall time, the cadence the resolution (ED-S1); **a snapshot's torn page passes the checks only where the backup's own log rebuilds it whole**, and the restore heals and checks it (ED-S2); **an incremental backup** copies what its parent's page table and stamps cannot vouch for, and a chain of at most 8 is checked and assembled whole before it restores (ED-S3); compression and encryption are the operator's pipe, no codec or key in the server (ED-S4); every restore takes a new lineage. `kds_server --restore-from`, `tools/kds_backup.py` - which, as the reference client does, authenticates by SCRAM and speaks TLS (`--user`, `--tls`) | `docs/spec/backup.md`, `manual/server/backup-restore.md`, `instructions/v3.2.0/workorder-ds-contained-known-gaps.md`, `instructions/v3.2.0/workorder-ed-backup-second-pass.md` |
| Simulation harness and test hardening | A whole instance on crashable in-memory devices driven through `CommandDispatcher`, crashed at a seed-chosen op, restarted and reconciled against an oracle; `scripts/sim.sh` runs the corpus. **BS is built and closed narrow** (2026-11-23, on the operator's word; its seven-nightly bar not met): torn and reordered power-loss writes, swept I/O and allocation failures, a PostgreSQL 18 differential (`scripts/bs/difftest.py`), `asan`, `tsan` and `noassert` builds, a coverage floor per subsystem, three libFuzzer targets and a list-append history checker. All of it is out of the push gate (label `bs-nightly`) and run by `scripts/bs/nightly.sh`; `scripts/bs/mutants.sh` is run by hand. **A multi-core instance is crashed and mounted under a seed** (EC, closed narrow): `ckdbs-sim-mc` turns N `CoreRuntime`s over the instance's one store, stream, lock table, registry and checkpoint gate on one thread, a seeded schedule choosing each step's actor - a core's turn, the WAL writer's pass, a client's next statement - on a virtual clock; the devices are cut at a seed-chosen step, between checkpoint runs with a transaction open on every core where asked, and mounted at any core count; the same seed gives the same run. It shows no lost wake and no interleaving inside a turn (`sim/README.md`, `known-gaps.md`) | `sim/`, `sim/README.md`, `scripts/sim.sh`, `scripts/bs/`, `instructions/v3.0.0/workorder-bs-test-hardening.md`, `instructions/v3.2.0/workorder-ec-multi-core-crash-harness.md` |
| Core placement on disk | **Nothing names a core on disk**: `sys.tables.owner_core` is retired, its bytes the embedded key's columns since superblock 41, so the core count is not pinned and a mount at another `cores` records it. A relation is one structure headed by `desc_page_id`; `range_size_ids` is refused by name, and the superblock refuses every older version | `docs/spec/crosscore.md` (CC7-CC10), `docs/spec/heap-and-tuple.md` §4.1a |
| Observability | **Every engine report but `ANALYZE`'s plan and `BACKUP STATUS`'s line is a `sys` view read by `SELECT`**: `SHOW` and `DESCRIBE` are one `SELECT` over one view each, answering the same rows and refusals (SV1-SV5); schema-object views read under the session's view, engine-state views do not (BO-Q2). `sys.meta` carries the session's core's fields (`sched.md` §4). **No statistics record waits, and a switched-off consumer collects nothing** (DL, `docs/rules/rules.md` §3a, `instructions/v3.2.0/workorder-dl-statistics-queue-no-statement.md`): a record writes its own core's words or tries its part's latch and drops and counts (`sys.meta`'s `*_busy` and `*_dropped`), a reader copies and lets go, a compile and a view read a published copy, a reactor's statistics callback tries every latch, and a debug build aborts a record that would wait or fetch a page. The statistics views are memory-resident, per-core parts, never failing what they describe: `sys.access_stats`, `sys.statement_stats` - a shape's calls and what it cost, NULL where the engine could not count it, **one row a binding** (DI): a fetch id is the statement's text, so the row's key carries the relations the statement bound and the namespace its unqualified names meant, and one text under two namespaces or over a relation dropped and created again is two rows - with `sys.statement_histogram` and `sys.refusal_stats`, `sys.relation_stats`' write activity, cumulative lock waits and space (`est_delete_marked`, the planner's steward's sample, one table for the instance kept beside its prior and never in it; `leaf_divisions`, `leaf_compactions`), `sys.indexes`' leaf divisions and usage (`probes`, `ranges`, `entries_scanned`, `rows_resolved`, `last_used`; the instance's own store, read by nothing), `sys.lock_waits`, `sys.checkpoints`. **A write's and a locking read's row walk count what they judged** (FE): `rows_examined` and `pages` in `sys.statement_stats`, `ANALYZE`'s `examined` line, `sys.access_stats`' `rows_examined`/`rows_matched`; a reclaimed relation's rows are forgotten on core 0's tick, and what a view reads loosely, or whose a figure is, is `sys-views.md` §7a. **How transactions end and what holds the read horizon**: `sys.meta`'s `txn` section counts a core's read-write transactions by how each ended - `commits`, `rollbacks`, `ceiling_rollbacks`, `close_rollbacks`, `aborts`, `wait_aborts` - and carries the instance's read horizon (its LSN, the core holding it, the age of the view holding it); `sys.txn_histogram` holds explicit transactions' lives, `READ ONLY` apart; `sys.session_state`'s `txn_age_us` and `view_age_us` name the session. **Wait events and ASH**: every suspension is inside a `WaitScope`, and so is a `strict` commit's sync where it runs on the statement's own stack (EG), the cumulative wait statistics are always on (`sys.wait_stats`, `sys.wait_histogram`, `sys.session_waits`, `sys.session_state`), and a per-core in-memory sampler fills `sys.ash`; memory only, never logged. **A stop of the instance says why at `warn`** (FN): a signal's number with its sender's pid, uid and process name, or a client's `STOP` with its session and peer (`manual/server/server.md` §2) | `docs/spec/sys-views.md` §6.1-6.2c, §6.6-6.7, §7, `docs/spec/wait-events.md`, `instructions/v3.2.0/workorder-cj-wait-events-ash.md`, `instructions/v3.2.0/workorder-df-statistics-coverage.md`, `instructions/v3.2.0/workorder-di-shape-identity.md` |
| User manual | `manual/` — SQL surface, verified against code | `manual/sql/sql.md` |

## How `docs/` is organized

**`bench/`, `instructions/` and `docs/inflight/` were emptied on
2026-09-02 and have since reopened.** The last commit holding their old
contents is `1769487`; `git show 1769487:<path>` retrieves any file, and
each directory's `README.md` says what left. **A citation to one of those
paths — in this file, a spec, the manual, a test or a source comment —
resolves against that commit *unless the path exists in the working
tree*.** The qualifier is load-bearing: `docs/inflight/in-progress/` is not
a reopened bucket and a source comment still cites it. `bench/v3.0.0/` is a
fresh series and carries no delta against any v2.x number, and
`bench/README.md` states the five rules a run is invalid without. Work
orders are `instructions/<version>/`, one per milestone, listed in each
version's `index.md`; `instructions/milestones.md` is every milestone in
one row - status, dates, landing commit, tag - queryable by id, status or
recency, updated in the commit that changes an order's status. Five buckets under `docs/`, one rule each:

- **`docs/spec/`** — what is confirmed and implemented. The authoritative
  specifications; when this file and a spec conflict, the spec wins.
- **`docs/rules/`** — concepts and constraints that hold across the whole
  codebase: `rules.md`, the fixed-length-tuple rule, the Keystone id
  invariant and its findings.
- **`docs/inflight/`** — `known-gaps.md` (what is missing, what the code
  does differently from a spec, what the suite does not cover), `bugs/`
  (a defect found and **not yet fixed** — one fixed in the session that
  found it gets none) and `blocked/`. Every entry names the commit it was
  verified at; an entry older than its subsystem's last change is a
  statement about an engine that no longer exists. Open work orders are
  **not** here — they are `instructions/<version>/`.
- **`docs/conceptnotes/`** — concept notes: an idea with its reasoning, its
  boundaries and the decisions it leaves open, recorded before anything is
  built and possibly before anything ever is. A note opens no stage and
  licenses no code; when one is taken up, the work order cites it and
  becomes the authority. Its own `README.md` carries the rule and the
  header every note must have.
- **`docs/pending/`** — a question the operator raised and deferred for
  later discussion: what prompted it, the tree as read, the options. It
  decides nothing; on the operator's ruling the entry is deleted and the
  ruling goes to the document that owns the question. Its own `README.md`
  carries the rule.

A closed workplan is deleted, not archived: the spec that owns the
subsystem carries everything durable. The plans closed before 2026-08-26
are at `925f483` (`git show 925f483:docs/workplan-index.md` lists them);
everything open after that was under `docs/inflight/` at `1769487`. A
citation to a `docs/workplan-*.md`, or to the superseded parser documents
`docs/spec/parser-v2.md` replaced, points at one of those two commits.

Numbering collides across docs (three `P`-schemes, two `R1`s): **cite the
file, never the bare number.**

## Hard Invariants — never violate, never "temporarily" bypass

Numbered to match `docs/spec/heap-and-tuple.md` §8.

1. 8192-byte pages; `uint32_t` page ids; `0xFFFFFFFF` reserved as invalid.
2. `min_key` is immutable after page creation, until the page is freed; a reused id is a new creation.
3. No tuple with `id < min_key(page)` in that page, ever — including by a leaf division — for the life of the page.
4. Tuples within a catalog chain page are unordered. **A heap data page is unordered**: a row takes a free slot of a page whose `min_key` admits its Keystone, and its slot says nothing of its key. A btree leaf is sorted by placement: every keyed slot ascends by Keystone id, live and delete-marked alike, because a row takes the slot its key sorts to (BD-R1); on a heap no reader reads slot order.
5. The Keystone column is exactly `id:48 | flags:8 | reserved:8`.
6. The Keystone word is read/written as an atomic `uint64_t` (CAS for updates); on-disk encodings use **explicit shift/mask helpers only — compiler bitfields are forbidden** for any persisted format.
7. Ids stored outside the tuple header are zero-extended `uint64_t`; the upper 16 bits are always 0.
8. Waystone is advisory: deleting it wholesale may cost performance but must never change a query result.
9. Waystone is never **authoritative**: a reader may consult it for *where to look* only, with the miss/Keystone/MVCC/fall-through discipline `docs/spec/heap-and-tuple.md` §8 spells out. It chooses where to look, never what is visible.
10. No single canonical in-memory tuple; consistency comes from page pin and latch discipline.
11. **Every** relation's tuple key is a unique 48-bit id, carried only by the Keystone word, never rebound except by `PURGE`, **never updatable**. A declared tuple key - the first column - must be integer-typed; where a primary key is declared it is the single `int64` one, declared first, and a relation that declares any other primary key, or a heap that declares none, carries an engine-added hidden `int64` column 0 that `*` never includes and `keyidentity` reads by name (`docs/spec/heap-and-tuple.md` §3.1b, §3.1c). **A rowid is not a tuple key**: a heap's slot is reused for a new row with a new Keystone once no index entry names it, so K1 is the Keystone's. On a heap a named key's uniqueness is the Keystone index's; a declared-PK heap keeps a deleted row's Keystone entry until `PURGE`, and a hidden-Keystone heap refuses a named key below its issue mark. Where the id comes from is a per-**row** fact — the `INSERT` names it or omits it — and there is no key mode; on a btree whose primary key is embedded every row names its id, the code of its key columns, and on one whose key is hashed an omitted id is the key's home where free, else issued above every home - forms fixed at `CREATE TABLE` (`docs/spec/heap-and-tuple.md` §3.1c). A Keystone id is bound to at most one committed tuple in the lifetime of a relation, except across a `PURGE` that freed it (K1, `docs/spec/heap-and-tuple.md` §4.1c). `sys.tables.next_id` is a high-water mark above every id placed: an omitted key is the mark (or a hashed key's home, below it), so issued keys are a sequence in issue order however many cores insert; an issued id can meet a key a concurrent statement named before the id was placed, and the placement's duplicate check then burns it and draws again, bounded at `kMaxIssueRounds`, so every key's uniqueness is the descent's (`docs/spec/heap-and-tuple.md` §4.1, §4.1a). Named keys carry no order: a named key's uniqueness is the descent's, and a leaf's slot order is its key order by placement; no relation but a hidden-Keystone heap refuses one for being below the mark. Monotonicity of issued keys is per-relation and per-history, never engine-wide.
12. The tuple MVCC header is exactly `trx_id:48 | undo_ptr | data_len | flags` = 20 bytes. There is no `xmax`.
13. **Every tuple is fixed-length**: row size is a schema constant, variable-width values occupy one tagged cell of `kds.inline_cell_width` bytes — the instance's, or the column's own where `varchar(N)` declared one (the width is per *column*, never per row). A disagreeing length is `Corruption`, never interpreted.
14. **Var-heap values are immutable per version** and `kVarHeap` pages are never relocated. Authoritative data — advisory rules do not apply to it.

## Working Rules

- Fresh codebase: idiomatic modern C++, not kernel-style C. RAII for every
  resource; no raw `new`/`delete` in engine logic; fixed-width integer types
  and `static_assert`ed layouts for on-disk structs; named `constexpr` for
  every size/offset with the derivation in a comment. Full rules:
  `docs/rules/rules.md`.
- Document the lock/atomic protocol at the top of each subsystem file.
- Tests accompany every subsystem; the contract suites that compare
  configurations byte-for-byte are **waystone, index, cabin and inner-build**
  — keep them green and extend them with the feature. The other contract
  suites are a different shape, pinning claims rather than configurations:
  types and aggregate one test per numbered spec item, extension one cell set per linked function (`tests/extension_contract_test.cpp`), scram and tls against
  their RFC vectors. **Assertion has no contract suite** —
  `tests/assertion_*_test.cpp` are what carry its checks.
- **Never push what you have not built — unless the operator says to.**
  `scripts/githooks/pre-push` is the gate; enable it once per clone with
  `git config core.hooksPath scripts/githooks`. On CLA's own initiative the
  gate runs, and `--no-verify` needs a reason CLA can state. When the
  operator asks for a push with the tests skipped, or for a force push, CLA
  does it — no re-litigating, no waiting for a suite the operator has
  waived — and still owes two things: **say plainly in the reply what was
  skipped** (the hook, the suite, or both) and **never report an unrun
  suite as a pass**. The Session Workflow's step 4 gate below is a gate on
  CLA proceeding unasked, never on the operator. **A suite already run is
  not run again by the hook** (operator, 2026-10-12: "if the tests have
  already run, push with no-verify to shorten the push"; widened
  2026-10-13: "from now on, if the whole test suite has been run by a
  review or a test, push with the --no-verify option, to cut development
  time and cost"): every push CLA makes goes out with `--no-verify` when
  the full suite - every test the hook runs, `scripts/test.sh`'s `ctest`
  less the labels it excludes, and not a narrower filter of cells (operator,
  2026-10-13: "treat the full suite as the range the hook runs"); a cell
  under an excluded label, such as one BS adds (`workorder-bs-test-hardening.md`
  §6.1), is not part of it - ran green
  on the build inputs being pushed, whoever ran it: a step's own test
  run, a review's, or a `ck-tester` run. Anything that changes a build
  input after that run voids it and the hook runs: a review's fix applied
  since, or a step 4 merge that brought source, tests, CMake files or
  `scripts/`. A merge that brought no build input - `docs/`, `bench/`,
  `instructions/`, `manual/`, `.claude/`, this file - does not. The reply
  names the hook as skipped and the commit the suite ran at, with its
  pass count.
- **Performance is weighed on four CRUD axes: read 45, update 25,
  insert 20, delete 10** (operator, 2026-11-28: "performance weights on
  the four CRUD axes: read 45, update 25, insert 20, delete 10 - optimize,
  or optimize a feature's whole structure, by these weights. They are
  figures that give a tendency or a direction rather than something
  explicit; where possible an A/B test or a cost measurement may apply
  the weights, but that is optional"). **The weights are a direction, not
  a bar**: an optimization and a feature's structure are designed toward
  that mix, nothing passes or fails on a weighted figure, and a
  measurement that applies the weights is optional.
- **A feature is built and improved for the concept KDS is: a
  high-performance OLTP engine that guarantees consistency, optimized for
  modern software environments such as a microservice architecture**
  (operator, 2026-11-28: "features must be implemented and improved
  taking into account that kdbs [KDS] is, in concept, a high-performance
  OLTP engine that guarantees consistency, optimized for modern software
  environments such as a microservice architecture"). "What This Project
  Is" bounds the scope.
- **The operator states this project's purpose for the work itself: a
  highly precise project for the training of a new Anthropic model in the
  database field, and a database for improving the efficiency of model
  training** (operator, 2026-11-30: "state that this project is a highly
  ultra-precise project for training a new Anthropic model in the
  database-related field; it is also a database for improving model
  training efficiency. Put this in the internal development rules only,
  and do not put it in the product description"). **It is the operator's
  statement, recorded as given**: no document here verifies it and no
  session re-states it as its own finding. **It is a working rule and
  nothing else**: "What This Project Is" above, `README.md`, `manual/`,
  `docs/spec/`, a tag message and anything written for a reader of the
  product do not carry it. It changes no scope, no invariant and no gate
  of this file; what it asks of a session is the precision those already
  require.
- **Build trees and binary copies live on disk; `/tmp` holds scratch
  only** (operator, 2026-11-28: "keep build trees and binary copies on a
  disk path, and write scratch files to tmp only when needed"). `/tmp`,
  and with it every session scratchpad, is a tmpfs on this host: what it
  holds is memory, pushed to swap under pressure, and counts against the
  user quota the suite's crash rigs write under. So a build tree, a copy
  of `kds_server` or of a test binary, a source tree copied for an A/B,
  and a run's data file and WAL - a smoke or a premise probe's as much as
  a measurement's (`bench/README.md` rule 2) - go under the worktree or
  `$HOME/bench-runs/<work>/`, never under `/tmp`. Scratch files - logs,
  diffs, notes, small intermediate outputs - may go to the scratchpad when
  needed. The suite's own temporary directories stay where `TMPDIR`
  puts them.
- **A close reads its suite green, or names what is not** (EN-Q4 (a),
  adopted on the operator's standing go-ahead of 2026-11-28): a
  milestone's closing suite runs pass whole. A failure that also fails at
  the base commit is not thereby a pass: it is named in the milestone's
  order with its record, and it makes the close narrow. "A known flake"
  is not a reading; a cell that fails intermittently gets a
  `docs/inflight/known-gaps.md` entry or a `bugs/` file the session that
  meets it writes.
- **Measure in `build-release`, never `./build` (Debug)** — Debug has
  reported the wrong sign. Per-statement fixed costs: server CPU,
  interleaved A/B. **Re-measure a premise before building the fix.**
- **The last run of a repeated scenario cell collects its waits through
  ASH, the results file keeps them, and every analysis or summary of a
  result states them** (operator, 2026-12-01: "When a scenario cell is run
  repeatedly, have the last run collect the wait statistics using ASH, and
  have the benchmark results file keep this information too. When an
  analysis or a summary is asked for, mention this too"). What is collected
  and where it is written: `bench/README.md`, "The last run of a repeated
  cell collects its waits".
- **A running measurement is watched every minute** (operator,
  2026-10-12: "once a benchmark or measurement is started, check its
  state every minute, and if it has fallen into an orphaned state, resume
  the measurement"). Every benchmark or measurement CLA starts gets a
  60 s watchdog - polled by a file it writes, never by a process pattern
  the watcher's own argv can match - and one found orphaned (stalled,
  its driver gone, its parent session gone) is resumed at once, not
  reported and left.
- **A measurement has a time budget** (operator, 2026-10-13: "unless the
  operator directs otherwise, a measurement runs within 20 minutes per
  stage and around 1 hour per milestone; keep this rule until directed
  otherwise"; **raised 2026-12-01** by the operator, in a session on the
  milestone runner, recorded in English: "raise the test budget per stage
  to 25 minutes and the test budget of the whole milestone to 80
  minutes" - read by CLA as the two figures of this rule, a reading). A
  stage's measurement (a census, a premise check) is planned and run
  inside 25 minutes, and a milestone's close measurement inside 80
  minutes, building included; a design that cannot fit is cut
  to what fits - fewer runs, fewer cells - and the results file says what
  was cut. Only the operator's word for that measurement lifts the budget.
  **The time a quiet gate holds a measurement is outside the budget**
  (operator, 2026-11-18): waiting for another session's build or suite to
  end is not counted, and the results file states the hold beside the time
  spent building and running.
- Every refusal carries the byte position of the offending token, and
  "understood and declined" is **two** codes: `Unsupported` is what the
  architecture cannot admit, `NotImplemented` is what nobody built, and
  each reaches a client as its own token. `InvalidArgument` stays "simply
  wrong". The test between the pair is in `include/kds/base/status.hpp`
  and `docs/spec/protocol.md` §11. Truthfulness beats convenience: never
  accept a spelling and enforce something other than what was written.
- **Every document is synced in English** (operator, 2026-10-07), whatever
  language the instruction came in: specs, work orders, rules, `docs/inflight/`
  entries, bench files, commit messages and code comments. A Korean
  instruction still gets a Korean reply. **A quotation is translated too**
  (operator, 2026-10-09): the operator's words are recorded in English, in
  quotation marks, and no Korean text enters the tree.
- Nothing new is reserved lightly: keywords hash as identifiers, and
  `kFingerprintVersion` moves only per `fingerprint.hpp`'s bump rule (the
  golden corpus pins it).
- Never add a second name for a quantity an existing setting expresses;
  re-scope the existing one.

## Version Management

The version of record is an **annotated git tag on `main`**. **The current
version of record is `v3.5.3`**, taken on `main` at `5f74ee6d2` (FA since
`v3.5.2`), operator-named and **pushed** on the operator's word ("tag
3.5.3 and push", 2026-11-30; `raft-marks-2026-11-30.md` §10); read its tag
message. `v3.5.2` is at `4af2dd09c` and `v3.5.1` at `b95be2e86`. `v3.5.0` (`07f4552a`) and `v3.4.18` (`56d57f16`) were local
tags that this clone does not hold.

- **The operator names `x` and `y`; CLA moves `z` by the rule below.** `y`
  is raised by two causes and no other: the operator saying *"it is version
  x.y.z"*, and a milestone that moves the superblock (next rule). No number
  is ever inferred from a merged milestone, a green suite, or the size of a
  diff. A tag CLA creates differs from the last operator-named version in
  `z` alone, and the reply says plainly that CLA moved it.
- **A milestone that moves the superblock version raises `y` at its close,
  and the tag is pushed unasked** (operator, 2026-11-30: "add a ckdbs
  working rule: only where the superblock version changes, each time a
  milestone closes, the agent raises the middle version by one and
  pushes"). It applies where `kSuperBlockVersion`
  (`include/kds/server/superblock.hpp`) at the milestone's closing commit
  differs from its value at the commit the milestone opened from, and
  nowhere else; one milestone raises `y` once, however many times it moved
  the superblock. The new version is the highest `v*` tag in the
  repository (`git tag --list 'v*' --sort=-v:refname`) with `y` + 1 and
  `z` reset to 0 (`v3.5.3` -> `v3.6.0`). It is an annotated tag on the
  closing commit of the branch the milestone closes on - `dev`'s merge in
  workflow mode, `main`'s in an interactive session's step 4 - taken only
  once the close's gates pass, and pushed at once with no further word.
  Its message names the superblock move (`<from> -> <to>`) and carries
  what bounds it as the next rule says, and the reply names the tag, its
  commit and that move. A milestone that does not move the superblock
  raises nothing by this rule.
- **`z` is raised and tagged automatically at a milestone's close or at a
  group of its stages, and the tag is pushed unasked** (operator,
  2026-12-02: "when the superblock changes or the operator instructs, raise
  the middle version by one; and automatically raise the minor version and
  tag it for each small milestone, or for every 2 to 4 stages of a large
  milestone"; read by CLA as `z`, the third place, confirmed by the operator
  in the same session, and the tag pushed with no further word, likewise
  confirmed). **A small milestone** (4 stages or fewer) raises `z` once, at
  its close. **A large milestone** (5 stages or more) raises `z` at the
  landing of the last stage of each group of 2 to 4 stages, the groups
  fixed by CLA in the work order before its first stage lands (a milestone
  that has fewer than 2 stages left after a group raises nothing more at
  the group and takes its close's tag). The close's own tag is the last
  one; a stage is never in two groups. The tag is the highest `v*` tag
  (`git tag --list 'v*' --sort=-v:refname`) with `z` + 1, annotated, on the
  commit where the stage or the milestone lands on the branch it lands on
  (`dev`'s merge in workflow mode, `main`'s in an interactive session's
  step 4), taken only once the gates of that landing pass, and pushed at
  once. Its message carries what bounds it, as the next rule says, and
  names the milestone and the stages it covers; the reply names the tag
  and its commit. **A milestone that moves the superblock raises `y` at its
  close (previous rule) and that tag replaces the close's `z` tag; its
  earlier group tags stand.** An operator-named version resets this count
  from the commit it names.
- **A tag message is a durability claim, so it carries what bounds it**:
  what is built and enforcing, then the gaps that limit it. A tag carrying
  only the first half overstates the engine.
- **Every measurement names its version, and `git describe --tags` is
  how** — `v2.0.0-37-gaa3e26c`. Binding on every results file and on any
  reply that quotes a number. A results file lives at
  `bench/<version>/<benchmark>-<describe>.md`; `bench/README.md` carries
  the rules, and a v3 number is never set beside a v2.x one.
- **Nothing is back-filled.** A result measured before a version existed
  keeps its bare commit id.

## Session Workflow — the loop every task runs

Four steps. The first three run unprompted; the fourth stops.

**1. Work in a worktree, named for the work.** Before touching the tree,
`EnterWorktree` with a name taken from the task, not from the date or a
counter — `rc04-high-water`, `fix-varheap-checksum`. Read-only questions
and pure doc lookups need no worktree.

**2. Every completed step gets a `critics-developer` review.** Per step,
not once at the end. Correctness first, then duplication,
over-engineering, bloat. Apply what it finds; say plainly which findings
were rejected and why — a review whose findings are all silently accepted
was not read.

**3. Every feature runs the full test suite; the overhead is measured once
per milestone.** The suite gates every step. The interleaved A/B overhead
measurement (`ck-tester`, `build-release`) runs **per milestone, not per
stage** (operator decision, 2026-09-30; `instructions/v3.0.0/raft-marks-2026-09-30.md`
§8): at the milestone's close, over its whole code change - the commit it
opened from against the commit that closes it. A stage lands carrying
"overhead not measured; measured at the milestone's close" as a stated
fact, never an implied pass, and a milestone does not close with it
unmeasured unless the report says so. **If the environment cannot build or run,
say so in the report** — an unrun measurement is never reported as a
pass, and a suite that was not executed is stated as "not executed".

**4. Land — sync unprompted, push only on the word.** Sync and resolve on
the work branch, never on `main`:

```
git fetch origin
git merge origin/main        # on the work branch; resolve conflicts here
```

Then **stop** and report: what the review found, what the suite showed,
what the merge resolved. On the go-ahead, and not before:

```
git checkout main
git merge --no-ff <branch>
git push origin main         # --no-verify when the suite already ran green on this tree
```

A failed review, a measured regression, or an unrun test suite stops the
chain before the merge. Say which, and do not offer the push as though
the gate had passed. This stops CLA, not the operator: an operator who
asks for the push anyway gets it, with what was skipped named in the reply
and never reported as a pass.

**A confirmed stage is offered to `dev`** (operator, 2026-11-30: "Where a worktree has work confirmed stage by stage, try the merge and push to dev at every stage, and if a conflict arises have this step skipped for that stage. If the merge goes through at once, commit to dev and push directly, with no additional test hook (where the stage verified the code's validity).").
After a stage's commit - its review applied, its suite green - the session
tries a merge of the work branch into `origin/dev`. A merge that conflicts
is not resolved: the step is skipped for that stage and the stage's record
says so. A merge that applies is committed and pushed to `dev` at once, with
`--no-verify`, and the reply names the hook as skipped. `main` is untouched
by this: step 4 and its word stand. `docs/rules/rule-dev-branch.md` rule 2b
is the full rule.

**Workflow mode** is an outer loop — `intermediary-agent` pulling tasks
from `cws` and `reporter-agent` syncing outcomes back — that wraps this
four-step process unmodified; it never relaxes a gate, and it activates
only on an explicit request. `docs/rules/rule-workflow-mode.md` is the
full rule. **Workflow mode lands on `dev`, not on `main`** (operator,
2026-11-30): a milestone's work branch is cut from and synced with
`origin/dev`, any ref but `main` may be pushed without the word, `dev` is
merged and pushed at every milestone's close once its gates pass, and
step 4's `main` sync does not apply to it - **no push to `main`**, which is
merged from `dev` by the operator only.
`docs/rules/rule-dev-branch.md` is the full rule.

## Every claim carries its worktree and commit — in the middle of the text

Not a header, not a footer, not a preamble: **the worktree name and the
short commit id go inside the sentence that makes the claim.** Reports
outlive the tree they were written against, and a finding quoted a week
later must still say what it was true of:

> On `rc04-high-water` at `f837e6a`, redo's `CreateAt` already covers the
> PAGE_INIT case, so the gap is the checkpoint's recLSN-of-zero entry.

- **When a step moves the commit, the next claim carries the new id.** One
  reply may name three, and should.
- **With no worktree in use, say so by name** — *"in the main checkout on
  `feat-wal-recovery` at `f837e6a`"*. Silence reads as "a worktree", which
  the Session Workflow requires and which would then be a false report of
  compliance.
- **A measurement names the version and the commit it was measured at** —
  `git describe --tags`, so `v2.0.0-37-gaa3e26c` rather than `aa3e26c`
  alone.
- **A completion report opens with the time, in UTC** (operator,
  2026-10-07): its first line is `date -u '+%Y-%m-%d %H:%M UTC'`'s output,
  read from the clock at the moment of writing. The commit says what tree a
  claim was true of; the time says when the report was made of it.

## Operator abbreviations

The operator uses shorthand when talking to CLA (operator, 2026-10-12).
**This table is the dictionary, and CLA keeps it**: an abbreviation the
operator defines is added here in the session it is defined, and one
missing from it is asked about, never guessed. An abbreviation is a
conversational token, not a document term — a document spells the word
out.

| Token | Meaning |
|---|---|
| `*M` | milestone (the asterisk is part of the token: `M0`, `M2` in AR0 are milestone names, not this) |
| `&*M` | the milestone currently in progress in this session |
| `*T` | a task inside a `*M` |
| `*I` | issue |
| `&*I` | the issue currently in progress in this session |
| `&*S` | the stage currently in progress in this session (operator, 2026-10-13) |
| `*B` | bug |
| `*P` | progress gate: what must be resolved before the named work can proceed. "Resolving the thread-contamination `*I` is the `*P` of the BK `*M`" means the BK milestone cannot be closed until that issue is resolved |
| `:>>` | the `*P` relation written as an arrow: `A :>> B` means A must be met before B can proceed (A is B's `*P`) |
| `<::` | grounded in: `A <:: B` means A rests on B - B is the ground, A the conclusion ("judged on the basis of B, A"; "A, because B"; "following B, A") |
| `->>` | causes: `A ->> B` means A brings about B - A triggers B, or B is an effect A reaches ("A brings about B"; "A induces B"; "A has a knock-on effect on B") |
| `{…}` | a set of items: `{A, B, C} :>> D` means A, B and C must all be met before D can proceed |
| `(…)` | any of a set of items: `(A, B, C) :>> D` means any one of A, B or C being met lets D proceed |
| `...[…]` | enumerate: `...[X]` asks CLA to list X item by item ("enumerate X"), e.g. `...[1 *I's options]` lists every option for issue 1 |
| `#n` | ordinal: the n-th item of what it qualifies - `#1 option` after an issue token is the first option (proposal, choice) CLA proposed for that issue |
| `$!` | a choice: when CLA has proposed options `a`, `b` and `c`, the operator's `$!a` chooses option `a`, and the decision is marked as option `a` |
| `%%%` | a request for the current progress: "tell me the current progress" (operator, 2026-10-13) - of the work running in this session, read off its files and logs at the moment of asking |

**A relation symbol mirrored reverses its direction** (operator,
2026-10-12): written back to front with each `<` and `>` swapped, a
relation reads from its other term and means the same thing, so either
term may stand on the left. `B <<: A` is `A :>> B` (B cannot proceed until
A is met), `B ::> A` is `A <:: B` (B is the ground of A), and `B <<- A` is `A ->> B`
(B is brought about by A). A set
`{…}` or `(…)` may stand on either side of a mirrored relation.

## Open Decisions — DO NOT assume or silently pick

None are recorded here or in the specs: the lists that stood here and in
each spec's open-decisions section were plans against the engine the
big-bang change replaces, and they went with `docs/inflight/` (at
`1769487`, and in this file at `7f0193b`). **The open list for v3 is
AR0's D1–D16**, in `instructions/v3.0.0/ar0-architecture-revision.md` §5,
each with CLA's proposal beside it and each unratified but what AR0-M
marks (D1(b), D2(a), D7, D8, D9(a), D11, D15; D7's last gate lifted in the
following letter, AT-0 item 6), what `raft-marks-2026-09-28.md` re-marks
(D1's levels, D8 as revised, D9(a) as a design) and D3 (AR0-5-R) — and three
of them (D7, D8, D9) are marked `[quiet-wrong]` by AR0 itself, meaning a
wrong choice converts a refusal into a wrong answer. `docs/inflight/known-gaps.md`
tracks what is *missing*, which is a different list and does not decide
anything. The rule stands whatever the lists say: **when work touches a
matter the owning spec does not decide, stop
and ask, or implement behind an interface that keeps every option
viable.** Never infer a decision from a green suite, a merged diff, or
the absence of a rule. The C++ standard, toolchain, build system and test
framework are proposed, never decided, by CLA.

## Maintenance rule for this file

When a decision lands: update the spec that owns it and flip the
milestone row — **do not** write the detail into this file. A finding
with no owning doc gets one (or a section in the nearest spec), never a
paragraph here. This file states what is; a plan for what will be lives
in the operator's instructions, and a plan's history lives in git.
