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
  history: `git show abe870fc:CLAUDE.md`;
- this file before its 2026-12-02 compaction - the long milestone rows
  (stage ids, superblock moves, work-order lists), the operator's dated
  quotations behind each working rule, and the operator abbreviation
  table, retired that day: `git show e71412f32:CLAUDE.md`.

## What This Project Is

KDS is a **userspace OLTP-specialized database storage engine written in
C++**, targeting financial systems. Its purpose is fast and *correct* OLTP,
where correctness is declared and the engine enforces it:

1. **Declared invariants, enforced on every write** — assertions,
   transitions, foreign keys (D9(a)), unique indexes, and a tuple identity
   bound to at most one live row at a time (Keystone).
2. **Acceleration that can be dropped without changing a result** — Cabin
   value sets, authoritative for the values they observed and droppable
   per value or wholesale (`cabin.md` C1); and Waystone trails for the
   shapes an operator opts in, which are advisory (invariants 8 and 9).

This purpose was settled as CF-Q6 (b)
(`instructions/v3.4.0/raft-marks-2026-10-21.md` §10).

Feature scope is deliberately narrow; do not add general-purpose DBMS
features unasked. **KDS is userspace software** — no kernel-module code,
kernel headers, or kernel-only APIs.

## Milestones

One row per subsystem: what is built and enforcing, in brief, then the
owning docs. **Read the owning spec before touching a subsystem** — each
carries rules that are correctness statements, not style, and the row here
is a map, not the contract. What a subsystem does *not* do is stated in its
spec. Which milestone built a behaviour, its work order and the superblock
it moved: `instructions/milestones.md` and the order it names.

