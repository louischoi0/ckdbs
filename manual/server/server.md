# KDS Server Manual

Building, running, configuring and operating `kds_server`, verified against
`src/server/main.cpp`, `scripts/*.sh`, `CMakeLists.txt`, `kds.conf.sample`
and `docs/spec/client-manual.md` as of 2026-08-10. For the SQL surface see
`manual/sql/sql.md`; for the wire-level command reference see
`docs/spec/client-manual.md`.

---

## 1. Building

Requirements: CMake ≥ 3.20, a C++20 compiler. The build has no external
dependencies apart from GoogleTest for the test targets
(`KDS_BUILD_TESTS`, default `ON`).

```sh
scripts/build.sh          # configure + build into ./build (Debug)
scripts/test.sh           # build, then ctest --output-on-failure
```

`build.sh` resolves paths from its own location, so it works from anywhere.

**Debug is the default build type** (`CMakeLists.txt` sets it when unset).
Two trees exist by convention:

- `./build` — Debug. Development and tests.
- `./build-release` — Release. **Every measurement must come from here** —
  Debug has reported the wrong sign of a change twice
  (`docs/inflight/in-progress/workplan-aggregate-perf.md`).

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release -j"$(nproc)"
```

The tree also builds `kds-inspect`. This read-only tool prints what the host
and a volume's devices report, before a server starts on them:
`manual/server/kds-inspect.md`.

## 2. Running

```
usage: kds_server [<data_file>] [--config <path>] [--port <n>]
                  [--log-file <name>] [--log-dir <dir>] [--log-level <level>]
```

```sh
./build/kds_server --config kds.conf.sample   # kds.db, port 15432, ./kdb.log
./build/kds_server --config kds.conf          # from your own settings file
scripts/run.sh                                # build + run with kds.conf.sample
scripts/stop.sh                               # graceful stop (sends STOP via the CLI)
```

**A config file is required to start**: `buffer_pool_frames` has no
default, so a bare `./build/kds_server` is refused at startup.
`kds.conf.sample` sets it to 131072 frames (1 GiB of page memory).

**In Docker**, `compose.yaml` at the repository root builds a Release image
and runs it with `docker/kds.conf` (`listen_address = 0.0.0.0`, 256 MiB of
page memory, data under the `kds-data` volume):

```sh
docker compose run --rm cli    # build, start the server, open a SQL prompt
docker compose up -d kds       # the server alone, published on 127.0.0.1:15432
docker compose down            # stop it (SIGTERM: a clean shutdown checkpoint)
```

The port is published on the host's loopback only, because `auth` is off;
set `auth = scram` and `tls = on` in `docker/kds.conf` before publishing it
wider. A container build has no `.git`, so the version a backup manifest
records is `unknown`.

On startup the server prints the data file, page count, superblock version,
log destination and the port, then blocks in `Serve()` for the life of the
process. At `log_level = info` the log also carries, after recovery, one
Waystone line, `INFO [waystone] waystone_recording=<on|off>
waystone_replay=<on|off> waystone_opted=<n>`: the two keys and how many
query shapes are opted in. With `waystone_opted=0` nothing records,
whatever the keys say (`manual/sql/sql.md`, `WAYSTONE ON`). Each start
takes the previous directories' pages back - their trail pages freed
whatever `waystone_recording` says - and with `waystone_recording = on`
gives every opted shape a fresh, empty trail directory, built on a previous
directory's page where one was taken (with it off, none is made, and every
taken directory page is left); at `log_level = info` it logs
`INFO [waystone] the stale directories: <n> trail page(s) freed, <n>
directory page(s) reused, <n> left` when there were any, and logs
`INFO [waystone] <n> opt-ins lapsed at fingerprint version <v>` when a newer
build stopped honouring opt-ins made under an older fingerprint. The data file is created if absent; the WAL segments live in
`<data_file>.wal/` unless `wal_dir` says otherwise. Every volume this build
mounts has **one WAL stream for the instance**, whatever `cores` says, and
`SHOW META`'s `wal_topology` field says so. A volume whose superblock
records more than one stream **does not mount**: there is no migration,
and the refusal names it.

**This build mounts superblock version 45 only** (2026-12-31: a row's id is 52
bits, and a primary key has up to eight columns and `BITS`). An older volume,
and a backup taken from one, is refused by name: §7 says how to move its
tables. Every WAL segment repeats its volume's identity, so **a log directory
that another data file left is refused at startup** - the refusal says the
segment is another volume's - instead of being replayed.

The listener is **loopback only** (`127.0.0.1`) unless `listen_address`
says otherwise, and by default plain TCP with no authentication: TLS 1.3
and SCRAM are off until `tls = on` and `auth = scram`. The port speaks the
binary wire protocol, KWP/1 (`docs/spec/protocol.md`).

**Every core accepts on the port.** With `cores > 1` each core binds `port`
with `SO_REUSEPORT` and the kernel decides which core accepts a connection,
under the same `tls`, `auth` and statement limits as on any other. A client
cannot choose its core, and **a session does not keep it**: at the start of
each transaction the server may move the session to a core that has been
markedly less busy, and the transaction then runs to its end there. A
session moves at most once per half second, and a session whose own work is
what makes its core busy is not moved. `SO_REUSEPORT` has one cost worth knowing: another process running as
the same user can bind the same port and silently take a share of the
connections, so do not start two instances on one port. With `cores = 1`
the port is bound exclusively. The `peer_listeners` key is refused at
startup.

Where the platform refuses `SO_REUSEPORT`, the server does not fail: it
logs a `WARN` from `expeditor` ("the port cannot be shared ... core 0
accepts and hands connections off"), core 0 binds the port exclusively and
accepts every connection, and each is handed round-robin to a core — core 0
included — from where its session may move between transactions as above. No configuration
selects this; Linux never refuses the option, so a Linux deployment does
not see it.

Shutdown: send `STOP` (what `scripts/stop.sh` does), which flushes and
persists pages before exiting — the clean path. A kill signal is a crash by
definition; see §6 for what that loses.

A server that stops says why in its log at `warn`, so the line is there at
every `log_level` a server is run at: `stopping on signal N from pid P uid
U [name]` for a `SIGTERM` or `SIGINT`, with the sender's process id, user id
and process name as the kernel reported them (`(exited)` where the sender
is already gone, `(kernel)` for a terminal's Ctrl-C), or `STOP from fd=N
session=S peer=a.b.c.d:port` for a client's `STOP`.

## 3. Configuration

Precedence, later wins: **built-in defaults → config file (`--config`) →
command-line flags.** Format is `key = value`, `#` comments;
`kds.conf.sample` is the commented template. **An unknown key is a startup
error, not a warning** — so are duplicates, malformed lines and
out-of-range values, each naming the file and line.

