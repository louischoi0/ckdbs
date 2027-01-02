# AUDIT_001 - index of every finding

Generated from `findings/*.md`. 'Lens' and 'severity' are the reader's; `REPORT.md` carries the status after checking. 212 findings: high 18, medium 74, low 117, critical 3. By lens: risk 81, dead 24, quiet-wrong 22, perf 50, scaling 35. Numbers repeat where two readers met the same defect.

| # | Lens | Severity | Confidence | Claim |
|---|---|---|---|---|
| [01-1](findings/01-dispatcher-1.md) | risk | high | high | A `CALL` whose body ends in a walked `SELECT` is refused and rolled back once the client's socket buffer fills, and its rows leave before its commit |
| [01-2](findings/01-dispatcher-1.md) | risk | medium | high | A `CALL` has one claim-first re-run for its whole body, where the spec gives each body statement the one a client's transaction statement has |
| [01-3](findings/01-dispatcher-1.md) | risk | low | high | `DROP EXTENSION` is not refused while a stored template's body calls one of its functions |
| [01-4](findings/01-dispatcher-1.md) | dead | low | high | The column-less `CREATE TABLE <name>` form can only refuse, yet has its own handler and opens a write transaction to do so |
| [01-5](findings/01-dispatcher-1.md) | risk | low | high | `BACKUP` splits its words on space and tab only, so a newline between them is refused with a misleading message |
| [02-1](findings/02-dispatcher-2.md) | quiet-wrong | high | high | A parent `DELETE` or key `UPDATE` can skip the reverse check of a child relation created while it runs, leaving a committed dangling foreign key |
| [02-2](findings/02-dispatcher-2.md) | quiet-wrong | medium | high | A `RENAME COLUMN` after a precision raise of the same column in one transaction is undone by `ROLLBACK`, and can leave two live columns of one name |
| [02-3](findings/02-dispatcher-2.md) | quiet-wrong | medium | high | `DROP TABLE` does not ask the name again under its `X`, so it can drop a relation that was renamed away in between |
| [02-4](findings/02-dispatcher-2.md) | risk | medium | high | An expression or predicate `CREATE CABIN` compiles its key against a memo it does not refresh under the `X`, and a key naming a dropped column makes the relation unopenable |
| [02-5](findings/02-dispatcher-2.md) | risk | low | high | `CREATE TABLE ... REFERENCES` can succeed against a parent that was dropped before its `IS` was granted |
| [02-6](findings/02-dispatcher-2.md) | perf | low | high | An insert into a child relation copies every row's values once more, only to drop the key column |
| [02-7](findings/02-dispatcher-2.md) | dead | low | high | Test seams and a test-only write path in the dispatcher |
| [03-1](findings/03-dispatcher-3.md) | risk | high | medium | The emptied-leaf unlink takes two neighbouring leaves exclusive, left then right, while a nested read holds the right one shared and asks for the left one: two cores can wait on each other forever |
| [03-2](findings/03-dispatcher-3.md) | scaling | medium | high | A nested read keeps the outer leaf's latch for as long as its inner work lasts, so one writer of that leaf stops its whole core |
| [03-3](findings/03-dispatcher-3.md) | perf | medium | high | A predicate Cabin gains one entry for every UPDATE that moves an input without moving the key, and for every UPDATE at all where an input is NULL, until the cap drops the set |
| [03-4](findings/03-dispatcher-3.md) | risk | low | medium | A rollback that must re-find a moved row turns any failed descent into "not found", which stops the log, with no retry and with the cause dropped |
| [04-1](findings/04-dispatcher-4.md) | scaling | medium | high | Every writing commit on every core takes the one instance-wide assertion latch, also where no assertion is declared |
| [04-2](findings/04-dispatcher-4.md) | scaling | low | high | One assertion on any relation makes every updated or deleted row of every other relation take the instance latch |
| [04-3](findings/04-dispatcher-4.md) | risk | low | high | A refused `CALL` commit whose outcome is unknown tells the client "the call is rolled back" |
| [04-4](findings/04-dispatcher-4.md) | perf | low | high | An `UPDATE` of a relation with a hook allocates and copies its row several times per row |
| [04-5](findings/04-dispatcher-4.md) | risk | low | high | `BEGIN` accepts a clause written twice or against itself, and the last one silently wins |
| [04-6](findings/04-dispatcher-4.md) | risk | low | high | `heap-and-tuple.md` §3.1b still says `PURGE` retires a delete-marked row |
| [05-1](findings/05-dispatcher-header-session.md) | perf | medium | high | A short session that shares a core with one long statement can never leave it, because the placer's session count misses a statement that began in an earlier window |
| [05-2](findings/05-dispatcher-header-session.md) | scaling | medium | high | When the first batch-level session appears, every interactive session on the batch cores moves to one and the same core, and between CPU-saturated cores the imbalance is never corrected |
| [05-3](findings/05-dispatcher-header-session.md) | risk | low | high | A `readonly` session can take a quarter of the cores (half at two cores) from every other session with `SET PRIORITY`, where the permission rule's stated reason is that it cannot |
| [05-4](findings/05-dispatcher-header-session.md) | risk | low | high | `--add-user` glues the new user onto the last line of a users file that has no final newline, reports success, and leaves a file the server refuses |
| [05-5](findings/05-dispatcher-header-session.md) | risk | low | high | Some command-line flags accept text that is not their value, and `--add-user` beside `--restore-from` leaves a restore laid out but not recovered |
| [05-6](findings/05-dispatcher-header-session.md) | risk | low | high | `claim_first_spent` compares a per-core statement number after a session has moved cores, so one claim-first re-run can be withheld |
| [05-7](findings/05-dispatcher-header-session.md) | dead | low | high | The dispatcher's synchronous `Dispatch` and its fallback `own_*` stores exist for test fixtures, and the server carries them on every core |
| [06-1](findings/06-expeditor-mount.md) | quiet-wrong | critical | high | A crash loser's reclaim job takes, by owner oid, the unlinked leaves of the live relation that was issued the same oid, and then frees that relation's live leaves to the right |
| [06-2](findings/06-expeditor-mount.md) | risk | medium | high | A dropped heap's data pages are freed from the head of a chain that only the head reaches, so a stop part-way leaks every page not yet freed |
| [06-3](findings/06-expeditor-mount.md) | perf | medium | high | Reclaiming a var-heap chain blocks core 0's reactor on one data-file sync per page, up to 64 in one step |
| [06-4](findings/06-expeditor-mount.md) | risk | low | high | The mount's volume census claims every live relation's pending unlinked leaves for a reclaim that does not exist, so they are never freed in that run |
| [06-5](findings/06-expeditor-mount.md) | scaling | low | high | One large reclaim holds up every later one, and its walk keeps every page id in memory |
| [06-6](findings/06-expeditor-mount.md) | scaling | low | medium | Background work of the whole instance runs on core 0's reactor with synchronous page reads and syncs |
| [06-7](findings/06-expeditor-mount.md) | risk | low | high | A relation's statistics that a busy latch kept are forgotten only when another reclaim job exists |
| [06-8](findings/06-expeditor-mount.md) | dead | low | high | The un-shared half of `CoreRuntime` is carried in the server for test fixtures only |
| [07-1](findings/07-network-wire.md) | risk | high | high | Running out of file descriptors spins every reactor silently, and a log segment roll in that state fail-stops the log |
| [07-2](findings/07-network-wire.md) | risk | medium | high | The idle-portal timeout never releases the unnamed portal, and a live one exempts its connection from the idle-session timeout |
| [07-3](findings/07-network-wire.md) | risk | medium | high | A connection is read without bound while its statement runs, and the backlog is then handled in one reactor turn |
| [07-4](findings/07-network-wire.md) | risk | medium | high | A peer that hangs up or half-closes while its statement runs makes the reactor spin until the statement ends |
| [07-5](findings/07-network-wire.md) | quiet-wrong | low | high | A column heading longer than 65,535 bytes corrupts the result description |
| [07-6](findings/07-network-wire.md) | risk | low | high | A malformed frame behind a good one in the same read leaves the connection hanging with no error |
| [07-7](findings/07-network-wire.md) | risk | low | high | The default port offers `BULK_LOAD` and answers its frames as unknown |
| [07-8](findings/07-network-wire.md) | risk | low | high | The load endpoint ignores a client's demand for TLS |
| [07-9](findings/07-network-wire.md) | risk | low | high | A spent portal keeps every batch it delivered, and a connection keeps its largest reply's buffers for life |
| [07-10](findings/07-network-wire.md) | perf | low | medium | Every execution of a named statement builds, copies and compares a statement text that the kept parse makes unnecessary |
| [07-11](findings/07-network-wire.md) | perf | low | high | Two smaller reply-path costs: TLS copies each reply through four buffers, and `RETURNING` copies its kept description on the wire |
| [07-12](findings/07-network-wire.md) | dead | medium | high | The load endpoint is a second server of about 830 lines on core 0, and it runs whole chunks and the commit's sync inside the I/O handler |
| [07-13](findings/07-network-wire.md) | risk | low | high | Four small defects |
| [07-14](findings/07-network-wire.md) | dead | low | high | One function in the slice is dead |
| [08-1](findings/08-backup-standby-sysviews.md) | quiet-wrong | high | high | A hole in the WAL archive silently ends `--restore-target latest`, and a time target, at the hole |
| [08-2](findings/08-backup-standby-sysviews.md) | quiet-wrong | medium | high | A path D data file taken outside the backup's window is accepted, and its stale pages are served |
| [08-3](findings/08-backup-standby-sysviews.md) | quiet-wrong | medium | high | A PITR restore interrupted by a crash leaves a volume that a plain start opens at the wrong point |
| [08-4](findings/08-backup-standby-sysviews.md) | risk | medium | high | Two concurrent `BACKUP ABORT`s end the backup under the running copier: freed vectors and a write to a closed, reusable descriptor |
| [08-5](findings/08-backup-standby-sysviews.md) | quiet-wrong | medium | high | A time target past the archive's end is answered with the last mark, however old, as if within the cadence |
| [08-6](findings/08-backup-standby-sysviews.md) | risk | medium | high | The archive's fail-closed gate is evaluated only after an attempt ends, so the log can fill the disk and fail-stop first |
| [08-7](findings/08-backup-standby-sysviews.md) | risk | low | high | `WalArchiver::Stop` can miss a command just spawned and then wait for it without bound |
| [08-8](findings/08-backup-standby-sysviews.md) | perf | low | high | `sys.tables` and `sys.relation_stats` scan `sys.tables` once a relation, and a drop that commits in between refuses the whole view |
| [08-9](findings/08-backup-standby-sysviews.md) | risk | low | high | `CurrentRootOf` answers the descriptor page as the root when the anchor cannot be read |
| [08-10](findings/08-backup-standby-sysviews.md) | risk | low | high | A restore checks the build after it has read the incrementals' files, and never the base's build in a chain |
| [08-11](findings/08-backup-standby-sysviews.md) | dead | low | high | Dead weight in the slice is one constant |
| [09-1](findings/09-step-compiler.md) | quiet-wrong | high | high | A subquery whose projected value is an enclosing block's column is placed and classified as if it read nothing outside, so a join can answer empty or wrong and a nested `EXISTS` can answer from the first outer row only |
| [09-2](findings/09-step-compiler.md) | perf | medium | high | An uncorrelated `IN (SELECT ...)`, `NOT IN` or scalar subquery is re-run for every outer row, where the spec says it is hoisted and executed once |
| [09-3](findings/09-step-compiler.md) | perf | medium | high | An ordered index walk displaces a narrower range on another index that shares the equality prefix |
| [09-4](findings/09-step-compiler.md) | perf | medium | high | One sub-chain anywhere in a statement makes every step decode every column, hoisted sub-chains included |
| [09-5](findings/09-step-compiler.md) | perf | low | high | An uncorrelated `EXISTS` that holds a subquery correlated only to the `EXISTS`'s own block is classified correlated and re-run per outer row |
| [10-1](findings/10-step-vm.md) | risk | high | high | A join's or a correlated subquery's outer leaf stays latched shared for every inner walk its rows run, so a writer on another core spins its reactor for that long |
| [10-2](findings/10-step-vm.md) | risk | high | medium | The unlink of an emptied leaf can deadlock two cores for good against a self-join, because a join reader holds a leaf and asks for the one to its left |
| [10-3](findings/10-step-vm.md) | risk | high | high | `max_rows_touched` does not bound an `UPDATE` or `DELETE` whose `WHERE` holds a subquery: each outer row gets a fresh allowance |
| [10-4](findings/10-step-vm.md) | perf | medium | high | A write re-walks an uncorrelated subquery once per outer row |
| [10-5](findings/10-step-vm.md) | scaling | medium | high | `StillOwned` fetches a relation's anchor and first page at every bind, a sub-chain's per-outer-row bind included |
| [10-6](findings/10-step-vm.md) | perf | medium | high | A Cabin hit fetches and verifies every entry's page twice |
| [10-7](findings/10-step-vm.md) | perf | medium | high | An index step allocates a hash node per entry and a `std::function` per walk |
| [10-8](findings/10-step-vm.md) | perf | low | high | The inner build's table degrades to quadratic on join keys that share their low bits |
| [10-9](findings/10-step-vm.md) | perf | low | medium | Every outer row of a join opens a coroutine frame for an inner point step that cannot suspend |
| [10-10](findings/10-step-vm.md) | dead | low | high | Small accessors with test-only callers, and a flag every fetch tests for tests alone |
| [11-1](findings/11-query-layer-expr.md) | perf | medium | high | A comma or `CROSS` join whose equality is in `WHERE` is built as the whole cross product first, and refused once that product passes `sort_max_rows`, however small the answer is |
| [11-2](findings/11-query-layer-expr.md) | perf | medium | high | Every layer walk is a whole `SELECT *`: no column mask, no row quota, no early stop |
| [11-3](findings/11-query-layer-expr.md) | perf | low | high | The result of the outermost query, and of every source read once, is copied into a cache nothing reads |
| [11-4](findings/11-query-layer-expr.md) | quiet-wrong | low | high | `x [NOT] IN ((SELECT ...))`, with doubled parentheses, is read as a one-value list, so `NOT IN` over an empty result drops every row |
| [11-5](findings/11-query-layer-expr.md) | quiet-wrong | low | high | An `ORDER BY` position past int64 wraps and sorts by another column |
| [11-6](findings/11-query-layer-expr.md) | risk | low | high | `types.md` section 3.2b denies the purity contract section 3.2a states and the code enforces |
| [11-7](findings/11-query-layer-expr.md) | dead | low | high | `Aggregator::Merge` and `MergeGroup` have no caller but a test |
| [12-1](findings/12-plans-templates.md) | quiet-wrong | medium | high | A plan's `WHEN ARG(k)` reads another value than the one it was written for, when the statement computes a distance in its select list |
| [12-2](findings/12-plans-templates.md) | risk | medium | high | Under the default `join_order = fixed`, a join first run on empty or nearly empty tables is captured for good, and nothing later says so |
| [12-3](findings/12-plans-templates.md) | scaling | medium | high | Every `CALL` takes an exclusive latch and writes at least three cache lines that all cores share, to read a definition that has not changed |
| [12-4](findings/12-plans-templates.md) | dead | low | high | Each dispatcher allocates and zeroes the whole `planned` order memo, which the default `join_order` never reads |
| [12-5](findings/12-plans-templates.md) | risk | low | high | `ALTER TEMPLATE ... REPLAN STATEMENT n PLAN (...)` refuses a clause that holds a `--` comment, naming a syntax error the statement does not have |
| [13-1](findings/13-rows-index-fk.md) | perf | medium | high | Every 50 ms core 0 fetches the page of every unlinked btree leaf that waits for the redo start, although the entry already holds an LSN that answers |
| [13-2](findings/13-rows-index-fk.md) | perf | medium | high | An UPDATE of a heap always decodes the whole row and fetches every spilled value, because the heap's own Keystone index counts as a hook |
| [13-3](findings/13-rows-index-fk.md) | perf | medium | high | The heap slot release judges every entry of every index, though it knows which slots it wants |
| [13-4](findings/13-rows-index-fk.md) | perf | medium | high | A parent DELETE or key UPDATE walks the whole child relation even when the foreign-key column has a secondary index |
| [13-5](findings/13-rows-index-fk.md) | scaling | medium | high | All heaps' placement goes through one mutex, and freed slots are handed out lowest first, so every core's inserts meet on one page |
| [13-6](findings/13-rows-index-fk.md) | risk | low | high | A release job that fails is run again at once, without end, and writes a warning each time |
| [13-7](findings/13-rows-index-fk.md) | risk | low | high | The set of freed heap slots has no bound |
| [13-8](findings/13-rows-index-fk.md) | perf | low | high | An INSERT parses its date, timestamp and decimal literals again for every index that uses them |
| [13-9](findings/13-rows-index-fk.md) | perf | low | high | The mount's var-heap sweep writes a log record for each slot that is already released, at every mount |
| [14-1](findings/14-assertion-cabin-transition.md) | scaling | medium | high | Every writing commit and abort takes the instance-wide assertion latch, with no assertion declared |
| [14-2](findings/14-assertion-cabin-transition.md) | risk | medium | high | A Cabin blocked by an extension cannot be dropped in several shapes, and its relation then takes no write |
| [14-3](findings/14-assertion-cabin-transition.md) | risk | medium | high | Each group keeps every entry ever written in memory, read in production only by an abort's name check, which scans it under the instance latch |
| [14-4](findings/14-assertion-cabin-transition.md) | risk | medium | high | Another transaction's rollback in progress turns a wait into a false ASSERTION_VIOLATION |
| [14-5](findings/14-assertion-cabin-transition.md) | perf | medium | high | Recovery keeps every reservation since the base, winners included, and folds a rollback in quadratic time |
| [14-6](findings/14-assertion-cabin-transition.md) | perf | medium | high | An UPDATE that touches no column of an assertion still decodes the whole row, copies it and keys it twice |
| [14-7](findings/14-assertion-cabin-transition.md) | scaling | medium | high | All asserted writes on the instance serialise on one latch held across key encoding, map scans and the WAL append |
| [14-8](findings/14-assertion-cabin-transition.md) | risk | low | medium | DROP EXTENSION does not look at templates, so it strands a template that calls the extension |
| [15-1](findings/15-catalog-core.md) | risk | high | high | `DROP CABIN` retires a row that another open transaction's rollback still has to compensate: `BEGIN; CREATE TABLE ... CABIN; DROP CABIN; ROLLBACK` stops the instance's log |
| [15-2](findings/15-catalog-core.md) | risk | high | medium-high | The Cabin controller's drop can retire a row an open `DROP TABLE` has delete-marked; its rollback then stops the log, and the next mount is refused |
| [15-3](findings/15-catalog-core.md) | risk | high | medium-high | A refused duplicate name can deadlock two cores on page latches: `CheckNameFree` rescans `sys.objects` from its root while it holds a later page of the same chain |
| [15-4](findings/15-catalog-core.md) | quiet-wrong | medium | high | A rename acknowledged as durable is undone by `ROLLBACK` when the same transaction had already rewritten that column's row, and the table can be left with two live columns of one name |
| [15-5](findings/15-catalog-core.md) | scaling | medium | high | Every `INSERT` that names its key takes page 7 exclusive and dirties it even when it writes nothing there |
| [15-6](findings/15-catalog-core.md) | scaling | low | high | `CREATE TABLE` moves the instance schema word once per catalog row, and each move can empty every other core's catalog memo |
| [15-7](findings/15-catalog-core.md) | perf | low | high | Catalog DDL walks each chain from its root with exclusive fetches, once per row written |
| [15-8](findings/15-catalog-core.md) | perf | low | high | `GetSysTableRow` decodes the whole of `sys.tables` to return one row, and is called once per relation |
| [15-9](findings/15-catalog-core.md) | risk | low | high | An oid burned by a rolled-back `CREATE` is issued again after a restart, which the spec says never happens |
| [15-10](findings/15-catalog-core.md) | dead | low | high | `DiscardUnloggedChain`'s refusal arm is unreachable |
| [16-1](findings/16-catalog-rest-base-ext.md) | risk | high | high | An existing volume whose free-map page reads as zeros is taken for a fresh one, and its superblock and catalog roots are overwritten before any identity check runs |
| [16-2](findings/16-catalog-rest-base-ext.md) | risk | medium | high | `DROP EXTENSION` does not see templates, so it succeeds under a registered template that calls the extension |
| [16-3](findings/16-catalog-rest-base-ext.md) | risk | low | high | The "allocation declined" branches of the statistics code cannot run in the server, so an advisory counter's failed allocation aborts it |
| [16-4](findings/16-catalog-rest-base-ext.md) | risk | low | high | The server log has no size bound and no reopen, and its lost lines are counted where nothing reads the count |
| [16-5](findings/16-catalog-rest-base-ext.md) | perf | low | high | Every fallible call carries a `std::string` in its result, success included |
| [16-6](findings/16-catalog-rest-base-ext.md) | scaling | low | medium | The instance's schema word may share a cache line with fields that writes change |
| [16-7](findings/16-catalog-rest-base-ext.md) | risk | low | high | The registry's contract check admits a module whose declared types are unknown |
| [16-8](findings/16-catalog-rest-base-ext.md) | dead | low | high | Small dead weight in the slice |
| [17-1](findings/17-wal-write.md) | quiet-wrong | medium | high | A directory listing that fails part-way at the log's open is taken as a complete one, and a time-targeted restore then ends early with no error |
| [17-2](findings/17-wal-write.md) | scaling | low | medium | A record's CRC32C over its whole payload is computed while the instance's one stream latch is held, page images included |
| [17-3](findings/17-wal-write.md) | risk | low | high | The segment preparer's thread is started inside the first append past half a segment, under the stream latch, and a refused thread stops the process |
| [17-4](findings/17-wal-write.md) | dead | low | high | Two entry points of the write side have no production caller |
| [18-1](findings/18-wal-records-recovery.md) | risk | high | high | A crash between a rollback's `SLOT_RETIRE` and its `TXN_ABORT` leaves a volume that never mounts, when the transaction had updated or deleted a row it inserted |
| [18-2](findings/18-wal-records-recovery.md) | quiet-wrong | high | high | Damage in an earlier log segment is read as a torn tail at mount, so committed transactions after it are dropped and rolled back in silence |
| [18-3](findings/18-wal-records-recovery.md) | quiet-wrong | medium | high | A restore to a time accepts an archived segment whose damage reads as zeroes, and restores to an earlier mark as if it were the last one |
| [18-4](findings/18-wal-records-recovery.md) | scaling | low | medium | Each drain pass with a commit pending takes the writer's mutex and signals its thread, even when its sync request changes nothing |
| [18-5](findings/18-wal-records-recovery.md) | scaling | low | high | The writer's per-core waiter counts share cache lines across 16 cores |
| [18-6](findings/18-wal-records-recovery.md) | perf | low | high | Analysis unpacks every page image of every page-list record only to read the page ids, and redo unpacks them again |
| [18-7](findings/18-wal-records-recovery.md) | dead | low | high | The 12-byte `PAGE_INIT` form can no longer reach this build |
| [19-1](findings/19-txn.md) | risk | medium | high | Under `lock_wake = first`, the server default, a waiter that is not woken keeps its wait-for edge to the decided holder, so an ordinary deadlock goes undetected until the fault net |
| [19-2](findings/19-txn.md) | risk | medium | high | A transaction's rollback trail keeps every overwritten row's full before-image in heap memory, with no bound but `max_rows_touched` |
| [19-3](findings/19-txn.md) | perf | medium | high | Every lock-table operation scans its partition linearly and every named-key INSERT scans the transaction's whole ledger, so one bulk transaction costs O(N^2) and lengthens every other session's latch hold |
| [19-4](findings/19-txn.md) | scaling | low | medium | The instance's floor shares a cache line with the commit ceiling that every commit stores, and the fix proposed for the per-core slots does not cover it |
| [19-5](findings/19-txn.md) | perf | low | high | Each commit allocates a hash node inside the instance-wide window latch, and a reclaim pass walks the window twice and frees nodes inside it |
| [19-6](findings/19-txn.md) | dead | low | high | The early-carve half of `TrxIdSequence` does nothing in a served instance and is still called every tick |
| [19-7](findings/19-txn.md) | risk | low | high | Three statements in the spec and headers disagree with the code |
| [20-1](findings/20-page-store.md) | scaling | medium | high | Every page written back is copied under the whole structure latch, where the page's own stripe is enough |
| [20-2](findings/20-page-store.md) | scaling | medium | high | The batch WAL gate reads every page header of its batch under one whole hold, so a client `SYNC` blocks every core for the whole dirty set |
| [20-3](findings/20-page-store.md) | risk | medium | high | The 50 ms tick writes the whole dirty eviction queue on core 0's reactor, with no page or time bound and no yield |
| [20-4](findings/20-page-store.md) | scaling | medium | high | A refused fill walks the frame table under the whole latch to word its error message, after up to eight back-to-back sweeps with no wait |
| [20-5](findings/20-page-store.md) | scaling | medium | high | A pool miss takes the whole latch four times |
| [20-6](findings/20-page-store.md) | scaling | medium | high | The pin gauge is two instance-wide atomic writes per fetch that no release build reads |
| [20-7](findings/20-page-store.md) | scaling | low | high | Each write fetch also writes two more shared words, next to each other |
| [20-8](findings/20-page-store.md) | perf | low | high | The sweep reads each page's own header before the tests that need only the frame |
| [20-9](findings/20-page-store.md) | risk | low | high | `pool_misses` counts fetches that read nothing |
| [20-10](findings/20-page-store.md) | risk | low | high | A page written to or read from the wrong place on the device passes verification |
| [20-11](findings/20-page-store.md) | risk | low | high | `allocated_pages()` reads a plain integer other cores write |
| [20-12](findings/20-page-store.md) | dead | low | high | Five accessors have no caller outside tests, and two comments describe a tree that is gone |
| [20-13](findings/20-page-store.md) | perf | low | high | A staged writeback zero-fills each run's buffer before copying over it |
| [21-1](findings/21-storage-rest-heap.md) | risk | medium | low | A data-file growth that fails part-way can leave a file size that is not a whole number of pages, and the next mount refuses the volume as `Corruption` |
| [21-2](findings/21-storage-rest-heap.md) | risk | low | high | At the 16 TiB ceiling the allocator hands out page id 2^31, which fails as `InvalidArgument` and then stays at the free list's end, so "full" is never said |
| [21-3](findings/21-storage-rest-heap.md) | perf | low | medium | Every CRC32C is one dependent chain of 8-byte steps, which leaves about two thirds of the instruction's throughput unused |
| [21-4](findings/21-storage-rest-heap.md) | perf | low | high | A heap insert scans its page's whole slot directory for a free slot, although freed slots are already handed out by a list |
| [21-5](findings/21-storage-rest-heap.md) | scaling | low | medium | The var-heap reuse table is one latch and ordered sets for the instance, and it sends every core's equal-length appends to the same page |
| [21-6](findings/21-storage-rest-heap.md) | risk | low | high | The heap locator cache costs up to 1 MiB for each heap relation on each core, with no budget, no setting and no view that reports it |
| [21-7](findings/21-storage-rest-heap.md) | dead | low | high | Each Bound Cabin entry carries an 8-byte location hint that every write fills and nothing in production reads |
| [21-8](findings/21-storage-rest-heap.md) | risk | low | high | When the kernel refuses io_uring submissions the reactor does the reads itself, and the counter that records it has no reader |
| [21-9](findings/21-storage-rest-heap.md) | dead | low | high | Functions of this slice that only tests call |
| [22-1](findings/22-btree-index.md) | risk | medium | high | A wide index grows a level-16 root that its own page check refuses, so the index, and every later write that maintains it, fails `Corruption` from then on |
| [22-2](findings/22-btree-index.md) | perf | medium | high | Every secondary-index write away from the rightmost leaf fetches and latches the right sibling, although the leaf's own last entry usually answers |
| [22-3](findings/22-btree-index.md) | perf | medium | high | An index leaf always divides at its midpoint, so an index on ascending keys keeps every leaf about half full |
| [22-4](findings/22-btree-index.md) | scaling | medium | high | A clustered leaf stays latched exclusive for the whole of a row's index maintenance, assertion reservation and undo append, so issued-key inserts of every core queue on the rightmost leaf |
| [22-5](findings/22-btree-index.md) | perf | low | high | An index divide leaves the vacated half's bytes in the old page, and the split's log record carries them |
| [22-6](findings/22-btree-index.md) | perf | low | medium | `CompactLeafAndInsert` has no minimum gain, so a full leaf under delete and insert churn can be rebuilt and imaged for each row |
| [22-7](findings/22-btree-index.md) | perf | low | high | The index insert path zeroes a 4,072-byte buffer and allocates for every entry |
| [22-8](findings/22-btree-index.md) | perf | low | high | Clustered seeks return only a page id, so each caller fetches the leaf a second time |
| [22-9](findings/22-btree-index.md) | risk | low | high | Comments in the slice and beside it state rules the code no longer follows |
| [22-10](findings/22-btree-index.md) | dead | low | high | Small test-only and single-use surface |
| [23-1](findings/23-parser.md) | risk | critical | high | A subquery inside a WHERE's time arithmetic recurses with no bound, so one statement of about 18 KB overflows the reactor's stack and kills the instance |
| [23-2](findings/23-parser.md) | risk | critical | high | A chain of set operations has no cap, and compiling it recurses once per operand, so about 185 KB of `SELECT 1 UNION ALL ...` overflows the stack and kills the instance |
| [23-3](findings/23-parser.md) | risk | medium | high | The 4,096-condition cap is asked only after the whole list is built, so a 16 MiB `IN` list costs several GB before it is refused |
| [23-4](findings/23-parser.md) | risk | medium | high | The duplicate-binding check is quadratic over a FROM list nothing caps, so one long join list holds a reactor for seconds to minutes |
| [23-5](findings/23-parser.md) | perf | medium | high | A prepared statement with `LIMIT ?`, `OFFSET ?` or `LIKE ?` keeps no parse, so every execution lexes and parses it again |
| [23-6](findings/23-parser.md) | perf | low | high | Every WHERE condition is a 600-byte object whatever it says, and an `IN` list holds one per value |
| [23-7](findings/23-parser.md) | quiet-wrong | low | medium | `ARG(k)` counts a literal in the select list, but the plan's key leaves the select list out, so a plan's rule can read the wrong argument |
| [23-8](findings/23-parser.md) | risk | low | high | The query grammar refuses an `IN` list past 127 values, where the native grammar takes 4,096 |
| [23-9](findings/23-parser.md) | quiet-wrong | low | high | `PURGE 'INDEX' <name>` is read as `PURGE INDEX <name>` |
| [23-10](findings/23-parser.md) | dead | low | high | Two parser functions have no production caller |
| [24-1](findings/24-stats.md) | quiet-wrong | high | high | `DROP CABIN` beside a recording walk lets the walk bank a set missing a committed row, and a statement compiled before the drop is then served that set |
| [24-2](findings/24-stats.md) | scaling | medium | high | Serving a Cabin set takes the partition's latch once per entry, and one Cabin's whole state is one latch |
| [24-3](findings/24-stats.md) | perf | medium | high | Re-recording an unchanged Waystone trail takes the pattern's directory root exclusive and dirties it on every execution |
| [24-4](findings/24-stats.md) | risk | low | high | Past 4,096 relations written on a core, the planner's refresh and the index purge driver stop seeing new relations |
| [24-5](findings/24-stats.md) | risk | low | medium | Recording a trail formats whatever page the directory slot names, without checking that it is a Waystone page |
| [24-6](findings/24-stats.md) | risk | low | high | A budget swap admits a CREATE without checking that the victim made enough room |
| [24-7](findings/24-stats.md) | dead | low | high | The Cabin controller is the largest component here that could be removed |
| [24-8](findings/24-stats.md) | dead | low | high | Dead symbols and write-only state in the slice |
| [25-1](findings/25-sched-platform.md) | risk | medium | high | The client listeners and the epoll descriptors are opened without close-on-exec, so an archive command that outlives the server keeps the port and takes connections nobody will serve |
| [25-2](findings/25-sched-platform.md) | risk | medium | high | Core 0's 50 ms and 1 s maintenance timers are all armed in phase and run back to back inside one reactor turn |
| [25-3](findings/25-sched-platform.md) | risk | low | high | Group shares do nothing until more than 64 tasks are queued on a core, so background tasks are not throttled at all in the ordinary case |
| [25-4](findings/25-sched-platform.md) | perf | low | high | An idle core pays two turns for every tick that does nothing, because progress made before the polls of a turn is counted as if the polls had missed it; a peer's 1 ms drain timer has almost no work of its own |
| [25-5](findings/25-sched-platform.md) | perf | low | high | Kicks that arrive while a wake is already on its way each pay their own `eventfd` write |
| [25-6](findings/25-sched-platform.md) | dead | low | high | `WakeRegistry::Wake`, the unconditional wake, has lost its reason and still costs the page reader a write for every read |
| [25-7](findings/25-sched-platform.md) | perf | low | high | The loop reads the clock twice at each boundary it crosses |
| [25-8](findings/25-sched-platform.md) | scaling | low | high | Every kick in the instance writes one shared cache line that every kick also reads |
| [25-9](findings/25-sched-platform.md) | dead | low | high | Small dead surface in the coroutine layer |
| [25-10](findings/25-sched-platform.md) | risk | low | high | `wait-events.md` says two things about `res.eviction_retry` |
| [31-1](findings/31-hunt-ddl-vs-compiled.md) | quiet-wrong | high | high | A templated `CALL` runs its whole body on the catalog memo of the call's head while each body statement reads under a fresh snapshot, so a `REINDEX` or a child table committed mid-call gives silently missing rows or a dangling foreign key |
| [31-2](findings/31-hunt-ddl-vs-compiled.md) | quiet-wrong | low | medium | A plain READ COMMITTED statement mints its snapshot after the memo is validated and never compares the two, so a `REINDEX` or `DROP INDEX` and a write that both commit in between hide a visible row |
| [32-1](findings/32-hunt-crash-schedules.md) | risk | high | high | A crash between a spill's undo record and the PAGE_INIT of a var-heap page grown onto a freed btree leaf makes every later mount refuse |
| [34-1](findings/34-trace-core-scaling.md) | scaling | medium | high | The mutex every writing commit takes twice shares its cache line with four words every statement on every core loads |
| [34-2](findings/34-trace-core-scaling.md) | scaling | medium | high | An autocommit `UPDATE` or `DELETE` mints a second read view, and registers and drops a reader lease for it, though its own transaction already holds one |
| [34-3](findings/34-trace-core-scaling.md) | scaling | medium | high | Reading a row written in the last thousand or so commits takes the instance's window latch, and a write asks it twice about the same writer |
| [34-4](findings/34-trace-core-scaling.md) | scaling | low | high | The per-core log floor words are packed eight to a line, and every commit and abort stores one |
| [34-5](findings/34-trace-core-scaling.md) | scaling | medium | high | A one-row `INSERT` takes its relation's one lock partition seven times and an `UPDATE` six; one of the seven asks for a unit the line above has just found held |
| [34-6](findings/34-trace-core-scaling.md) | scaling | low | high | Lock partitions sit two to a cache line, and each new entry allocates and frees under its partition's latch |
| [34-7](findings/34-trace-core-scaling.md) | scaling | low | high | The stream's durable watermark, which parked commits poll, shares a line with the append point every append stores |