| Subsystem | Built | Owning docs |
|---|---|---|
| Pages, heap pages, Keystone, fixed-length tuples, var-heap | An `UPDATE` carries every cell it does not assign, so versions share a spilled value; **a value a committed write superseded is released unasked** once no reader can reach it, a next value of exactly its length takes its slot (`VARHEAP_REFILL` and `VARHEAP_REPLACE`, kinds 46 and 47, which an older build refuses at redo; §3.4c, §3.4d; boot key `varheap_reuse`, on by default), and a var-heap page with no live value left takes its relation's next values (§3.4b); a value longer than one page is a chain of immutable chunks, capped at 1 MiB. The var-heap, loser-undo, leaf, version-chain and Bound Cabin walks are bounded by a cycle check (`base/cycle_guard.hpp`) | `docs/spec/heap-and-tuple.md` (authoritative), `docs/rules/rule-fixed-length-tuple.md`, `docs/spec/page.md` |
| Heap relations | **`kHeapData` pages in no key order, each row at a rowid (`page << 16 \| slot`) kept for life, found by key only through its Keystone index**. A first `int64 PRIMARY KEY` is the Keystone, else a hidden one (`keyidentity`). **A slot is reused only once no index entry names it**, released on core 0's tick | `docs/spec/heap-and-tuple.md` §3.1b |
| Primary keys | **A key over the Keystone, never a second identity**: a single `int64` first column is the Keystone itself; a btree's key of up to eight `int8`/`int16`/`int32`/`date`/`bool` columns, or integer columns bounded by `BITS n` in the key's list (a value outside is refused; a read's names no row), ≤ 52 bits together, is **embedded** (the id is the key's code, no index, a key column's `UPDATE` moving the row, a deleted key free); **a btree refuses any other key**, naming the bits, `BITS` and `HEAP`; a heap keeps any in the unique index `$pkey_<oid>` beside a hidden Keystone. Form fixed at `CREATE TABLE`. A write naming a unique key whole descends by it; joins and `ON CONFLICT` use the key forms | `docs/spec/heap-and-tuple.md` §3.1b, §3.1c |
| Multi-page free map | Region-based, ceiling 2^31 pages / 16 TiB, unlogged and repaired by recovery. One primitive frees a page (frame discarded, bit cleared, one hold). Unreachable allocated pages are **counted, not swept** (`volume_census_at_mount`, `sys.volume_census`) | `docs/spec/page.md` §5, `docs/spec/sys-views.md` §6.4a |
| Clustered B+ tree | **A leaf is in key order by placement.** A split holds every parent it writes before writing, is one `BTREE_SPLIT` (or packed) record replayed whole, and an unrevalidatable path is refused `TxnConflict` with nothing written. A write descent takes its leaf exclusive below level 1 and moves right up to 8 hops; a stale descent's `TxnConflict` is re-run for a statement that wrote nothing | `docs/spec/heap-and-tuple.md` §5, `docs/spec/wal.md` |
| WAL | **One stream for the instance**, core 0 holding the log; a pre-M0 volume does not mount. **Every record carries a tag under its segment's key, and every segment its volume's identity**: bytes a client or another volume wrote are not read as the stream's, and a segment of another volume or of an older segment format is refused at the scan. Every data mutation is logged except the free map and Waystone classes; **a row record and an undo append are logged packed** (their zero bytes left out, rebuilt byte for byte at redo; record kinds 38 to 41, which an older build refuses at redo; under `wal_update_delta`, on by default, an update's record carries its new row as the bytes that differ from its before-image, kind 45). Recovery at mount: analysis, redo, high-water, undo, a checkpoint. **A torn page of a logged class is healed** from a full or packed page image (and packed splits); page 0, the maps and unlogged pages still refuse the mount torn. Checkpoints: one run at a time, one cadence run per `checkpoint_interval_ms`, the cores in turn, as a yielding `system` task, its page writes spread over a share of the period and its publish writing what its anchor needs (`wal.md` §8 items 2 and 3); **a run is also asked for, ahead of the clock, once the log since the instance's last cadence run reaches `checkpoint_wal_percent` (25) of `max_wal_size_mb` (4096), a target that refuses no write; a period is not taken while the asking core's log since its last run is within `checkpoint_skip_log_percent` (1) of that threshold, a moved log forced within four periods, so an idle instance writes nothing** (`wal.md` §11). **The log is recycled** below a durable anchor's redo start (a retired segment's file can be a later segment's body only in a build with `KDS_WAL_SEGMENT_POOL`, on by default, at two cores and above, `wal_pool_bodies` of them kept, 16 by default); a sync `fdatasync`s only segments written since their last sync; **a failed log write or sync fail-stops the log**. `group`/`strict` commit sync placement: `wal.md` §6 | `docs/spec/wal.md` §4.2, §5.2, §6, §8, §10, §11, `docs/spec/sched.md` §4, `docs/inflight/known-gaps.md` |
| Transactions & MVCC | **Every reader is a commit-LSN snapshot**; `SnapshotTooOld` is never raised. A version walk refuses a record of another tuple key (`Corruption`). `BEGIN ... READ ONLY` holds a view with no id or record; a `READ WRITE` transaction that wrote nothing ends with no commit record. **`SELECT ... FOR UPDATE`** claims each row with an `UPDATE`'s `U`. A commit whose record was appended and whose sync failed is `UNKNOWN_OUTCOME retryable=0`. An explicit transaction is rolled back at `txn_lifetime_ceiling_ms` (60 s). The lock family: relation/range/tuple/index-key/advisory units, `IS IX S X U` modes, a deadlock detector, one table in 64 partitions, nothing persisted. **`LOCK ADVISORY <class>, <id>`** holds a key an application names to the transaction's end and protects nothing stored; the statement after a grant sees every earlier holder's commit, under `REPEATABLE READ` by a view taken again before the first read. `READ COMMITTED` may re-run once a statement that wrote nothing and lost to a later commit (in autocommit only after 4 such losses in a row; `txn.md` §5). A read borrows every relation it names for the statement | `docs/spec/txn.md` §1, §3.7, §4.2, §5, §5a, §6, `docs/rules/rules.md` §3 |
| Transactional DDL | Catalog writes logged, DDL under a real transaction, losers rolled back at mount. `CREATE INDEX`/`DROP INDEX` take the relation `X` (a plain autocommit `CREATE INDEX` builds online under `IS`); **`DROP TABLE` is atomic but not isolated**. One name, one row on every core. Every core reads the instance schema word at task boundaries; the relation `IS` keeps a stale parse from executing | `docs/spec/ddl-transactional.md`, `docs/spec/catalog.md` |
| Namespaces | A name-collision domain; its declared affinity is read by nothing. **An unqualified name means the session's namespace only** (`public` until `USE`, no search path, `sys.<view>` qualified); identity stays the oid | `docs/spec/namespace.md`, `docs/spec/catalog.md` CT3 |
| Query language, parser, step chains, joins, subqueries | **The engine chooses an inner-join block's order** by a cost model (exhaustive to four relations, greedy above). **`join_order` (`fixed` by default) captures a searched order once and runs it at every later compile** from logged `sys.plans`; **an administrator's plan outranks it** (`CREATE PLAN ... VARIANT ... WHEN ... ORDER ... ACCESS ... BUILD`, `ALTER PLAN`, `ADVISE PLAN`), and a plan a rename put out of reach reads `invalid`. **Without `ORDER BY` emission order is no contract.** `OR`/`NOT` groups are three-valued residuals; a literal's own null test (`5 IS NULL`) is folded out of every `WHERE` at the parse, a FALSE one reading no relation (I10); **what every branch of an `OR` holds is a conjunct beside it**, and **a block whose values admit no row reads none either**, judged at each bind (§5); a value list is a key set; **an `OR` whose every branch has a structure is read by each** (`kIndexUnion`, `index.md` §8b); writes find rows by key, index, bound or such an `OR` (`index.md` §9a). A **query layer** answers what the native compile declines (I19); the DML forms are I20; `FOR UPDATE` is the one locking clause (I11a); `DATE()` and `NOW()` are WHERE residuals | `docs/spec/parser-v2.md`, `docs/spec/plan-stats.md`, `docs/spec/index.md` §9a, `docs/spec/types.md` §3.2a, `docs/pending/keyed-write-beside-a-subquery.md` |
| `UPDATE ... SET` expressions | A SET value is an expression, **typed at compile with no implicit conversion and evaluated per row against the before-image** (`SET a = b, b = a` swaps); a foreign-key column takes a constant only; what is refused by name is listed in the spec | `docs/spec/types.md` §3.2b |
| `ORDER BY` | Up to 8 keys, `sort_max_rows`-capped, top-N under `LIMIT`; **an order a structure already holds is read in it under a `LIMIT`, no sort** (reverse walk, ordered index walk, embedded key order, and the tuple key alone over an index probe pinning its index whole). Refused over aggregated output | `docs/spec/parser-v2.md` I11, I12, `docs/spec/index.md` IX8c |
| Aggregation | `GROUP BY`, `COUNT/SUM/MIN/MAX/AVG`; a global fold over one relation with no predicate, no `DISTINCT` and no `varchar` or `bytea` argument reads the page's bytes under the leaf hold; an aggregated walk yields | `docs/spec/aggregate.md` |
| Types | DATE, TIMESTAMP, DECIMAL, DECIMAL128, UUID, FLOAT64 (finite values, `SUM`/`AVG` refused), INTERVAL (months and microseconds; `=` and `!=` only; a compared `NOW() - CAST(... AS interval)` folded at the compile and never kept), BYTEA (any bytes in a `varchar`'s cell, hexadecimal as text), **`vector(N)`** (N `float32` up to 4,096, out of the row unless declared `IN ROW`, `=` and `!=` only and no key; `l2_distance`, `cosine_distance` and `inner_product` give one specification's bits on every CPU, and **a search by a distance to a constant is the step chain's**, exact, its ties ended by the tuple key, its cold vectors read a window at a time while its core runs others), `char(N)`, `varchar(N)` (N is the column's inline cell width in `[16, 4096]`, not a length cap) | `docs/spec/types.md`, `docs/rules/rule-fixed-length-tuple.md` §4 |
| NULL | A tail bitmap, sole authority; **NOT NULL is the default**; nullable index keys refused; NULLs sort largest; WHERE is three-valued | `docs/spec/null.md` |
| Waystone | Recording and replay **for opted shapes only** (`WAYSTONE ON/OFF <select>`), keyed by `{fetch_id, arg_hash}` under the relations its example bound. Trails are unlogged, renewed empty at every mount, never retired | `docs/spec/waystone-concpets.md` |
| CREATE PATTERN | Withdrawn; `$name` parameters refused outside templates. `SysPatternRow` bit 0 is the Waystone opt-in | `docs/spec/create-pattern-user-defined-patterns-v1.md` (withdrawn) |
| Cabin | **One store for the instance**; a set is authoritative for an observed value whole; memory-resident. A Cabin is a key function (column, immutable expression, literal conjunction). A build announces an empty set first and the banking gate covers the rest. A join's Cabin miss falls to the statement's build map | `docs/spec/cabin.md`, `docs/spec/join-inner-build.md` §5a |
| Secondary indexes | Multi-column, covering, unique; no index-only scan. A plain autocommit `CREATE INDEX` builds online (`UNIQUE`, `REINDEX` and a create inside `BEGIN` keep the `X` build); a unique index checks per row under a `kIndexKey` lock. An entry's sort key is the whole entry. **An index step stops once a `LIMIT` over an index pinned whole, or an `EXISTS`/`IN`, has its rows** (IX8d). A conjunct on a key column past the prefix is tested on the entry (IX7a). A plan may bound the step with `CAP n`, past which it walks (IX8e), or enter an index without its leading column, `INDEX (SKIP)` (IX8f); the engine chooses neither. `REINDEX INDEX`, `PURGE INDEX`, and an opt-in purge driver (`index_purge_driver`, off by default) | `docs/spec/index.md` |
| Statement-local inner build | A walked join buckets rows into a statement map, capped by `join_build_max_rows` (`0` off); feeds no Waystone trail | `docs/spec/join-inner-build.md` |
| Foreign keys | Enforced where the statement runs. **D9(a)**: the forward check takes `IS` on the parent relation and `S` on the parent row before it descends, held to the decide. A parent `UPDATE` passes open child writers (an accepted deadlock class, `txn.md` §5). Refused: self-reference, reference by a primary key's value, CASCADE/SET NULL | `docs/spec/foreign-keys.md` |
| Assertions | Enforcing on every core from mount. **One registry for the instance**; an admission holds its contribution until its reservation is logged; an assertion that cannot be enforced refuses its relation's writes. No contract suite (`tests/assertion_*_test.cpp`) | `docs/spec/assertion.md` |
| Transitions | `CREATE TRANSITION`: initial states, `old => new` edges, deletable states, checked per row from the row alone; `TRANSITION_VIOLATION`; a deleted key is free on a governed relation, its next row held to the initial states | `docs/spec/transition.md` |
| Views | **A view's body never changes under its oid**; an absorbable body is spliced into the reading block before the bind, any other is a derived table. Nesting to 8; no write names a view; what a view names RESTRICTs drops and renames | `docs/spec/view.md` |
| Scalar functions and extensions | **One function catalog** (`FindFunction`, row and value forms). An extension is C++ under `contrib/<name>/` linked by `KDS_EXTENSIONS`, from trusted suppliers only, inactive until `CREATE EXTENSION`, called qualified in a native WHERE comparison; an absent module reads `unavailable` and is refused by name | `docs/spec/extension.md`, `contrib/SUPPLIERS.md` |
| Templated transactions | `CREATE TEMPLATE ... AS ...; END` binds and compiles every statement at registration; **`CALL` is one statement that is one transaction**, rolled back whole on any refusal. Statements carry one row's values forward (`INTO $a`) - a key window's first row, an `UPDATE`'s `SUM` - and **`INTO ... OPTIONAL` skips each later statement that reads a name it left unbound**, the one branch; a compared key may be computed from the call's integers. `CHECK` refuses `CHECK_VIOLATION`, each statement's plan is fixed and stored (`ALTER TEMPLATE ... REPLAN`) | `docs/spec/template.md` |
| Managed statistics | An operator's statistics object outranks the sampled prior while published (`GATHER`/`LOCK`/`PUBLISH`/`RESTORE`/`EXPORT`/`IMPORT STATISTICS`); unlogged, kept across a clean shutdown only. **Column statistics are gathered behind the workload** (`statistics_update`, `auto` by default), a step at a time and only while the instance is quiet; a column's object has a relation's acts, a relation's lock covers its columns, and the engine replaces no locked or imported one; **the join planner prices by them** (the literal under `planned`, the column's average under `fixed`), `ADVISE PLAN` proposes from them how one relation is read and a join's order by value, and nothing else reads them | `docs/spec/plan-stats.md` §8 to §12 |
| Access statistics | `SHOW ACCESS`, memory-resident per-core parts merged when read, emptied by a restart | `docs/spec/heap-and-tuple.md` §7, `docs/spec/sys-views.md` §6.2d |
| ALTER TABLE | Catalog-only renames. **`ADD COLUMN`/`DROP COLUMN` write no row** (`SPARE n` slots); `PURGE DROPPED COLUMNS` zeroes dropped cells as a yielding run. **`ALTER COLUMN ... TYPE` raises a decimal's precision in the catalog alone, or converts every row by `CAST` through a free slot** under the relation `X`, the column then where its slot is. Rows never resized; any other type change refused | `docs/spec/alter.md` AL11, AL12 |
| DROP TABLE | Oid tombstoned, never reissued; takes the relation `X` (can be refused `TxnConflict` under a reader stream); pages reclaimed past the durable redo start, as are a `CREATE TABLE` that did not stand. Atomic, not isolated | `docs/spec/drop-table.md` |
| Bulk insert | Multi-row VALUES through the full pipeline; the KWP load stream carries every column, tuple key first | `docs/spec/bulkinsert.md` |
| Page epoch and decay score | Page epoch moved only by a leaf division or compaction; the lazy-decay score is the one time-weighting. **No mover exists** | `docs/spec/heap-and-tuple.md` §3.1a, §7.1, `docs/spec/decay.md` |
| Cabin controller | `SHOW`/`SET CABIN_OPTIMIZER`, one surface for the instance, memory-resident, collects nothing while off. **It builds and chooses no statement's arm**: its Cabin is read only through an administrator's plan naming it | `docs/spec/cabin-controller.md` |
| Buffer-pool eviction | **One pool for the instance**, `buffer_pool_frames` required and a hard ceiling; slots, free list, CLOCK. A full pool refuses `ResourceExhausted` only outside a mutation's no-refuse window; a write refused before it wrote drains and re-runs. Writeback checksums its copy. A `SELECT`'s miss that would wait is handed to the **disk queue** (four threads by default, or one `io_uring` a core under `disk_queue = ring`) and its statement parked. **The pages of the rows a statement has already named are asked of the kernel ahead of it** (`read_ahead_pages`, 16 by default), and no answer depends on one. **`WARM <relation> WHERE <tuple keys>` asks for rows' pages ahead of their statement** and is answered before any is read: an option, off until `warm_keys_per_second` is set, and no answer depends on it | `docs/spec/eviction.md`, `docs/spec/page.md` §3, §8, §12 |
| Cross-core execution | **Every statement runs on its session's core; a transaction is one core's, whole**; a session may move at a transaction's head. `SET PRIORITY` puts `analytic`/`background` on batch cores. The one cross-core path is write-then-kick, and no kick is lost. A `SELECT` walk and a walked or keyed `UPDATE`/`DELETE` yield on slices (64 pages / 2 ms); nothing else running yields except at a page read that would wait, and a `CALL` body between two statements under `call_yields_to_durable_commit` (on by default) | `docs/spec/crosscore.md`, `docs/spec/sched.md` §3, §5, §7 |
| Task representation | C++20 stackless coroutines | `docs/spec/sched.md` §3 |
| Keystone id issue-once contract | **A tuple key `UPDATE` moves its row** (K2 as KEY-AA-001 restates it): on a btree that declares its key, for the one row the `WHERE` names by the key whole with `=`, the old key's delete-mark and the row's insert at the new key in one statement, every wait taken before either write; a referenced row's is refused as its `DELETE` is; `keyidentity` and a heap's key are refused. **A deleted key is free** (K1 as KEY-AA-001 restates it): an `INSERT` naming it is placed over its tombstone on a btree as the slot's next version, one `kInsertOver` undo record carrying the tombstone whole, and on a declared-Keystone heap retires the tombstone once every reader is past the delete. **The engine retires a delete-marked row unasked** once its deleter is resolved for every reader: a driver on core 0's tick over the leaves `DELETE`s noted, an `INSERT` that finds its leaf full (in place of a split) or names the key, and every heap's slot release; a lost note costs space, never an answer. **No statement retires a deleted row** (`PURGE FROM` is none); the retire's horizon gate is `[quiet-wrong]` | `docs/rules/keystoneid-invariant.md`, `docs/rules/keystoneid-k0-findings.md`, `docs/spec/heap-and-tuple.md` §4.1c, §4.1d, §4.1e, §4.1f, `docs/spec/txn.md` §3.6a, `docs/inflight/known-gaps.md` KG-522 |
| Caller-supplied tuple key | Per row, an `INSERT` names the key or the engine issues one. A named key is refused for its key only as `AlreadyExists` (a live row keyed `k`; on a heap by its Keystone index entry), `OutOfRange` (outside `[1, 2^52 - 1]`, or below the mark on a hidden-Keystone heap) or, on a declared-Keystone heap, `TxnConflict` (a deleted row a reader still needs). A rolled-back key and a deleted one are free; a named key meeting an undecided insert or delete of it waits for its decide. No key mode exists | `docs/spec/heap-and-tuple.md` §3.1b, §4.1, §4.1d |
| Wire protocol KWP/1 | **Every core accepts on the default port.** Length-prefixed binary frames: SCRAM, PARSE/BIND/EXECUTE, typed batches, portals, a pinned error registry; a named statement's parse is kept and a named `SELECT` of tuple key descents alone keeps its compiled chain. Rows stream while a `SELECT` runs. `C_CANCEL`, `max_connections`, `idle_session_timeout_s`, `statement_ceiling_ms`, `RESET SESSION`. TLS 1.3 and roles off by default; the text protocol is a loopback debug surface | `docs/spec/protocol.md`, `docs/spec/client-manual.md` |
| Backup and restore | Server copy (B) or atomic snapshot (D), each with its own log range and manifest. **Restore is mount recovery from the backup's start and does not open short of the stop.** WAL archive, PITR to an LSN or a time, incremental chains of up to 8; no codec or key in the server | `docs/spec/backup.md`, `manual/server/backup-restore.md` |
| Warm standby | A second instance laid out from a backup **replays the primary's archived segments, whole and in order, and appends nothing** (`--standby-from`, `--standby-archive`); it answers `SHOW STANDBY`, `PROMOTE`, `STOP` and `PING` and reads no page. `<data_file>.standby` keeps its volume from being served. **`PROMOTE` is a mount's recovery under a fresh lineage, on an operator's word only**; nothing stops the old primary. `wal_seal_interval_s` (off by default) seals a segment at an age, so a failover's loss is that, the archiver's look and one copy, while archiving keeps up. No standby reads | `docs/spec/standby.md`, `manual/server/standby.md` |
| Simulation harness and test hardening | Crashable in-memory devices, seed-chosen crashes reconciled against an oracle (`scripts/sim.sh`); the multi-core harness `ckdbs-sim-mc`. Power-loss, fault sweeps, a PostgreSQL differential, sanitizer builds, fuzzers: label `bs-nightly`, outside the push gate (`scripts/bs/nightly.sh`) | `sim/README.md`, `scripts/bs/` |
| Core placement on disk | **Nothing names a core on disk**; the core count is not pinned | `docs/spec/crosscore.md` (CC7-CC10), `docs/spec/heap-and-tuple.md` §4.1a |
| Observability | **Every engine report but `ANALYZE` and `BACKUP STATUS` is a `sys` view read by `SELECT`.** **No statistics record waits, and a switched-off consumer collects nothing** (`docs/rules/rules.md` §3a). Statement, access, relation, index, lock, checkpoint and transaction statistics; wait events and ASH (`sys.ash`), memory only. A stop says why at `warn` | `docs/spec/sys-views.md`, `docs/spec/wait-events.md`, `manual/server/server.md` §2 |
| User manual | `manual/` — SQL surface, verified against code | `manual/sql/sql.md` |

## How `docs/` is organized

`bench/`, `instructions/` and `docs/inflight/` were emptied on 2026-09-02
and have since reopened; **a citation to one of those paths resolves
against `1769487` unless the path exists in the working tree** (an
`instructions/` path the 2026-12-03 re-filing moved resolves at
`34c316050`, `instructions/README.md`). Closed
workplans and superseded parser documents are at `925f483` or `1769487`.
Work orders are `instructions/<version>/`, listed in each version's
`index.md` and indexed by `instructions/milestones.md`. `bench/README.md`
carries the rules a run is invalid without. Five buckets under `docs/`:

- **`docs/spec/`** — what is confirmed and implemented; authoritative.
- **`docs/rules/`** — constraints across the whole codebase.
- **`docs/inflight/`** — `known-gaps.md`, `bugs/` (found and **not yet
  fixed**) and `blocked/`; every entry names the commit it was verified at.
  Open work orders are not here.
- **`docs/conceptnotes/`** — ideas recorded before anything is built; a
  note licenses no code (its `README.md` carries the rule).
- **`docs/pending/`** — a question the operator deferred; it decides
  nothing (its `README.md` carries the rule).

A closed workplan is deleted, not archived. Numbering collides across
docs: **cite the file, never the bare number.**

## Hard Invariants — never violate, never "temporarily" bypass

Numbered to match `docs/spec/heap-and-tuple.md` §8, which carries each in full.

1. 8192-byte pages; `uint32_t` page ids; `0xFFFFFFFF` reserved as invalid.
2. `min_key` is immutable after page creation, until the page is freed; a reused id is a new creation.
3. No tuple with `id < min_key(page)` in that page, ever — including by a leaf division — for the life of the page.
4. Catalog chain pages and heap data pages are unordered; a btree leaf is sorted by placement, every keyed slot ascending by Keystone id, live and delete-marked alike.
5. The Keystone column is exactly `id:52 | flags:8 | reserved:4`.
6. The Keystone word is read/written as an atomic `uint64_t` (CAS for updates); on-disk encodings use **explicit shift/mask helpers only — compiler bitfields are forbidden** for any persisted format.
7. Ids stored outside the tuple header are zero-extended `uint64_t`; the upper 12 bits are always 0.
8. Waystone is advisory: deleting it wholesale may cost performance but must never change a query result.
9. Waystone is never **authoritative**: a reader may consult it for *where to look* only, never for what is visible.
10. No single canonical in-memory tuple; consistency comes from page pin and latch discipline.
11. **Every** relation's tuple key is a unique 52-bit id, carried only by the Keystone word, bound to one row at a time (a deleted key is free), **never rewritten in place** (a key `UPDATE` moves its row to the new key, `heap-and-tuple.md` §4.1f). A declared tuple key is the first column, integer-typed; a declared primary key is the Keystone only as the single `int64` one declared first, and a relation declaring any other primary key, or a heap declaring none, carries an engine-added hidden `int64` column 0 (`*` omits it, `keyidentity` reads it). **A rowid is not a tuple key.** A Keystone id is bound to at most one committed tuple at a time, and to another only once the first is deleted (K1). Whether a row's id is named or issued is a per-row fact; there is no key mode. `sys.tables.next_id` is a high-water mark above every id placed; every key's uniqueness is the descent's; named keys carry no order, and no relation but a hidden-Keystone heap refuses one for being below the mark; issued keys are monotonic per relation and per history, never engine-wide (`heap-and-tuple.md` §3.1b, §3.1c, §4.1, §4.1a, §4.1c).
12. The tuple MVCC header is exactly `trx_id:48 | undo_ptr | data_len | flags` = 20 bytes. There is no `xmax`.
13. **Every tuple is fixed-length**: row size is a schema constant; variable-width values occupy one tagged cell of the column's inline width; a disagreeing length is `Corruption`, never interpreted.
14. **Var-heap values are immutable per version** and `kVarHeap` pages are never relocated. Authoritative data — advisory rules do not apply to it.

## Working Rules

The operator's words and dates behind each rule: `git show e71412f32:CLAUDE.md`.

- Idiomatic modern C++: RAII for every resource, no raw `new`/`delete` in
  engine logic, fixed-width types and `static_assert`ed on-disk layouts,
  named `constexpr` sizes with their derivation. Full rules:
  `docs/rules/rules.md`. Document the lock/atomic protocol at the top of
  each subsystem file.
- Tests accompany every subsystem. Byte-for-byte contract suites:
  **waystone, index, cabin, inner-build**. Claim-pinning suites: types and
  aggregate (one test per spec item), extension
  (`tests/extension_contract_test.cpp`), scram and tls (RFC vectors).
  Keep them green and extend them with the feature.
- **Never push what you have not built — unless the operator says to.**
  `scripts/githooks/pre-push` is the gate (`git config core.hooksPath
  scripts/githooks`); on CLA's own initiative it runs, and `--no-verify`
  needs a reason CLA can state. When the operator asks for a push with tests skipped,
  or a force push, CLA does it and **says plainly what was skipped, never
  reporting an unrun suite as a pass**. **A suite already run green on the
  build inputs being pushed is not run again**: push with `--no-verify`,
  naming the hook as skipped and the commit and pass count of the run. The
  full suite is the hook's range (`scripts/test.sh`'s `ctest` less its
  excluded labels), never a narrower filter of cells; a change to a build input after the run voids it, a
  docs-only change (`docs/`, `bench/`, `instructions/`, `manual/`,
  `.claude/`, this file) does not.
