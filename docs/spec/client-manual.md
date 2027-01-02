# KDS Client Manual

> **The wire is KWP/1.** `kds_server`'s default port speaks the binary
> framed protocol `docs/spec/protocol.md` specifies: a handshake,
> PARSE / BIND / EXECUTE over server-side statement and portal handles,
> typed row batches, transaction and durability frames, structured
> errors. The newline text protocol is an **off-by-default loopback debug
> surface** — Appendix A, `debug_text_port`.
>
> The statement surface is the same on either port: the command
> reference is SQL (`manual/sql/sql.md`), and SQL does not depend on how
> the bytes are framed.

How to talk to the `kds_server` process from a client: the wire protocol,
the full command reference, and how to use the bundled CLI tool. This
documents the *client-facing* surface only - for server internals see
`CLAUDE.md` / `docs/spec/overview.md`.

---

## 1. Connecting

`kds_server` listens on a TCP socket, loopback only, port `15432` by
default (`Expeditor`'s `port` in `include/kds/server/expeditor.hpp`), and that port
speaks **KWP/1** (§2). Authentication is off by default; when it is on,
the exchange runs inside the handshake and no statement is admitted
before it succeeds.

The newline text protocol is **not** on that port. It is reachable only
where a deployment opens `debug_text_port`, which defaults to 0 — no
socket at all — and Appendix A documents it. One consequence worth
stating before it is discovered: **`STOP` is a newline command**, so an
instance with no debug port open cannot be stopped by connecting and
typing `STOP`. Sending `STOP` as an ordinary *statement* over KWP works
and is admin-classed; `STOP` is not a capability-gated protocol frame
(`docs/spec/protocol.md` §10).

With `tls = on` (off by default; `docs/spec/protocol.md` §1) the same port
speaks **direct TLS 1.3**: every connection must open with a handshake,
and a plaintext client is refused at its first byte. To talk to a
TLS-enabled server interactively:

```sh
openssl s_client -connect 127.0.0.1:15432 -CAfile server.crt -quiet
```

With `auth = scram` (off by default) every connection must complete a
**SCRAM-SHA-256** exchange (RFC 5802/7677) before its first statement —
anything else is refused and the connection closed. Over KWP/1 the
exchange runs in `C_AUTH` / `S_AUTH` frames and the server withholds
`S_HELLO` until it succeeds, so an unauthenticated connection never
learns a session id or a cancel key; the message bodies are **the same
strings** the newline exchange sends, one per frame instead of one per
line. On the debug port, one SCRAM message per line:

```
C: AUTH SCRAM-SHA-256 <client-first-message>
S: AUTH+ <server-first-message>
C: AUTH <client-final-message>
S: AUTH+ <server-final-message>        ← connection is now open
```

The password never crosses the wire (proofs do), and the server's final
message proves *it* holds the verifier — check it. Provision users with
`kds_server --add-user <name> [--role readonly|readwrite|admin][+plan]
--users-file <path>` (prompts for the password; the server does not
start; the role defaults to `readonly`).

Every authenticated user holds one of three **roles**, checked per
statement (`docs/spec/protocol.md` §10):

| Role | May run |
|---|---|
| `readonly` | `SELECT`, `WARM`, `WITH`, `ANALYZE`, `SHOW *`, `DESCRIBE`, `PING`, `BEGIN`/`COMMIT`/`ROLLBACK`, `SET ISOLATION`, `SET DURABILITY`, `SET PRIORITY` (all but `TRANSACTIONAL`, which is `admin`'s), `USE`, `RESET SESSION` |
| `readwrite` | everything above, plus `INSERT`, `UPDATE`, `DELETE`, `LOCK ADVISORY` |
| `admin` | everything, including `CREATE`/`DROP`/`ALTER`, `STOP`, `SYNC`, `SET CABIN_OPTIMIZER`, `SET JOIN_ORDER`, `SET ASH`, `CREATE PLAN`, `ALTER PLAN`, `DROP PLAN` |

**A user may also hold the `plan` capability**, written beside the role as
`readonly+plan` or `readwrite+plan` (`admin+plan` is refused: `admin`
already runs everything). It adds exactly `CREATE PLAN`, `ALTER PLAN`,
`DROP PLAN` and `ADVISE PLAN` to what the role may run, and nothing else:
a `readonly+plan` user can set a statement's plan for every caller and can
write no row, drop no table and change no server setting. It is the grant
for a client that tunes plans - a person's script or an AI agent's
session - and such a client should not be pointed at a server running
`auth = off`, where every connection is `admin`.

A refused statement answers `ERR permission: <cmd> needs <role>; this
connection is <role>` - for a plan statement, `ERR permission: CREATE PLAN
needs admin or the plan capability; ...`. Commands the server does not recognize also
require `admin` — refused by default, never admitted by omission. A role
change is re-provisioning (delete the line, `--add-user` again); with
`auth = off` every connection is `admin`.

Start the server:

```sh
./build.sh
./build/kds_server --config kds.conf     # buffer_pool_frames is required, so a config is too
```

It prints the data file, the log destination, and the port it bound. A
start with no config is refused, because `buffer_pool_frames` has no
default (below).

### Configuration

Settings come from three places, later winning over earlier: **built-in
defaults → config file (`--config <path>`) → command-line flags.** See
`kds.conf.sample` for a commented template.

| Key | Flag | Default | Meaning |
|---|---|---|---|
| `data_file` | positional arg | `kds.db` | Data file path; created if absent. |
| `port` | `--port` | `15432` | TCP port the default (KWP/1) listener binds, on every core. |
| `listen_address` | — | `127.0.0.1` | The IPv4 address the default port binds. `0.0.0.0` is every interface; a name is refused. `debug_text_port` and `kwp_port` stay loopback whatever this says. With `auth = off`, a non-loopback address serves anyone who can reach it. |
| `kwp_port` | — | `0` | The KWP load endpoint's port; `0` opens no socket. Loopback only. |
| `tcp_keepalive_s` | — | `60` | Idle seconds before keepalive probes a connection; a dead peer is reaped after about twice this value. `0` turns it off; above 32767 is refused. |
| `max_connections` | — | `0` | How many sessions the default port serves on every core together; `0` is no limit. Past it a session is refused where its handshake ends, `RESOURCE_EXHAUSTED` with the connection-limit detail, fatal. A cancel connection is never refused (`docs/spec/protocol.md` §10). |
| `reserved_admin_connections` | — | `3` | Seats past `max_connections` for sessions authenticated as `admin`; in force only beside `max_connections` and `auth = scram`, and refused at startup where named without either. |
| `idle_session_timeout_s` | — | `0` | Seconds a connection may sit with no statement running, no transaction open and no portal held before the server tells it why (`RESOURCE_EXHAUSTED`, idle-session-timeout detail) and closes it; `0` is no timeout, `1`-`59` is refused. A `C_PING` is not activity. |
| `max_locks_per_txn` | — | `65536` | The lock family's per-transaction entry budget (`docs/spec/txn.md` §5). |
| `lock_wait_fault_net_ms` | — | `1000` | The longest a lock wait other than `LOCK ADVISORY`'s runs before it is refused `TxnConflict`; `0` refuses immediately. |
| `advisory_lock_wait_ms` | — | `1000` | The longest a `LOCK ADVISORY` with no `WAIT` of its own waits before it is refused `TxnConflict`; from `1` to `txn_lifetime_ceiling_ms`, whose value it takes where unset and that is lower (`docs/spec/txn.md` §5a). |
| `warm_keys_per_second` | — | `0` | The most keys the instance's `WARM`s together may ask for in a second, `0` to `1000`, up to 128 at once after an idle time, the rest let go; `0` is off, and a `WARM` is then answered and does nothing (`docs/spec/page.md` §12.3). |
| `ash_enabled` / `ash_interval_ms` / `ash_capture_arg_hash` / `ash_ring_bytes_per_core` | — | `on` / `1000` / `off` / `4194304` | The active-session sampler behind `sys.ash` (`docs/spec/sys-views.md` §6.7). The interval is 100-10000 ms and the ring 1-64 MiB; `SET ASH` changes the first three at runtime, the ring only on restart. |
| `txn_lifetime_ceiling_ms` | — | `60000` | An explicit transaction older than this is rolled back at its listener's sweep; `0` is refused, there is no off-switch (`docs/spec/txn.md` §1). |
| `tls` | — | `off` | Direct TLS 1.3 on the port above (`docs/spec/protocol.md` §1): every connection opens with a handshake, no plaintext fallback, no STARTTLS-style upgrade. Requires both file keys below; a server built with `-DKDS_WITH_TLS=OFF` refuses `on` naming the flag. |
| `tls_cert_file` | — | — | PEM certificate presented to every client, leaf first with any chain appended. Read once at startup. |
| `tls_key_file` | — | — | PEM private key for the certificate, unencrypted. Read once at startup. |
| `auth` | — | `off` | `off` or `scram`. `scram` gates every connection behind a SCRAM-SHA-256 exchange (see "Connecting"); named values only, so a future method is a new word rather than a reinterpreted boolean. |
| `users_file` | `--users-file` | — | The user store: one `<username> <role> <verifier>` per line, `#` comments. Required (and non-empty) when `auth = scram`; a malformed line, unknown role, or missing role column refuses startup naming the line. Written by `--add-user`, never by the running server. |
| `wal_dir` | — | `<data_file>.wal` | WAL segment directory. |
| `buffer_pool_frames` | — | **required** | The buffer pool's hard ceiling in frames, for the whole instance (`docs/spec/eviction.md`). A missing key, `0`, or a value below the volume's floor (resident-class pages plus 256) refuses startup. |
| `isolation` | — | `read committed` | The level a connection starts at, and so the level an autocommit statement runs at (`docs/spec/txn.md` §1). `read committed` takes a read view per **statement**; `repeatable read` takes one per **transaction**. READ COMMITTED is the default for a reason specific to this engine: holding one view for a whole transaction turns more concurrent writes into retryable aborts, and it also **narrows what a write can wait for** — a repeatable-read statement waits on a holder of a coarser unit or on an `INSERT`'s refusal, never on the writer of the row it wants, because that commit is invisible to a view minted at `BEGIN` (`docs/spec/txn.md` §5). A writer meeting an undecided holder waits for its decide; a read-committed session refused four statements in a row because their row was committed after their view has its next such statement, having written nothing, run again once by the engine, claiming the row first (`docs/spec/txn.md` §5), so a retrying client cannot lose the row without bound. `serializable` and `read uncommitted` are refused by name, each with its reason. This is the server rung of a three-level chain — a connection overrides it with `SET ISOLATION LEVEL`, one transaction with `BEGIN ISOLATION LEVEL`. Names are case-insensitive and accept `-`/`_`. |
| `checkpoint_interval_ms` | — | `15000` | How often dirty pages are flushed (`docs/spec/wal.md` §11). `0` disables the cadence, leaving `SYNC`/shutdown as the only durability points. |
| `checkpoint_spread_percent` | — | `50` | The share of `checkpoint_interval_ms` a cadence run spreads its page writes over, `0`..`90`; `0` does not spread them (`docs/spec/wal.md` §8 item 2). |
| `checkpoint_backlog` | — | `datasync` | The device call a checkpoint step asks for and does not wait on: `datasync` or `writeback` (`docs/spec/wal.md` §8 item 2). |
| `checkpoint_publish` | — | `needed` | What a cadence run's publish writes: `needed` (the pages its anchor needs) or `all` (`docs/spec/wal.md` §8 item 3). |
| `checkpoint_backlog_pages` | — | `128` | The pages a cadence run writes between two backlog syncs, `1`..`65536`; `128` asks every other step, `64` after every step (`docs/spec/wal.md` §11 item 2). |
| `max_wal_size_mb` | — | `4096` | The size stated for the log, in MiB, `1`..`16777216`: the base of the checkpoint threshold, a target and never a refusal (`docs/spec/wal.md` §11, "A run asked for by the log accumulated"). |
| `checkpoint_wal_percent` | — | `25` | A cadence run is asked for, ahead of the clock, once the log since the instance's last cadence run reaches this share of `max_wal_size_mb`, `1`..`100` (`docs/spec/wal.md` §11). |
| `checkpoint_skip_log_percent` | — | `1` | A cadence period is not taken while the log since the asking core's last cadence run is at or under this share of the checkpoint threshold's bytes (`checkpoint_wal_percent` of `max_wal_size_mb`), `0`..`100`; `0` takes every period (`docs/spec/wal.md` §11, "A period not taken"). |
| `durability` | — | `group` | Durability class for every **logged** statement — `INSERT`, `UPDATE` and `DELETE` (`docs/spec/wal.md` §1). It is applied at `COMMIT`, so inside an explicit transaction one wait covers every statement in it rather than one per statement. `strict`/`d1` fsyncs before replying; `group`/`d2` is the same durability point with the fsync amortized over concurrent committers; `relaxed`/`d3` replies immediately and syncs on the drain below. Names are case-insensitive. |
| `wal_drain_interval_us` | — | `1000` | How often the WAL drain runs. Bounds a `relaxed` commit's loss window; a tick with nothing staged does no I/O. `0` disables it. |
| `inline_cell_width` | — | `64` | How many bytes a variable-width value (`varchar`) occupies inside a tuple (`docs/spec/heap-and-tuple.md` §3.3), unless the column declared its own width as `varchar(N)` (`docs/spec/types.md` §2b). A longer value still stores fine — it spills to the var-heap and the cell holds a pointer — so this is a **performance** knob, not a limit: raising it keeps more values in the tuple at the cost of padding every short one. Read **once**, at the bootstrap of a new database, and pinned into the superblock; every later mount validates the running value against the pinned one and refuses to start on a disagreement, naming both. Changing it for existing data is a rebuild, which is `Unsupported` — there is no migration. Legal range 16..4096. |
| `cores` | — | `1` | How many reactor cores this instance runs. **Not pinned**: the superblock records the count, and a mount under a different one records the new count and logs the change rather than refusing - nothing on disk names a core, and one stream publishes the anchor's slot 0 alone. A value above 1 spawns that many pinned reactor threads, which **share one WAL stream**: core 0 owns the log and every other core appends through it. (A volume written at an older superblock version, a multi-stream one among them, does not mount — there is no migration.) Bounded above by 64 (the superblock's WAL anchor slots, indexed by `core_id`) and by the machine's reported core count — pinned reactors never block, so overcommitting them serializes whole workloads behind each other. |
| `reactor_cpus` | — | *(absent)* | The CPU each reactor is pinned to, core 0 first: `0,2` puts reactor 0 on CPU 0 and reactor 1 on CPU 2 (BA-S2). It must name exactly `cores` distinct CPUs, each one the machine reports, or the server refuses to start. Absent, each reactor `k` above 0 runs on CPU `k` and core 0 runs unpinned - which, on a host numbering SMT siblings adjacently, puts reactors 0 and 1 on one physical core. A measurement at `cores > 1` names the map it ran under. |
| `indexes` | — | `on` | Whether a secondary index may be **read** (`docs/spec/index.md` §12.3). Off makes a statement on an indexed column take the walk it would have taken had the index not existed - a write's `WHERE` on an indexed column too, which reads the index to find its rows since DU (a write by a unique key named whole still descends by it). It does **not** change the compiled plan — `ANALYZE` still reports `IndexProbe`, and the switch steers the branch inside that step — so replies are byte-identical either way and the difference is work, not planning. **There is deliberately no key for index maintenance**: an index that stops being maintained is *wrong* rather than slow, and a config key that can produce a wrong answer is not a config key. Turning the write cost off is `DROP INDEX`. |
| `statistics_update` | — | `auto` | Who gathers column statistics (`docs/spec/plan-stats.md` §10). `auto`: the engine by itself, behind the workload; `manual`: a user's `GATHER STATISTICS` alone. Any other value refuses the boot. `SET STATISTICS_UPDATE auto \| manual` (admin) changes it for the run, instance-wide; a restart reads the key again. |
| `join_order` | — | `fixed` | Who may change the order a `SELECT`'s inner joins run in (`docs/spec/parser-v2.md` I12). `fixed` captures the order the engine chooses for a statement shape once every relation of the join has a published prior, and runs it from then on - no plan changes on its own; a captured order is persisted to `sys.plans` off the statement and loaded at a mount; `DROP PLAN <name>` (admin) re-arms one. `planned` chooses at every compile from the plan statistics (`docs/spec/plan-stats.md`). `written` runs the order written. Any other value refuses the boot. `SET JOIN_ORDER planned \| fixed \| written` (admin) changes it for the run, instance-wide; a restart reads the key again. |
| `physical_optimizer` | — | *(retired)* | **Retired since BZ**: the relayout planner and `SHOW RELAYOUT` it switched are deleted (`docs/spec/heap-and-tuple.md` §7.1), and a file naming the key is refused at startup by name. |
| `cabin_optimizer` | — | `off` | The Cabin controller (`docs/spec/cabin-controller.md`): the background controller over Observational Cabins. **Off by default, experimental** — a controller that acts is not a report. `SET CABIN_OPTIMIZER ON\|OFF` flips it at runtime (non-destructive both ways), and `SHOW META` reports it. The consumer is the controller's cadence task, which reads it at every batch boundary — before a tick's snapshot, between actions, and between a build's pages — so an `off` lands mid-build and the build discards cleanly. `SHOW CABIN_OPTIMIZER` is the view. |
| `cabin_optimizer_*` | — | see sample | The controller's tuning (`cabin-controller.md` §II.6): `_page_budget` (pages for the instance's optimizer-managed Cabins, > 0), the five `_theta_*_pct` thresholds as **percent integers** (300 = ratio 3.0; validation enforces the hysteresis gap `theta_drop < 100 < theta_create`, whatever the numbers), `_confirm_snapshots` (1..1000), `_amort_windows` (64 half-lives, 0 refused), `_cooldown_half_lives` (128, 0 accepted) and `_snapshot_interval_ms` (0 = no cadence). Parsed and validated at boot. |
| `decay_half_life` | — | `600` | How long an untouched lazy-decay score takes to lose half its weight, in seconds (`docs/spec/decay.md` R1). The one time-weighting the engine has; decay is computed lazily at read and touch, so the key prices nothing per second — it only decides how fast "hot" goes cold. `0` is refused: instant decay is "no score", which is not a configuration this engine offers. Consumed by the Cabin controller (`cabin-controller.md` PO2). |
| `log_dir` | `--log-dir` | *(empty)* | Prepended to `log_file` unless that is absolute. Created if missing. |
| `log_file` | `--log-file` | `kdb.log` | Log file name. Empty disables file logging. |
| `log_level` | `--log-level` | `info` | `trace`/`debug`/`info`/`warn`/`error`/`off`. |