| Key | Default | Meaning |
|---|---|---|
| `data_file` | `kds.db` | Data file path (also the positional argument). |
| `port` | `15432` | TCP port of the default (KWP) listener. |
| `listen_address` | `127.0.0.1` | **The IPv4 address the default port binds**, on every core; `0.0.0.0` is every interface, which is what a container needs to publish the port. A name or anything that is not a dotted IPv4 address is refused at startup. `debug_text_port` and `kwp_port` stay loopback whatever it says. With `auth = off` a non-loopback address serves anyone who can reach it. |
| `tcp_keepalive_s` | `60` | **Seconds of silence before an accepted client socket is probed.** Six probes follow a sixth of this apart, and `TCP_USER_TIMEOUT` is set to the same total, so a client that vanished without closing - power lost, a cable pulled - is reaped after about twice this. Every listener: the default port, `debug_text_port` and `kwp_port`. A live idle client is never ended by keepalive - `idle_session_timeout_s` is what ends one, where set - **but a live client that leaves a reply unread (a zero receive window) for about twice this is**, which is what the user timeout costs. `0` turns keepalive off; above `32767` (Linux's `MAX_TCP_KEEPIDLE`) is refused at startup. |
| `max_connections` | `0` | **How many sessions the default port serves**, on every core together. `0` is no limit. A session is a connection that has finished its handshake - authenticated, where `auth = scram` - until it closes; past the cap a new one is refused with `RESOURCE_EXHAUSTED` and the connection-limit detail, the key named in the message, and closed. **A cancel is always admitted**: a `C_CANCEL` connection is not a session and takes no seat, so a full server still cancels. `debug_text_port` and `kwp_port` are neither counted nor capped. A connection that has not finished its handshake is not counted - so a client without credentials cannot use up the cap - and is ended by `idle_session_timeout_s` where that is set, and by keepalive when its peer is gone: the cap bounds sessions, not sockets. Read the count as `connection_sessions` in `sys.meta`. At most `1000000`. **`SET MAX_CONNECTIONS n` (admin) changes it while running**, `0` to `1000000`: the next handshake on every core reads it, a session already admitted keeps its seat, and a restart reads this key again - so an administrator admitted through the reserve can raise the cap of a full server without a restart. The reserve and `idle_session_timeout_s` are read at startup only. |
| `reserved_admin_connections` | `3` | **Seats past `max_connections` kept for `admin` sessions**, so a full server does not lock out the operator who would raise the cap. In force only with `max_connections` set and `auth = scram`: a session is seated once it has authenticated, a `readonly` or `readwrite` one while fewer than `max_connections` are held and an `admin` one while fewer than `max_connections + reserved_admin_connections` are. With `auth = off` every session is `admin` and nothing is reserved - the limit is `max_connections` itself - and naming this key there, or without `max_connections`, is refused at startup. `0` reserves nothing. |
| `idle_session_timeout_s` | `0` | **Seconds a connection may sit idle before the server closes it.** `0` is no timeout. Idle means no statement running, no transaction open, no portal held and no statement run: an open transaction is `txn_lifetime_ceiling_ms`'s to end and a held portal the portal timeout's (60 s), and only a connection holding neither is closed. A held portal is one bound and not yet executed, or suspended with rows left; one whose result has been delivered whole is not held, closed or not. **A `C_PING` does not count as activity** - a pool that keeps connections open by pinging must set this to `0` or above its own idle period - and neither does a `C_SYNC` or a `C_PARSE`; a statement does. The client is told first - `RESOURCE_EXHAUSTED` with the idle-session-timeout detail and the key named, or an `ERR` line on `debug_text_port` - so a pool can tell this close from a failure; nothing is lost and reconnecting is the remedy. The close comes no sooner than the timeout after the last statement ended and within a quarter more of it. Applies to the default port and `debug_text_port`, `admin` sessions included, and to a connection that never finished its handshake; not to `kwp_port`. A value from `1` to `59` is refused at startup: a session holding a portal is not idle until the 60 s portal timeout releases it. |
| `wal_dir` | `<data_file>.wal` | WAL segment directory. |
| `cores` | `1` | Reactor cores, pinned one per CPU. **The count is not pinned to the volume**: a mount under a different count records the new one in the superblock and logs the change. Above 1 the cores share one WAL stream and one log: core 0 owns it, peers append through it, and every `fdatasync` is issued once (`docs/spec/wal.md` §3). |
| `inline_cell_width` | `64` | Bytes every `varchar` occupies inside a tuple. **Pinned at bootstrap**, mount-checked; changing it for existing data is a rebuild, no migration. Range 16..4096. |
| `isolation` | `read committed` | The level a connection starts at; overridable per session (`SET ISOLATION LEVEL`) and per transaction (`BEGIN ISOLATION LEVEL`). |
| `durability` | `group` | `strict`/`d1`, `group`/`d2`, `relaxed`/`d3` — applied at COMMIT for every logged statement (INSERT/UPDATE/DELETE). The instance's default: a connection overrides it with `SET DURABILITY`, and one transaction with `BEGIN ... DURABILITY <class>` or the `C_TXN_BEGIN` frame's field. |
| `wal_drain_interval_us` | `1000` | WAL drain cadence; bounds a `relaxed` commit's loss window. `0` disables, and with it every gather of column statistics. |
| `wal_update_delta` | `on` | Whether an `UPDATE`'s log record carries its new row as the bytes that differ from the before-image the same record holds. `on` shortens the record by every byte the `UPDATE` left alone; no page, undo record or answer differs, and recovery rebuilds the same record from the log alone. A format event for the log written while it is on: a build older than the record kind refuses that log at recovery, restore and PITR; a build with it reads it whatever the setting. |
| `wal_seal_interval_s` | `0` | The age in seconds at which a log segment holding a commit is sealed so that the WAL archive takes it, instead of only when it is full; `0` seals none for its age. Bounds how long a commit is out of the archive while the server runs and archiving keeps up. Costs a whole 64 MiB file in the archive a seal. Refused without `archive_dir` or `archive_command` (`backup-restore.md` section 4) |
| `wal_pool_bodies` | `16` | How many retired log segments' files the body pool keeps to be later segments' bodies, `0` to `64` (two cores and above). A reclaim retires in one batch what a checkpoint period wrote; what the pool has no room for is unlinked, and each roll that then finds the pool empty builds its body, a 64 MiB zero fill and its sync on the commits' device. With a bound at or above the segments one checkpoint period writes, no body is built while each reclaim's poolable batch stays within the bound; every roll before the first reclaim (about `cores` x `checkpoint_interval_ms` after the start) builds, and a segment the mount found or the archiver still holds is never pooled. The cost is disk: the pool can hold this many segments (`16` is 1 GiB). No record, answer or durability differs. |
| `wal_sync_gap_us` | `800` | The least time the WAL writer thread leaves between the end of one log sync and the start of its next, `0` to `10000` microseconds. `0` is no gap. With a gap, commits arriving inside it are made durable by one sync instead of several - fewer, larger syncs, for a device whose cost is by the flush - and a commit arriving later than the gap after the last sync ended waits nothing for it; one arriving sooner waits the rest of the gap, or until as many commits wait again as waited when the last sync ended, whichever is first - so one session committing in a loop waits no gap - and a `relaxed` commit's loss window is longer by up to the gap. Durability is unchanged. |
| `relaxed_flush_interval_us` | `10000` | How long a `relaxed` commit may sit unsynced. |
| `checkpoint_interval_ms` | `15000` | Dirty-page flush cadence **of the instance**: one checkpoint starts each interval whatever `cores` is, the cores taking turns, so a core's own checkpoint comes every `cores` intervals and a restart after a crash replays up to about `cores` intervals of log, and a checkpoint's own length more (`checkpoint_spread_percent`, `checkpoint_publish`). A checkpoint is also asked for before the interval ends once the log written since the last one reaches `checkpoint_wal_percent` of `max_wal_size_mb`. `0` disables — durability then rests on `SYNC` and clean shutdown alone. |
| `checkpoint_spread_percent` | `50` | The share of `checkpoint_interval_ms` a checkpoint spreads its page writes over, `0` to `90`: its own writes over the first nine tenths of the spread, its publish over the rest. `0` writes them as fast as the log admits. A larger spread publishes its anchor that much later, so that much more log is kept and replayed after a crash. |
| `checkpoint_backlog` | `datasync` | What a checkpoint step asks of the data file after its writes, not waited on: `datasync` an `fdatasync`; `writeback` a start of the kernel's writeback with no wait and no flush of the device's cache. Nothing durable rests on either - the publish makes and waits for its own `fsync`. |
| `checkpoint_publish` | `needed` | What a checkpoint's publish writes: `needed` the dirty pages its anchor needs (changed before the checkpoint began, or described by no log record), the rest left to the next checkpoint; `all` every dirty page. `needed` keeps and replays one checkpoint's length more of log. |
| `checkpoint_backlog_pages` | `128` | The pages a checkpoint writes between two backlog syncs (`checkpoint_backlog`), `1` to `65536`. `128`, the default, asks every other checkpoint step of 64 pages; `64` asks after every step. A larger value asks less often, each sync pushing more pages; what the steps leave under it is asked for once when they end. Nothing durable rests on when it is asked. |
| `max_wal_size_mb` | `4096` | The size stated for the log, in MiB (`4096` is 4 GiB), `1` to `16777216`. The checkpoint threshold (`checkpoint_wal_percent`) is a share of it. A target, never a refusal: no write waits or fails because the log is larger, and with `cores` above 1 the log kept on disk can be several thresholds (`SHOW META`, `checkpoint_log_since_mark`). |
| `checkpoint_wal_percent` | `25` | A checkpoint is asked for, without waiting for `checkpoint_interval_ms`, once the log written since the instance's last checkpoint reaches this percent of `max_wal_size_mb` (`25` is 1 GiB), `1` to `100`; whichever of the two comes first. Read every sixteenth of the interval. A checkpoint asked for this way is spread as any other, and one asked for while another runs waits for it. A smaller threshold replays less log after a crash and writes more page images. Off with `checkpoint_interval_ms = 0`. `SHOW META` counts them (`checkpoints_by_volume`) beside the log since the last checkpoint (`checkpoint_log_since_newest_mark`) and the threshold in bytes (`checkpoint_wal_bytes`). |
| `checkpoint_skip_log_percent` | `1` | A checkpoint period is not taken while the log written since the core's last checkpoint is at or under this percent of the checkpoint threshold (`checkpoint_wal_percent` of `max_wal_size_mb`; `1` is 10.24 MiB of the default 1 GiB), so an instance nobody writes to writes and syncs nothing at all once every core has checkpointed once. Once anything was written, a checkpoint is still taken within four periods, which bounds how far a restore to a time falls short. `0` takes every period; `0` to `100`. What it costs: up to that much more log replayed after a crash and kept from recycling. `SHOW META` counts the periods not taken (`checkpoints_idle_skipped`). |
| `max_rows_touched` | `100000000` | Per-statement tuple ceiling; exceeding it is `ResourceExhausted`. An availability knob, not a performance one. `0` = unlimited. |
| `waystone_recording` / `waystone_replay` | `on` / `on` | **Ceilings over the shapes an operator opted in** with `WAYSTONE ON` (`manual/sql/sql.md`), boot-only. Since superblock 33 nothing records until a shape is opted in, so `on` here no longer means every repeated `SELECT` records: it means an opted shape may record (and replay). With `waystone_recording = off` an opt-in is accepted, gets no trail directory and records nothing; the next start with it on gives it one. Turning either off must never change a reply (invariant 8). The boot log and `SHOW META`'s `waystone` section print both with the opted count. |
| `access_statistics` | `on` | Per-shape access recording for `SHOW ACCESS`, into memory (emptied by a restart). Off records nothing and allocates nothing. |
| `access_stats_bytes_per_core` | `458752` | The bytes of one core's part of the access statistics: 56-byte slots, half of them admitted as shapes - the default admits 4,096 a core. `[112, 268435456]`; `0` refused. A shape past a part's bound is dropped and counted in `SHOW META`'s `access_stats_dropped`. |
| `decay_half_life` | `600` | Seconds for an untouched decay score to halve. `0` refused. |
| `index_purge_driver` | `off` | The unasked index purge: `on` lets core 0 run `PURGE INDEX`'s pass over a relation's indexes once its deletes and its updates of an indexed or covered value pass a threshold, 16 leaves every 50 ms. No query answers differently either way; off, a `BTREE`'s deleted rows' entries, and on either kind the entries of values a row moved off, stay until an administrator's `PURGE INDEX`. `sys.meta`'s `index_purge` section (core 0) reports it. |
| `cabin_optimizer` | `off` | The Cabin controller (PHY04): `on` lets it CREATE/EXTEND/HEAL/DROP Observational Cabins for `CABIN AUTO` columns. Tuning keys (`cabin_optimizer_page_budget`, `_theta_*_pct`, `_confirm_snapshots`, `_amort_windows` — 64, the build-cost amortization window ratified from `bench/results-cabin-optimizer-days.md` — `_cooldown_half_lives` — 128, the DECAYING dwell, its own parameter since 2026-08-10 and the one that provides overnight survival — and `_snapshot_interval_ms`) documented in `kds.conf.sample`. |
| `max_insert_rows` | `1024` | Cap on rows in one multi-row `INSERT ... VALUES (...), (...)`. Over-cap refuses the whole statement, inserting nothing. |
| `cabins` | `on` | Whether Cabins may be built and served. Does nothing until a `CREATE CABIN`. |
| `pass_emptied_leaves` | `on` | Whether a read walk passes a page every slot of which is retired - a leaf whose rows were all deleted and retired, which stays in its chain (`manual/sql/sql.md` §3, "A relation used as a queue") - after one look at its slot directory instead of visiting each slot. Replies are byte-identical; the page is still read and still ends a bounded walk past its range; `ANALYZE` counts the pages passed as `passed=`. |
| `unlink_emptied_leaves` | `on` | Whether the engine's retire takes a `BTREE` leaf it left with no row out of the chain and out of its parent, so no walk reads it again. The leftmost leaf under each parent stays; `pass_emptied_leaves` passes those. Replies are byte-identical. The page is freed once every statement and transaction begun before the unlink has ended and a checkpoint has passed it, or by the next mount; `SHOW META`'s `retire_leaves_unlinked`, `retire_leaves_pending`, `retire_leaves_freed` and `retire_leaves_oldest_pending_ms` count them. |
| `leaf_division_cut` | `run` | Where a `BTREE` leaf that has a right neighbour divides when a new key sorts inside it. `median` cuts its keys in half. `run` cuts just above the new key when that key ends a run of keys (a key below it in the leaf, and a gap above it more than twice the span from the leaf's lowest key to it), so keys issued in ascending order inside key groups - an order's keys under each district - fill their leaves whole instead of half; any other key takes the median. It changes how full leaves are and how large a division's log record is, never an answer or a format. |
| `reclaim_skip_ids` | `64` | How many transaction ids the oldest point still issuable must stand above the instance's visibility floor before the undo log's purge raises the floor, under the commit window's latch. Below it the purge reads the floor as it stands: memory and undo pages kept a little longer, never a different answer. A commit's own pass, a core's attach and the idle burn always run. `SHOW META`'s `contention_horizon_reclaims`, `contention_horizon_reclaims_skipped` and `contention_horizon_reclaims_pinned` count the purge's passes. `0` runs every pass. |
| `latch_spin_us` | `20` | How many microseconds a contended acquisition of three internal latches - the buffer pool's frame table, the commit window and a lock-table partition - keeps retrying before its thread sleeps. Each of the three is mostly held far shorter than a sleep and a wake take, so a spin can take it back sooner; a wait behind a checkpoint's walk of the frame table spins the whole bound and then sleeps. `0` sleeps at once; at most `1000`. Spends CPU on a contended host; `SHOW META`'s `contention_<kind>_parks` beside `contention_<kind>_waits` reads how many waits still slept. |
| `lock_wake` | `first` | Whom a released row or relation lock wakes among the statements waiting for it. `every` wakes them all, and each runs again; `first` wakes only those that could take it now - of several writers waiting on one row, one - and a woken statement that is refused again keeps its turn. Replies are the same; `first` runs fewer statements again under contention. `every` or `first`. |
| `call_yields_to_durable_commit` | `on` | Whether a `CALL`'s body gives its core one turn, before a body statement, when a commit of the same core is parked and its record is already durable, so that commit is answered before the body's remaining statements run instead of after them. At most one turn a body statement, none after the last. Replies are the same; the call holds its rows one round of its core's queue longer a turn. `SHOW META`'s `contention_call_commit_yields` counts the turns. |
| `varheap_reuse` | `on` | Whether the space of a superseded `varchar` or `bytea` value stored outside its row is used again. `on`: once no transaction can read the old value, the relation's next values take its bytes; core 0 works in steps of 0.2 ms, one every 1 ms while there is much and every 10 ms otherwise. `off`: every such value, and the bytes of a rolled-back one, stay until `DROP TABLE`. No answer differs, and the setting may change between starts; what a run under `off` left is not found later. `SHOW META`'s `owed_values` and `varheap_reuse` sections count the work. |
| `indexes` | `on` | Whether a secondary index may be **read**. Off takes the walk instead; replies are byte-identical. There is deliberately no maintenance switch — that is `DROP INDEX`. |
| `cabin_max_values` / `cabin_max_entries_per_value` | `4096` / `4096` | Cabin caps. A cap refuses to observe, never truncates. |
| `aggregate_max_groups` / `aggregate_max_distinct` | `65536` / `1048576` | Aggregation caps. A cap fails the statement, never truncates. |
| `sort_max_rows` | `1048576` | How many rows one `ORDER BY` may hold. Fails the statement naming the key; never truncates, never spills. A `LIMIT` caps what is held at `offset + limit`, so this binds only an unlimited sort — and `ORDER BY <tuple key>` ascending is elided rather than sorted, so it is never bound at all. |
| `plan_holder_max_plans` | `64` | How many plans one user holding the `plan` capability may own (SQL manual, "Who may write a plan"). Past it that user's `CREATE PLAN` fails naming the key until it drops one. Disabled plans count. `0` admits none. Administrators are not bound. A provisional figure. |
| `plan_holder_ddl_per_minute` | `60` | How many `CREATE PLAN`, `ALTER PLAN` and `DROP PLAN` statements one such user may issue in a minute, refused ones included. Past it the statement fails naming the key until the minute that began at its first has passed. `0` admits none. Administrators are not bound, and `ADVISE PLAN` is not counted. A provisional figure. |
| `disk_queue` | `thread` | **How a read that would wait leaves a core** (IO-AA-001-S3). `thread`: four threads of the instance's make it and wake the asking core. `ring`: one kernel completion queue (`io_uring`) for each core, the read submitted and completed on the core that asked; where the kernel refuses the queue - a container's default policy refuses it - the server says so at `info` and runs `thread`. Chosen at start; any other value refuses the boot. `SHOW META`'s `disk_queue` block names the one in force. Measured on the development host: under `ring` a statement waits about a third less for such a read, and the asking core spends up to about 13 µs more CPU a read than under `thread` while the server as a whole spends the same or less; `thread` stays the default. |
| `read_ahead_pages` | `16` | **How many pages a statement may ask the device for ahead of the row that reads them.** `0` is off; up to `32`, anything wider refused at startup. It helps a statement that finds many rows by a secondary index, or on a `BTREE` relation by a list of keys, and an `UPDATE`, a `DELETE` or a `SELECT ... FOR UPDATE` that does so on a `BTREE` relation, and a search ordered by a vector's distance, which reads that many vectors together and gives its core to other sessions meanwhile, where neither the buffer pool nor the operating system's cache holds their pages; a statement whose pages are held asks for nothing. No reply depends on it. The pages are read into the operating system's cache, so a file system that does not support reads that do not wait gets no window. `ANALYZE` shows `ahead_asked` a step, and on a write's line; `SHOW META`'s `read_ahead_asked` counts them. |
| `warm_keys_per_second` | `0` | **Whether `WARM` does anything, and how many keys all sessions' `WARM`s together may ask for in a second.** `0` is off: a `WARM` is answered and does nothing. Up to `1000`, anything higher refused at startup; keys past the rate are let go, 128 at once being allowed after a quiet moment. With it on and no client sending `WARM`, nothing runs. Turn it on for an application that knows its keys ahead of its writes and whose pages are on the device. Each key costs the server CPU and a page of the pool whether or not anyone uses it, which is why the rate is bounded, and **point reads of other sessions got slower while asks were sent back to back** (SQL manual, `WARM`, has the figures); any user who may `SELECT` may send one. Read at start. `SHOW META`'s `warm` block shows the value in force, what the asks brought in, and what was let go by cause. |
| `statistics_update` | `auto` | **Who gathers column statistics.** `auto`: the engine by itself, for the columns an index or a foreign key names, only while the instance is quiet. `manual`: a user's `GATHER STATISTICS` alone. The engine reads them to choose the order of a join's relations; `sys.column_statistics` shows them. They are kept across a clean shutdown only. Under `auto` the engine also replaces a table's own gathered statistics object once it is stale; it replaces nothing imported or locked. Any other value refuses the boot. An admin changes it for the run with `SET STATISTICS_UPDATE auto \| manual`. `SHOW META`'s `column_statistics` block shows the value in force and what the gathers did. |
| `join_order` | `fixed` | **Who may change the order a `SELECT`'s inner joins run in.** `fixed`: the engine chooses a statement shape's order once - the first time every relation of the join has a published size in the plan statistics - and runs it from then on, so no plan changes on its own; a captured order is written to `sys.plans` within about a second, off the statement, and is in force again after a restart - and after a crash once the log was next synced (the next commit, or the next checkpoint under a read-only load); one a crash loses is captured again; `DROP PLAN <name>` removes one and its shape is captured again. `planned`: the engine chooses at every compile, so a plan follows the statistics. `written`: the order the statement wrote. Any other value refuses the boot. An admin changes it for the run with `SET JOIN_ORDER planned \| fixed \| written` (every session, from its next statement; a restart reads this key again; captured orders are kept across a switch). `SHOW META`'s `join_order` block shows the value in force and `captured_plans`, `captured_served`, `capture_deferred`, `capture_unkeyed`, `capture_over_ceiling`, `capture_declined`, `captured_pending`, `captured_persisted`, `captured_loaded`. |
| `lock_wait_fault_net_ms` | `1000` | **How long a statement may wait before the engine calls the wait a fault.** Not the ordinary end of a wait: a statement waiting for a row, a range or a relation is woken by the holder's decide whenever that comes, and this bound is for the case where no decide comes — a detector that missed a cycle, or a holder that is stuck. It aborts the **waiter**, never the holder, and logs the fault as one. `0` refuses at once instead of waiting, which is the other policy rather than an off-switch. **A file that sets `in_doubt_ceiling_ms` is refused at startup naming this key.** |
| `advisory_lock_wait_ms` | `1000` | **How long a `LOCK ADVISORY` with no `WAIT` of its own waits for its key** before it is refused `TXN_CONFLICT`, retryable, its transaction failed. Reaching it is an ordinary outcome and logs no fault; `lock_wait_fault_net_ms` does not bound this wait. From `1` to `txn_lifetime_ceiling_ms`, anything else refused at startup; where unset and the ceiling is lower, the ceiling. |
| `statement_ceiling_ms` | `0` | **How long a statement may run before the server cancels it**, autocommit or not. `0` is no ceiling. The server sets the statement's cancel, as `C_CANCEL` does, between the ceiling and a quarter more of it after the statement began (at 8 ms and above; a smaller ceiling is asked within 2 ms more); the statement takes it where a cancel is taken - a `SELECT`'s or a walked `UPDATE`'s or `DELETE`'s slice boundary, a relation-`X` build's, an advisory lock's wait - and ends `CANCELLED`, failing an open transaction. **A statement that reaches no such point - an `INSERT`, a write by one key, a walk shorter than one slice - runs to its end**, and the ask lapses with it: the next statement is not refused. The default port and `debug_text_port`; not `kwp_port`. |
| `txn_lifetime_ceiling_ms` | `60000` | **How old an explicit transaction may get before the server rolls it back**, counted from its `BEGIN`: busy or idle, poisoned or not, DDL inside it included. The client's next statement is refused `RESOURCE_EXHAUSTED` with the transaction-lifetime-ceiling detail - `COMMIT` included, because the writes are already undone - until it sends `ROLLBACK`. A running statement is never interrupted; the rollback comes at the first sweep after it ends, and the sweep runs every quarter of the ceiling. Autocommit statements are not bounded by it, and a KWP load session (`kwp_port`) is exempt: a load is one transaction and may run as long as it needs. `0` is refused: the ceiling has no off-switch. |
| `volume_census_at_mount` | `off` | **Counts, at startup, the pages the data file holds allocated that nothing reaches.** After recovery and before the port opens, the server walks every structure its catalog names and counts every allocated page none of them reaches, by page class and owner. The count is one log line (`INFO [census] <n> page(s) allocated, <n> reached, <n> reached by no root (...), <n> previous-run undo page(s); the mark is whole`) and the rows of `sys.volume_census` for the life of the process. It reads every allocated page once, so a start takes longer by the size of the data file - measured at about 0.5 to 0.7 s per GiB of allocated pages with the file already in the page cache (`v3.4.17-182-g82235ad2c`, one relation holding nearly all of the volume; a cold cache not measured) - and it frees nothing. A line ending `the mark is not whole` names a structure that could not be walked: the count then proves nothing. |
| `standby_promotable` / `standby_reads` | `on` / `off` | **What an instance started as a standby may do** (`--standby-from`, `--standby-archive`): whether `PROMOTE` is taken, and whether it answers queries. `standby_reads = on` is refused at startup, on any server, since no standby answers one yet. Neither does anything else on a server that is no standby. How to run one and fail over to it: [standby.md](standby.md). |
| `ash_enabled` / `ash_interval_ms` / `ash_capture_arg_hash` / `ash_ring_bytes_per_core` | `on` / `1000` / `off` / `4194304` | **The active-session sampler behind `sys.ash`.** Once per interval each core records one row per task that is not idle (a statement's wait, its run-queue time, a background task) into a fixed in-memory ring that overwrites its oldest; a restart begins empty. The interval is 100-10000 ms and the ring 1-64 MiB per core, a value outside is refused at startup. `SET ASH ENABLED off\|on`, `SET ASH INTERVAL_MS n` and `SET ASH CAPTURE_ARG_HASH on\|off` (admin) change the first three while running; turning it off keeps the ring. Cumulative wait statistics (`sys.wait_stats` and the other `sys.wait_*` views) are always on and have no key. `docs/spec/wait-events.md` says what every event means. |
| `log_dir` / `log_file` / `log_level` | — / `kdb.log` / `info` | Log destination and level (`trace`..`off`). Empty `log_file` disables file logging. |

`inline_cell_width` is the one superblock-pinned key and the one that can
refuse a mount: it is read once when a *new* database is bootstrapped, and
every later start validates the running value against it. Five keys are
refused by name - `peer_listeners`, `in_doubt_ceiling_ms`,
`placement`, `range_size_ids` and `physical_optimizer` - each refusal saying what replaced it.

## 4. Connecting

One command per line in, exactly one reply line back (multi-row replies are
one response with embedded `\n`). Anything that talks line-oriented TCP
works:

```sh
python3 tools/ckdbs_cli.py                          # interactive REPL
python3 tools/ckdbs_cli.py PING                     # one-shot
python3 tools/ckdbs_cli.py "SELECT * FROM accounts WHERE id = 1"
python3 tools/ckdbs_cli.py -f schema.sql -f load.sql > out.txt
python3 tools/ckdbs_cli.py --host 127.0.0.1 --port 15432 SHOW TABLES
```

The CLI ships lines verbatim and prints replies; SELECT results are
rendered as a table client-side (pandas when available). Script files
split statements on `;` (or one per line when a file has no `;`).

`tools/run_sql.py` runs `.sql` scripts with inline expectations
(`-- expect:` / `-- reject:` / `-- error:` / `-- rows:`) — the ad-hoc test
harness.

One statement is in flight per connection; replies leave in arrival order.
A connection that closes with a transaction open gets it rolled back.

## 5. Operating

**Durability points.** Dirty pages reach the data file on the checkpoint
cadence, on client `SYNC`, and at clean shutdown. The WAL narrows the gap
for logged statements (INSERT/UPDATE/DELETE at the configured durability
class), and every mount runs recovery from the log (below), so a crash loses
only what the log had not yet made durable, which the durability class
bounds. WAL-before-data is store-enforced regardless (a frame is not flushed until
its log is durable).

**A read that misses the buffer pool.** A page that is not in the pool is
read from the data file. For most statements that read is made on the
core's own thread, and every other session on that core waits for the
device while it lasts (`io.page_read` in `sys.wait_stats` is where the time
shows). Three kinds of statement give the core back instead, when the page is
not in the operating system's cache either: a plain `SELECT` by tuple key,
key list or probe, a `SELECT` that walks a relation, and a `SELECT` over one
relation ordered by a vector's distance, for its vectors. Such a statement
is suspended while a reader thread fetches the page, and the core serves
its other sessions meanwhile; `pool_would_wait` in `SHOW META` counts the
reads that left a core this way and `contention_miss_reruns` the point
reads that were started over for one. Writes, locking reads, a `SELECT`
under `ANALYZE`, a query the engine answers through its general query layer
(for example outer joins and set operations), joins' inner lookups
and the reads under a walked page (an index's row fetch, a spilled value)
still read on the core. The server starts four
reader threads at boot for this, at every `cores` setting; there is no
setting for them. A pool sized to the working set (`buffer_pool_frames`)
remains the remedy: the mechanism bounds what a miss costs the sessions
that did not miss, not what it costs the one that did.

**The log.** One line per event:
`<unix_seconds> <LEVEL> [component] message`, opened append-only so a
restart preserves why the last run died. Levels are a cost contract:
`info` (default) is per lifecycle event; `debug` is per request; `trace` is
per tuple — a development tool, not an operating mode. Successful replies
are summarized, never echoed; failed replies are logged in full. Component
tags and per-level detail: `docs/spec/client-manual.md` §1.

**Health and inspection.** `PING` → `PONG`. `SHOW META` (instance),
`SHOW TABLES` / `DESCRIBE`, `SHOW BUDGET` (Keystone id headroom; on a
`BTREE` whose key is embedded it reads the largest key, not a count of rows), `SHOW ACCESS` (access shapes),
`SHOW PAGE <id>
[VALUES]` (page-level debugging). Full list: `manual/sql/sql.md` §6.

**Multi-core.** `cores > 1` spawns one pinned reactor thread per core.
No relation is tied to a core, and every statement runs on the core its
session is on; a namespace groups relations and decides nothing about cores
(`docs/spec/namespace.md`).
The cores share **one WAL stream** — core 0 opens the log and every peer
appends through it — so a peer's `SHOW META` WAL block reads zero syncs by
construction and the instance's durability cost is read on core 0
(`docs/spec/wal.md` §3). `waystone_recording` and `access_statistics` mean
the same thing on every core: a peer records an opted shape's trail and
its own access shapes itself, and `sys.patterns`, `sys.access_stats`
and the trails are the instance's one - the access statistics one store
with a part per core, merged when read. A `WAYSTONE ON` on one core reaches
every other core within one statement.
Recovery runs once, on core 0, before any peer exists.
`SHOW META`'s `contention_*` fields, and since BQ-S1 `wal_append_lsn` and the
segment roll's `wal_rolls`/`wal_roll_*`, are the exceptions to "read on core
0": the first are summed over every core and count where one core waited for
another; the second are the one stream's totals, printed the same on every
core and never summed, and they include rolls on peers, whose inline
syncs `wal_syncs` never counts (`docs/spec/client-manual.md`).

**Which CPU each reactor runs on.** By default a peer reactor `k` is pinned
to CPU `k` and core 0 runs unpinned, which on a host that numbers SMT
siblings adjacently puts reactors 0 and 1 on one physical core.
`reactor_cpus = 0,2` pins reactor `k` to the `k`th CPU listed, core 0
included; it must name exactly `cores` distinct CPUs this machine has, or
the server refuses to start.

## 6. What a restart loses — known gaps

The engine-wide list lives in **`docs/inflight/known-gaps.md`** — durability and
recovery gaps, what a restart loses, multicore limits
and protocol gaps, each entry naming its owning doc. Every mount runs
recovery from the log (§5): a crash loses only what the log had not made
durable, an uncommitted transaction is rolled back at the mount, a torn
page of a logged class is healed from the log, and assertions enforce
immediately after a restart. What an operator must know before trusting
this server with data: **a torn page 0 or free-map page refuses the
mount, and a torn page of an unlogged class is refused `Corruption`**,
each lost until a restore (`docs/spec/wal.md` §10), and **memory-resident
state is gone after a restart** - Cabin entry sets, Waystone trails, the
access and statement statistics, and the planner's statistics after a
crash.

## 7. Moving to a build with another superblock version

A build mounts the superblock version it writes and no other. On an older
volume it exits at startup and changes nothing: `startup failed: superblock
version 44 is not this build's (45); ...`. **There is no migration and no dump
tool**: the tables are read out through a client under the old build and
loaded under the new one. Keep the old build until the new volume is checked,
and with its backups: a backup restores only under the build that wrote it.

1. **Under the old build**, with the writers stopped, take down what is
   declared: each namespace (`sys.namespaces`), table (`sys.tables`,
   `sys.columns`, with its `SPARE`), index (`sys.indexes`), foreign key, Cabin,
   assertion, transition, view, template, plan, extension and Waystone opt-in.
   Users are in `users_file`, not in the volume: give the new build the same
   file.
2. Read each table out, parents before children. Where its tuple key is one of
   its columns, `SELECT * FROM t`. Where it is hidden - a `PRIMARY KEY` that is
   not one `int64` first column, and a `HEAP` with no `PRIMARY KEY` - `SELECT
   keyidentity, <columns> FROM t ORDER BY keyidentity`. A `HEAP` of more than
   `sort_max_rows` rows refuses that sort: read it in parts, `WHERE keyidentity
   > <the last one read> ORDER BY keyidentity LIMIT 10000`.
3. **Start the new build** on a new `data_file` and `wal_dir`.
4. Create the namespaces, then the tables. **A `BTREE` whose primary key takes
   more than 52 bits is refused**, one with no storage clause included: give its
   columns `BITS`, or declare it `HEAP` (`manual/sql/sql.md`, Choosing a primary
   key).
5. Load each table, parents first, naming `keyidentity` in the column list
   where you read it: `INSERT INTO shipment (keyidentity, carrier, tracking)
   VALUES (?, ?, ?)`. Bind the values into a **named** prepared statement: SQL
   text cannot spell a string that holds a single quote. What a row's id
   becomes:

   | the table | its rows' ids |
   |---|---|
   | the tuple key is a column | that column, as they were |
   | a key a `BTREE` embedded before, declared again with no `BITS` | as they were |
   | a `HEAP` with a hidden key | as they were **if you name them, ascending**; one left out is issued a new id |
   | a `BTREE`'s key that has `BITS` now | **new**, and naming the old one is refused: leave `keyidentity` out |

   The engine issues new ids above the largest one loaded, so the id of a row
   deleted before the move can be issued again. Where another system keeps
   ids, `INSERT` and `DELETE` a row at the old table's `next_id - 1`
   (`sys.tables`), if no row is there, before the writers return.
6. **Where a parent's ids are new, rewrite its children.** A foreign key
   column holds the parent's id. Keep the old id beside the key when you read
   the parent, read the new one back with `INSERT ... RETURNING keyidentity`,
   and write each child with the new one. **An old id loaded as it was may be
   another parent's**: the foreign key refuses only an id no parent has. A
   child whose own `BTREE` key includes the reference gets new ids as well, so
   it is a parent in turn.
7. **After the rows**, create the extensions, indexes, Cabins, transitions,
   assertions, views, templates and plans, in that order, and the Waystone
   opt-ins. A transition made first refuses each row that is past its initial
   states. Compare each table's `COUNT(*)`, and a join of each child to its
   parent, with what the old build answers.
8. Take a new backup.