- **Performance is weighed read 45, update 25, insert 20, delete 10** — a
  direction for design, not a bar; applying the weights in a measurement
  is optional.
- **The perf archive's TPC-C shaped scenarios are weighed C01 0.2, C02
  0.3, C03 0.2, C04 0.3** (operator, 2026-12-07; `db-perf-archive`:
  C01 baseline mix, C02 high contention, C03 memory exceeded, C04 single
  terminal). The weights lean toward OLTP's own cases - one hot
  warehouse's contention and one terminal's commit cost - and are applied
  heuristically: a direction for choosing and judging work, not an
  absolute weighting and not a gate. **The ceiling target is +50 % over
  PostgreSQL's case `PGS-0004` with templated transactions on**, the
  driver in mode `templates mixed` (operator, 2026-12-07, raised from
  +40 %), read across the four
  scenarios by these weights; it is the most this work aims for, not a
  bar a stage must pass.
- **The perf archive is read before anything is measured again**
  (operator, 2026-12-08). `db-perf-archive` (`louischoi0/df-perf-archive`)
  exists to raise ckdbs's development productivity, and its default is
  that the same item is not measured twice. Before a version A/B, a
  feature's spike, a breakdown of where time goes or a breakdown by the
  weights, read the archive's reports and raw files first and keep a
  re-measurement of a case it already holds to the least the question
  needs. A figure taken from it names its case and the archive's commit,
  and is compared only inside its method.