An **unknown key is a startup error**, not a warning — a typo such as
`chekpoint_interval_ms` would otherwise look like it applied. Duplicate
keys, malformed lines, and out-of-range values are refused the same way,
each naming the file and line.

### The log

One line per event: `<unix_seconds> <LEVEL> [component] message`.

```
1785309288 INFO [expeditor] opening database 'lg.db', wal dir 'lg.db.wal'
1785309288 INFO [expeditor] checkpoint cadence 2000ms
1785309288 INFO [expeditor] listening on 127.0.0.1:15499
1785309290 DEBUG [checkpoint] checkpoint complete: redo_start=4096 pages_flushed=5
1785309295 INFO [expeditor] stopped cleanly; 8 pages persisted
```

The file is opened append-only, so a restart continues it rather than
erasing why the last run died.

**What each level costs.** The level a component reports at is a deliberate
contract, not a preference: `info` has to stay quiet under load, or a busy
server pays a `write()` syscall per tuple to say nothing.

| Level | Components | Volume |
|---|---|---|
| `error` | failed checkpoint, failed WAL sync, failed client `SYNC`, page corruption detected on read, a refused WAL-gate flush, a failed page write or barrier, a failed anchor publish, io-backend failure | rare; something is wrong |
| `warn` | failed query (with its full reason), cadence disabled, failed heap insert, buffer-pool frame exhaustion, io backend recovering | per failure |
| `info` | startup/shutdown, fresh-vs-existing bootstrap, catalog bootstrap, DDL (`CREATE TABLE`), published checkpoint anchor, client `SYNC`, `STOP` received | per lifecycle event — the default |
| `debug` | every query with its duration, checkpoint start/completion, connection accept/close, WAL sync, page-flush batches and their WAL waits, free-map and device syncs, superblock anchor writes, the catalog side of a DDL (root page, desc-page relink), catalog cache invalidation | **per request** |
| `trace` | every client request line, every heap insert/overwrite, every WAL record appended, **every page dirtied**, every page allocated/read/written, every row id issued | **per tuple** — a development tool, not an operating mode |