- **A feature is built for what KDS is**: a high-performance OLTP engine
  that guarantees consistency, for environments such as microservices;
  "What This Project Is" bounds the scope.
- **The operator states this project's purpose for the work itself**: a
  highly precise project for training a new Anthropic model in the database
  field, and a database for improving model-training efficiency. It is the
  operator's statement, recorded as given, a working rule only: no
  product-facing text (`README.md`, `manual/`, `docs/spec/`, tag messages)
  carries it, and it changes no scope, invariant or gate.
- **Build trees and binary copies live on disk; `/tmp` holds scratch
  only.** `/tmp` and the scratchpad are tmpfs: build trees, binary copies,
  copied source trees and a run's data file and WAL go under the worktree
  or `$HOME/bench-runs/<work>/` (`bench/README.md` rule 2). The suite's own
  temporary directories stay where `TMPDIR` puts them.
  **Once the work is complete and merged into `dev`, the session that merged
  it deletes its build trees and temporary bench files** (data files, logs of
  the engine, source copies), keeping results and evidence
  (`docs/rules/rule-dev-branch.md` rule 9).
- **A close reads its suite green, or names what is not**: a failure that
  also fails at the base commit is not thereby a pass — it is named in the
  milestone's order with its record and makes the close narrow; "a known flake" is
  not a reading — an intermittent cell gets a `known-gaps.md` entry or a
  `bugs/` file.