**Component tags.** `expeditor` (lifecycle), `client`/`query` (connections and
statements), `ddl`/`catalog` (schema and catalog writes), `heap` (tuple
writes), `page` (a page being dirtied — the page-modification journal),
`buffer` (frame table, flush batches, the WAL gate), `pagestore` (device
reads/writes, free map, corruption), `wal` (record append and sync),
`checkpoint` (checkpoint progress), `superblock` (anchor writes),
`bootstrap` (fresh vs existing), `sched` (reactor and io backend).

Two of these are worth knowing before turning `trace` on: `page` emits one
line per page mutation, and `buffer`/`pagestore` emit one per page touched.
On a write-heavy workload that is several lines per tuple.

Successful replies are summarized (`-> 29B reply`), never echoed: a log that
reproduces result sets is a log that cannot be kept. A *failed* reply is
logged in full, because its whole content is the reason.

Sample at `trace`:

```
1785309852 DEBUG [client] accepted fd=8 open_connections=1
1785309852 TRACE [client] fd=8 request "INSERT INTO acct VALUES ('alice')"
1785309852 TRACE [heap] insert page=128 slot=0 id=1 bytes=15
1785309852 DEBUG [query] "INSERT INTO acct VALUES ('alice')" -> 29B reply in 81us
1785309852 WARN [query] "SELECT * FROM nosuchtable" -> ERR no relation named 'nosuchtable' (byte 14) in 32us
1785309849 TRACE [wal] append CHECKPOINT_BEGIN lsn=4096 txn=0 page=4294967295 bytes=40
1785309849 DEBUG [wal] sync durable_lsn=4176 appended_lsn=4176 pending_group_commits=0
1785309852 TRACE [catalog] issued row id 1 for table oid 1000
1785309852 TRACE [page] dirty page=128 lsn=4176 rec_lsn=4176
1785309853 DEBUG [checkpoint] started: begin_lsn=4256 dirty_pages=3 active_txns=0 redo_start=4176
1785309853 DEBUG [buffer] wal wait: page 128 needs lsn 4176 durable
1785309853 TRACE [pagestore] wrote page=128 (checkpoint)
1785309853 DEBUG [superblock] wal anchor written for core 0: redo_start=4176 durable_lsn=4340
1785309853 INFO [checkpoint] anchor published: core=0 checkpoint_lsn=4256 redo_start=4176 durable_lsn=4340 segment=0
```

This is a *diagnostic* log, not per-request tracing — no per-request
tracing surface exists. The `in <n>us` figure on a query line is the
closest thing available, and it is one number for the whole request, not
a per-layer breakdown.

## 2. Wire protocol — KWP/1

The whole normative description is `docs/spec/protocol.md`; this is what a
client author has to know to write one.

- **Transport:** one TCP connection per session. TLS 1.3 when the port is
  configured for it, from the first byte — there is no upgrade handshake.
- **Framing:** every message in both directions is
  `{length u32 LE, type u8, flags u8, reserved u16, payload}`, where
  `length` counts everything after itself. Binary, little-endian end to
  end. Two string shapes inside a payload: `Str` is `{u16 len, bytes}` for
  names, `Text` is `{u32 len, bytes}` for content, both UTF-8 and neither
  NUL-terminated.
- **Handshake, before anything else:** `C_HELLO` carries the magic
  `'KWP1'`, a `[min, max]` version range, a capability bitset and an
  `auth_method`. The server answers `S_HELLO` with the chosen version, the
  **intersection** of the capabilities, a `session_id` and a `cancel_key`,
  then `S_READY`. A capability bit this server does not know is dropped by
  the intersection rather than refused, which is how a newer client
  connects to an older server.
- **Statements:** `C_PARSE {name, sql}` → `S_PARSE_OK {pattern_id}`;
  `C_BIND {portal, statement, params}` → `S_BIND_OK`;
  `C_EXECUTE {portal, max_rows}` → a result. A named statement lives until
  `C_CLOSE` or disconnect; the unnamed one (`""`) is replaced by the next
  `C_PARSE`. **`pattern_id` is informational** — log it, never interpret
  it; it names a row in this instance's statistics and is not a handle.
- **Parameters carry their own type**: `{type_oid u32, type_mod u32,
  i32 len | -1 = NULL, bytes}`, and they replace the `?` placeholders of
  the parsed statement in order. `type_oid` is the engine's own column
  type number, which is also what `S_ROW_DESC` reports — one numbering,
  two directions.
- **Prepare into a named statement to be parsed once** (`protocol.md` §5,
  EA): a named statement's parse is kept, and each `C_BIND` of it fills
  the parse with values, so an execution parses nothing; the unnamed
  statement, and a bind carrying a NULL, are parsed at every execution.
  **A text value holding a single quote binds only into a named
  statement**: SQL text has no spelling for it, so the unnamed statement
  refuses it at `C_BIND`.
- **Results:** `S_ROW_DESC` describes the shape once — per field a name, a
  `type_oid`, a wire width (`-1` for variable), flags and a `type_mod`
  (the packed `(precision, scale)` of a `DECIMAL`, zero otherwise). Then
  `S_ROW_BATCH` frames, each `{row_count u16, rows…}`, each row a
  `{i32 len | -1 = NULL, bytes}` per field. Then `S_COMPLETE {tag,
  rows_affected}`.
- **A relation's tuple key field is always 8 bytes**, little-endian, whatever
  integer type the column declares: `type_oid` names the declared type,
  `type_len` is 8, and the value can exceed the declared range. A load
  chunk sends it the same way (`protocol.md` §6). Decode an integer by
  the field's own length, not by its `type_oid`.
- **A statement with no result set** answers `S_COMPLETE` alone, its `tag`
  being the sentence the engine rendered. Where that sentence carries
  *lines* — `ANALYZE`'s plan, the one such reply since `SHOW` and
  `DESCRIBE` became views (`sys-views.md` SV5) — it arrives as a
  one-column `varchar` result set, one row per line, flagged
  `kFieldFlagDiagnosticLine` in the description.