- **Measure in `build-release`, never `./build` (Debug).** Per-statement
  fixed costs: server CPU, interleaved A/B, read as a diagnostic (the next
  rule). **Re-measure a premise before building the fix.**
- **A change is judged by throughput; server CPU is not a cost**
  (operator, 2026-12-04). I/O and commit waits and row-lock waits are what
  bound this engine's throughput, so CPU spent to raise throughput is
  welcome: a bar is set on throughput and each transaction type's p50 and p99 at a
  cell that reaches its limit, under the stage's named method, read beside
  the cell's waits; server CPU an operation is reported and never a bar,
  and a performance change that spends CPU and gains neither throughput
  nor p50 or p99 is rejected. Owning rule: `bench/README.md`, "What a change is
  judged by".
- **The last run of a repeated scenario cell collects its waits through
  ASH**; the results file keeps them and every analysis states them
  (`bench/README.md`).
- **The ukjin host's NVMe slows after back-to-back writes and recovers in
  a minute** (measured 2026-12-03; raw output in
  `~/bench-runs/ssd-state/2026-12-03/`, outside the tree). The drive is
  `nvme0n1` under `/`, a Sandisk Optimus 5100 500GB. The lone-syncer probe
  (`~/bench-runs/gf/bin/s1_probe.sh`) read:
  - 81,480 syncs / 6 s fresh;
  - 44,868 to 53,526 (55 to 66 %) after 3 to 5 back-to-back `ge/cell.sh`
    cells of about 6 GB each, with the device's write time going from
    76 µs to 5.2 to 6.3 ms;
  - with idle alone, 87 % after 7 s and 100 % after 67 s.

  It is not TRIM: the drive read 96 % before fstrim ran. It is not heat:
  the peak was 43 °C against a WCTEMP of 89.85 °C, and the SMART throttle
  counters stayed 0. It reads as the drive's internal write cache.
  **Proposed, not adopted:** rest 90 s between disk-heavy cells, gate on
  90 % of a fresh probe reading rather than 33,000, and skip fstrim. Cell
  tps did not follow the probe (6,395 to 7,690); whether a cell fills the
  cache within itself is unverified.