- **No text result mode exists.** A `DATE` is an epoch day, a `TIMESTAMP`
  is microseconds, a `DECIMAL` is its unscaled integer with the scale in
  the description, a `UUID` is its 16 bytes in text order, a
  `FLOAT64` its 8 IEEE 754 bytes, an `INTERVAL` its microseconds (int64) and
  then its months (int32) in 16 - as a parameter in arithmetic, written
  `CAST(? AS interval)`, a `BYTEA` its bytes as they are, and a `VECTOR` its `float32`s little-endian with
  N in the description's `type_mod`, each in a result and as a parameter alike. Rendering them for a human is the client's job, and
  `tools/kwp.py`'s `render_value` is the reference for how.
- **Pipelining and errors:** a client may send `C_PARSE`/`C_BIND`/
  `C_EXECUTE` without waiting. After any `S_ERROR` the server **discards
  every frame until the next `C_SYNC`**, then answers `S_READY` with the
  transaction state. That skip-to-sync rule is the whole pipelining error
  contract; a client that does not send `C_SYNC` after an error will find
  its next statement swallowed. **Pipelined, the answers arrive together**:
  `S_PARSE_OK` and `S_BIND_OK` for frames sent ahead of a `C_EXECUTE` come
  with the statement's own answer, at its completion, or with its first rows
  when it streams (`protocol.md` §5, BN-R7 of
  `workorder-bn-opt-read-update-path.md`); a client that waits for
  `S_PARSE_OK` before executing gets it at once.
- **Rows can arrive before the statement ends**: with `max_rows = 0`, an
  unsorted, unaggregated `SELECT` whose outermost relation is walked sends
  its rows every 64 pages it walks (`protocol.md` §7 names the shapes,
  CE), so a client may process `S_ROW_BATCH`es as they come - but **a
  statement that ends in `S_ERROR` has no result**, whatever rows came
  before it, and a client discards them. A client that stops reading
  parks the statement, which keeps its read view and its borrow - and an
  explicit transaction past its lifetime ceiling - until the client reads
  again or the connection closes.
- **Errors** are `S_ERROR {code, retryable, severity, message, detail?,
  position?}`, `code` being `category << 16 | detail`. `severity` says
  whether the connection survives: an ordinary refusal leaves it standing,
  and only framing corruption and a handshake failure close it.
- **Transactions:** `C_TXN_BEGIN {durability}` / `C_TXN_COMMIT` /
  `C_TXN_ABORT` → `S_TXN_OK`, whose `flags` bit 0 says the commit was
  acked under D3's relaxed semantics. `durability` is 0 for the session
  default, 1/2/3 for D1/D2/D3.

### What a client must special-case

These are the engine's own semantics, unchanged by the framing, and they
hold on the debug port too (Appendix A gives the text spellings).

- **`TXN_CONFLICT` with `retryable = 1` is the one error worth a retry
  loop.** Another transaction wrote a row this one wanted, or a wait for a
  lock closed a cycle or reached its bound; there is no partial recovery, so
  the whole transaction is rolled back and retried. **Every other code is not retryable**, and
  the bit is the compatibility surface: read the bit, not the message.
  After a conflict the session is in a failed transaction and answers only
  `C_TXN_ABORT` and `C_SYNC` until it is rolled back - except a
  statement-owned DDL lock's refusal: a `TXN_CONFLICT` refusing `CREATE
  ASSERTION`, `CREATE TRANSITION` or an `ALTER TABLE` rename its relation
  fails nothing, and when the session's own transaction holds that
  relation, end the transaction, then re-issue the statement.
- **`LOCK ADVISORY ... IF AVAILABLE` that finds the key held is a success**:
  `S_COMPLETE` with the tag `LOCK ADVISORY BUSY` and `rows_affected = 0`,
  against `LOCK ADVISORY` and 1 for a grant. A client library hands the count
  to its caller. What an application owes: `manual/client/client.md` §5.
- **`UNKNOWN_OUTCOME` means the statement may have run, and must not be
  retried.** The engine answers it to a commit whose record reached the
  log and whose sync then failed (`txn.md` §6): the log has stopped, so
  every later write is refused until a restart, and the restart decides
  whether the commit stands. This engine issues tuple keys, so a retry
  would insert a *second* row rather than replay an idempotent one; **read
  the data back after the restart**, or carry a token (below). It is not a
  `TXN_CONFLICT` and never carries `retryable = 1`.
- **A connection that drops mid-statement may find the statement applied.**
  That is the contract, not an edge case. A drop sets the session's cancel
  flag, as `C_CANCEL` does (`protocol.md` §10), and rolls back an open
  transaction: a walking `SELECT` and a walked `UPDATE` or `DELETE` end at
  their next pause, an autocommit one with its rows undone. **A write that
  does not pause - an `INSERT`, a write by one key - and a `COMMIT`
  already dispatched run to completion**, and the client never hears how.
  Shutting down the sending side alone is a drop: read every reply first.
  `C_TERMINATE` closes at once too, so a reply the socket has not yet taken
  when it is handled is lost; send it after the last reply is read.
- **`UNSUPPORTED` and `NOT_IMPLEMENTED` are two different answers to "will
  this ever work?"** Both mean the statement was understood and declined,
  both carry the byte position of what was declined, and neither is
  retryable. They differ in one thing, and it is the thing a client library
  wants: `UNSUPPORTED` is a form this engine's architecture cannot admit —
  updating `keyidentity`, comparing two decimals of different width, a
  subquery nested deeper than the engine's fixed limit — so **no later server answers
  it** and the statement must be rewritten. `NOT_IMPLEMENTED` is a form the
  design admits and this release has not built — outer joins, CTEs,
  `ALTER TABLE ... MODIFY` — so a client may feature-detect and
  try again against a newer server.
- **`REPEATABLE READ` is one snapshot on one core.** A transaction pins
  its view at `BEGIN` and every statement of it - read and write - runs
  where the session is, so the promise needs no cross-core protocol
  (background: until v3.0.0's M3 a transaction could reach another core
  and carried its snapshot there).
- **Money is `int64` minor units, or `decimal(p, s)`, never `float64`**: it
  holds no exact `0.1`, and `SUM` and `AVG` over it are refused.

## 3. A retry that cannot run twice: the token recipe

A reply lost on the network leaves the client one safe move, to send the
request again, and this engine issues tuple keys, so a resent `INSERT`
inserts twice. **The client makes the work at-most-once with a row of its
own**, committed in the same transaction as the work. The engine keeps no
token of its own (`instructions/v3.5.0/workorder-el-commit-outcome-and-at-most-once.md`,
EL-Q2 (a)); the recipe's tests are the cells of
`tests/el_token_recipe_rig_test.cpp`.

```sql
CREATE TABLE tok (token char(16) PRIMARY KEY, state int64, result int64) HEAP;
-- HEAP: a BTREE, which a table with no storage word is, refuses a string key
-- or: (token int64 PRIMARY KEY, ...), a named 52-bit tuple key, on either

-- the work, and every resend of it, with the request's token:
BEGIN;
INSERT INTO tok VALUES ('req-0000000042', 1, <result>);   -- first statement, one row
<the request's writes>;
COMMIT;

-- the burn: "did it commit?", final
INSERT INTO tok VALUES ('req-0000000042', 2, 0);          -- autocommit
```

- **The token insert must be the transaction's first statement, one
  row.** Only a statement that has written nothing waits for an undecided
  holder's decide and runs again (`index.md` §10.2); a later one, or a
  second row of a multi-row `INSERT`, is refused `TXN_CONFLICT` instead.
- **What a resend's token insert answers**: the first attempt committed -
  refused `already present` or `already held` (or `rows=0` spelled
  `ON CONFLICT (token) DO NOTHING`, which refuses nothing): `ROLLBACK`
  and read the stored result; undecided - it waits for the decide and is
  answered by it; rolled back, or a dropped connection's - it is placed
  and the resend runs the work.
- **The burn** answers once: refused means the original committed;
  placed means it never will, because the original's own token insert is
  then the duplicate. Undecided, it waits.
- **The refusal is durable at `group` and `strict`, and not at
  `relaxed`.** A commit is visible at `group` and `relaxed` before its
  sync (`txn.md` §4.1), so the token can be found held by a commit a crash
  would still withdraw. A session at `group` or `strict` is answered
  `already present`, `already held` or `rows=0` only once the log is
  durable up to that commit (`txn.md` §1, E2): the answer may take one
  log sync, and a log that fails in that wait answers its own error, on
  which nothing is known and the resend is sent again after the restart.
  A session at `relaxed` is answered at once and may be told of a commit
  the next crash takes back: run the resend and the burn at `group` or
  `strict`, never `relaxed`.
- **A resend meeting the lock wait's fault net** (1 s) is refused
  `TXN_CONFLICT retryable=1`: send it again.
- **Retention is yours.** A deleted token under a `char(16)` primary key
  is free at once, so a late resend would run the work again, and so is
  one under an `int64` tuple key. Keep a token's row for
  at least your retry horizon, and put the time in the token if you
  expire them.
- **What it does not give**: no comparison of a resend's request with the
  original's unless you store one in the row; a token's scope is whoever
  can write `tok`; an autocommit write pays `BEGIN` and `COMMIT` round
  trips it did not; and nothing makes `UNKNOWN_OUTCOME` (§2) knowable
  before the restart - a burn after it is answered by what the restart
  kept.

## 4. Using `tools/ckdbs_cli.py`

A one-shot command's exit code is 0 whatever the server replied - the CLI
does not interpret the reply. It exits 1 if it cannot connect, if a `-f`
file cannot be read, or if any statement of a `-f` run replied `ERR`.

**Interactive REPL** - omit the command:

```sh
python3 tools/ckdbs_cli.py
ckdbs> PING
PONG
ckdbs> DESCRIBE accounts
oid=4000 root_page_id=128 clustered_type=BTREE next_id=1 columns=2
pos=0 name=id type=int64 notnull=yes tuple_key=yes autoincrement=if-omitted
pos=1 name=name type=varchar notnull=yes tuple_key=no autoincrement=no
ckdbs> help        # local-only hint list (KNOWN_COMMANDS), not sent to the server
ckdbs> exit         # local-only: closes this connection, does NOT stop the server
```

`exit` / `quit` (and Ctrl-D) close just the CLI's own connection. Sending
the server's own `STOP` command instead shuts the whole server down, and
the REPL detects that and exits automatically since there is nothing left
to talk to.

**`SHOW META`'s log recycling block** (BC, `docs/spec/wal.md`
§11-4), on core 0 only: `wal_first_segment` (the oldest segment the log
still holds), `wal_segments_removed` and `wal_remove_failures`; beside
them, every device sync's live segments and the ones it `fdatasync`ed,
totalled, `wal_sync_segments` and `wal_sync_synced` (a segment is synced
only where it was written since its last sync, ET). A failed
removal refuses nothing; the log is only larger than it needs to be.
**The body pool's counts** (`docs/spec/wal.md` §4.1), beside that block
and **on every core** - the device is the instance's one, so every core
prints the same counts: `wal_pool_pooled` (retired segment files kept as
bodies), `wal_pool_taken` (bodies a creation took from the pool, the one
pooled last first), `wal_pool_read` (taken bodies the preparer read whole
and then offered to a roll; an inline take is not read), `wal_pool_built`
(bodies built new), `wal_pool_refused` (files a test or a rename kept out
of the pool: a second link, a shared or unwritten extent, a file system
that does not answer for its extents, a short file), `wal_pool_overflow`
(files retired while the pool was full) and `wal_pool_held` (pool files
now). A refused or overflowing file is unlinked. In a build with
`-DKDS_WAL_SEGMENT_POOL=OFF`, and at one core in any build, every count but
`wal_pool_built` reads 0. A taken body is counted beside the roll's
outcome (`wal_roll_body_hit`, `_waited`, `_inline`), not as a fourth one:
a body built ahead and one built by the roll can each be a taken file. The
recovery block prints `recovery_redo_start` and
`recovery_redo_start_recomputed` only when redo's floor raised the start;
its `recovery_torn_tail` is 1 where the mount's scan ended on bytes that
were not zeroes - a record a crash cut, or, on a pooled body, an earlier
segment's bytes, which a clean stop leaves there too.

**`SHOW META`'s `contention` block** (BA-S2,
`include/kds/base/contention.hpp`). Unlike the WAL block it is the
instance's, summed over every core when read, so it reads the same from any
session. Per latch kind - `other`, `frame_table`, `free_map`, `free_map_flush`, `window`,
`lock_partition`, `lock_wait_for`, `wal_stream`, `wal_sync_gate`,
`assertion_dir`, `optimizer`, `superblock`, `cabin_partition`, `handoff`,
`stats_ring`, `plan_table` - `contention_<kind>_waits` and `contention_<kind>_wait_us`
count only the acquisitions that found the latch held, and the time they
waited; for `frame_table`, `window` and `lock_partition`, the three kinds
`latch_spin_us` lets spin before they park (TXN-AA-001-S1),
`contention_<kind>_parks` counts those waits that parked on the latch's
mutex - every one at `latch_spin_us = 0` - a wait the spin outlasted being
a wait and not a park. For `frame_table`, a latch of 16 stripes, `_waits`
and `_parks` count the stripes waited for - a hit waits for one, an
acquisition of the whole latch for each stripe it found held - and
`_wait_us` is the time waited either way. Beside them: `contention_page_latch_waits` and
`contention_page_latch_spin_turns`; `contention_syncs_inline` (a sync run
inline on a reactor) and `contention_syncs_writer` (the writer
thread's); `contention_drain_passes_pending`; `contention_ceiling_waits` and
`contention_ceiling_wait_us` (a statement waiting for another commit's
marker, at its head for its own session's last commit, BA-S1c, or
mid-statement for a busy row's writer that committed above the snapshot
ceiling, `foreign-keys.md` §3a; one per wait entered, including one the
ceiling already covers); `contention_carves`, `contention_checkpoint_runs`,
`contention_carve_longest_us` and `contention_checkpoint_longest_us`; and
one `contention_refused_<site>` per site a stale descent is refused
`TXN_CONFLICT` at (`btree_descend`, `btree_parent`, `btree_secure`,
`btree_lookup`, `index_descend`, `index_parent`, `index_secure`), and
`contention_descent_hops`, the moves right along a leaf chain a descent
took in place of starting over from the root (DK's D2).
`contention_frame_table_walks` counts the holds of the frame table's latch
that walk resident frames - each 1,024-slot chunk of a checkpoint's two
dirty tables (a flush collects through the second), a full pool's refusal
message and two census readers; the table is sized once, so no insert
rehashes it - with
`contention_frame_table_walk_us`, their total, `contention_frame_table_walk_longest_us`,
the longest, and `contention_frame_table_walks_over_100us`, `_over_1ms` and
`_over_10ms`; above one core only, since no latch is held at one (DO-Q1).
A server built with `-DKDS_LATCH_HOLD_CENSUS=ON`, a bench build, also
prints per latch kind `contention_<kind>_holds`, `contention_<kind>_hold_ns`
and `contention_<kind>_hold_longest_us`: every acquisition, uncontended
ones included, and how long it was held.
Since BA-S14 a clustered-tree refusal is re-run inside the engine rather
answered, for a statement that wrote nothing before it, and
`contention_structural_reruns` counts the re-runs. A `READ COMMITTED` statement re-run because its row's writer committed after its view (`txn.md` §5) is counted as `contention_claim_first_reruns`, and the wait some of those take for another core's commit to stop hiding that writer's is counted among `contention_ceiling_waits`, which no tally separates. A `SELECT` discarded and run again for a page whose read left its reactor (`page.md` §12) is counted apart, as `contention_miss_reruns`, and is never answered as a refusal. Every
field is printed at every core count; at `cores = 1` only the latches that
are armed there (the window, the superblock, the WAL sync gate) can move, and only if another thread takes them - the sync gate
does, since the WAL writer thread syncs through it beside the reactor.

**`SHOW META`'s WAL segment roll instruments** (BQ-S1,
`instructions/v3.0.0/workorder-bq-wal-segment-roll.md`). Three kinds of
field, read differently:

- **The stream's totals, the same on every core and never summed across
  cores**, since the instance has one stream: `wal_append_lsn` (the
  stream's byte position, whose delta over a window is the log volume
  written in it), `wal_rolls`, `wal_roll_hold_us` and
  `wal_roll_hold_max_us` (the latch hold of every roll, summed, and the
  longest), the step times `wal_roll_seal_us`, `wal_roll_flush_us`,
  `wal_roll_sync_gate_us` (waiting out a sync in flight), `wal_roll_sync_us`
  (the roll's own device sync, split into `wal_roll_sync_tail_us` for the
  segment being left and `wal_roll_sync_rest_us` for the rest of the live
  run - a segment not written since its last sync is skipped and costs
  nothing - over `wal_roll_sync_segments` live segments in all and at most
  `wal_roll_sync_segments_max` in one) and `wal_roll_create_us` (the new
  segment's creation, split into `wal_roll_body_wait_us`, `wal_roll_body_us`,
  `wal_roll_header_us`, `wal_roll_rename_us` and `wal_roll_dirsync_us`), and
  the body's outcome counts `wal_roll_body_hit` (built ahead and ready),
  `wal_roll_body_waited` (built ahead, not yet ready) and
  `wal_roll_body_inline` (built by the roll itself). The totals include
  rolls on peers, whose inline syncs `wal_syncs` never counts.
- **Three contention tallies, parts of the stream latch's own pair and never
  additions to it**: `contention_wal_drain_latch_wait_us`, the WAL drain's
  part of `contention_wal_stream_wait_us`; `contention_wal_roll_blocked_waits`,
  the part of `contention_wal_stream_waits` whose wait a roll's hold
  overlapped; and `contention_wal_roll_blocked_wait_us`, the part of the wait
  the hold covered. All three stay 0 at `cores = 1`, where the stream latch
  is null.
- **A parked commit's wait by span** (GC-S1, `sys-views.md` §6.6a,
  `wait-events.md`, `commit.wal_flush`): the `commit_wait` section's
  `cwf_*` fields are the session's core's row of `sys.commit_wait_spans`;
  `wal_sync_tail_us` and `wal_sync_rest_us` (core 0's, beside
  `wal_sync_calls`) are the device's time in the log's syncs;
  `wal_span_notes_dropped` is the instance's; and two contention tallies,
  `contention_wal_flush_wait_outs` and `contention_wal_flush_wait_out_us`,
  are the times a flush found another thread's write in flight and how
  long it waited it out, summed over the instance (per core as
  `load_c<k>_wal_flush_wait_outs` and `load_c<k>_wal_flush_wait_out_us`,
  each absent when 0). The log's device writes and their time are
  `sys.commit_wait_spans`' `device_write` row.
- **`contention_visibility_window_lookups`** (BM-S1): every
  `LookupCommit` - a read view's question its floor did not answer, or a
  horizon wait's - counted at every core count, under the window latch only
  above one core.
- **`contention_horizon_reclaims`, `contention_horizon_reclaims_skipped`,
  `contention_horizon_reclaims_pinned`** (TXN-AA-003): the undo purge's
  asks for the visibility floor (`txn.md` §4.1) - one that ran a
  reclamation pass, one `reclaim_skip_ids` answered without it, and the
  passes that left the floor more than `reclaim_skip_ids` ids below its
  candidate (at 0, any pass a live snapshot held back).
- **`contention_call_commit_yields`** (SCHED-AA-001): the turns a `CALL`
  body gave its core at a statement boundary for a parked commit that was
  durable (`template.md` §4); 0 unless `call_yields_to_durable_commit` is
  on.
- **Per core, beside `load_c<k>_waited_wal_stream_us`**:
  `load_c<k>_wal_drain_latch_wait_us`, `load_c<k>_wal_roll_blocked_waits`,
  `load_c<k>_wal_roll_blocked_wait_us` and `load_c<k>_visibility_window_lookups`,
  each absent when 0. The rest of
  `load_c<k>_waited_wal_stream_us` is every other stream-latch acquisition on
  that core - statements, the checkpoint's flush, writeback's, the anchor
  publish's detach, and on core 0 the threads that declared no core.

Each roll also writes one Info line to the server log, `[wal] roll seg=...`,
with its start and end on the steady clock and every step's time; it is
absent at `log_level = warn`.

**Above one core, core 0's `group` syncs moved from `wal_syncs`'s inline
half to the writer's at BA-S7** (`docs/spec/wal.md` §3):
`contention_syncs_inline` counts only `strict` commits, `SYNC` and
write-ahead gates there, and `contention_drain_passes_pending` counts every
drain taken with a commit staged, a pass reported as work or not. At one
core nothing moved.

**A failed log write stops the instance's writes** (`docs/spec/wal.md`
§6-5). Once the log device refuses a write or a sync, every statement that writes is
refused with the `IoError` category, naming the stop, and `SHOW META` prints `wal_stopped=1`.
Autocommit reads go on. Only a restart brings writes back; the mount recovers every
`strict` and `group` commit acknowledged before the stop, while a `relaxed`
commit whose bytes had not reached the device is lost, as in a crash. A
`COMMIT` refused by the stop is not known to have failed: its record may
already be on the device, and the mount then recovers it. A client that
retries a refused write before the restart is refused again.

`--host` / `--port` override the loopback default if the server is bound
elsewhere.

## 5. Writing your own client

**Read `docs/spec/protocol.md` first** — it is the normative description
and this is the orientation.

The shortest correct client is a loop over four things: frame, handshake,
statement, sync.

1. **Frame.** Write `{length u32 LE, type u8, flags u8, reserved u16,
   payload}` and read the same. TCP has no message boundaries, so a read
   may split a frame anywhere including mid-header — accumulate until
   `4 + length` bytes are buffered, then take exactly that many. Refuse a
   `length` outside `[4, 16 MiB]` rather than allocating against it.
2. **Handshake.** Send `C_HELLO`, expect `S_HELLO` then `S_READY`. Keep
   the negotiated capability set: it is the intersection, so a bit you
   asked for and did not get is a feature this server does not have.
3. **Statement.** `C_PARSE`, `C_BIND`, `C_EXECUTE`; then read frames until
   `S_COMPLETE` or `S_ERROR`, collecting `S_ROW_DESC` once and
   `S_ROW_BATCH` repeatedly, and answering `S_PORTAL_SUSPENDED` with
   `C_CONTINUE` if you set a `max_rows`.
4. **Sync.** Send `C_SYNC` and wait for `S_READY` — **always, not only
   after an error**. After an `S_ERROR` the server discards frames until
   it sees one, so a client that skips it loses its next statement to the
   discard; sending it unconditionally is one code path instead of two.

`tools/kwp.py` is the reference implementation of exactly that, with the
reasoning in comments, and `tools/ckdbs_cli.py` drives it. It authenticates
(`Connection(..., user=, password=)`: SCRAM-SHA-256 in `C_AUTH` frames, the
server's signature verified before `S_HELLO` is read) and speaks TLS 1.3
(`tls=kwp.tls_context(...)`, the certificate and name verified unless told
not to); the tools spell these `--user`, `--tls`, `--tls-ca <file>` and
`--tls-insecure`, with the password from `KDS_PASSWORD` or a terminal
prompt and never an argument (`manual/server/backup-restore.md` §10).

Things a robust client should handle that the CLI does not bother with,
since it is a manual-use tool:

- A `read()`/`recv()` returning zero bytes means the server closed the
  connection (after `C_TERMINATE`, a fatal error, or a crash) — do not
  spin retrying.
- **Render values yourself.** There is no text result mode: a `DATE`
  arrives as an epoch day, a `TIMESTAMP` as microseconds, a `DECIMAL` as
  its unscaled integer with the scale in `S_ROW_DESC.type_mod`. A client
  that prints the integer has printed the wrong thing.
- **Switch on the error `code`, not on the message.** The category is the
  compatibility surface and the message is prose. In particular, retry on
  `retryable = 1` and nothing else, and never retry `UNKNOWN_OUTCOME`.
- Many clients are served concurrently, cooperatively, on one thread per
  core; no client blocks another, and no two statements of one connection
  run at once. Do not send a second statement before the first has
  answered — the session is stateful and the protocol has no request ids,
  which is why `C_SYNC` is the barrier.

---

# Appendix A — the newline debug surface

**Off by default.** It exists on `debug_text_port` and nowhere else
(`docs/spec/protocol.md` §12): one command per line in, one line out, no
framing beyond the newline. It is an internal development and inspection
protocol, not a client-facing API.

`tools/ckdbs_cli.py --text` speaks it, and so does any tool that can open
a TCP socket and write newline-terminated text:

```sh
printf 'PING\n' | nc 127.0.0.1 <debug_text_port>
```

Everything the command reference (`manual/sql/sql.md`) says about statements applies unchanged
— the difference is only how the bytes are framed and how the answer is
rendered.

- **Transport:** one TCP connection per client.
- **Request:** exactly one command per line, terminated by `\n` (a
  trailing `\r` before the `\n` is tolerated, so CRLF clients work too).
- **Response:** exactly one line back per command, `\n`-terminated, never
  containing an embedded newline of its own.
- **Encoding:** ASCII/UTF-8 text; commands are case-insensitive keywords,
  arguments are space-separated.
- **Session model:** a connection can send any number of commands in
  sequence, reusing the same socket. There is no pipelining contract
  beyond "one line in, wait for one line out, then send the next" -
  clients should not assume out-of-order or batched responses.
- **Errors** are just another response line, always prefixed `ERR `. There
  is no separate error channel - a malformed or unrecognized line never
  closes the connection or crashes the server, it just gets an `ERR ...`
  reply (see `CommandDispatcher::Dispatch`, `src/server/command_dispatcher.cpp`).
- **The special cases of §2 carry their category as a token** a retry
  loop reads rather than prose: `ERR TXN_CONFLICT retryable=1 ...`,
  `ERR UNKNOWN_OUTCOME retryable=0 ...`, `ERR UNSUPPORTED retryable=0 ...`,
  `ERR NOT_IMPLEMENTED retryable=0 ...`, `ERR FK_VIOLATION retryable=0 ...`,
  `ERR ASSERTION_VIOLATION retryable=0 ...`, `ERR TRANSITION_VIOLATION retryable=0 ...`,
  `ERR CHECK_VIOLATION retryable=0 ...` (a templated transaction's `CHECK`
  that did not hold; the call is rolled back, `template.md` §4a).
  The `retryable=` token will not change spelling. The semantics are §2's;
  every other `ERR` is not retryable. After a conflict the connection is
  in a failed transaction and answers only `ROLLBACK`/`ABORT`/`SYNC`/
  `STOP`/`PING` until it is rolled back, except after §2's statement-owned
  DDL lock refusal, which fails nothing.