- **A measurement names its method, and the operator names the method.**
  The device's state is an independent variable (operator, 2026-12-03):
  a results file's Stamp carries a row **Method**, a figure is compared
  only with figures of the same method and level, and which method a
  measuring stage runs under is asked of the operator when the stage
  opens. The names (`dev`:
  `instructions/v3.6.0/workorder-wal-ab-002-pool-read-on-a-fixed-device.md`
  §2):
  - **`DEV-FIXED`** - a memory-backed `null_blk` device with XFS, made
    new for every cell, its completion delay set to a level (`L0` none,
    `L100` 100 µs, `L1000` 1 ms). Reads the engine's own cost with the
    device held. Not durability across a power cut, and not a real
    drive. The rig is unverified on the host until WAL-AB-002-S0.
  - **`DEV-GATED`** - the host's NVMe, a cell started only on a probe at
    or above 90 % of the rested reading, after 90 s idle.
  - **`DEV-ASIS`** - the host's NVMe run whatever the probe reads
    (WAL-AB-001's S4 and S5). Nothing is read across its cells.
  - **`DEV-TMPFS`** - the log on tmpfs: a floor with no device.
- **A running measurement is watched every minute** by a 60 s watchdog
  polling a file it writes; an orphaned one is resumed at once.
- **A measurement has a time budget**: 25 minutes a stage, 80 minutes a
  milestone's close, building included; what does not fit is cut and the
  results file says what. Only the operator lifts it. Time held by a quiet
  gate (another session's build or suite) is outside the budget and stated.
- Every refusal carries the byte position of the offending token.
  `Unsupported` (the architecture cannot admit it) and `NotImplemented`
  (nobody built it) are two codes; `InvalidArgument` is "simply wrong"
  (`include/kds/base/status.hpp`, `docs/spec/protocol.md` §11). Never
  accept a spelling and enforce something other than what was written.
- **Every document is synced in English** — specs, work orders, rules,
  `docs/inflight/` entries, bench files, commit messages and code comments —
  quotations included; no Korean text enters the tree. A Korean instruction still gets a Korean reply.
- **A milestone work order written from 2026-12-03 on is named
  `<CATEGORY>-<LL>-<NNN>`** (`WAL-AA-001`): the category, two letters for
  the milestone, and a number that is `001` for its first order and
  `002`, `003` for **follow-up orders to the same milestone**. Earlier
  orders keep their two-letter ids. How each part is given, the categories
  and the file and item names: `docs/rules/rule-document-ids.md`.
- Nothing new is reserved lightly: keywords hash as identifiers, and
  `kFingerprintVersion` moves only per `fingerprint.hpp`'s bump rule.
- Never add a second name for a quantity an existing setting expresses;
  re-scope the existing one.

## Version Management

The version of record is an **annotated git tag**; the current one is the
highest `v*` tag (`git tag --list 'v*' --sort=-v:refname`) — `v3.6.2` at
`e71412f32` when this file was compacted, and operator-named.

- **The operator names `x` and `y`; CLA moves `z`**, and `y` by the
  superblock rule below. No number is inferred from a merged milestone, a
  green suite or a diff's size; the reply says plainly when CLA moved one.
- **A milestone that moves `kSuperBlockVersion`**
  (`include/kds/server/superblock.hpp`, closing commit against opening
  commit) **raises `y` once at its close** — highest `v*` tag, `y` + 1,
  `z` = 0 — annotated on the closing commit of the branch it closes on
  (`dev` in workflow mode, `main` in an interactive step 4), once its
  gates pass, pushed at once. Its message names the move (`<from> -> <to>`);
  the reply names the tag, its commit and the move.
- **`z` is raised and tagged automatically, pushed unasked**: a small
  milestone (≤ 4 stages) once at its close; a large one (≥ 5 stages) at the
  last stage of each group of 2 to 4 stages, groups fixed in the work order
  before its first stage lands, a stage in one group only (fewer than 2
  stages left after a group: no more group tags, the close tags). Highest
  `v*` tag with `z` + 1, annotated on the landing commit once its gates
  pass, naming the milestone and stages; the reply names the tag and commit.
  A superblock close's `y` tag replaces its close's `z` tag; an
  operator-named version resets the count.
- **A tag message is a durability claim**: what is built and enforcing,
  then the gaps that limit it.
- **Every measurement names its version by `git describe --tags`**; a
  results file lives at `bench/<version>/<benchmark>-<describe>.md`, and a
  v3 number is never set beside a v2.x one. **Nothing is back-filled.**

## Session Workflow — the loop every task runs

Four steps. The first three run unprompted; the fourth stops.

**1. Work in a worktree, named for the work** (`EnterWorktree`, a name from
the task, e.g. `fix-varheap-checksum`). Read-only questions need none.

**2. Every completed step gets a `critics-developer` review** — correctness
first, then duplication, over-engineering, bloat. Apply what it finds and
say which findings were rejected and why.

**3. Every feature runs the full test suite; the overhead is measured once
per milestone.** The suite gates every step. The overhead is an interleaved
A/B (`ck-tester`, `build-release`) at the close, opening commit against
closing commit (`instructions/v3.0.0/raft-marks-2026-09-30.md` §8), read in
throughput, p50 and p99 with server CPU beside it (`bench/README.md`, "What a change is
judged by"). A stage
lands stating "overhead not measured; measured at the milestone's close",
and a milestone does not close unmeasured unless its report says so. An unrun suite
or measurement is reported as "not executed", never as a pass.

**4. Land — sync unprompted, push only on the word.** On the work branch:

```
git fetch origin
git merge origin/main        # on the work branch; resolve conflicts here
```

Then **stop** and report the review, the suite and the merge. On the
go-ahead, and not before:

```
git checkout main
git merge --no-ff <branch>
git push origin main         # --no-verify when the suite already ran green on this tree
```

A failed review, a measured regression or an unrun suite stops the chain
before the merge; this stops CLA, not the operator, whose push request is
carried out with what was skipped named.

**A confirmed stage is offered to `dev`**: after a stage's commit (review
applied, suite green) the work branch is merged into `origin/dev`; a
conflicting merge is skipped for that stage and recorded, a clean one is
pushed at once with `--no-verify`, the reply naming the hook as skipped;
`main` is untouched by this (`docs/rules/rule-dev-branch.md` rule 2b).

**Workflow mode** (`intermediary-agent` + `reporter-agent` over `cws`) wraps
this process unmodified, only on an explicit request, and **lands on
`dev`, never pushing `main`**, which the operator merges
(`docs/rules/rule-workflow-mode.md`, `docs/rules/rule-dev-branch.md`).

## Every claim carries its worktree and commit — in the middle of the text

**The worktree name and the short commit id go inside the sentence that
makes the claim**:

> On `rc04-high-water` at `f837e6a`, redo's `CreateAt` already covers the
> PAGE_INIT case, so the gap is the checkpoint's recLSN-of-zero entry.

- When a step moves the commit, the next claim carries the new id.
- With no worktree in use, say so by name — *"in the main checkout on
  `feat-wal-recovery` at `f837e6a`"*.
- A measurement names its `git describe --tags` version.
- **A completion report opens with the time, in UTC**: its first line is
  `date -u '+%Y-%m-%d %H:%M UTC'`, read at the moment of writing.

## Open Decisions — DO NOT assume or silently pick

**The open list for v3 is AR0's D1–D16**
(`instructions/v3.0.0/ar0-architecture-revision.md` §5), each unratified
except what AR0-M marks (D1(b), D2(a), D7, D8, D9(a), D11, D15), what
`instructions/v3.0.0/raft-marks-2026-09-28.md` re-marks (D1's levels, D8 as
revised, D9(a) as a design) and D3 (AR0-5-R); D7, D8 and D9 are
`[quiet-wrong]` — a wrong choice turns a refusal into a wrong answer.
`known-gaps.md` tracks what is missing and decides nothing. **When work
touches a matter the owning spec does not decide, stop and ask, or
implement behind an interface that keeps every option viable.** Never infer
a decision from a green suite, a merged diff or the absence of a rule. The
C++ standard, toolchain, build system and test framework are proposed,
never decided, by CLA.

## Maintenance rule for this file

When a decision lands: update the spec that owns it and flip the
milestone row — **do not** write the detail into this file. A finding
with no owning doc gets one, never a paragraph here. This file states what
is; plans live in the operator's instructions, and history in git.
