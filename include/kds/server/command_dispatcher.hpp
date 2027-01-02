#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "kds/base/function_ref.hpp"
#include "kds/base/latch.hpp"
#include "kds/base/log.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/aggregate.hpp"
#include "kds/exec/heap_release.hpp"
#include "kds/exec/tombstone_retire.hpp"
#include "kds/exec/index_purge_driver.hpp"
#include "kds/exec/heap_store.hpp"
#include "kds/exec/query_layer.hpp"
#include "kds/exec/sort.hpp"
#include "kds/exec/assertion_check.hpp"
#include "kds/exec/transition.hpp"
#include "kds/exec/budget.hpp"
#include "kds/exec/embedded_key.hpp"
#include "kds/exec/admin_plans.hpp"
#include "kds/exec/plan_advice.hpp"
#include "kds/exec/column_gather.hpp"
#include "kds/exec/captured_plans.hpp"
#include "kds/exec/plan_catalog.hpp"
#include "kds/exec/plan_ddl.hpp"
#include "kds/exec/plan_memo.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/server/warm_counters.hpp"
#include "kds/stats/column_statistics.hpp"
#include "kds/stats/plan_stats.hpp"
#include "kds/exec/fk_check.hpp"
#include "kds/exec/index_maintain.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/exec/plan_printer.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/cabin_ddl.hpp"
#include "kds/exec/cabin_expr.hpp"
#include "kds/exec/cabin_optimizer_exec.hpp"
#include "kds/exec/cabin_optimizer_view.hpp"
#include "kds/exec/index_maintain.hpp"
#include "kds/parser/ast.hpp"
#include "kds/stats/access_stats.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/stats/trail_recorder.hpp"
#include "kds/stats/trail_store.hpp"
#include "kds/stats/index_stats.hpp"
#include "kds/stats/lock_wait_log.hpp"
#include "kds/stats/relation_stats.hpp"
#include "kds/stats/statement_binding.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/coro.hpp"


#include "kds/server/gather_look.hpp"
#include "kds/server/connection_limits.hpp"
#include "kds/server/result_sink.hpp"
#include "kds/server/sys_views.hpp"
#include "kds/exec/catalog_view.hpp"
#include "kds/server/session.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_chain.hpp"
#include "kds/sched/disk_queue.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wire/error_registry.hpp"

// Command dispatch: turns one client statement into an action against the
// running database and a response. Pure engine logic - no sockets, no
// syscalls, no clock reads (rules.md #4) - which is why it is split from the
// platform-layer listener (TcpServer, tcp_server.hpp) and unit-tested
// directly. The SQL statements are parsed by src/parser and executed here;
// column types resolve through `Catalog::ResolveTypeByName()` against
// sys.types.
//
// CREATE TABLE keeps a bare-name form with no parens, which asks for a
// zero-column table and therefore always errors (every relation needs a
// Keystone tuple key column); a '(' after the name selects the full form.
//
// Newline protocol: one command per line, case-insensitive keyword; a
// response is exactly one line with no embedded newline - the listener
// appends the terminator.
//
// ---- WAL: every mutation is logged --------------------------------------
//
// Given a WalManager, every write path - INSERT, UPDATE, DELETE, the retire and
// the catalog rows under DDL - appends the records that describe it, and a
// commit is not answered until durable to its class (wal.md sections 1 and
// 5.2). An INSERT logs, in order: its spills, its index entries, then the
// row - a BTREE_INSERT, or the one BTREE_SPLIT carrying every page a leaf
// split wrote (BD-R12).
//
// ---- Every user relation is a clustered B+ tree ----------------------------
//
// Since BZ (`instructions/v3.4.0/workorder-bz-heap-hidden-key.md`) a heap is
// a btree whose tuple key is the engine's hidden column 0, so no handler
// here branches on storage. A btree **leaf is a heap page**: the row codec,
// `PageView` reads/overwrites and the `SHOW PAGE` dump work on it as on any
// slotted page. `SELECT`/`UPDATE ... WHERE id = <n>` descends the tree,
// which is **authoritative** - a miss means the row does not exist, and no
// scan follows. `INSERT` may split a leaf and grow the tree a level, in
// which case the relation's root is repointed before the client is
// answered.
//
// ---- Ordering: an insert's records are appended under its holds (AT-S21) --
//
// The storage call writes the tuple and hands back the pages it changed,
// still held (`InsertPlacement::held`: the leaf and the parents a split
// secured); index maintenance logs each entry under the
// index tree's hold; every spill keeps its var-heap page held. `LogInsert`
// appends and stamps under those holds, then drops them - before an own
// transaction's commit, whose durability wait must not run under a latch
// (wal.md section 8-1). Ground: a write runs on every core (since AT-S5), so
// unheld, another core could move the row the record names - divide its
// leaf, or place a row below it and shift it a slot (BD-R2) - write back a
// parent whose split was not yet logged, or shift the index entry the record
// was re-read from (`insert_log_crash_rig_test.cpp`).

namespace kds::sched {
// Only the pointer is held here; `set_scheduler` below says what for.
class Scheduler;
class UnitStamps;  // `unit_stamps.hpp`
}  // namespace kds::sched

namespace kds::exec {
struct TemplateStatement;  // `template_catalog.hpp`
class KeptWrite;           // `kept_write.hpp`
}  // namespace kds::exec

namespace kds::server {

struct ReclaimCounters;  // page_reclaim.hpp
class BackupControl;     // backup.hpp
class WalArchiver;       // wal_archive.hpp
class PageReclaimer;     // page_reclaim.hpp
struct VolumeCensus;     // volume_census.hpp
class StatementEpochs;   // statement_epoch.hpp

// What the mount's recovery did (`server/mount_recovery.hpp`), reported by
// SHOW META. Forward-declared rather than included: only the pointer is held
// here, and the definition drags in the WAL and catalog headers that every
// consumer of this file would then pay for.
struct MountRecovery;


// A `SELECT` whose walk runs on after its head returns (BA-S15); defined
// in `command_dispatcher.cpp`.
class SelectRun;
class ReadBorrow;  // `read_borrow.hpp`

// A relation-X build - `CREATE INDEX`, `REINDEX INDEX`, `CREATE ASSERTION`,
// `CREATE TRANSITION` - whose walk runs on after its head returns (A1 stage
// 2); defined in `command_dispatcher.cpp`.
class BuildRun;

struct DispatchOutcome {
    std::string response;
    bool should_stop = false;

    // **How many rows the statement affected**, for a caller that needs the
    // number rather than the sentence. `S_COMPLETE{tag, rows_affected}`
    // (docs/spec/protocol.md §7) is the one such caller today.
    //
    // Carried rather than parsed out of `response`: the DML replies do not
    // share a spelling (`UPDATED 7`, `INSERTED oid=.. id=..`, a bulk
    // insert's `rows=`). Set where the count is known; 0 everywhere else,
    // the truthful answer for a read, a DDL and a session statement.
    std::uint64_t rows_affected = 0;

    // **Why the statement failed, as a `Status`.** OK on every success and
    // on the handful of refusals built from a bare message.
    //
    // Carried because a typed client switches on the error's *category*
    // (protocol.md §11), and `StatusFromErrorReply` on the rendered line
    // folds every code but four into `InvalidArgument`.
    Status status = Status::OK();

    // **The wire detail this failure carries**, or `kNoDetail`. A `Status`
    // has no room for one - `protocol.md` §11's details live on the wire
    // error, which the session builds - so a refusal that knows *which*
    // limit it hit has to carry the answer up here beside the status. Only
    // the borrow cap sets it today (`wire::ResourceDetail::kLockCap`): the
    // client's fix differs from every other `ResourceExhausted` - a shorter
    // transaction, not a smaller statement - which is why it has a number.
    std::uint16_t resource_detail = wire::kNoDetail;

    // A write this core is holding back because something it needs is held
    // by a transaction that **has not decided yet** - or since AY-S3 (B6)
    // has decided and not yet released a unit whose wake this statement
    // holds (AO-S3).
    //
    // Two things set it: `CheckWriteConflictBlocking` when the row's last
    // writer is in flight, and the foreign-key forward resolution when the
    // *parent* row's writer is. `NoteBlockingWriter` is the single gate on
    // both and holds the conditions.
    //
    // Set only where a re-run could get past the refusal: the statement
    // wrote nothing before the conflict. `DispatchAsync` parks on the doubt
    // and re-runs; a statement that had written rows is not re-runnable (a
    // second `SET v = v + 1`) - it parks mid-walk instead (`parked_mid_walk`).
    //
    // **The synchronous `Dispatch()` never waits on one**: a path with no
    // reactor cannot park, so it answers the retryable conflict itself.
    //
    // **AX-S2b: where the refused ask handed back a slot, the wait is on it.**
    // `slot` is the wake the refused unit ask registered (`BorrowChain`),
    // flipped by the holder's release from whichever core releases and
    // followed by a kick to this core - so a waiter asleep in its idle block
    // is woken, and its re-run comes after the release rather than between
    // the holder's decide and its release. A wake is not a grant: a third
    // writer can take the unit first, and the re-run is refused and parks
    // again under the same deadline. Since AY-S2 a cross-unit refusal - a
    // declared range met by a row's `X`, a row under a range fence - hands
    // back a slot too, registered on the unit that refused it, which `key`
    // names. Null where the refusal handed back none - an assertion's
    // group, a dispatcher with no lock table, a holder only the header
    // names - and there the wait polls `IsInFlight`.
    //
    // **`ceiling_lsn` set: the holder has released, and the wait is for the
    // snapshot ceiling to cover its commit** (`WaitForRowWriter`'s grant
    // arm carries the argument). No `slot` stands beside it and no wait-for
    // edge is drawn; the marker's lift kicks this core
    // (`TransactionManager::CeilingWait`).
    struct WriteBlock {
        std::uint64_t trx_id = 0;  // the holder being waited for
        std::uint64_t tuple_key = 0;      // the row it holds
        txn::LockKey key{};        // the unit `slot` is registered on
        std::shared_ptr<txn::LockWaitSlot> slot;
        // The mode the refused ask wanted, for `sys.lock_waits`; meaningful
        // only beside a `slot`.
        txn::LockMode mode = txn::LockMode::kExclusive;
        std::uint64_t ceiling_lsn = 0;  // `txn::kNoCommitLsn`: no ceiling wait
        // **Set: the holder had committed after the statement's view, and
        // the re-run claims this unit before it mints its view** (EN-S2,
        // `txn.md` §5). No lock is waited for - `trx_id` has decided - and
        // `mode` is the claim's; `ceiling_lsn` is that decide's commit LSN,
        // which the re-run waits for the snapshot ceiling to cover (CR-S1).
        // Only a `READ COMMITTED` statement that wrote nothing, once a
        // statement (`Session::claim_first_spent`).
        std::optional<txn::LockKey> claim_first = std::nullopt;
    };
    std::optional<WriteBlock> write_block = std::nullopt;

    // **The unit this statement's refused ask is registered on** (AO-S6e-b)
    // - the relation it asked for, or since AY-S2 the fence a foreign-key
    // check's parent row sits under - or nullopt. Asked by a DDL's relation `X` (`DROP TABLE`,
    // `CREATE`/`DROP INDEX`, a `CREATE ASSERTION`'s build) against a
    // writer's `IX` or a reader's `IS`, and since AT-S5e by a writer's first
    // `IX` against a DDL's `X`. The wait is on the table's own slot and not
    // on the holder's decide, because the release flips it and kicks this
    // core wherever the holder runs, and a read borrow's holder is no
    // transaction `TransactionManager::IsInFlight` knows.
    //
    // The slot is what a release flips (`lock_table.hpp`, AU-S2's
    // write-then-kick). `holder` names the refusal and draws the wait-for
    // edge where both ends are transactions - a waiter inside an explicit
    // transaction holds what that transaction has written
    // (`AwaitRelationLock`); a read borrow is never an edge's end, and a
    // holder of 0 is a stale-memo re-run (`BorrowChain`) that waits on
    // nobody.
    struct LockWait {
        txn::LockKey key;
        std::uint64_t holder = 0;
        std::shared_ptr<txn::LockWaitSlot> slot;
        // Whether the refusal that ends the wait badly poisons an explicit
        // transaction - false for a statement that is not the transaction's,
        // a `CREATE ASSERTION`'s build (AT-S5e).
        bool poisons = true;
        // The mode the refused ask wanted (`sys.lock_waits`). Every site
        // names it; the default is only aggregate initialization's.
        txn::LockMode mode = txn::LockMode::kExclusive;
        // **A row wake's only** (`WaitForRowWriter`, carried to
        // `WriteBlock::ceiling_lsn`): the holder's commit, above the
        // snapshot ceiling. Never set on a relation wait.
        std::uint64_t ceiling_lsn = 0;
        // **An advisory key's only** (`AwaitAdvisoryLock`): how long its
        // statement waits, whole.
        sched::MonoTimeNs bound_ns = 0;
    };
    std::optional<LockWait> lock_wait = std::nullopt;

    // **An advisory lock was granted to a REPEATABLE READ transaction, and
    // its view is owed** (`txn.md` §5a, `[quiet-wrong]`): the commit a
    // snapshot must cover before the view is taken again. Beside a reply that
    // says granted, which stands only once `TakeGrantView` has run; the
    // statement is never run again for it, since a second ask would find the
    // key held, add no hold and take no view.
    std::optional<wal::Lsn> grant_view = std::nullopt;

    // **A statement judged a row it may not write yet** (BH PU4, PU5): its
    // latest writer is undecided, or its committed deleter is still
    // invisible to some reader. `DispatchAsync` polls until the doubt
    // clears, re-runs the statement whole, and refuses it `TxnConflict` at
    // `exec::kPurgeHorizonWaitNs`; the synchronous path answers with that
    // refusal at once, which is `response`. A poll, because no release or
    // horizon advance kicks it (`known-gaps.md`). Two statements set it: an
    // autocommit `INSERT` naming a declared-Keystone heap's deleted key
    // (KEY-AA-001-Q12 (a)), and `PURGE DROPPED COLUMNS` (CD-S2), which also
    // waits for a third thing: `epoch` non-zero is the schema word every
    // core's running statements must have revalidated at or after - none may
    // still hold a layout in which a dropped column is live.
    struct PurgeWait {
        std::uint64_t tuple_key = 0;
        std::uint64_t trx_id = 0;  // the writer waited for, or the deleter
        bool horizon = false;      // waiting for every reader, not a decide
        std::uint64_t epoch = 0;   // waiting for every statement epoch, not a writer
    };
    std::optional<PurgeWait> purge_wait = std::nullopt;

    // **DE: a fetch of this statement's body would have had to wait for the
    // device, and the body was discarded** (`storage/miss_refusal.hpp`,
    // DE-Q10). The page it was refused. `DispatchAsync` hands the page to
    // the disk queue, parks until it is read and runs the statement again;
    // `Dispatch` does the same with nowhere to park. Set only where
    // `StageStatement` found the thread's note, and then the reply beside it
    // is the refusal, never what the body answered: a caller that recovered
    // from the refusal may have answered anything.
    std::optional<PageId> page_wait = std::nullopt;

    // **The walk stopped inside the statement and the scope is still open**
    // (AO-S3b). `write_block` says which row and holder; this says the
    // statement is *resumable* rather than re-runnable - it has written rows,
    // a re-run would write them twice and there are no savepoints, so it
    // resumes where it stopped. `Session::parked_write` carries what the
    // resume needs; this flag tells the handler's tail not to end the scope.
    bool parked_mid_walk = false;
    WalkCursor walk_cursor = {};

    // **A write's walk gave its core back at a slice boundary** (DT,
    // `instructions/v3.5.0/workorder-dt-write-path-yield.md` §2.3): beside
    // `parked_mid_walk`, and it says the park waits for nothing - the
    // statement is resumed after one yield. Never beside `write_block`: a
    // pause is taken between two leaves and a held row inside one. The
    // statement may have written nothing; it is resumed all the same, under
    // the view it has, because a pause is no conflict. **A templated call's
    // turn between two statements is this outcome alone** (SCHED-AA-001-S4,
    // `HandleCall`): no `parked_mid_walk`, no cursor, the call's place on
    // `Session::TemplateCallRun`.
    bool walk_pause = false;

    // The commit this statement staged, when the client may not be told
    // about it until the log is durable (`durability = group`, docs/spec/wal.md
    // D2). `kNoLsn` means there is nothing to wait for - every relaxed
    // statement, every read, and every strict commit, which synced on its
    // own stack before returning.
    //
    // **The wait is deliberately not taken where the commit happens**: an
    // inline sync holds the core while the device works and serializes every
    // other connection (a group batch of exactly 1). The caller decides:
    // `Dispatch()` waits inline, having no scheduler; `DispatchAsync()`
    // parks, so the next connection's commit joins the same sync.
    wal::Lsn pending_lsn = wal::kNoLsn;
    // `pending_lsn` is no record of this statement's: a transaction that
    // wrote nothing waits for its views' commits to be durable (EQ), and an
    // `unchanged` `WAYSTONE ON`/`OFF` for the record that set its state. A
    // refused durability then answers the device's own error, where a
    // staged record of its own answers `UnknownOutcome` (EL-S1).
    bool pending_wrote_nothing = false;

    // The `DispatchAsync` call this outcome belongs to, carried so a wait's
    // re-run - inside `AwaitStatementWaits`, which has only the outcome -
    // opens its window as the same statement (`MayParkScope`). 0 outside
    // `DispatchAsync`.
    std::uint64_t statement = 0;

    // **A `SELECT`'s walk, not yet run** (BA-S15, BA-R12). Set only under
    // `DispatchAsync`, on the plain path's reply - the one shape whose walk
    // is unbounded - after the head has parsed, compiled and described the
    // statement: the walk runs on after the head returns, yielding its core
    // every `SlicePolicy::pages_per_slice` pages, and `DispatchAsync`
    // awaits it before it reads anything else here. It owns everything the
    // walk reads, holds this core's statement epoch at the word the head
    // revalidated against and pins the catalog memo, and gives all three
    // back when it is destroyed. Null on every other reply, and always
    // null once `DispatchAsync` returns.
    std::shared_ptr<SelectRun> select_run = nullptr;

    // **A relation-`X` build, not yet walked** (A1 stage 2, `sched.md` §3).
    // Set only under `DispatchAsync`, on a `CREATE INDEX`, `REINDEX INDEX`,
    // `CREATE ASSERTION` or `CREATE TRANSITION` reply whose head took the
    // relation `X` and answered every refusal: the walk runs on after the
    // head returns, yielding its core every `SlicePolicy::pages_per_slice`
    // leaves, and its tail publishes and decides. It owns the `X`'s holder,
    // the build and the progress registration, holds this core's statement
    // epoch and pins the catalog memo. Null on every other reply, and always
    // null once `DispatchAsync` returns.
    std::shared_ptr<BuildRun> build_run = nullptr;

    // **The poison `EndWrite` withheld for a structural re-run** (BA-S14),
    // carried with the statement rather than read back off the dispatcher:
    // since BA-S15 another statement of this core can run between this
    // statement's head and the end of `DispatchAsync`, and would overwrite
    // a member.
    bool poison_withheld = false;

    // **The statement's shape for `sys.statement_stats`** (BO-S5): its
    // fingerprint's `fetch_id`, 0 for a kind that carries none (only
    // `SELECT`, `INSERT`, `UPDATE` and `DELETE` do). Carried for `poison_withheld`'s
    // reason: another statement of this core can run before this one ends.
    std::uint64_t fetch_id = 0;
    // The statement's own clause's hash (FO-S3), `sys.statement_stats`' key
    // beside `fetch_id`; 0 where it wrote none.
    std::uint64_t plan_id = 0;
    // The same fingerprint's shape (CJ WE13), for ASH. Its argument hash is
    // not carried: a KWP bind is substituted into the text before the parse, so
    // the hash covers bind values, which WD11 forbids recording.
    std::uint64_t pattern_id = 0;
    // **What the statement bound** (DI, `stats/statement_binding.hpp`): the
    // relations its last run declared and the namespace its unqualified
    // names were resolved in, which with `fetch_id` is the row
    // `sys.statement_stats` keeps the statement in. Carried for
    // `fetch_id`'s reason; a re-run's replaces the run before it, and a
    // reply rebuilt over the outcome keeps it.
    stats::StatementBinding binding;

    // **Where a `SELECT`'s join order came from** (CX-R11), for
    // `sys.statement_stats`: `exec::PlanSourceName`'s static text, or
    // `written`; empty for a statement with no join block. `plan_label` is
    // `<plan>/<variant>` where an administrator's plan chose it. Carried
    // for `fetch_id`'s reason.
    std::string_view plan_source = {};
    std::string plan_label = {};

    // **The relation `rows_affected` counts rows of** (BO-S6), for
    // `sys.relation_stats`: set beside a write's count, 0 everywhere else.
    catalog::Oid written_oid = 0;
    // Of `rows_affected`, the rows an `INSERT ... ON CONFLICT DO UPDATE`
    // updated: `sys.relation_stats` counts them as updates (FE-S4, KG-173),
    // while the reply's one count stays CG-Q7 (a)'s.
    std::uint64_t rows_conflict_updated = 0;

    // **The reply carries rows besides its tag** (RETURNING, BU-Q17): the
    // rows went out through the session's sink, and `response` is still the
    // DML's tag, which a KWP `S_COMPLETE` carries in place of `SELECT`. A
    // `CALL` whose body ends in a `SELECT` (FQ-S1) answers the same way.
    bool returning = false;

    // **What the statement's last run counted, for `sys.statement_stats`**
    // (DF-S1, `instructions/v3.4.0/workorder-df-statistics-coverage.md` §2
    // part A). Carried for `fetch_id`'s reason; a re-run's replaces the run
    // before it, and a refusal built over the outcome drops them.
    //
    // `rows_returned`: the rows a result set's statement gave its sink - what
    // was produced, not what a KWP `max_rows` let leave - and 0 for every
    // other statement, whose count is `rows_affected`. `examined`: set where
    // the statement's own step chain ran to its end and counted (a native
    // `SELECT`'s, an `ANALYZE`'s); the chains of a subquery and of a query
    // layer walk are counted on no outcome (DF-R7). `compile_ns`: the run's
    // head to its own chain compiled, unset for a statement that compiles
    // none.
    std::uint64_t rows_returned = 0;
    struct Examined {
        std::uint64_t rows = 0;
        std::uint64_t pages = 0;
        bool cap_declined = false;  // `exec::ExecStats`'s
    };
    std::optional<Examined> examined;
    std::optional<std::uint64_t> compile_ns;
    // **The statement was refused because its core had no in-flight slot**
    // (DJ-S3): a `BEGIN`, or an autocommit write's own transaction, met
    // `Begin`'s cap before it wrote anything. `DispatchAsync` parks on a
    // slot and runs the statement again.
    bool slot_wait = false;
    // **The statement was refused a buffer-pool frame and wrote nothing**
    // (DX-S2), on a dispatcher that can park: `DispatchAsync` drains the
    // pool's dirty queue holding nothing and runs the statement again.
    bool pool_wait = false;
    // `RESET SESSION` ran (DJ-S2): the engine's half of the session is at
    // its defaults, and the protocol's half - named statements and portals,
    // which the dispatcher cannot reach - is the caller's to drop.
    bool session_reset = false;
};

// The one spelling of an error reply on the newline protocol (docs/spec/txn.md
// §5, docs/spec/protocol.md §11): `ERR <TOKEN> retryable=<b> <message>` for the
// codes a client library switches on - TXN_CONFLICT, FK_VIOLATION,
// ASSERTION_VIOLATION - and `ERR <message>` for everything else. Every
// dispatcher path reports through it, which is what keeps the shape from
// drifting between them; declared here so the spellings, a compatibility
// surface, can be pinned by a test that owns no socket and no dispatcher.
std::string ErrorReply(const Status& status);

// One statistics statement's act, past its relation (`HandleStatistics`).
struct StatisticsAct {
    std::string verb;  // upper case, `DISCARD PENDING` whole
    catalog::Oid relation = 0;
    std::string label;  // as written
    // The columns it names, `all` for `ALL COLUMNS`, and the byte of each.
    std::vector<catalog::SysColumnRow> columns;
    std::vector<std::size_t> column_at;
    bool all = false;
    bool pending = false;
    bool force = false;
    std::optional<std::uint64_t> to_version;
    std::optional<std::string> document;
    std::size_t document_at = 0;  // the opening quote
    // Each document character's byte past `document_at`: an escaped `''` is
    // two bytes and one character.
    std::vector<std::size_t> document_bytes;
};

// **The inverse**, for the paths that hold a rendered `ERR` line and need
// the *code* back: the KWP session and the KWP load server, as the fallback
// where `DispatchOutcome::status` is OK on a refusal built from a bare
// message. Exact for the four spellings a client switches on; every other
// code renders as a bare `ERR <message>` and comes back as one, and
// `ErrorReply(StatusFromErrorReply(line)) == line` for every line
// `ErrorReply` produces (its test asserts it).
//
// A line that is not an error reply is a bare `kOk`; the line itself is not
// carried, since the caller already holds it.
//
// The classification is prefix-shaped: a *success* line beginning `ERR `
// would read as a refusal. The replies keep that unreachable - a DML answer
// opens with a fixed keyword (`INSERTED`/`UPDATED`/`DELETED`/`OK`), and a
// SELECT's header line is comma-joined identifiers - so a reply shape added
// later that can lead with free text breaks it silently.
Status StatusFromErrorReply(std::string_view reply);

// What an outcome refused with: the `Status` it carries where there is one,
// else the code its line folds back to. OK for an outcome that is no refusal.
Status OutcomeStatus(const DispatchOutcome& outcome);

// **The deadlock victim's refusal, one sentence for both sites** (AO-R7):
// the dispatcher loop and the owner-side arm. `TxnConflict`, the one
// retryable code - the survivor will have released by the time this one
// comes back - with a message naming deadlock, so an operator looks for a
// lock-order bug rather than contention. The statement is aborted; the
// transaction is poisoned and still holds its rows. `waited_for` names what
// the victim waited on: a row and its holder, or a core's transaction.
Status DeadlockVictim(const std::string& waited_for);

// The default of `txn_lifetime_ceiling_ms` (AN-R14, docs/spec/txn.md §1):
// an explicit transaction older than this, counted from its `BEGIN`, is
// rolled back by the listener's sweep. The operator's number, provisional
// until AS-E measures the lifetime distribution; 60 s is six times the
// 10 s envelope the engine is built for.
inline constexpr sched::MonoTimeNs kDefaultTxnLifetimeCeilingNs = 60ull * 1000 * 1000 * 1000;

// `advisory_lock_wait_ms`' default, provisional: about 24 of the slowest
// contended transactions of the TPC-C shaped archive in a row, at p99.9
// (`instructions/v3.7.0/txn-ac-001-s0-census.md` §8).
inline constexpr sched::MonoTimeNs kDefaultAdvisoryLockWaitNs = 1ull * 1000 * 1000 * 1000;

// **The statement limits a config file sets, as one value** (AT-S8). Every
// core accepts sessions, so every core's dispatcher runs under the same
// ones: built once from the config, applied by one call on every core. Each
// default is the dispatcher's own.
struct StatementLimits {
    bool indexes = true;
    std::uint64_t max_insert_rows = parser::kDefaultMaxInsertRows;
    exec::AggregateLimits aggregate;
    std::size_t sort_max_rows = exec::kDefaultSortMaxRows;
    std::size_t join_build_max_rows = exec::kDefaultJoinBuildMaxRows;
    bool scan_kernel = true;
    bool pass_emptied_leaves = false;
    // `advisory_lock_wait_ms`: how long a `LOCK ADVISORY` with no clause of
    // its own waits (`txn.md` §5a). Not the fault net: reaching it is an
    // outcome. And the most a `WAIT` may ask for, the lifetime ceiling.
    sched::MonoTimeNs advisory_lock_wait_ns = kDefaultAdvisoryLockWaitNs;
    sched::MonoTimeNs txn_lifetime_ceiling_ns = kDefaultTxnLifetimeCeilingNs;
};

// **The Cabin controller's surface, as one value** (AT-S8, on the
// operator's word). The pieces are the instance's - one
// signal collector (a part a core), one switch, one controller and
// executor - and every core's dispatcher is handed the same value.
// **`view_board` is where core 0's cadence publishes what the controller's
// views show** (DL-S3, `exec/cabin_optimizer_view.hpp`): a view on any core
// reads the published copy and never the controller, which is the tick's
// alone. A null board is a dispatcher whose one thread owns the controller
// too - a fixture - which reads it where it stands. A null switch leaves
// the dispatcher's own; every other member is taken as given.
struct OptimizerSurface {
    stats::OptimizerSignals* signals = nullptr;
    // The join planner's statistics (docs/spec/plan-stats.md), the
    // instance's one store.
    stats::PlanStats* plan_stats = nullptr;
    // `join_order`, the instance's one value (CX-R10): the boot key seeds
    // it and any core's `SET JOIN_ORDER` flips it. With it, the instance's
    // captured plans (`exec/captured_plans.hpp`). A null leaves the
    // dispatcher's own.
    std::atomic<exec::JoinOrder>* join_order = nullptr;
    exec::CapturedPlans* captured_plans = nullptr;
    // The instance's administrator's plans (`exec/admin_plans.hpp`), read
    // under every `join_order`. A null leaves the dispatcher's own.
    exec::AdminPlans* admin_plans = nullptr;
    // The instance's table of templated transactions
    // (`exec/template_table.hpp`, FQ-S2). A null leaves the dispatcher's own.
    exec::TemplateTable* templates = nullptr;
    // The instance's `ADVISE PLAN` rows (`exec/plan_advice.hpp`, CX-S7). A
    // null leaves the dispatcher's own.
    exec::PlanAdvices* plan_advices = nullptr;
    // The instance's index usage counts (`stats/index_stats.hpp`, DF-S3). A
    // null leaves the dispatcher's own.
    stats::IndexStats* index_stats = nullptr;
    // The instance's access statistics (`stats/access_stats.hpp`, DA). A
    // null leaves the dispatcher's own.
    stats::AccessStats* access_stats = nullptr;
    // The instance's column statistics and `statistics_update`
    // (`stats/column_statistics.hpp`, PLAN-AE-002). A null leaves the
    // dispatcher's own.
    stats::ColumnStatistics* column_statistics = nullptr;
    // What the instance's `WARM`s did; null leaves the dispatcher its own.
    WarmCounters* warm_counters = nullptr;
    std::atomic<bool>* cabin_optimizer_on = nullptr;
    // The controller and its executor are not here: they are the tick's
    // alone, and a core that held a pointer to them could read them.
    const exec::CabinOptimizerViewBoard* view_board = nullptr;
};

// A fingerprinted SELECT's two identities, both from the parse (AP-R2,
// instructions/v3.0.0/workorder-ap-function-catalog-fetch-id.md).
//
// `trail` is what the Waystone keys on - `{fetch_id, arg_hash}`, so two
// statements differing only in their select list share a trail.
// `pattern_id` is the statement's own shape, which the cabin optimizer
// counts by and `ANALYZE` prints: a `SUM(x)` and an `x` over one fetch are
// one trail and two plans.
struct StatementIdentity {
    stats::InstanceKey trail;
    std::uint64_t pattern_id = 0;
    // The opted `sys.patterns` row the statement's gate found for what it
    // bound, 0 where it found none (DI-S3): what the recorder writes its
    // trail through.
    catalog::Oid opted_row = 0;
};

class CommandDispatcher {
public:
    // `log` and `clock` are optional and independently so: a null logger
    // disables every diagnostic below, and a null clock only drops the
    // duration from the ones that report one. Both default to off so the
    // socket-free unit tests stay socket- *and* clock-free.
    //
    // The clock is the reason this class is no longer strictly free of
    // injectable interfaces (see the note above): reporting how long a
    // query took needs a monotonic reading, and taking one directly would
    // be the std::chrono call rules.md section 4 forbids.
    // `wal` is optional too, and null means INSERT mutates pages without
    // logging them - the unlogged path, which the socket-free
    // unit tests and the catalog-level tests still run on.
    CommandDispatcher(SuperBlock& superblock, catalog::Catalog& catalog,
                       storage::PageStore& page_store, Logger* log = nullptr,
                       const sched::Clock* clock = nullptr, wal::WalManager* wal = nullptr,
                       wal::DurabilityClass durability = wal::DurabilityClass::kGroup,
                       exec::Budget budget = exec::Budget(),
                       stats::TrailRecorder* recorder = nullptr,
                       bool replay_enabled = false,
                       bool access_statistics = true,
                       stats::CabinStore* cabins = nullptr,
                       txn::TransactionManager* txn = nullptr,
                       txn::IsolationLevel isolation =
                           txn::IsolationLevel::kReadCommitted,
                       std::uint32_t core_id = 0, bool indexes = true,
                       std::uint64_t max_insert_rows =
                           parser::kDefaultMaxInsertRows) noexcept
        : superblock_(superblock),
          catalog_(catalog),
          page_store_(page_store),
          log_(log),
          clock_(clock),
          wal_(wal),
          durability_(durability),
          budget_(budget),
          recorder_(recorder),
          replay_enabled_(replay_enabled),
          access_stats_enabled_(access_statistics),
          cabins_(cabins),
          txn_(txn),
          core_id_(core_id),
          indexes_enabled_(indexes),
          max_insert_rows_(max_insert_rows),
          // Last two, matching their declaration order below. Order-free:
          // every initializer here reads a constructor parameter, and none
          // reads another member.
          default_isolation_(isolation),
          autocommit_session_(isolation) {
        // The one place a catalog and a manager are known to belong
        // together, which is why DT9's wiring is here and not in each
        // server's startup: a new construction site - a test fixture
        // especially - cannot forget it. Two dispatchers over one catalog
        // leave the later manager installed, the same relation the single
        // `catalog_` reference already has.
        if (txn != nullptr) catalog.SetTransactionManager(txn);
        // The declaration loader (BV-S2, AQ-S1), here for the manager's
        // reason: a construction site cannot forget it, so every serving
        // catalog fills `TableAccess::transitions` and every expression
        // Cabin's `F`. It captures the catalog and the store, never the
        // dispatcher, which a test may destroy before them.
        catalog.SetDeclarationLoader(
            [&catalog, &page_store](catalog::TableAccess& access) {
                if (Status s = exec::LoadTransitions(catalog, page_store, access); !s.ok()) {
                    return s;
                }
                return exec::LoadExprCabins(catalog, page_store, access);
            });
        ArmAssertionRecordBudget();
        WatchHeapRollbacks();
    }

    // Parses and executes one line. Never fails outward: a malformed or
    // unrecognized line produces an "ERR ..." response rather than any
    // kind of error return - a bad line from one client must never be
    // able to bring the dispatcher (or the server driving it) down.
    //
    // Recognized commands (case-insensitive):
    //   PING                  -> "PONG"
    //   STOP                  -> "OK bye" and should_stop = true
    //   SYNC                  -> "OK synced" or "ERR ...". Writes the page
    //                            store back to stable storage.
    //   SHOW META             -> superblock stats, one line
    //   SHOW TABLES           -> space-separated table names
    //   SHOW PATTERNS         -> `SELECT * FROM sys.patterns` (the show
    //                            sugar): one row per shape ever opted in
    //                            with `WAYSTONE ON`, its `fetch_id` in
    //                            decimal, and a `waystone` column (1 or 0)
    //                            that replaced `origin` and `pinned` at
    //                            CF-S1b - 1 only for a current-version row
    //                            with the opt-in bit. `use_count` and
    //                            `last_seen` read 0 since BL-S4's ruling 1
    //                            deleted their writer (rows.hpp). Rows from
    //                            older fingerprint revisions are listed
    //                            too, `waystone` 0, their
    //                            `fingerprint_version` saying why.
    //   SHOW ACCESS           -> "access_shapes=<n>", then one "\n"-escaped
    //                            section per recorded access shape:
    //                            "kind=<Lookup|Probe|Range|FilterScan|Scan>
    //                             rel=<s> columns=[<s>,...] uses=<n>
    //                             last_seen=<n>". Access statistics
    //                            (docs/spec/heap-and-tuple.md §7), keyed
    //                            by *columns* and never by values - so
    //                            `WHERE flag = 1` and `WHERE flag = 2` are
    //                            one shape, which is what keeps the list
    //                            bounded by the schema rather than by the
    //                            data.
    //   SHOW PAGE <page_id> [VALUES]
    //                         -> page dump: header + slot directory for a
    //                            heap page or a B+ tree leaf, or level +
    //                            separator array for a B+ tree internal
    //                            node.
    //                            Still exactly one wire line (never a raw
    //                            newline byte), but sections are joined
    //                            with the literal two-character escape
    //                            "\n" for a readable multi-line render on
    //                            the client side (tools/ckdbs_cli.py
    //                            unescapes it before printing). Development/
    //                            inspection only - not part of any
    //                            transactional read path. The optional
    //                            VALUES keyword additionally hex-encodes
    //                            each live slot's tuple payload (hex, not
    //                            raw text, since a payload can contain any
    //                            byte including '\n' - see HexEncode()'s
    //                            comment in the .cpp).
    //   DESCRIBE <name>       -> a summary line
    //                            "oid=<n> root_page_id=<n>
    //                             clustered_type=<HEAP|BTREE> next_id=<n>
    //                             columns=<n>" (plus height=<n> leaves=<n>
    //                             for a BTREE relation), then one "\n"-escaped
    //                            (see SHOW PAGE above) section per column:
    //                            "pos=<n> name=<s> type=<s> len=<n>
    //                             notnull=<yes|no> tuple_key=<yes|no>
    //                             autoincrement=<if-omitted|no>". DESC is
    //                            accepted as a synonym.
    //   CREATE TABLE <name>   -> the bare, pre-parser form: a zero-column
    //                            table. Now always "ERR ...", because
    //                            every relation's first column is its
    //                            mandatory Keystone tuple key
    //                            (heap-and-tuple.md section 4) and a
    //                            zero-column relation cannot have one.
    //                            Kept only so the failure names the
    //                            reason; use the column-list form.
    //   CREATE TABLE <name> (<col> <type> [, ...])
    //       [HEAP | BTREE] [EXPLICIT]
    //                         -> same CREATED/EXISTS response as above,
    //                            but with real columns: parsed via
    //                            src/parser, types resolved through
    //                            Catalog::ResolveTypeByName(). The storage
    //                            word: BTREE (default) is a clustered B+
    //                            tree on the first column, the Keystone
    //                            tuple key; HEAP is one on a hidden tuple
    //                            key the engine adds (BZ-R1). EXPLICIT is
    //                            accepted and does nothing; ASSIGNED is
    //                            refused. Either order, each at most once.
    //                            See src/exec/row_codec.hpp for the
    //                            supported column type set.
    //   INSERT INTO <name> [(<col> [, ...])] VALUES (<val> [, ...]) [, (...)]*
    //                         -> "INSERTED oid=<n> id=<n> page=<n> slot=<n>"
    //                            for one row, "INSERTED oid=<n> rows=<n>
    //                            first_id=<n> last_id=<n>" for several, or
    //                            "ERR ...". Without a column list, positional:
    //                            per row, `n` values name the tuple key first
    //                            and `n - 1` have it issued (heap-and-tuple.md
    //                            §4.1, invariant 11). With one (BW-S6), one
    //                            value per listed column; the tuple key left
    //                            out or `NULL` is issued, and a nullable
    //                            column left out is NULL.
    //   SELECT * FROM <name> [WHERE <cond> [AND <cond>]*]
    //                         -> a full ordered scan of the relation,
    //                            WHERE-filtered; a bare `WHERE <tuple key> = <n>`
    //                            instead takes the point path (a tree
    //                            descent, on a btree relation).
    //                            One wire line: "col1,col2,..." then one
    //                            "\n"-escaped (see SHOW PAGE above) section
    //                            per matching row, comma-joined values.
    //                            No rows matching -> just the header line.
    //   UPDATE <name> SET <col> = <expr> [, ...] [WHERE ...]
    //                         -> "UPDATED <n>" (n = rows touched) or
    //                            "ERR ..." (types.md §3.2b). DELETE,
    //                            BACKUP, the transaction statements and the
    //                            rest route through `DispatchAndStage`.
    //
    // `session` carries the connection's transaction state (session.hpp);
    // **null means autocommit through a private session**. A cache-dropping
    // boundary, as `DispatchAndStage` below states.
    DispatchOutcome Dispatch(std::string_view line, Session* session = nullptr);

    // `Dispatch` for a statement **the engine issues itself** - a listener's
    // ROLLBACK at a transaction's lifetime ceiling or a client's disconnect,
    // a KWP load's own BEGIN, COMMIT and ROLLBACK. It runs exactly as
    // `Dispatch` does and is no client's statement, so `sys.statement_stats`
    // does not count it (BO-S5); `Dispatch` is this, timed and counted.
    DispatchOutcome DispatchInternal(std::string_view line, Session* session);

    // The statement path without the durability wait: it runs the statement
    // and reports any commit it staged through `DispatchOutcome::pending_lsn`.
    // Both entry points above go through it; they differ only in how they
    // wait.
    //
    // **A statement boundary, and since AT-S2 a cache-dropping one**: its
    // head revalidates this core's catalog against the schema word, which
    // frees every cached `TableAccess` when the word has moved. Every public
    // entry - `Dispatch`, `DispatchAsync`, this - is therefore one: hold no
    // `const TableAccess*` and no `Schema&` borrowed from the catalog across
    // a call to any of them; copy out what you need first
    // (`kwp_load_server.cpp`'s load begin is the shape).
    DispatchOutcome DispatchAndStage(std::string_view line, Session* session);

    // The suspendable form. Writes its reply through `out` - which the
    // **caller** owns and must keep alive across suspension - and finishes
    // with a Status describing the dispatch itself, not the statement (a
    // failed statement is an "ERR ..." in `out`, exactly as it is for the
    // synchronous form).
    //
    // ---- Why both forms exist -------------------------------------------
    //
    // This one can suspend: it parks on a statement's waits (a held row, a
    // refused lock, a horizon (`purge_wait`), a `group` commit's sync) and runs a
    // `SELECT`'s walk in slices (`select_run`). The synchronous `Dispatch()`
    // stays for every caller with no reactor - the socket-free tests, the
    // rollback on connection close - waiting inline for a commit's sync and
    // answering every other wait's refusal at once. Both run
    // `DispatchAndStage`, so there is one dispatch path.
    //
    // **`line` is not copied.** A coroutine's parameters live in its frame,
    // but a `string_view` parameter copies the view and not the bytes - and
    // the parser's tokens are themselves views into this buffer
    // (parser-v2.md's zero-copy tokens). The caller must keep the statement
    // text alive until the coroutine finishes, which is why `TcpServer`
    // copies each line out of its inbox before dispatching one.
    //
    // A cache-dropping boundary, as `DispatchAndStage` states.
    sched::Coro DispatchAsync(std::string_view line, Session* session, DispatchOutcome* out);

    // The level a fresh session starts at (`isolation`). TcpServer stamps
    // it on each connection's session at accept.
    txn::IsolationLevel default_isolation() const noexcept { return default_isolation_; }

    // **A test seam on the insert path** (AT-S21): runs
    // once per `INSERT` row, after the row is placed and its indexes,
    // reservation and undo are written, immediately before the row's own
    // record is appended. A two-core cell puts another core's split (a
    // divide or an append), a forced writeback or another core's index insert
    // there - the three windows the insert's logging bug entry named (AT-S21
    // closed it).
    // Unset in production, where it costs one empty-function test per row.
    void SetBeforeInsertLogForTest(std::function<void()> hook) {
        before_insert_log_for_test_ = std::move(hook);
    }

    // **A test seam at the instant a row's id is fixed** (BB-S2): runs once
    // per id `InsertOneRow` fixes for a row - on a btree's omitted tuple key once
    // per draw, so a draw that collides with a named key and is burned
    // (BD-S3's re-draw) fires it again with the next id - once its id is
    // borrowed and its row encoded. It sits before the descent and, for a
    // named key, before its admission (BD-R6), so another core's insert does
    // not block on it. Unset in production.
    void SetAfterRowIdFixedForTest(std::function<void(std::uint64_t)> hook) {
        after_row_id_fixed_for_test_ = std::move(hook);
    }

    // **A test seam between an omitted tuple key's issue and its borrow** (BD-S3's
    // review): runs once per issue on a btree, with the id drawn. A cell that
    // stops here lets a named key place the same id first - the one
    // collision BD-R6 leaves, which the insert answers by drawing again.
    // Unset in production.
    void SetAfterRowIdIssuedForTest(std::function<void(std::uint64_t)> hook) {
        after_row_id_issued_for_test_ = std::move(hook);
    }

    // **A test seam between a row's placement and its first record** (BD-S1,
    // `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md` E5): runs
    // once per `INSERT` row, after the row is placed and before its index
    // maintenance. A non-OK status fails the row exactly as a failed index
    // maintenance does - the placement left with no trail entry and no
    // record, the case E5 names. Unset in production.
    void SetAfterPlacementForTest(std::function<Status()> hook) {
        after_placement_for_test_ = std::move(hook);
    }

    // **A test seam on CREATE ASSERTION** (AZ-S2): runs once per create,
    // after the build's publish run is logged and immediately before the
    // `sys.assertions` row - where a checkpoint on another core, a writer
    // on another core, or a racing create of the same name is put. Unset
    // in production.
    void SetAfterAssertionPublishRunForTest(std::function<void()> hook) {
        after_assertion_publish_run_for_test_ = std::move(hook);
    }

    // **A test seam on a plain `SELECT`'s walk** (CE-S1): runs on the
    // reactor after each row the walk emits, with the count emitted so far
    // in this run. A non-OK status ends the walk with it, as a row's own
    // refusal would - after rows have reached the sink, which is what the
    // re-run and streaming cells need. Unset in production.
    void SetSelectRowEmittedForTest(std::function<Status(std::uint64_t)> hook) {
        select_row_emitted_for_test_ = std::move(hook);
    }

private:
    // AZ-S3: the registry refuses at admission a group no log record of this
    // dispatcher's stream can carry. Every core's stream is the instance's
    // one, so the value is the same from every dispatcher.
    void ArmAssertionRecordBudget() noexcept {
        if (wal_ != nullptr) enforcer_->SetRecordBudget(wal_->shared_record_payload_bytes());
    }

    std::function<void()> before_insert_log_for_test_;
    std::function<void(std::uint64_t)> after_row_id_fixed_for_test_;
    std::function<Status()> after_placement_for_test_;
    std::function<void(std::uint64_t)> after_row_id_issued_for_test_;
    std::function<void()> after_assertion_publish_run_for_test_;
    std::function<Status(std::uint64_t)> select_row_emitted_for_test_;

    // ---- Transaction control (docs/spec/txn.md sections 1, 6) ----------------
    DispatchOutcome HandleBegin(std::string_view line, std::string_view args, Session& session);
    // `BEGIN ... READ ONLY` (CS): a held view and its lease, no transaction.
    DispatchOutcome BeginReadOnly(txn::IsolationLevel level, Session& session);
    DispatchOutcome HandleCommit(Session& session);
    DispatchOutcome HandleRollback(Session& session);
    DispatchOutcome HandleUse(std::string_view line, std::string_view args, Session& session);
    // `RESET SESSION` (DJ-S2, `docs/spec/protocol.md` §10): the session's
    // settings back to what a new connection has, whole or refused.
    DispatchOutcome HandleReset(std::string_view line, std::string_view args, Session& session);
    DispatchOutcome HandleSetIsolation(std::string_view args, Session& session);
    // `SET DURABILITY {STRICT|GROUP|RELAXED}` (protocol-wp.md P03,
    // docs/spec/protocol.md §9). The session rung of the same chain
    // `HandleSetIsolation` sets, and deliberately the same shape: a
    // session statement the dispatcher routes, not a `parser::Statement`
    // arm - see the note at its definition.
    DispatchOutcome HandleSetDurability(std::string_view args, Session& session);
    DispatchOutcome HandleSetPriority(std::string_view line, std::string_view args,
                                      Session& session);

    // The read view a statement reads through. In autocommit it is minted
    // fresh here and belongs to no transaction; inside an explicit one it
    // is the transaction's, re-minted per statement under READ COMMITTED
    // and held since BEGIN under REPEATABLE READ.
    //
    // Returns a snapshot that sees everything when no TransactionManager
    // was given - the pre-MVCC engine, exactly.
    StatusOr<txn::LeasedSnapshot> SnapshotFor(Session& session);

    // ---- The write scope (section 6's failure atomicity) ----------------
    //
    // A write statement runs inside a transaction whether or not the client
    // asked for one. `owned` says which: in autocommit this scope began the
    // transaction and must end it, and inside an explicit transaction it
    // borrows the session's and ends nothing.
    struct WriteScope {
        txn::Transaction* txn = nullptr;
        bool owned = false;
        // The session this write belongs to. Carried here rather than
        // threaded separately through every *Inner() because the scope
        // already *is* this write's transaction context, and the home-core
        // binding (crosscore.md CC3) is part of that context.
        Session* session = nullptr;
        bool ok() const noexcept { return txn != nullptr; }
    };

    // Fails only if a transaction cannot be started. A dispatcher with no
    // manager returns an empty scope, and the write path stamps
    // kBootstrapXid. `isolation`, when given, is an owned scope's level in
    // place of the session's - an online `CREATE INDEX` runs at READ
    // COMMITTED so its view, re-minted per slice, moves the horizon (CI §3.5
    // A6).
    StatusOr<WriteScope> BeginWrite(
        Session& session, std::optional<txn::IsolationLevel> isolation = std::nullopt);

    // Ends what BeginWrite began. `result` is the statement's outcome: OK
    // commits an owned scope, anything else aborts it. Inside an explicit
    // transaction a failure **poisons the session** rather than unwinding -
    // rows already written stay, and the client must ROLLBACK (section 6).
    Status EndWrite(Session& session, WriteScope& scope, const Status& result);

    // A write handler's tail: `EndWrite` under the reply's verdict, then the
    // rows the write reported counted into `sys.relation_stats` as `kind`
    // (BO-S6) - `out.written_oid`'s, once the statement has answered.
    DispatchOutcome FinishWrite(Session& session, WriteScope& scope, DispatchOutcome out,
                                stats::RelationWrite kind);
    // `FinishWrite` without the count: ends a write scope with `out` as its
    // verdict (`EndWrite`), an `ERR` reply being a failed statement. `out`
    // is left as it was, or replaced by the scope's own refusal when a
    // statement that succeeded could not be ended.
    void EndWriteWith(Session& session, WriteScope& scope, DispatchOutcome& out);

    // **The one way an owned scope ends without committing** (AO-S6d,
    // AO-0 item 15). Three arms of `EndWrite` reach it: the statement
    // failed, its assertion entries could not be cleared, or its commit
    // record could not be written. Ground: `TransactionManager::Commit`
    // fails only *before* `PublishCommit`, so the transaction is still
    // active and `Release` refuses it; without `Abort` it stayed live, was
    // counted in flight by every later view, and held its borrows until
    // every later writer of its rows hit the fault net.
    //
    // `reported` is what the client is owed: the commit's own failure
    // where there was one, so the answer names what actually went wrong
    // rather than the compensation that followed it. `Status::OK()` means
    // the caller has no answer of its own and wants the unwind's.
    // `cause` is the end it is counted under (`stats::TxnEnd`): an abort, or
    // the transaction a write gave up to wait (DF-Q13 (a)).
    Status AbortOwnedScope(WriteScope& scope, const Status& reported,
                           stats::TxnEnd cause = stats::TxnEnd::kAbort);

    // The trx_id a write stamps: the scope's transaction, or
    // kBootstrapXid when there is no manager.
    static std::uint64_t WriterId(const WriteScope& scope);

    // First-updater-wins, plus **who** the conflicting writer is.
    // `TransactionManager::CheckWriteConflict` still decides the verdict;
    // this records `trx` as the holder the statement waits for (AO-S3), one
    // function for every call site so they cannot disagree about which
    // conflicts are waitable. It records only when the wait is both **safe**
    // and **capable of a different answer**:
    //
    //   - a reactor to park on (`may_park_`), and a holder in flight - or,
    //     since AY-S3 (B6), one decided but not yet released whose wake this
    //     statement holds;
    //   - **safe**: with a lock table the wait-for edge is recorded before
    //     the park and a waiter that would close a cycle is refused
    //     (AO-S4a); without one, only a waiter holding nothing may wait, so
    //     no cycle can form;
    //   - **capable**: a `kRepeatableRead` waiter is not parked where the
    //     re-run is `kFutile` - its view, minted at `BEGIN`, cannot see the
    //     holder's commit, so the re-run would be refused on the same
    //     ground. Conservative: an *aborted* holder would have admitted it.
    //
    // `RepeatableReadWait` is asked per wait, at each recording site (AO-S6d,
    // AO-0 item 17): a blocker may hold a coarser unit over the key - a range
    // fence, a `WHERE`-less write's relation unit - having written no version
    // of it, and an `INSERT`'s verdict does not go through the view at all (a
    // named key's uniqueness is a **physical** descent, an issued one the
    // mark). If such a blocker writes the row meanwhile, the re-run is
    // refused first-updater-wins (the operator's ruling of 2026-09-09).
    //
    // `waiter` is the transaction the statement runs in, or null in
    // autocommit before one is opened - which holds nothing and re-mints its
    // view by construction.
    enum class RepeatableReadWait {
        // The re-run answers what it answered before: the blocker wrote
        // this row's current version, so a commit is invisible to a view
        // minted at `BEGIN` and the refusal is the one already owed. Also
        // the answer wherever the site cannot tell - the table reports
        // *who* refused a borrow and not *what* they hold, so a statement
        // that declared a coarse unit and was refused keeps the exclusion
        // rather than guessing.
        kFutile,
        // The re-run may answer differently: the blocker wrote no version
        // of this key, or the statement's verdict is not a function of the
        // waiter's view.
        kCapable,
    };
    void NoteBlockingWriter(const txn::Transaction* waiter, std::uint64_t trx, std::uint64_t tuple_key,
                            RepeatableReadWait rerun);

    // Ends a parked write with `refused`, on every channel a client reads.
    // Every ending a park can have - the deadlock victim, the fault net and
    // a re-run a gate answered before its handler (`AwaitStatementWaits`) -
    // is this call plus its own sentence, because writing them out twice is
    // what let the `status` half be forgotten in two of them.
    //
    // **`response` is not enough.** `KwpSession::OnStatementComplete`
    // prefers `out.status` over `StatusFromErrorReply(out.response)`, and
    // KWP is the default port, so a refusal that sets only the rendered
    // line reaches the debug arm and nobody else.
    void RefuseParkedWrite(DispatchOutcome& out, Session& session, const Status& refused,
                           bool poison = true);

    // **The write-block wait** (AO-S6d, AO-0 item 16). Parks until
    // `out->write_block`'s holder decides and then re-runs `line` whole,
    // ending at a grant, at the deadlock verdict, or at the fault net - and
    // on every one of those `out->write_block` is empty on return, so a
    // caller's test of it *after* the call means "the re-run opened a new
    // wait". `AwaitStatementWaits` is its caller.
    //
    // `statement_deadline_ns` is in-out and zero means "not taken yet":
    // the fault net bounds the *statement*, so a second entry inherits the
    // first one's deadline instead of starting a fresh one.
    // `parser::Parse`, setting `statement_fetch_id_` from the parse (BO-S5),
    // or the session's kept parse where it was bound for `line` (`KeptFor`),
    // in a write's form: an UPDATE's SET expressions keep their holes
    // (`BoundStatement::MaterializeWrite`).
    StatusOr<parser::Statement> ParseKeepingShape(std::string_view line, const Session* session);
    // **The kept parse of the statement `line` is** (EA-S1,
    // `parser/kept_parse.hpp`): the session's bound statement when `line` is
    // the text it was bound for, else null - a statement not prepared, and
    // every text a statement reads again that is not its whole own (a SET
    // value's subquery, an `ANALYZE`'s stripped write), which parse as before.
    static const parser::BoundStatement* KeptFor(const Session* session,
                                                 std::string_view line) noexcept;
    // `ParseKeepingShape`'s head for a statement served from `kept`: its
    // shape ids and `NoteKeptParseServed`, the AST left to the caller.
    void ServeKeptShape(const parser::BoundStatement& kept, const Session* session) noexcept;
    // A statement took its AST from `KeptFor`'s parse: counted, and noted on
    // the session's call, where it is a templated transaction's body
    // statement (FQ-S3; `template_parses_served`).
    void NoteKeptParseServed(const Session* session) noexcept;
    // **A statement's head, for what its end subtracts** (DF-Q6 (a),
    // DF-Q12 (a)): the session's cost sample, and whether the statement runs
    // inside a task of its own session - the only case in which the
    // session's statistics hold its time and its log. A local of the
    // statement's own frame, never a member: statements of one core
    // interleave at a park.
    struct StatementHead {
        // The statistics the running task books to, null where it books to
        // none of this session's: the statement is then not timed.
        const sched::SessionWaitStats* booked_to = nullptr;
        sched::SessionCostSample sample;
    };
    StatementHead BeginStatement(Session* session);
    // One statement's `sys.statement_stats` count, at its end (BO-S5), and
    // its refusal's `sys.refusal_stats` count: `began_ns` is when it
    // entered, re-runs and waits included.
    void RecordStatement(std::string_view line, const DispatchOutcome& out,
                         sched::MonoTimeNs began_ns, const StatementHead& head,
                         Session* session);
    // The running statement's own chain is compiled: `compile_ns` is taken
    // (DF-S1). Its own compile, so a later one - an UPDATE's WHERE after its
    // SET subquery's - replaces an earlier.
    void NoteStatementCompiled() noexcept {
        const sched::MonoTimeNs now_ns = NowNs();
        statement_compile_ns_ = now_ns > statement_head_ns_ ? now_ns - statement_head_ns_ : 0;
    }

    sched::Coro AwaitWriteBlock(std::string_view line, Session* session, DispatchOutcome* out,
                                sched::MonoTimeNs* statement_deadline_ns);
    // A `sys.lock_waits` row for a wait on `key` (BO-S3), stamped with this
    // core and the wall instant; the caller sets its outcome or times it.
    stats::LockWaitRecord LockWaitRow(const txn::LockKey& key, txn::LockMode mode,
                                      std::uint64_t waiter, std::uint64_t holder) const;

    // **The statement waits for the unit it was refused, then runs again
    // whole** (AO-S6e-b). It polls the table's slot - one atomic load per
    // reactor iteration, never a partition latch - under the same statement
    // deadline as the write-block wait: both are the lock family's fault
    // net, and a second bound would be a second name for one quantity.
    //
    // The registration is dropped before the re-run, whichever way the wait
    // ended: the re-run asks under a new transaction id, so the record left
    // by this one is addressable only by its slot.
    //
    // On return `out->lock_wait` is empty unless the re-run asked again,
    // which the loop that calls this is what handles.
    sched::Coro AwaitRelationLock(std::string_view line, Session* session, DispatchOutcome* out,
                                  sched::MonoTimeNs* statement_deadline_ns);

    // **The wait for an advisory key** (`txn.md` §5a), in place of the one
    // above where `out->lock_wait` names that unit. The bound is the ask's own
    // and reaching it is an outcome: no defect is logged, no holder's progress
    // extends it, and a cancel ends the wait. Bound, cycle and cancel each fail
    // the transaction.
    sched::Coro AwaitAdvisoryLock(std::string_view line, Session* session, DispatchOutcome* out,
                                  sched::MonoTimeNs* statement_deadline_ns);

    // **What a REPEATABLE READ grant still owes** (`DispatchOutcome::
    // grant_view`): the wait for the snapshot ceiling, which a cancel ends and
    // no clock does, and then the view. The wait is of no unit - the key is
    // held - and has the bound every ceiling wait has (`instance_visibility.hpp`).
    sched::Coro AwaitGrantView(Session* session, DispatchOutcome* out);
    void TakeGrantView(Session& session, DispatchOutcome* out);
    void FailGrant(Session& session, DispatchOutcome* out, const Status& refused);
    // `Dispatch`'s wait for the ceiling to cover `bound`, with nowhere to park.
    void SpinUntilCovered(wal::Lsn bound);

    // **BA-R1c**: the session's bound while no snapshot minted now would cover
    // it, else `wal::kNoLsn` - consuming a covered one, since the ceiling never
    // falls back below it. What `DispatchAsync` parks on and `Dispatch` spins
    // on before the statement runs. `kNoLsn` too for a `line` that mints no
    // snapshot and may stand between an advisory grant and the read it is owed
    // to, the bound kept for the statement after it.
    wal::Lsn UncoveredCommit(std::string_view line, Session* session);

    // The statement's waits (page read, walk pause, write block, a lock, a
    // grant's view), looped until none is set, through one function so they cannot
    // diverge (AT-S5e): each wait's re-run is a whole fresh statement and can
    // meet what another waits for. Then a stranded park is ended and a
    // handed-on walk or build run.
    sched::Coro AwaitStatementWaits(std::string_view line, Session* session, DispatchOutcome* out,
                                    sched::MonoTimeNs* statement_deadline_ns);
    // **Whether `AwaitStatementWaits` would act on `out`** (GD-S1). Every
    // call of the function is behind this one predicate, so a statement that
    // waits for nothing makes no frame for it.
    bool StatementWaitsPending(const Session* session, const DispatchOutcome& out) const noexcept;

    // `cur` is the row's own writer, from the tuple header, and decides the
    // **MVCC verdict** (first-updater-wins, `txn.md` §5) - a writer this
    // view cannot see refuses the write whether or not anybody holds a
    // lock, and a *committed* one is a refusal no wait can get past.
    //
    // `blocker` is in-out, and it is who to **wait** for.
    //
    // *In*, whoever refused this write's borrow, from the lock table
    // (AO-S6c-b). Zero when the table refused nobody: the borrow was
    // granted, or a coarse unit already covers the row, or no table exists.
    //
    // *Out*, the holder this write is blocked by: the table's where the
    // table named one, `cur` where it did not. A **union, not a cutover** -
    // the table names holders the header never could (a fence over a key
    // nobody has written), and the header names writers the table does not
    // (a dispatcher with no lock table). Zero out means nothing to wait for
    // and the refusal is the plain conflict, which the write sites test.
    //
    // `unit` and `mode` are the row claim the caller holds (EN-S2): where the
    // row's writer committed after a `READ COMMITTED` statement's view and
    // the claim was granted, they are recorded for a re-run that claims
    // first. A caller with no claim - a declared unit covers the row -
    // passes no `unit`, and the refusal stands.
    Status CheckWriteConflictBlocking(const WriteScope& scope, std::uint64_t cur,
                                      std::uint64_t tuple_key, std::uint64_t& blocker,
                                      const std::optional<txn::LockKey>& unit,
                                      txn::LockMode mode);

    // The refusal a borrow the table declined produces, in
    // `CheckWriteConflict`'s own shape - `txn/manager.cpp` calls that
    // message part of the wire contract rather than a diagnostic, so the
    // three sites that can now raise it must not each invent one. It names
    // the **holder** rather than the row's writer, because that is who the
    // client is waiting for and, for a range fence, the two are not the
    // same transaction.
    static Status HeldByHolder(std::uint64_t tuple_key, std::uint64_t holder);

    // **The borrow, and the refusal a unit somebody else holds produces.**
    // `nullopt` means the unit is this statement's to write. A `Status`
    // means it is not - and the holder has already been recorded where
    // `DispatchAsync` can park on it, so the caller has only to render it.
    //
    // **A refusal naming nobody is not one of these.** The cap comes back as
    // a `Status` (AO-S6c-c), so the bool means grant or conflict only - and
    // the `blocker` test stays, so a refusal is never read as transaction 0
    // holding a row.
    //
    // The message is rendered from the **unit**, because a fence is not a
    // row: a run that borrowed `[lo, hi)` and was refused must not tell the
    // client that `lo` is held, since the descendant that conflicted may be
    // any key in the window.
    //
    // `rerun` is `NoteBlockingWriter`'s question and is the caller's to
    // answer, because the unit asked for does not settle it: an `INSERT`
    // asks for a tuple and may be refused by a fence, and a declared range
    // may be refused by a tuple holder that wrote the row.
    //
    // **`before_wait`, when set, is asked once a refusal is in hand and
    // before it becomes a wait.** A non-OK answer is returned in the wait's
    // place and nothing of the refusal is kept: no blocker is recorded, so
    // the wake `BorrowChain` registered is dropped at the statement's end.
    // Asked for a narrower unit only - a refusal at the relation stays a
    // wait. A named-key insert borrows before it is admitted, and asks
    // through this whether the key can ever be placed - so a key that never
    // can is refused, not left waiting on a fence it could never write past
    // (AO-S6c-c's rule): a duplicate whose writer decided or a committed row
    // under an undecided writer (BD-R5). Asked only on a refusal, so a
    // granted borrow pays nothing for it.
    std::optional<Status> BorrowOrWait(const WriteScope& scope, const txn::LockKey& unit,
                                       RepeatableReadWait rerun,
                                       txn::LockMode mode = txn::LockMode::kExclusive,
                                       FunctionRef<Status()> before_wait = {});

    // **The unique keys one row writes** (BX), each with the index it
    // belongs to. Encoded under the row's span; checked with it released.
    using UniqueKeysOfRow =
        std::vector<std::pair<const catalog::TableAccess::IndexRef*, exec::UniqueKey>>;

    // The key units a row's unique checks took, given back when the row's
    // write ends - its entries appended, or nothing of it written (BX-Q2
    // (a)). Every unit is given back before the next row's check, so none
    // is held across two.
    class UniqueKeyHolds {
    public:
        UniqueKeyHolds(txn::LockTable* locks, txn::Transaction* txn) noexcept
            : locks_(locks), txn_(txn) {}
        UniqueKeyHolds(const UniqueKeyHolds&) = delete;
        UniqueKeyHolds& operator=(const UniqueKeyHolds&) = delete;
        ~UniqueKeyHolds() { Release(); }
        void Add(const txn::LockKey& unit) { units_.push_back(unit); }
        void Release();

    private:
        txn::LockTable* locks_;
        txn::Transaction* txn_;
        std::vector<txn::LockKey> units_;
    };

    // `ta`'s unique keys the write moves, from `values` as `MaintainIndexes`
    // takes them; empty for a relation with no unique index, and for a row
    // one of whose keys does not encode (the row's own encode refuses it).
    UniqueKeysOfRow UniqueKeysOf(const catalog::TableAccess& ta,
                                           std::span<const parser::AstValue> values,
                                           std::uint16_t first_col_pos,
                                           std::span<const parser::AstValue> previous);

    // BX-R1..R4: for each key, its unit `X` (a refusal is a wait, as any
    // refused borrow), then the latest-state check - held is the row's
    // refusal at the written value's byte, busy a wait on the holder's
    // decide. Holding no page: the check descends the clustered tree. `self`
    // is an UPDATE's own row. `nullopt` when every key is free, its unit in
    // `holds`.
    std::optional<Status> CheckUniqueKeys(const WriteScope& scope,
                                          const catalog::TableAccess& ta,
                                          const UniqueKeysOfRow& keys, std::uint64_t self,
                                          UniqueKeyHolds& holds);
    // One key of `CheckUniqueKeys`: its unit `X` into `holds`, then the
    // latest-state verdict, free or held; busy is the wait it answers.
    StatusOr<exec::UniqueVerdict> CheckUniqueKeyLatest(const WriteScope& scope,
                                                       const catalog::TableAccess& ta,
                                                       const catalog::TableAccess::IndexRef& ix,
                                                       const exec::UniqueKey& key,
                                                       std::uint64_t self, UniqueKeyHolds& holds);

    // **The unit a write declares before it walks** (AO-0 item 14, marked
    // by the operator on 2026-09-08), or `nullopt` for the per-row borrow.
    // A write whose predicate covers a key window borrows that window
    // **once** instead of one entry per row, which keeps a bulk write inside
    // `max_locks_per_txn`, a cap that refuses rather than truncates.
    //
    // **A declaration, never an escalation.** The unit is read off the
    // predicate at dispatch, before a row is touched, so it does not depend
    // on how many rows match; the mark of 2026-09-08 §1 item 4 forbids
    // *widening* accumulated tuple borrows into a coarse one. Choosing
    // coarsely up front is what AR2 §3 does for DDL, a mover's key interval
    // and an FK reverse check with no covering structure.
    //
    // **What it costs, both ways.** A coarse borrow blocks writers the
    // per-row borrow admitted: a `DELETE FROM t` with no `WHERE` holds the
    // relation against every other writer for the transaction's length. And
    // two coarse borrows must still meet - `WHERE id > 1` and `WHERE id
    // BETWEEN 2 AND 3` overlap at row 2 - or detection would be *weaker*
    // than per-row, a wrong answer rather than a cost;
    // `LockTable::ConflictingOverlap` makes them meet.
    //
    // **What it does not reach**: a predicate naming no tuple key window - `WHERE
    // name = 'x'` - stays per-row and is the one shape the cap can refuse.
    std::optional<txn::LockKey> DeclaredWriteBorrow(
        const catalog::TableAccess& access, const std::vector<parser::Condition>& where) const;

    // **The tuple key window an AND-list bounds** - the one recognizer of it (BH-R2),
    // `DeclaredWriteBorrow`'s and a write walk's bound (`BoundBy`). `[lo, hi)`
    // is folded from every conjunct that compares the tuple key with a
    // non-negative integer literal in one of six forms (`=`, `<`, `<=`, `>`,
    // `>=`, `BETWEEN`); `bounded` says at least one did. A conjunct that does
    // not fold is skipped, soundly: an AND-list only removes rows, so the
    // window is a superset of what is written.
    struct TupleKeyWindow {
        std::uint64_t lo = 0;
        std::uint64_t hi = 0;
        bool bounded = false;
    };

    // **The tuple keys a write's walk visits** (DU-S1): `[lo, hi)`, a
    // superset of the keys of every row the statement's WHERE can pass, so
    // a row outside it is one the walk would have visited and declined.
    // Read off the statement, never off a row: the window its conjuncts
    // fold to (`FoldTupleKeyWindow`, one-sided bounds included), the ids an
    // embedded primary key's conjuncts name (`exec::WriteEmbeddedWindowOf`)
    // and the bounds an `OR`'s branches share (`exec::DrawnKeyRangeOf`).
    // **It bounds what is read and declares nothing**: the unit a write
    // declares is `DeclaredWriteBorrow`'s, unchanged.
    struct WalkBound {
        std::uint64_t lo = 0;
        std::uint64_t hi = kIdSpaceEnd;
    };
    TupleKeyWindow FoldTupleKeyWindow(const catalog::TableAccess& access,
                          const std::vector<parser::Condition>& where) const;

    // **The DDL's relation `X`** (AO-S6e-b; AR2 §3's DDL row). Empty when
    // it was taken - and it is taken for the DDL transaction, so its decide
    // is what releases it. A conflict answers the refusal and, where there
    // is a reactor to park on, leaves `lock_wait_` set so `DispatchAsync`
    // waits for the holder to release and runs the statement again.
    //
    // `DROP TABLE`, the index DDL and an assertion's build take the relation
    // `X`; `CREATE TABLE` takes each referenced parent's `IS` through `mode`
    // (BF-Q11 (a)), so a parent's drop and a child's declaration exclude
    // each other.
    std::optional<Status> BorrowRelationForDdl(txn::Transaction* holder, catalog::Oid oid,
                                               bool poisons = true,
                                               txn::LockMode mode = txn::LockMode::kExclusive);

    // **The borrow a write takes, before the header it judges is
    // interpreted** (AO-S6a, on the operator's choice of 2026-09-08) - one
    // chain for every unit, the declared one before the walk and a tuple
    // per row where nothing was declared. The intention first - relation
    // `IX`/`IS`, then the unit - because a unit borrowed without it is
    // invisible to a relation-level ask; a refused intention takes nothing
    // under it. A relation unit has no intention above it.
    //
    // **Non-queueing**: takes the unit when free, else answers `false`
    // with `*blocker` set and, where the dispatcher may park, a wake
    // registered on the refusing unit (`TakeLockWait`). `blocker` is never
    // null: a refusal writes through it. The non-OK statuses are the cap's,
    // a refusal no wait gets past (AO-R10, AR2-R4), and the stale memo's
    // `TxnConflict`, which re-runs the statement.
    //
    // A dispatcher with no lock table, or a null transaction, borrows
    // nothing and answers granted.
    //
    // `mode` is the unit's: `U` for an `UPDATE`'s row or window (CP-S2b),
    // `X` for a `DELETE`'s and an `INSERT`'s, `S` for a foreign key's parent
    // row (D9(a), AY-S5). The intention asked above it follows - `IX` over
    // `U` and `X`, `IS` over `S`.
    StatusOr<bool> BorrowChain(const WriteScope& scope, const txn::LockKey& unit,
                               std::uint64_t* blocker,
                               txn::LockMode mode = txn::LockMode::kExclusive);

    // **The schema word moved under what the statement bound**: a
    // `TxnConflict` naming `during`, with a wait on a slot already flipped
    // where the dispatcher may park, so a statement that wrote nothing runs
    // again at once through a head that re-resolves.
    Status CatalogMoved(catalog::Oid relation, txn::LockMode intention, std::string_view during);

    // `max_locks_per_txn` reached: counted, logged, and its wire detail
    // recorded for the outcome. Answers `cap`.
    Status RefuseLockCap(const Status& cap);

    // **One wait per statement, and the registration of the one it drops
    // goes with it.** A statement can reach two asks that each want to
    // park: since AT-S5f the forward foreign-key check takes the parent
    // row's at the dispatch fork, and the relation's `IX` is asked after
    // it. `DispatchOutcome` carries one, so the second install replaces the
    // first - and a wake registration is the caller's to remove
    // (`lock_table.hpp`), with nothing else that will: an entry is erased
    // only when it has neither holder nor waiter, so one left behind keeps
    // its entry, its waiter and its per-release kick for the life of the
    // instance. `into` is the statement's relation wait (`lock_wait_`) or
    // its row wake (`blocking_wake_`, AX-S2b), on the same terms.
    void TakeLockWait(std::optional<DispatchOutcome::LockWait>& into,
                      DispatchOutcome::LockWait wait);

    // **A woken registration carried across its statement's re-run**
    // (`lock_wake = first`, TXN-AA-001-S2, Q2 (a)). A park that ended on a
    // flipped slot keeps the registration instead of dropping it
    // (`CarryWake`); the re-run's asks hand it to `TryAcquire`
    // (`PrimedWake`), which re-arms it in place when the re-run is refused
    // on that unit (`NoteCarriedWake` then lets it go to the wait that
    // took it); `SettleCarriedWake`, right after the one synchronous
    // `DispatchAndStage`, drops it otherwise - which passes the wake on.
    // Set and settled around that call alone, so no other statement of
    // this dispatcher sees it.
    bool CarryWake(const txn::LockKey& key, const std::shared_ptr<txn::LockWaitSlot>& slot);
    txn::LockWake* PrimedWake(txn::LockWake& wake);
    void NoteCarriedWake(const StatusOr<bool>& took, const txn::LockWake& wake);
    void SettleCarriedWake();


    // `{CREATE | DROP} NAMESPACE <name>` (AF-T3). One handler for both, as
    // the parser has one production - see `NamespaceStmt` (ast.hpp).
    DispatchOutcome HandleNamespace(std::string_view line, Session& session);
    // `CREATE VIEW` / `DROP VIEW` (instructions/v3.5.0/workorder-dp-view.md).
    DispatchOutcome HandleView(std::string_view line, Session& session);

    // Both take the session so a `CREATE TABLE` inside an explicit
    // transaction stamps its catalog rows with that transaction's id and
    // registers them for rollback (ddl-transactional.md DT3b).
    DispatchOutcome HandleCreateTable(std::string_view args, Session& session);
    DispatchOutcome HandleCreateTableSql(std::string_view line, Session& session);

    // The duplicate-name check's answer, for **both** CREATE TABLE forms:
    // `EXISTS oid=` when a relation of `name` is on the page in
    // `namespace_oid` (a name is unique within its namespace, namespace.md
    // NS6), nullopt when the name is free there. Unfiltered, deliberately
    // (`ddl-transactional.md`'s duplicate check), and **not the answer that
    // binds**: `Catalog::CreateTable` asks again under `sys.objects`' held
    // root page (AT-S17), and a create that loses the name there comes back
    // through this so it answers as if it had arrived second.
    std::optional<DispatchOutcome> ExistingRelationReply(catalog::Oid namespace_oid,
                                                         std::string_view name);

    // The DDL half of a transaction: the id a catalog row should carry,
    // and where to put the rows it wrote so `ROLLBACK` can retire them.
    // Answers `kBootstrapXid` and a null sink outside an explicit
    // transaction, which is every pre-DT3b caller.
    struct DdlScope {
        std::uint64_t trx_id = catalog::kBootstrapXid;
        std::vector<catalog::CatalogRowRef> written;
        txn::Transaction* txn = nullptr;
        std::vector<catalog::CatalogRowRef>* sink() {
            return txn != nullptr ? &written : nullptr;
        }
    };
    // RV3-3: the scope-based sibling every DDL handler now uses. The
    // transaction comes from the WriteScope - explicit or the implicit
    // one BeginWrite opened (D2: autocommit DDL is a real transaction) -
    // and installing the catalog's undo hook happens here, so a handler
    // cannot write catalog rows a crash loser could not roll back. The
    // hook is uninstalled by FinishDdlStatement, every exit - and by
    // `InDdlStatement` before an index build it hands on first yields.
    DdlScope DdlScopeFor(WriteScope& scope);
    // `DdlScopeFor`'s hook alone, for `txn`: an index build's tail
    // installs it again, since its head's was uninstalled before the first
    // yield - the hook is the dispatcher's, and another session's statement
    // runs on this core while the build is away.
    void InstallDdlUndoHook(txn::Transaction* txn);
    // The one shape a DDL route may have: BeginWrite, the body, then
    // FinishDdlStatement on every exit - structural, so no route can
    // install the undo hook and leave it armed (review S4).
    template <typename Fn>
    DispatchOutcome InDdlStatement(
        Session& session, Fn&& body,
        std::optional<txn::IsolationLevel> isolation = std::nullopt);
    // The tail every DDL route runs: uninstalls the undo hook, resolves
    // the write scope (commit/abort for an owned one), and for an owned
    // scope runs the DDL-resolution seam - cache invalidation and the §5d
    // purge - that explicit COMMIT/ROLLBACK reaches through EndDdlScope.
    void FinishDdlStatement(Session& session, WriteScope& scope, DispatchOutcome& out);
    // D1/D2's promise for the transactionless DDL statements (pattern,
    // assertion, cabin, ALTER): their records sync before the
    // acknowledgement - they have no commit record for the durability
    // class to ride on. Every route that writes without a WriteScope owes
    // this call on its success path; the .cpp says why D2 syncs rather
    // than batching.
    Status AwaitDdlDurability();
    // EndDdlScope's core, keyed by id: the session-based wrapper serves
    // explicit COMMIT/ROLLBACK, this serves an implicit DDL transaction
    // whose resolution EndWrite performed.
    //
    // `committed_lsn` is the commit's LSN on a commit arm and `kNoLsn` on
    // every other: a drop the transaction made is queued for reclamation
    // only on the first (BF-R9), and forgotten on either.
    void EndDdlScopeById(std::uint64_t txn_id, wal::Lsn committed_lsn = wal::kNoLsn);
    // The spilled values a write of `scope`'s transaction left with no live
    // version, owed at its commit. `[quiet-wrong]` Called only once the write
    // can no longer be taken back (VHEAP-AA-001 OW2).
    void OweSpills(const WriteScope& scope, catalog::Oid rel_oid,
                   std::span<const exec::SpillRef> spills);
    // `[quiet-wrong]` What a step that releases into `rel_oid`'s var-heap, or
    // sets a page of it back, asks first (VHEAP-AA-001 RL2): the relation's
    // `IX` for `holder`, without waiting - no drop holds its `X` then - and the
    // memo made current under it, so an oid that is found still owns every page
    // of its chain. False where the `IX` is refused; `NotFound` for an oid no
    // relation has any more.
    StatusOr<bool> HoldLiveRelation(std::uint64_t holder, std::uint64_t rel_oid,
                                    txn::LockHoldings& holdings);
    // One step over the var-heap slots and pages releases left
    // (`storage/varheap_reuse.hpp`): the slots whose stamp is past offered and
    // the next batch closed and stamped. Then the pages a release emptied: each relation's
    // awaiting pages set back and listed once their stamp is past, then its
    // noted ones looked at and stamped. At most `budget` pages, ended at the
    // first done at `until` or after. The first failure is the answer; the
    // page it is about is lost and the others go on.
    Status StepPageReuse(std::uint32_t budget, sched::MonoTimeNs until);
    // BY-R2: records what an index DDL may orphan, settled at its decide.
    void NoteOwedIndex(const WriteScope& scope, catalog::Oid rel_oid, catalog::Oid index_oid,
                       bool created);
    // An index DDL's `sys.indexes` delete-mark, and any DDL's written
    // catalog row, handed to the transaction so a rollback undoes them;
    // each a no-op when nothing was written or the scope has no transaction.
    void NoteIndexRowDropped(DdlScope& ddl, const catalog::CatalogRowChange& change);
    void NoteRowWritten(DdlScope& ddl, const catalog::CatalogRowRef& row);

    // The view a statement resolves relation names under
    // (workplan-ddl-transactional.md DT3c), or `nullopt` for "see
    // everything" - which is the *fast* path and the common one.
    //
    // **A view is minted only while some transaction holds uncommitted
    // DDL.** With none in flight every catalog row is either a bootstrap
    // row or a committed one, so an unfiltered read is correct for every
    // reader - and a filtered read would cost a catalog page scan per
    // statement, because a filtered lookup deliberately bypasses the
    // shared cache (DT3). That is ddl-transactional.md §6's cache
    // decision, taken: pay for isolation only where isolation is at
    // stake. **Or while one was open when the statement head read the
    // count**, before it revalidated: one that closed since may have left
    // an entry the head did not drop.
    std::optional<txn::ReadView> ViewFor(Session& session);
    // `ViewFor`'s minting half, whatever the count says.
    txn::ReadView MintResolveView(Session& session);

    // **Every name resolution goes through this** (`ddl-transactional.md`
    // §4): `resolve(view)` runs under `ViewFor`'s answer, and once more under
    // a minted view when the fast path was taken and a DDL opened anywhere
    // meanwhile (`InstanceVisibility::DdlGeneration` moved) - the unfiltered
    // read may then have found the row that DDL wrote. A DDL moves the
    // generation before its first catalog write, so a lookup that saw the
    // row sees the move. With no session there is no view to resolve under.
    //
    // `borrow`, where the resolve declares into one: what the first resolve
    // asked of it and the second does not bind again is given back (EZ-S1,
    // KG-071; `ReadBorrow::BeginRedo`). `Borrow` is `ReadBorrow` or
    // `NoBorrow`, a template parameter so this header needs no definition of
    // the first.
    template <typename Borrow, typename Fn>
    auto ResolveNames(Session* session, Borrow* borrow, Fn&& resolve) {
        if (session == nullptr) return resolve(nullptr);
        const std::uint64_t generation =
            txn_ != nullptr ? txn_->visibility().DdlGeneration() : 0;
        std::optional<txn::ReadView> view = ViewFor(*session);
        if (after_view_for_test_) after_view_for_test_();
        // What the first resolve declares is forgotten if it is made again
        // (DI): the statement's binding is the resolution that answered.
        const stats::StatementBinding::Mark bound = statement_binding_.mark();
        const std::size_t asked = borrow != nullptr ? borrow->mark() : 0;
        auto answer = resolve(view.has_value() ? &*view : nullptr);
        if (!view.has_value() && txn_ != nullptr &&
            txn_->visibility().DdlGeneration() != generation) {
            view = MintResolveView(*session);
            statement_binding_.Rewind(bound);
            if (borrow != nullptr) borrow->BeginRedo(asked);
            answer = resolve(&*view);
            if (borrow != nullptr) borrow->EndRedo();
        }
        return answer;
    }
    // A resolve that declares into no borrow.
    struct NoBorrow {
        std::size_t mark() const noexcept { return 0; }
        void BeginRedo(std::size_t) noexcept {}
        void EndRedo() noexcept {}
    };
    template <typename Fn>
    auto ResolveNames(Session* session, Fn&& resolve) {
        return ResolveNames(session, static_cast<NoBorrow*>(nullptr), std::forward<Fn>(resolve));
    }
    template <typename Fn>
    auto ResolveNames(Session& session, Fn&& resolve) {
        return ResolveNames(&session, std::forward<Fn>(resolve));
    }
    template <typename Borrow, typename Fn>
    auto ResolveNames(Session& session, Borrow* borrow, Fn&& resolve) {
        return ResolveNames(&session, borrow, std::forward<Fn>(resolve));
    }

    // **The statement boundary, taken exactly once per statement.**
    // Under READ COMMITTED a transaction re-mints its view at each
    // statement (`txn.md` §1); every route - `DESCRIBE`, `SHOW TABLES`,
    // `ALTER`, `DROP TABLE`, the FK parent lookup included - resolves under
    // it (DT3c). Latched, reset per statement, so two resolutions in one
    // statement never see different views.
    Status EnsureStatementBoundary(Session& session);
    bool statement_boundary_taken_ = false;

    // CS-Q8 (a): this core's `READ ONLY` transactions begun, and the write
    // statements refused inside one - written and read (`sys.meta`) by this
    // core's dispatcher only, like `catalog_marks_purged_`.
    std::uint64_t read_only_begins_ = 0;
    std::uint64_t read_only_write_refusals_ = 0;

    // Registers everything `written` holds on the transaction's trail.
    // Called **even when the DDL failed**: rows written before the failure
    // are on the page either way, and a rollback that skipped them would
    // leave the half-built relation this feature exists to prevent.
    // The rollback trail for a DDL route that changes rows rather than
    // inserting them (`DROP TABLE`, `DROP NAMESPACE`). No-op outside an
    // explicit transaction.
    void NoteCatalogRowChanges(DdlScope& scope,
                               const std::vector<catalog::CatalogRowChange>& changed);

    void NoteDdlRows(DdlScope& scope);

    // This core's transactions that opened a DDL scope and have not been
    // decided. Each is counted once in the instance's open-DDL count
    // (`OpenDdl`), which is what `ViewFor` asks. Entries are removed when the
    // transaction resolves, by `EndDdlScope`.
    std::vector<std::uint64_t> ddl_txns_;
    void EndDdlScope(const Session& session, wal::Lsn committed_lsn = wal::kNoLsn);

public:
    // **The delete-mark purge's trigger** (BP-H11, ddl-transactional.md
    // §5d): core 0's 50 ms `system` tick. A sweep write-fetches every
    // catalog page even when it retires nothing, so it runs only while a
    // mark is pending and only when the pending count or the settlement
    // (`TransactionManager::SettlementNow`) moved since the last sweep. Core
    // 0 only, a placement. A failed sweep is logged; its marks stay exactly
    // as reachable as before.
    void SweepSettledDeleteMarks();

private:
    // Delete-marked catalog rows retired since mount by the horizon-gated
    // purge (ddl-transactional.md §5d), and the sweeps that ran. SHOW META
    // prints both; `catalog_marks_finalized` beside them counts the
    // previous mount's leftovers - these are this mount's own.
    std::uint64_t catalog_marks_purged_ = 0;
    std::uint64_t catalog_purge_sweeps_ = 0;
    // What the last sweep saw: a sweep runs again only when the settlement
    // or the pending count differs (`SweepSettledDeleteMarks`).
    struct PurgeSeen {
        txn::TransactionManager::Settlement settlement;
        std::uint64_t marks;
        bool operator==(const PurgeSeen&) const = default;
    };
    std::optional<PurgeSeen> purge_seen_;
    // Records that this transaction now holds uncommitted catalog rows, so
    // the schema word moves at its decide. Its DDL scope opened it already
    // (`DdlScopeFor`, `OpenDdl`).
    void MarkHoldsDdl(txn::Transaction& txn);
    // Adds the transaction to `ddl_txns_` and, the first time, to the
    // instance's open-DDL count, which is what turns on every core's
    // `ViewFor` filtering. `EndDdlScopeById` closes both.
    void OpenDdl(std::uint64_t txn_id);

    // `CREATE CABIN` / `DROP CABIN` (docs/spec/cabin.md §10). One handler
    // for both: they share a parse and a reply shape, and differ only in
    // which catalog call they reach. Takes the whole statement line rather
    // than a suffix, because the parser is what resolves the two
    // identifiers.
    DispatchOutcome HandleCabin(std::string_view line, Session& session);
    // Both statements' catalog half and reply, under whatever hold
    // `HandleCabin` took.
    DispatchOutcome RunCabinDdl(const parser::CabinStmt& stmt, const Session& session);

    // `ALTER TABLE ... RENAME TO | RENAME COLUMN` (docs/spec/alter.md,
    // workplan ALT03). One handler for both forms, for HandleCabin's
    // reason; the AL4 assertion RESTRICT and the AL7 system-relation
    // refusal live here, before the catalog write.
    DispatchOutcome HandleAlter(std::string_view line, Session& session);
    // `ALTER TABLE ... DROP COLUMN` (BW-R6..R8): under the relation `X`, in
    // the statement's DDL transaction.
    DispatchOutcome HandleDropColumn(const parser::AlterStmt& stmt, Session& session);
    // `ALTER TABLE ... ADD COLUMN` (BW-R4, BW-R5, BW-R7): a nullable column
    // in the lowest free slot, under the relation `X`, in the statement's
    // DDL transaction.
    DispatchOutcome HandleAddColumn(const parser::AlterStmt& stmt, Session& session);
    // `ALTER TABLE ... ALTER COLUMN ... TYPE` (AL12): a decimal's precision
    // raised, in the catalog alone, under `DROP COLUMN`'s `X` and transaction,
    // or a conversion through a slot (`ConvertColumnType`).
    DispatchOutcome HandleAlterColumnType(const parser::AlterStmt& stmt, Session& session);
    // The conversion's head: the relation `X` for a holder of its own, the
    // refusals, and the run handed on (`ConvertColumnRun`). Autocommit only.
    DispatchOutcome ConvertColumnType(const parser::AlterStmt& stmt, Session& session,
                                      catalog::Oid oid, const catalog::SysColumnRow& to);
    enum class TypeChange : std::uint8_t {
        kCatalogOnly,  // every stored byte already means the right thing
        kConverted,    // every row's value by `CAST`, into a column slot
    };
    // How `from` becomes `to`, or why it does not, at the type's byte. What
    // names the column is not asked here.
    StatusOr<TypeChange> JudgeTypeChange(const parser::AlterStmt& stmt, catalog::Oid oid,
                                         const catalog::SysColumnRow& from,
                                         const catalog::SysColumnRow& to);
    static Status TypeChangeMoved(const parser::AlterStmt& stmt);
    // A dependant's answer as the statement's refusal, at the column's byte.
    static Status TypeChangeRestricted(const parser::AlterStmt& stmt,
                                       const StatusOr<std::optional<std::string>>& restricted);
    // `int64`, `decimal(10,2)`: the type a column row declares.
    std::string TypeTextOf(const catalog::SysColumnRow& row);
    // The position a column is about to become live at, freed of what names it:
    // a column Cabin there names no column and is dropped, its id answered;
    // anything else refuses.
    StatusOr<std::vector<std::uint64_t>> FreePosition(catalog::Oid oid, std::uint16_t pos);
    // A copy of the live column `stmt.old_column` names, asked under the
    // relation `X`; `NotFound` at its byte.
    StatusOr<catalog::SysColumnRow> AlterTargetColumn(const parser::AlterStmt& stmt,
                                                      catalog::Oid oid);
    // Every ALTER form's head: the relation resolved under the session's
    // view and its qualifier, a system relation refused (AL7).
    StatusOr<catalog::Oid> ResolveAlterTarget(const parser::AlterStmt& stmt, Session& session);
    // The two column forms' head: `ResolveAlterTarget`, then the relation `X`
    // taken for `scope`'s transaction (BW-R7).
    StatusOr<catalog::Oid> AlterColumnRelation(const parser::AlterStmt& stmt, Session& session,
                                               WriteScope& scope);
    // A parsed column definition as its `sys.columns` row at `pos`, or the
    // refusal (CREATE TABLE's and ADD COLUMN's one resolver).
    std::optional<DispatchOutcome> ColumnRowOf(const parser::ColumnDef& col, std::uint32_t pos,
                                               catalog::SysColumnRow& row);
    // BW-R8: the first object that depends on column `pos` of `oid`, named,
    // or nullopt. Asked under the relation `X`.
    StatusOr<std::optional<std::string>> DropColumnRestriction(catalog::Oid oid,
                                                               std::uint16_t pos);
    // What names `pos` of `oid` by position - an index key or covered
    // column, a foreign key's child column, a Transition, a column Cabin, an
    // expression Cabin's key: `DropColumnRestriction` less its assertion arm,
    // which resolves names and so cannot name a position. Asked by every
    // ADD COLUMN of the position it takes (CD-S4).
    StatusOr<std::optional<std::string>> PositionDependant(catalog::Oid oid, std::uint16_t pos);

    // A view's columns, named as the view names them and typed as its body
    // returns them now - through the query layer's describe, which reads
    // every body (DESCRIBE, `sys.columns`).
    StatusOr<std::vector<exec::LayerColumn>> DescribeView(const catalog::ViewDef& def,
                                                          Session& session);
    // A query-layer body's columns, compiled and not run, its unqualified
    // names in `namespace_oid` (DP-Q21): what `CREATE VIEW` and `DescribeView`
    // ask. Every relation it describes is appended to `described` when given;
    // `parsed` is the body's parse when the caller holds one.
    StatusOr<std::vector<exec::LayerColumn>> DescribeBody(
        std::string_view text, catalog::Oid namespace_oid, Session& session,
        std::vector<catalog::Oid>* described = nullptr, const parser::Query* parsed = nullptr);
    // The query layer's caps, as every statement of this dispatcher has them.
    exec::LayerLimits LayerLimitsNow() const;
    // How many views deep `reads` goes: 0 for relations alone, else one more
    // than the deepest view among them (DP-Q8).
    // `depths` memoises each oid walked (0 for a relation), so a chain's
    // shared views are read once.
    StatusOr<std::uint32_t> ViewDepthOver(const std::vector<catalog::ViewDef::Dependency>& reads,
                                          std::map<catalog::Oid, std::uint32_t>& depths);
    // **A view a change to relation `oid` would break** (DP-Q16), named for
    // the refusal, or nullopt: with `column`, one naming that schema
    // position; with `new_name`, one whose text names it (an added or renamed
    // column could re-point the body's bare name); with neither, any view
    // reading the relation (a drop, a rename of the relation).
    StatusOr<std::optional<std::string>> ViewDependant(catalog::Oid oid,
                                                       std::optional<std::uint16_t> column,
                                                       std::string_view new_name);
    // Drops every column Cabin of `oid` on one of `positions` - each a
    // position no live column holds, so no statement can name it to drop it
    // (CD-S0 P5) - transactionless and durable, and returns their ids. The
    // clean's sweep of its dropped columns and an ADD's of the position it
    // takes (CD-S3, CD-S4).
    StatusOr<std::vector<std::uint64_t>> SweepColumnCabins(
        catalog::Oid oid, std::span<const std::uint16_t> positions);

    // `DROP TABLE <name>` (docs/spec/drop-table.md, workplan DT03). The
    // DT3 RESTRICT gate lives here - a referencing foreign key and an
    // assertion each refuse naming the blocker - before the catalog's
    // tombstone-and-retire; the in-memory Cabin sets are forgotten after.
    DispatchOutcome HandleDropTable(std::string_view line, Session& session);


    // Emits one INDEX_INSERT per index mutation, or one BTREE_SPLIT of the
    // pages a split restructured, with the anchor when it grew a root.
    // Called **before** the HEAP_INSERT or HEAP_OVERWRITE the entries point
    // at (docs/spec/index.md §12.1): a dangling entry is dropped by
    // verification, a row with no entry is lost.
    Status LogIndexWrites(const std::vector<exec::IndexWrite>& writes, std::uint64_t txn_id);
    Status LogIndexWrite(const exec::IndexWrite& write, std::uint64_t txn_id);

    // What `MaintainIndexes` hands each write to (AT-S21). With a manager
    // owning the transaction the write is logged there and then, under the
    // index tree's hold, with the transaction's id; without one - the
    // own-transaction configuration, whose `TXN_BEGIN` `LogInsert` writes -
    // it is collected into `pending` for `LogInsert`, as before. Null with
    // no log.
    exec::IndexWriteLog IndexWriteLogFor(const WriteScope& scope,
                                         std::vector<exec::IndexWrite>& pending);

    // `VarHeapSink::on_append` for a row `tuple_key` of `rel_oid` (AT-S21's
    // review): with a manager owning the transaction, the spill's undo record
    // (`NoteVarHeapAppend`) and then its records (`exec::LogSpill`), under the
    // var-heap page's hold. Null without a manager, whose spills are
    // collected and logged by `LogInsert`.
    std::function<Status(const exec::AppendedSpill&)> SpillLogFor(const WriteScope& scope,
                                                                  std::uint32_t rel_oid,
                                                                  std::uint64_t tuple_key);

    // `CREATE INDEX` / `DROP INDEX` (docs/spec/index.md §10). One handler
    // for both, for HandleCabin's reason. Both take the relation `X` before
    // their first catalog write and build where the session is (AT-S5e).
    DispatchOutcome HandleIndex(std::string_view line, Session& session);

    // `CREATE ASSERTION` / `DROP ASSERTION` (docs/spec/assertion.md §3,
    // workplan AST03). One handler for both, for HandleCabin's reason.
    //
    // Validates the declaration against the catalog (§3.1), builds the
    // Bound Cabin (AST06), publishes the row and adopts the live directory
    // into the instance's registry, which is what makes the reply's
    // `enforcing=1` true rather than a claim about a row.
    //
    // **Built where the session is** (AT-S5d): the registry is one and
    // every core writes. Non-transactional DDL (`ddl-transactional.md` §5): the
    // session is read only to tell its own transaction's `IX` from another
    // writer's when the build's relation `X` is refused (AT-S5e).
    DispatchOutcome HandleAssertion(std::string_view line, Session& session);

    // `CREATE TRANSITION` / `DROP TRANSITION` (BV-S2,
    // `instructions/v3.2.0/workorder-bv-transition-constraints.md`): under
    // the relation `X` of a transaction of the statement's own, as
    // `CREATE ASSERTION`'s build is (BV-R4), and committed at the statement
    // like it - never with the session's transaction. `SHOW TRANSITIONS` is
    // `SELECT * FROM sys.transitions` (BO's SV1).
    DispatchOutcome HandleTransition(std::string_view line, Session& session);

    // **The relation `X` a declaration's build holds** (AT-S5e, AT-0 item
    // 13), shared by `HandleAssertion` and `HandleTransition` - and by
    // `HandleAlter`'s two renames (`alter.md` AL4a): a
    // transaction of the statement's own that writes nothing and is rolled
    // back when the lock goes out of scope, so a refused build poisons
    // nothing (a cancelled one fails an open transaction, as any cancelled
    // statement does) - a transaction rather than a minted id because a
    // waiter names its holder. No manager or lock table: no lock, which is the pre-MVCC
    // engine every socket-free test runs on. Returns the refusal, if any.
    struct DdlBuildLock {
        txn::TransactionManager* manager = nullptr;
        txn::Transaction* txn = nullptr;
        // The build's report to its waiters' fault net, registered before
        // the ask, so no waiter parks on this holder before it. A member,
        // so it is withdrawn after the destructor's release: a waiter never
        // finds the holder silent while it still holds.
        std::optional<txn::HolderProgress::Scope> progress;
        DdlBuildLock() = default;
        DdlBuildLock(const DdlBuildLock&) = delete;
        DdlBuildLock& operator=(const DdlBuildLock&) = delete;
        ~DdlBuildLock();
        // The release, then the registration withdrawn; idempotent. A build
        // handed on ends it in its tail (A1 stage 2), the rest at their
        // scope's end.
        void End();
    };
    // Latest settled state, the view a declaration's build and its name
    // resolve under: `MintCheckView` with no writer, or everything with no
    // manager (the pre-MVCC engine every socket-free test runs on).
    txn::ReadView SettledView() const;
    std::optional<Status> TakeDdlBuildLock(Session& session, catalog::Oid relation,
                                           std::string_view relation_name, std::string_view verb,
                                           DdlBuildLock& out);
    DispatchOutcome HandleSetCabinOptimizer(std::string_view rest);
    DispatchOutcome HandleSetJoinOrder(std::string_view line, std::string_view rest);
    DispatchOutcome HandleSetStatisticsUpdate(std::string_view line, std::string_view rest);
    DispatchOutcome HandleSetMaxConnections(std::string_view line, std::string_view rest);
    DispatchOutcome HandleDropPlan(std::string_view line, Session& session);
    // `DROP PLANS OF <user>` (FR-S3): an administrator's lapse of every plan
    // a holder owns, in one statement.
    DispatchOutcome HandleDropPlansOf(std::string_view line, Session& session);
    // **FR-R6: what a holder did is readable.** `out`, after recording the
    // lever statement `line` of a session below admin in the instance's
    // lever log and the server's log at Info. An administrator's statement
    // is returned as it came: one rank comparison, on plan statements only.
    DispatchOutcome LeverRecorded(DispatchOutcome out, std::string_view lever,
                                  std::string_view line, const Session& session);
    // **FR-R5's rate**: one plan DDL statement charged to a session below
    // admin's user where the statement begins, `ResourceExhausted` past
    // `plan_holder_ddl_per_minute`. An administrator is charged nothing.
    Status ChargeHolderPlanDdl(const Session& session);
    // `CREATE EXTENSION <name>` and `DROP EXTENSION <name>` (FP-S2,
    // `docs/spec/extension.md`): admin, autocommit only.
    DispatchOutcome HandleExtension(std::string_view line, Session& session, bool create);
    // **Templated transactions** (FQ-S1, `docs/spec/template.md`).
    // `CREATE TEMPLATE <name> (<parameters>) AS <statement>; ... END` and
    // `DROP TEMPLATE <name>`: admin, autocommit only, a `sys.templates` row.
    DispatchOutcome HandleTemplate(std::string_view line, Session& session, bool create);
    // `CALL <name>(<literals>)`: one statement that begins a transaction,
    // runs the body's statements with the arguments in their holes, and
    // commits; nothing is kept compiled (FQ-S1). **Re-entrant on the
    // session**: a body statement that parks, pauses or is to be run again
    // answers as it would inside a client's explicit transaction, the
    // dispatcher dispatches the `CALL` again, and the call goes on from that
    // statement (`Session::TemplateCallRun`).
    DispatchOutcome HandleCall(std::string_view line, Session& session);
    // **No transaction outlives a call** (FQ-R1): where a statement ends
    // with a call still in flight on its session - a body statement's
    // refusal that nothing ran again - the call's transaction is rolled back
    // and the refusal names the template, the statement's ordinal and its
    // byte in the stored source (FQ-R8). Called at `Dispatch`'s and
    // `DispatchAsync`'s one exit, after every wait and re-run.
    void EndUnfinishedCall(Session* session, DispatchOutcome* out);
    // The template that holds relation or view `oid`, for the RESTRICT of
    // its `DROP` and `RENAME` and of its columns' (CN-11 O9), named for the
    // refusal, or nullopt; `exec::TemplateNaming`'s rule.
    StatusOr<std::optional<std::string>> TemplateDependant(catalog::Oid oid);
    // **A body statement bound and compiled, nothing run** (GB-S1,
    // `template.md` §2): `bound` is the statement with a literal of each
    // parameter's declared type in its holes. Every relation and view it
    // binds is declared to `borrow`. True where the statement was compiled
    // whole; false where part of it is left to the call (a `SELECT` the
    // native grammar or compile hands the query layer, an `INSERT ...
    // SELECT`'s read, a write holding a subquery, a write naming a view), so
    // the oids declared may not be all it reads. A refusal is the
    // statement's own, its byte in `bound` - the statement under `placeholders`,
    // one per name bound so far.
    //
    // **And what carriage needs proved** (GB-S2, `template.md` §4a): a
    // statement that binds carried names is compiled whole or refused -
    // never left to the call - its source is a row the call holds (GB-R1),
    // its `WHERE` or its `VALUES` names one row (GB-R2), each bound column
    // is NOT NULL and of a class a hole takes, and the columns' types are
    // appended to `carried_types`, one per name it binds; a `CHECK` is typed
    // over the parameters' declared types and the carried names' so far and
    // reads no row (GB-R3).
    //
    // **The statement's plan** (GB-S3, `template.md` §4b): its own `PLAN`
    // clause is checked as its run checks it - a write's by
    // `StatementWritePlan`, a `SELECT`'s by the compile - and `note` takes
    // what the statement's compile says besides.
    struct TemplateCompileNote {
        // In: ask the sources for the statement's plan. Read only for a
        // statement that takes a clause and has none in force.
        bool derive = false;
        // Out: the clause the sources give now, or empty - a write found by
        // one tuple key, a key list or a unique key named whole pins that
        // arm's class; a native `SELECT` is searched under the statistics of
        // this moment (no memo, captured order or administrator's plan
        // between the search and its answer, nothing captured) and its chain
        // written out (`PlanClauseOf`). Every other statement's arm is
        // chosen at the call.
        std::string plan;
        // Out: the unique index a carrying statement's one row is proved by
        // (GB-R2), where it is not the tuple key.
        std::string proof_index;
    };
    StatusOr<bool> CompileTemplateStatement(const std::string& bound,
                                            const exec::TemplateDef& def,
                                            const exec::TemplateStatement& statement,
                                            std::span<const exec::TemplateArgument> placeholders,
                                            Session& session, ReadBorrow& borrow,
                                            std::vector<exec::SetType>& carried_types,
                                            TemplateCompileNote* note = nullptr);
    // **A body bound and compiled whole, nothing run** (GB-S1's proof, one
    // code for `CREATE TEMPLATE` and `ALTER TEMPLATE ... REPLAN`): every
    // statement of `def` through `CompileTemplateStatement`, in order, a
    // carried name typed by the statement that binds it. `binding` takes the
    // relations and views the compiles declared and the count of statements
    // left to the call; `notes` is one per statement. With `hold`, every
    // bound relation's `IS` is taken into it before the compiles' borrow is
    // given back (KG-485) and a relation gone since is refused.
    //
    // A refusal is the statement's own, of the text its compile read:
    // `refusal` says which statement and which text
    // (`exec::TemplateRefusalMessage`'s arguments), or that the byte named
    // is the stored source's already.
    struct TemplateBodyRefusal {
        static constexpr std::size_t kNoStatement = static_cast<std::size_t>(-1);
        std::size_t statement = kNoStatement;
        bool in_source = false;
        std::vector<exec::TemplateArgument> in_text;
    };
    Status CompileTemplateBody(const exec::TemplateDef& def, Session& session,
                               std::span<TemplateCompileNote> notes,
                               exec::TemplateBinding* binding, std::optional<ReadBorrow>* hold,
                               TemplateBodyRefusal* refusal);
    // **A body's plans fixed** (GB-S3, the order's §3.3 step 4). `source` is
    // the body as stored, no plan applied; `plans` the stored plans carried
    // as they are; `derive[i]` asks statement i's plan of the sources, set
    // by `by`. The body is compiled under `plans` to derive, then compiled
    // again under every clause in force - the proof that what is stored is
    // what a call can run. **A derived clause its statement does not compile
    // under is not stored** and the proof is run again without it; a refusal
    // under a carried clause, or under none, is the caller's refusal, through
    // `refuse` (the statement's index, the statement as compiled, the text
    // its bytes are of). The binding answered holds the plans and the
    // indexes held in place; its `revision` is the caller's to set.
    using TemplateRefusalMap = std::function<Status(
        const Status&, std::size_t, const exec::TemplateStatement&,
        std::span<const exec::TemplateArgument>)>;
    StatusOr<exec::TemplateBinding> PlanTemplateBody(const exec::TemplateDef& source,
                                                    std::vector<exec::TemplatePlan> plans,
                                                    const std::vector<bool>& derive,
                                                    std::string_view by, Session& session,
                                                    std::optional<ReadBorrow>& hold,
                                                    const TemplateRefusalMap& refuse);
    // A template's row as the body a call runs: refused where the row does
    // not read (`Corruption`) or a relation or view it was bound to is gone
    // (`Unsupported`, `invalid`: GB-S1), else its source parsed with every
    // stored plan standing in its statement (GB-S3). `at_name` is the
    // refusing statement's byte suffix.
    StatusOr<exec::TemplateDef> TemplateBodyOf(const exec::TemplateRow& row,
                                              const std::string& at_name);
    // `ALTER TEMPLATE <name> REPLAN [STATEMENT <n>] [PLAN [STRICT] (...)]`
    // (GB-S3, GB-R7): sets one statement's plan or derives plans again, the
    // body's source untouched; admin, autocommit only, from the template's
    // namespace. The row is replaced under a revision one higher and the
    // schema word moved, so no kept definition of the name is served again.
    DispatchOutcome HandleAlterTemplate(std::string_view line, Session& session);
    // The first of `oids` that is neither a relation nor a view of the
    // catalog as it stands, or nullopt.
    std::optional<catalog::Oid> FirstGoneRelation(std::span<const catalog::Oid> oids);
    // `LOCK ADVISORY` (`txn.md` §5a): a key an application names, held by the
    // session's transaction to its decide.
    DispatchOutcome HandleAdvisoryLock(std::string_view line, Session& session);

    // **`WARM <relation> WHERE <keys>`** (IO-AE-001; `docs/spec/page.md`
    // §12.3). The statement parses, binds and answers; `RunWarm` is the task
    // it leaves on this core, which descends to each key's leaf a pass at a
    // time and hands every page the pool does not hold to the disk queue.
    // Between two passes the task holds nothing: no pin, no lock, no epoch.
    //
    // `[provisional]` numbers, every one.
    static constexpr std::size_t kWarmKeysAStatement = WarmRate::kBurst;
    // A core's live warms: half the polls of a scheduler round, so other
    // `maintenance` work is met every round however fast warms are sent.
    static constexpr std::size_t kWarmsACore = 32;
    static constexpr std::uint32_t kWarmPasses = 8;
    static constexpr std::uint64_t kWarmDeadlineNs = 1'000'000'000;
    static constexpr std::uint64_t kWarmBackOffNs = 200'000;  // the queue had no room
    // One hold's bound: the keys it descends for, and its time.
    static constexpr std::size_t kWarmKeysAStep = 64;
    static constexpr std::uint64_t kWarmStepNs = 2'000'000;
    struct WarmRun {
        struct Key {
            std::uint64_t id = 0;
            PageId awaited = kInvalidPageId;  // its first page the pool did not hold
            bool read = false;                // a page of it was asked of the queue
            bool finished = false;
        };
        struct Asked {
            PageId page = kInvalidPageId;
            sched::DiskQueue::Ticket ticket;
        };
        catalog::Oid relation = 0;
        std::uint64_t deadline_ns = 0;
        std::vector<Key> keys;     // the unfinished ones, between passes
        std::vector<Asked> asked;  // this pass's reads, a page once
        std::size_t next = 0;      // the pass's place in `keys`

        bool all_read() const noexcept;
    };
    DispatchOutcome HandleWarm(std::string_view line, Session& session);
    sched::Coro RunWarm(WarmRun run);
    // One hold of a pass, from `run.next`. A reason ends the warm with it.
    std::optional<WarmDrop> StepWarm(WarmRun& run);
    std::optional<WarmDrop> StepWarmPages(WarmRun& run);
    // **The statistics statements** (CY-S1b, CY-S4; `plan-stats.md` §9):
    // `GATHER`, `LOCK`, `UNLOCK`, `PUBLISH`, `DISCARD PENDING`, `RESTORE`,
    // `EXPORT`, `IMPORT` and `DELETE STATISTICS ON <relation> ...`.
    // Admin-classed, autocommit only.
    DispatchOutcome HandleStatistics(std::string_view line, Session& session);
    // Its `(a, b)` or `ALL COLUMNS`, into `act`; `options` is left past it.
    // Answers a refusal, or nothing.
    std::optional<DispatchOutcome> ReadStatisticsColumns(std::string_view line,
                                                         std::string_view& options,
                                                         catalog::Oid relation,
                                                         StatisticsAct& act);
    // The same verbs over columns (PLAN-AE-002-S2). `GATHER` is queued and
    // answered at once (Q3 (a)). `written` is the relation as the line has it.
    DispatchOutcome HandleColumnStatistics(std::string_view line, std::string_view written,
                                           const StatisticsAct& act, Session& session);
    // `EXPORT`: the `document`s of `sys.<view>`'s rows for the relation where
    // each of `where` holds.
    DispatchOutcome ExportStatisticsDocument(
        std::string_view view, const StatisticsAct& act,
        std::vector<std::pair<std::string, parser::AstValue>> where, std::size_t byte,
        Session& session);
    DispatchOutcome HandleCancelGather(std::string_view line, std::string_view rest);
    // A committed `DROP TABLE`: the relation's managed statistics and their
    // history, and every later store for its oid (CY-S4).
    void ForgetRelationStatistics(catalog::Oid oid);
    // `CREATE PLAN` and `ALTER PLAN` (CX-S1b, `exec/plan_ddl.hpp`): an
    // administrator's plan for a statement shape, made, enabled, disabled
    // and edited. Admin, autocommit only, answered once durable.
    DispatchOutcome HandleCreatePlan(std::string_view line, Session& session);
    // **`CREATE PLAN ... FOR <update | delete>`** (DU-S3, DU-Q4 (a)): a
    // write's plan is a one-relation statement's - `ORDER (<the relation>)`
    // and at most one `ACCESS` pin - keyed by the write's own fetch id.
    // Each variant's pin is settled against the example as a statement's is
    // at its run (`WriteWalk::BoundBy`): one no arm of the example meets is
    // refused here, as a `SELECT`'s is (CX-R2). The row, not yet installed.
    StatusOr<exec::PlanRow> WritePlanRow(const exec::CreatePlanStmt& create,
                                         const std::string& example,
                                         const parser::Statement& statement,
                                         std::uint64_t fetch_id, std::uint32_t arguments,
                                         Session& session, std::optional<ReadBorrow>& hold);
    // The plan DDL's claim, the one-plan-a-shape check and the row's write.
    StatusOr<exec::PlanRow> InstallAdminPlan(exec::PlanRow row, const exec::CreatePlanStmt& create,
                                             const Session& session);
    // **FR-R3: a holder changes only the plan it made.** For a session the
    // `plan` capability admitted - any below admin - the permission refusal
    // of `verb` on `row` unless `row` is a holder's plan whose creator is
    // the session's user; nullopt for an administrator and for the owner.
    // Asked under the plan DDL's claim, of the row the write will replace.
    static std::optional<std::string> PlanNotOwned(const Session& session,
                                                   const exec::PlanRow& row,
                                                   std::string_view verb);
    // What a write's plan may not pin, said the same by `CREATE PLAN` and
    // `ALTER PLAN ... REPLACE VARIANT`: a join's `BUILD`, and a Cabin, which
    // no write reads through. OK otherwise.
    static Status WritePinAdmitted(const exec::PlanVariantSpec& spec, const exec::ArmPin& pin);
    // `CREATE PLAN`'s end: the durability wait and the reply, or the refusal.
    DispatchOutcome CreatedPlan(StatusOr<exec::PlanRow> created,
                                const exec::CreatePlanStmt& create);
    DispatchOutcome HandleAlterPlan(std::string_view line, Session& session);
    // `ADVISE PLAN FOR <select>` (CX-S7): the search's order for the
    // statement as a `CREATE PLAN` text, priced against the plan in force,
    // recorded in `sys.plan_advice`. Admin; writes nothing durable.
    DispatchOutcome HandleAdvisePlan(std::string_view line, Session& session);
    // The `<select>` a plan statement holds at `[at, at + size)` of `line`,
    // as every layer below sees it - the rest of the command blanked, so a
    // byte any of them names is the command's own: refused where it is no
    // SELECT (`<head> takes a SELECT`), or holds a `?` (by example, with
    // literals). With `writes`, an `UPDATE` or a `DELETE` is a statement it
    // takes too (`CREATE PLAN`, DU-S3).
    StatusOr<std::string> PlanExampleText(std::string_view line, std::size_t at,
                                          std::size_t size, std::string_view head,
                                          bool writes = false);
    // The `IS` of every relation `key` names, taken into `hold` and kept
    // until it is destroyed: what keeps a `DROP TABLE` from committing
    // under a plan DDL's install. A plan DDL is not a read that must never
    // wait on a DDL: `TxnConflict` where any ask is refused.
    // The views an absorbed block was made through, into a plan's key
    // (DP-R4); Unsupported past what a key holds.
    static Status KeyViews(const parser::SelectStmt& block, exec::CapturedKey& key);
    // A statement's block with the views its `FROM` names absorbed, under
    // the session's view (DT3), or nullopt when it names none: what the
    // locking read and the plan DDL take their block from (DP-Q10, DP-R4).
    StatusOr<std::optional<parser::SelectStmt>> AbsorbFor(Session& session,
                                                          const parser::SelectStmt& stmt,
                                                          catalog::Oid default_namespace);
    // The enabled administrator's plan that names `oid` - a relation or a
    // view - and can still match a statement, for a drop's RESTRICT
    // (CX-Q24 (a), DP-Q6): its refusal, or nullopt.
    StatusOr<std::optional<std::string>> EnabledPlanNaming(catalog::Oid oid,
                                                           std::string_view what);
    // What a committed drop of `oid` leaves to forget: its captured plans,
    // its disabled administrator's plans, its statistics and its opt-ins.
    void ForgetDropped(catalog::Oid oid);
    Status HoldPlanRelations(const exec::CapturedKey& key, std::optional<ReadBorrow>& hold);
    DispatchOutcome HandleSetAsh(std::string_view line, std::string_view rest);


    // ---- Foreign-key checks (docs/spec/foreign-keys.md §§2-4) -----------
    //
    // The write paths' three entry points. They live here rather than in
    // `exec/` because they are what turns a verdict into a *reply* - which
    // needs relation names, the access-statistics switch, and the retryable
    // spelling - while the verdicts themselves are `exec::fk_check`'s, so
    // there is exactly one implementation of each check.

    // A read view of **now**, for a constraint check. See §4: not the
    // statement's snapshot, because a check reads latest state.
    txn::ReadView CheckView(const WriteScope& scope);

    // A refused parent-row hold's status, restated as the foreign key's
    // (a conflict names the child and parent relations; any other code
    // stands).
    Status ParentRowHeld(const catalog::TableAccess& child, catalog::Oid parent_rel,
                         std::uint64_t tuple_key, const Status& held);

    // The forward check for one foreign key and one written value (§2),
    // **answered from what the extraction pass already resolved** (§2a,
    // AH-T1). OK when the value is not an id at all - the row codec has the
    // better error for that. A violation gives back the `S` of every parent
    // the statement resolved as absent, whoever took it (AZ-S5, AZ-R5 as
    // amended 2026-10-02; `foreign-keys.md` §2c).
    Status CheckForeignKeyOnWrite(const catalog::TableAccess& child,
                                  const catalog::ForeignKeyRef& fk, const parser::AstValue& value,
                                  const exec::FkParentVerdicts& held, const WriteScope& scope);
    // Gives back the `S` of every parent `held` resolved as absent, in one
    // pass over the ledger: what the violation above does, and what an
    // `INSERT` statement's failure exit does for any other refusal (EZ-S1,
    // KG-049) - no row of the statement stands on an absent parent, since a
    // row naming one is refused `FK_VIOLATION`, so its `S` guards nothing.
    // A present parent's `S` and the relation's `IS` stay.
    void GiveBackAbsentParents(const exec::FkParentVerdicts& held, const WriteScope& scope);

    // The extraction pass (§2a, AH-R1): resolves every parent tuple key one row's
    // body names, into `into`, deduplicated by (parent relation, tuple key) so a
    // statement naming one parent from a thousand rows descends once.
    //
    // Called **before any row work** - at the dispatch fork for a statement
    // whose rows are all known there, and once per row otherwise. Nothing it
    // does may depend on a row having been written, which is what makes it
    // legal to run early - and why no foreign key references its own
    // relation (`catalog::RefuseSelfReference`).
    // **Each parent is held before it is descended** (D9(a), AY-S5): `IS`
    // on its relation and `S` on its row, into `scope`'s transaction until
    // it decides, and a refused `S` is a wait. The descent reads a view
    // minted after the grant.
    Status ResolveForeignKeyParents(const catalog::TableAccess& child,
                                     std::span<const parser::AstValue> body,
                                     exec::FkParentVerdicts& into, const WriteScope& scope);


    // The body `ResolveForeignKeyParents` and the FK checks index into: the
    // columns after the tuple key, which is the shape every downstream
    // consumer takes - a positional row's and a column-listed row's alike,
    // since `NormalizeInsertRows` maps a listed row onto it first (BW-S6).
    // Mirrors `InsertOneRow`'s arity split without repeating its refusals -
    // a row of neither legal length yields an empty body here and is
    // refused there, in the order it always was.
    static std::vector<parser::AstValue> InsertBodyOf(
        const catalog::TableAccess& ta, const std::vector<parser::AstValue>& values);

    // The reverse check for every foreign key pointing at `parent` (§3),
    // run per row about to be delete-marked.
    // Every child is walked here: the answer is this core's for the whole
    // relation, so there is nothing resolved elsewhere to read.
    //
    // Called with the parent row's `X` held; the check view is minted
    // inside, after that grant (the body says why).
    //
    // A busy answer naming a child writer records a wait on it (AY-Q8,
    // `WaitForRowWriter`), which the caller parks its walk on.
    Status CheckNoChildrenBeforeDelete(const catalog::TableAccess& parent, std::uint64_t parent_tuple_key,
                                       const WriteScope& scope);

    // **A latest-state check's wait on a row's undecided writer**: the row
    // `tuple_key` of `rel` is being written by `holder`, whom the check
    // knows only by the row's header - a child row under the reverse check
    // (AY-Q8; `holder` holds no `S` on the parent), or a row a unique
    // check's run names (`index.md` §10.2). Registers a wake on that row
    // where a table and a reactor exist, and records the block. Where the
    // writer has already released, the wait is for whatever still hides its
    // decide from a fresh check view - nothing, or the snapshot ceiling.
    void WaitForRowWriter(const WriteScope& scope, catalog::Oid rel, std::uint64_t tuple_key,
                          std::uint64_t holder);

    // One access shape, recorded by hand because a check is not a step
    // (FK-M4). Never fails a write.
    void RecordFkAccess(exec::AccessKind kind, catalog::Oid rel_oid, std::uint64_t column_mask);

    // The namespace a `CREATE TABLE ns.t` names, or the session's (`USE`)
    // for an unqualified name (namespace.md NS7): it decides the namespace
    // the relation is created in. An unknown namespace is refused with its
    // byte and is **not** created - see `ast.hpp`'s namespace-qualifier
    // rule.
    StatusOr<catalog::Oid> ResolveCreateNamespace(std::string_view qualifier,
                                                  std::uint32_t byte_offset,
                                                  const Session& session,
                                                  const txn::ReadView* view);

    // A relation's name for a human-readable reply, or `oid=<n>` when it
    // cannot be resolved. Inspection surfaces only: catalog rows store oids
    // so they stay fixed width, and printing one is where the name is
    // needed. Never called from an execute path - resolving a name during
    // execution is what parser-v2.md I11 forbids.
    std::string RelationNameOf(catalog::Oid oid);

    DispatchOutcome HandleInsert(std::string_view line, Session& session);

    // The statement itself, inside a write scope the wrapper opened and
    // will close. Split so that every early return below is an ordinary
    // return rather than one that has to remember to end a transaction.
    DispatchOutcome InsertInner(std::string_view line, WriteScope& scope,
                                const exec::StatementContext& context);

    // Where one row landed, for the reply.
    struct InsertRowResult {
        std::uint64_t id = 0;
        PageId page_id = kInvalidPageId;
        std::uint16_t slot = 0;
    };

    // Whether a btree slot keyed `id` makes a named key a duplicate now
    // (BD-R5): `AlreadyExists` at `byte` when one is there, except one an
    // undecided insert of a transaction other than `own` wrote, whose
    // rollback frees it (BD-Q9, a wait); OK when absent, **and OK for a
    // tombstone** (KEY-AA-001, IO-4): a decided delete freed the key and an
    // undecided one is waited for. `own`'s own live version is a duplicate:
    // no decide of another frees it.
    Status NamedKeyVerdict(const catalog::TableAccess& ta, std::uint64_t id, std::uint32_t byte,
                           const txn::Transaction* own);
    // **A row placed over a tombstone as its slot's next version**
    // (KEY-AA-001-Q1 (b); `docs/spec/heap-and-tuple.md` §4.1d): `placed` is
    // `BtreeInsert`'s tombstone hand-back, its leaf held exclusive. Judges
    // the deleter (decided, or this transaction: IO-1), appends the
    // insert-over undo record (IO-2), then clears the mark and writes the
    // bytes, both stamped with the record's pointer. `AlreadyExists` for a
    // deleter still in flight, with nothing written. The log records are
    // `LogInsert`'s, the trail entry the caller's. `kept` is left holding the
    // values the tombstone names, which the caller owes once the insert is
    // logged (VHEAP-AA-001 OW2).
    StatusOr<storage::InsertPlacement> PlaceOverTombstone(WriteScope& scope,
                                                          const catalog::TableAccess& ta,
                                                          std::uint64_t id,
                                                          std::span<const std::byte> encoded,
                                                          storage::InsertPlacement placed,
                                                          std::vector<exec::SpillRef>& kept);
    // One row's no-refuse window (`eviction.md` §3.3), its share the usual one
    // and a frame for each page its spilled values may create
    // (`exec::SpillPages`). An unremembered var-heap tail is found first, so a
    // cold chain is not walked on the window's share.
    StatusOr<storage::NoRefuseWindow> OpenRowWindow(const catalog::TableAccess& ta,
                                                    std::size_t spill_pages);
    // **Retire first** (KEY-AA-001-S3, proof §3.6): the tombstone
    // `BtreeInsert` handed back, retired under that hold where its deleter
    // is resolved for every reader (RT1; RT2 is the hold), its values
    // added to `retired` for the caller to release - then true, the hold gone,
    // and the caller places the row as a plain insert. False with nothing written where a reader
    // is still owed the deleted row, which `PlaceOverTombstone` answers.
    StatusOr<bool> RetireHandedTombstone(WriteScope& scope, const catalog::TableAccess& ta,
                                         storage::InsertPlacement& placed,
                                         std::vector<exec::SpillRef>& retired);
    // **A heap's tombstone, retired by the `INSERT` that names its key**
    // (KEY-AA-001-Q12 (a)): OK once the slot is retired (or was by a peer);
    // `TxnConflict` while a reader is still owed the deleted row;
    // `AlreadyExists` where no retry inside the transaction can pass - its
    // own delete, or a delete above a REPEATABLE READ transaction's snapshot.
    Status FreeHeapTombstone(WriteScope& scope, const catalog::TableAccess& ta, std::uint64_t id,
                             std::uint64_t deleter, PageId page_id, std::uint16_t slot,
                             std::vector<exec::SpillRef>& retired);
    // ON CONFLICT DO NOTHING's question (BU-Q18): is `id` placed? Takes the
    // key's row unit as a named-key insert does, waiting as it waits, and
    // keeps it only when the answer is no.
    StatusOr<bool> TupleKeyPlaced(const catalog::TableAccess& ta, std::uint64_t id,
                                  std::uint32_t byte, WriteScope& scope);

    // **What an `ON CONFLICT` reacts to** (CG-Q1 (b), EB-S4): the unique
    // index whose key the written columns are whole, in any order, or null
    // for the tuple key - which on an embedded relation is its primary key.
    StatusOr<const catalog::TableAccess::IndexRef*> ResolveConflictArbiter(
        const catalog::TableAccess& ta, const parser::InsertStmt& written);

    // The tuple key a row of an `INSERT` names for the tuple key arbiter
    // (EB-S4), and the byte its refusals point at: on an embedded relation
    // the id its key encodes to, by the insert's own `EmbeddedRowId` and
    // under its rule - a `keyidentity` the row wrote must be that id - else
    // the `keyidentity` it wrote. Nothing where the row names none or names
    // one the insert would refuse: the insert then issues one, or refuses the
    // row by name, as it does with no `ON CONFLICT`.
    struct ConflictKey {
        std::uint64_t id = 0;
        std::uint32_t byte = 0;
    };
    std::optional<ConflictKey> ConflictTupleKeyOf(const catalog::TableAccess& ta,
                                                  const std::vector<parser::AstValue>& row);

    // **`ON CONFLICT DO UPDATE`, and `DO NOTHING` on a unique index** (CG):
    // each row's verdict - insert, update the holder, skip, or refuse - taken
    // and acted on before the next row's, so a unique key's unit is never
    // held across two rows (`UniqueKeyHolds`). The insert arm is
    // `InsertOneRow`; the update arm is `UpdateParsed` on the holder, under
    // its row unit - `X` on the tuple-key arm, `U` on the unique arbiter's
    // (CP-S2b) - with `EXCLUDED.<col>` bound to the proposed row.
    DispatchOutcome InsertOnConflict(catalog::Oid oid, const catalog::TableAccess& ta,
                                     const parser::InsertStmt& written,
                                     const parser::InsertStmt& shaped,
                                     const catalog::TableAccess::IndexRef* arbiter,
                                     WriteScope& scope, const exec::StatementContext& context);
    // Whether `tuple_key`'s slot holds a live row whose `ix` key is `key` -
    // the update arm's re-read under the row's `X` (CG-S0 reading 1b).
    StatusOr<bool> RowHoldsUniqueKey(const catalog::TableAccess& ta,
                                     const catalog::TableAccess::IndexRef& ix,
                                     std::uint64_t tuple_key, const exec::UniqueKey& key);

    // The per-row write pipeline, verbatim and in order (bulkinsert.md
    // §4, BI2): arity, FK forward check, assertion admission, id, encode +
    // spill, placement, Cabin witness, index maintenance, reservation,
    // rollback trail, WAL, root repoint. **A refactor of InsertInner's
    // body, not a second write path** - there is exactly one place a row
    // becomes durable state, and it is this one for one row and for a
    // thousand. Returns the full error reply on failure (spellings intact -
    // ErrorReply's leading tokens are a compatibility surface, which is why
    // the bulk loop appends its row ordinal rather than prefixing it).
    //
    // `ta` is the statement's borrow from the catalog's cache, valid across
    // every row: a root a split republishes is adopted into the cached entry
    // in place (`Catalog::AdoptRoot`).
    //
    // `fk_held` is what the caller's extraction pass resolved over **every**
    // row of the statement (§2a): this function answers from it and starts
    // no descent of its own, which is what makes a bulk insert against one
    // parent cost one.
    //
    // A refusal comes back as its `Status`, rendered by the caller (BB-S3):
    // the code it carries reaches the wire, not only its line.
    //
    // `moved`: the row is one a key `UPDATE` moves here from another key
    // (KEY-AA-001 KU-3, KU-7), which the caller has delete-marked. It
    // continues its row, so no Transition holds it to an initial state, and
    // its unique keys are the ones the caller's check cleared and holds, so
    // none is checked again. Everything else is an insert's.
    std::optional<Status> InsertOneRow(catalog::Oid oid, const catalog::TableAccess& ta,
                                       const std::vector<parser::AstValue>& values,
                                       WriteScope& scope, const exec::FkParentVerdicts& fk_held,
                                       InsertRowResult& out, bool moved = false);

    // **The delete-mark of one row its statement holds `X` on** (a
    // `DELETE`'s row, and the old key of a key `UPDATE`): the assertion
    // departure, the undo record, the header and the flag, the log record,
    // and the retire's note. Called with the row's page held exclusive and
    // every check that can wait already made; the one refusal left is the
    // departure's own admission (a negative summed value leaving a group at
    // its bound, `assertion.md` §4.2), answered before anything of the row
    // is written. `old_row` is the departing row, schema-indexed, `trx_id`
    // and `undo_ptr` the version the claim judged. `noted_leaf` is the leaf
    // the statement last noted for the retire (one note a leaf). `rearriving`
    // is a key `UPDATE`'s new row, schema-indexed; empty for a `DELETE`.
    Status DeleteMarkClaimed(WriteScope& scope, const catalog::TableAccess& ta, PageId page_id,
                             std::uint16_t slot, std::uint64_t id, std::uint64_t trx_id,
                             std::uint64_t undo_ptr, std::span<const parser::AstValue> old_row,
                             PageId& noted_leaf,
                             std::span<const parser::AstValue> rearriving = {});

    // The already-parsed half of InsertInner: everything after the parse -
    // cap, manager guard, resolution, affinity, the row loop.
    // Split out for the KWP load session (docs/inflight/in-progress/workplan-kwp-load.md KW5),
    // whose rows arrive binary and never had text - BI2's "same write
    // path" made literal, since this IS the path a T1 statement takes.
    // **No `line`**: an INSERT reaches this path the way a KWP load chunk
    // always did, with no text.
    //
    // `context` is the statement's (`functions.hpp`), taken once by the
    // caller and read by every expression the statement evaluates.
    //
    // `holes`, where given, is the values of the `?`s that `stmt`'s rows and
    // value expressions still hold: a kept parse's own statement, read in
    // place (`InsertInner`). Never with `ON CONFLICT DO UPDATE`, whose SET
    // list is read without them. `typed` is that statement's trees
    // (`exec/kept_write.hpp`), or null.
    DispatchOutcome InsertParsed(const parser::InsertStmt& stmt, WriteScope& scope,
                                 const exec::StatementContext& context,
                                 const std::vector<parser::HoleValue>* holes = nullptr,
                                 exec::KeptWrite* typed = nullptr);

public:
    // KW5's public seam: run one parsed INSERT under `session` exactly as
    // HandleInsert runs a textual one - same write scope, same verdict
    // rule, same atomicity. The load session synthesizes an InsertStmt per
    // chunk and calls this.
    DispatchOutcome ExecuteInsert(const parser::InsertStmt& stmt, Session& session);
    // The load's bind (`C_LOAD_BEGIN`): `qualifier.name`, or a bare `name` in
    // the session's namespace, resolved under `session`'s view through
    // `ResolveNames`, so a relation the session cannot see is not answered
    // READY.
    StatusOr<catalog::Oid> ResolveRelationName(Session& session, std::string_view qualifier,
                                               std::string_view name);

    // For the sibling platform layers (the KWP load endpoint's schema
    // reads). The catalog's own discipline applies unchanged.
    catalog::Catalog& catalog() noexcept { return catalog_; }

private:
    // `analyze` switches the reply from rows to the compiled plan plus
    // the per-step counters the run produced. Everything before that -
    // parse, compile, execute - is the same code on the same statement
    // text, which is the point: an ANALYZE that took a different path
    // would describe a run nobody performed.
    //
    // `line` is always the *stripped* statement, never the ANALYZE-
    // prefixed text. Dispatch() strips the keyword before anything sees
    // the line, so a fingerprint taken anywhere below here is the same
    // one the unprefixed statement would produce - which is what keeps
    // `sys.patterns` and a Waystone trail from splitting in two over a
    // diagnostic prefix.
    //
    // `pinned`, when given, is the snapshot the SELECT reads at instead of one it
    // mints: a scalar subquery of an UPDATE reads at the UPDATE's own (BJ-S7),
    // so the statement sees one state of the database. No lease comes with it -
    // the transaction the UPDATE holds keeps the horizon beneath it for as long
    // as the subquery runs. `context` is pinned with it: the subquery's
    // `NOW()` is the UPDATE's.
    // `top_level`: the statement is itself this `SELECT` (`DispatchInner`'s
    // word), so its body may be refused a page (DE-Q10 (i)).
    DispatchOutcome HandleSelect(std::string_view line, Session& session, bool analyze = false,
                                 const txn::Snapshot* pinned = nullptr,
                                 const exec::StatementContext* context = nullptr,
                                 bool top_level = false);

    // Everything `HandleSelect` does once `run` holds its snapshot and its
    // parsed statement: the compile, the trail, the walk or its hand-off.
    // `line` is the statement's text, empty for a query layer walk, which
    // has no text of its own - and so no parser, no fingerprint and no trail
    // (BU-Q12) - and is never handed back to the layer.
    DispatchOutcome SelectBody(const std::shared_ptr<SelectRun>& run, Session& session,
                               bool analyze, const exec::StatementContext* context,
                               std::string_view line);

    // **A locking read** (DC; `docs/spec/txn.md` §5, "A locking read"): a
    // parsed `SELECT ... FOR UPDATE`, which `HandleSelect` hands here before
    // anything compiles a chain for it. The gates first, each refused at the
    // byte of `FOR` with nothing asked or held: `ANALYZE` and a pinned
    // caller, the `readwrite` role, a `READ ONLY` transaction, autocommit,
    // the shape. Then `RunLockingRead`.
    DispatchOutcome HandleLockingRead(const parser::SelectStmt& stmt, Session& session,
                                      bool analyze, bool pinned,
                                      const exec::StatementContext& context,
                                      const txn::Snapshot& snap);
    // The two passes of a gated locking read, under the session's
    // transaction. **The claim pass** is an `UPDATE`'s row walk with no
    // `SET` list (`WriteWalk`: the same `Qualify`, the same `Claim` in `U`,
    // the same declared window, the same arms in the same order), its
    // leaves fetched for read, keeping each claimed row's key; a held row
    // ends it with the conflict `DispatchAsync` waits on and re-runs. **The
    // emit pass**, only once every row is claimed, reads each key again by
    // a shared descent and renders it as a `SELECT`'s row. Writes nothing.
    // `snap` is the statement's view, which `HandleSelect` took.
    DispatchOutcome RunLockingRead(const parser::SelectStmt& stmt, Session& session,
                                   const exec::StatementContext& context,
                                   const txn::Snapshot& snap);

    // The query layer's host (`exec::LayerHost`): a relation's description
    // and its walks, at the statement's snapshot.
    class LayerHostImpl;

    // What UPDATE's and DELETE's row walks share: a row's first stage, its
    // claim, the collection pass and the park (command_dispatcher.cpp).
    class WriteWalk;

    // **Where a write's walk gives its core back** (DT,
    // `instructions/v3.5.0/workorder-dt-write-path-yield.md` §2.3): between
    // two leaves, the one place it holds no latch, no pin and no no-refuse
    // window (DT-R1). `leaves` is the slice: a walk that has visited that
    // many pauses before the next. A leaf whose read would wait is read
    // where the walk stands (DT-Q1, the order's §7).
    //
    // **A pause is a stop the cursor can resume from, and is taken only
    // where one exists.** A btree's walk resumes by key, above the highest
    // key of the last leaf it finished, read under that leaf's hold (the
    // keyed slots of a leaf ascend, invariant 4): so a row it visited sorts
    // below the resume key wherever a split has since put it (DT-R3,
    // `[quiet-wrong]`), and a walk that has met no key yet, or none above
    // the key it resumed at, walks on. A heap's resumes at the next page's
    // first slot (its rows never move).
    //
    // In: `leaves`. Out: `paused`. `walked` is the walk's own count of the
    // leaves this run of the statement has finished, kept here because one
    // run calls the walk again for each row it stopped at.
    struct WalkSlice {
        std::uint32_t leaves = 0;  // 0: no slice boundary
        std::uint32_t walked = 0;
        bool paused = false;
    };
    // **A write's slice ends at its time too** (FA-S2, `exec::SliceClock`):
    // asked by a write walk of its leaves or descents done; a slice found
    // spent ends at the walk's next boundary as one that reached its count
    // does. A resumed walk's slice begins at its resume (`WriteSliceFor`).
    // **The dispatcher's, not the slice's**: one statement's body runs at a
    // time on a dispatcher and a `WalkSlice` is made anew at every dispatch,
    // so one clock serves - and `WalkSlice` keeps the size it had. **Why
    // here, as measured at FA's close** (`bench/v3.5.2/results-fa-close-*`,
    // §11): with the clock carried in the slice - a walk's frame 20 bytes
    // larger - a walked `UPDATE` cost 12 % more CPU on every core but 0.
    // Taking the walk's time check out did not remove that (§11.8); this
    // form did (§11.10). Whether the frame's size or the clock's place is
    // the cause was not separated, and that it is where a walk's scratch
    // sits on its thread's stack is a hypothesis. The member is the class's
    // last (`write_slice_clock_`, below), so no other member's place moves
    // for it either.

    // **A write walk looks at a leaf before it takes it for writing** (DT's
    // close, `workorder-dt-write-path-yield.md` §7): whether the visitor
    // would write the row at a slot, asked slot by slot under a shared hold
    // until one answers yes. A leaf no slot of which is wanted is passed
    // over there - never fetched for write, so never marked dirty and never
    // owed a page image for a write that did not happen (`wal.md` §10); one
    // that is wanted is then fetched for write and visited as before, the
    // visitor judging every row again under its exclusive hold. So the
    // probe decides which leaves are dirtied, never which rows are written:
    // a row that changes between the look and the visit is judged at the
    // visit, and a row in a leaf passed over was judged at the look, which
    // is when the walk reached it.
    using LeafProbe = std::function<StatusOr<bool>(heap::PageView&, std::uint16_t)>;

    // **The query layer's door** (BU-S4, BU-Q9): `line` as the query
    // grammar reads it, run by `exec::RunQuery` at `snap`, its reply emitted
    // through the session's sink. nullopt when the query grammar refuses
    // the text too, and the caller's native refusal is then the answer -
    // but a locking clause this grammar met is refused here, by name, its
    // own refusal being the true one (DC-R2).
    std::optional<DispatchOutcome> TryQueryLayer(std::string_view line, Session& session,
                                                 const txn::Snapshot& snap,
                                                 const exec::StatementContext* context);
    // RETURNING (BU-Q17): when `line` - an INSERT, UPDATE or DELETE that
    // answered `out` - has a RETURNING list, the rows this statement wrote,
    // found on its transaction's trail since the statement's mark and read
    // back by tuple key, emitted through the session's sink. Read before
    // the write scope ends, so a failure here fails the statement.
    // `context` is the writing statement's, so a function in the list
    // reads what the write read.
    DispatchOutcome WithReturning(std::string_view line, Session& session, WriteScope& scope,
                                  DispatchOutcome out, const exec::StatementContext& context);
    StatusOr<parser::InsertStmt> InsertSelectRows(const catalog::TableAccess& ta,
                                                  const parser::InsertStmt& written,
                                                  WriteScope& scope,
                                                  const exec::StatementContext& context);
    // Runs a query-layer query whose text is `text` at `snap`, under this
    // dispatcher's row and group caps (BU-Q10): TryQueryLayer's and
    // INSERT ... SELECT's one way in.
    StatusOr<exec::RowSet> RunLayerQuery(const parser::Query& query, std::string_view text,
                                         Session& session, const txn::Snapshot& snap,
                                         const exec::StatementContext& context);

    // One relation's walk for the query layer: `stmt` - a single-relation
    // `SELECT *` with native conjuncts - run through `SelectBody` at `snap`,
    // its rows captured as values.
    StatusOr<std::vector<std::vector<parser::AstValue>>> WalkForLayer(
        parser::SelectStmt stmt, Session& session, const txn::Snapshot& snap,
        const exec::StatementContext& context);

    // Runs the walk a `DispatchAndStage` reply left in `out->select_run`
    // and writes the reply over `out` (BA-S15). `DispatchAsync` only.
    sched::Coro CompleteSelect(std::string_view line, DispatchOutcome* out);

    // Runs the walk and the tail a `DispatchAndStage` reply left in
    // `out->build_run` and writes the reply over `out` (A1 stage 2).
    // `DispatchAsync` only.
    sched::Coro CompleteBuild(std::string_view line, DispatchOutcome* out);

    // `DispatchAndStage`'s statement frame around `body(session)`: the
    // per-statement members cleared, the statement epoch published, this
    // core declared, and what the body left in the members carried onto its
    // outcome. Also the frame a relation-X build's tail (`BuildRun`) runs
    // in, after its
    // head's has closed (`BuildRun`).
    template <typename Body>
    DispatchOutcome StageStatement(Session* session, Body&& body);

    // `DispatchInner`'s per-statement stamps - the boundary not yet taken,
    // the commit's durability class - which a relation-X build's tail
    // (`BuildRun`) takes again, since other statements of this core ran since its head,
    // and a load chunk (`ExecuteInsert`) takes for itself.
    void StampStatement(Session& session);

    // The statement log line `DispatchAndStage` writes, split out so a
    // `SELECT` whose walk ends after its head is logged when it ends.
    void LogStatement(std::string_view line, const DispatchOutcome& outcome,
                      sched::MonoTimeNs started_ns) const;

    // The ANALYZE reply: run the chain for its counters, print the plan
    // beside them. Split out so HandleSelect's row-formatting path and
    // this one visibly share everything above the sink.
    //
    // `trail` and `replay` are the same two halves an ordinary execution
    // gets. ANALYZE takes them because its contract is that the run it
    // describes is the run that actually happened: a diagnostic that
    // skipped replay would report descents no real execution performs.
    //
    // It takes no statement text: the `pattern_id` and `fetch_id` it
    // prints come from `identity`, which the caller got from the parse.
    //
    // `borrow` is the statement's read borrow, taken at the bind by
    // `HandleSelect` (AT-R1) rather than constructed here: a borrow made at
    // execution would be made after the compile it exists to protect.
    DispatchOutcome RunAnalyze(const exec::StepChain& chain, exec::TrailCollector* trail,
                               const exec::TrailReplay* replay,
                               const std::optional<StatementIdentity>& identity,
                               const txn::Snapshot& snapshot, exec::OutputSort& sorter,
                               const std::string& plan_clause, const std::string& folded);

public:
    // AG11's caps, from `aggregate_max_groups` / `aggregate_max_distinct`.
    //
    // A setter rather than a fifteenth constructor parameter: the ceiling
    // is read once at boot and never varies per statement, so it does not
    // need to be threaded through every test's construction - and the
    // defaults are the spec's `[PROPOSED]` numbers, so a dispatcher that is
    // never told behaves exactly as the documented configuration does.
    void set_aggregate_limits(exec::AggregateLimits limits) noexcept {
        aggregate_limits_ = limits;
    }

    // `sort_max_rows`, from the config. A setter for the same reason.
    void set_sort_max_rows(std::size_t rows) noexcept { sort_max_rows_ = rows; }
    // Set on the statement budget template directly: the knob rides
    // `Budget` into every runner and sub-chain (exec/budget.hpp), so the
    // dispatcher needs no member of its own for it.
    void set_join_build_max_rows(std::size_t rows) noexcept {
        budget_.set_join_build_max_rows(rows);
    }
    // `join_order` (CX-R10): the boot key seeds it, `SET JOIN_ORDER` flips
    // it at run time, `SHOW META` reports it, and every SELECT's compile
    // reads it once. **A dispatcher that is never told runs `planned`**, as
    // it did before CX - the suites' rigs build one bare; a server's default
    // is `fixed` (`Expeditor::Config::join_order`).
    void set_join_order(exec::JoinOrder value) noexcept {
        join_order_->store(value, std::memory_order_relaxed);
    }
    exec::JoinOrder join_order() const noexcept {
        return join_order_->load(std::memory_order_relaxed);
    }
    // The captured plans `fixed` reads and fills: the instance's, or this
    // dispatcher's own.
    exec::CapturedPlans& captured_plans() noexcept { return *captured_plans_; }
    // The administrator's plans every compile asks first: the instance's,
    // or this dispatcher's own.
    exec::AdminPlans& admin_plans() noexcept { return *admin_plans_; }
    // The table a `CALL` asks before `sys.templates` (FQ-S2): the
    // instance's, or this dispatcher's own.
    exec::TemplateTable& template_table() noexcept { return *templates_; }
    // The join planner's statistics store, or null - every hand-built
    // dispatcher, which then plans data-free and folds nothing.
    void set_plan_stats(stats::PlanStats* plan_stats) noexcept {
        plan_stats_ = plan_stats;
        plan_source_ = stats::PlanStatsSource(plan_stats);
    }

    // All of them at once, as an instance hands them to each core (AT-S8,
    // `StatementLimits`).
    void set_statement_limits(const StatementLimits& limits) noexcept {
        indexes_enabled_ = limits.indexes;
        max_insert_rows_ = limits.max_insert_rows;
        set_aggregate_limits(limits.aggregate);
        set_sort_max_rows(limits.sort_max_rows);
        set_join_build_max_rows(limits.join_build_max_rows);
        budget_.set_scan_kernel(limits.scan_kernel);
        budget_.set_pass_emptied_leaves(limits.pass_emptied_leaves);
        advisory_lock_wait_ns_ = limits.advisory_lock_wait_ns;
        advisory_lock_wait_max_ns_ = limits.txn_lifetime_ceiling_ns;
    }



    // The instance's reclaim counters (BF-R11), which `SHOW META` prints on
    // every core; null - every hand-built dispatcher - prints none of the
    // reclaim half. `counters` must outlive this.
    void SetReclaimCounters(const ReclaimCounters* counters) noexcept {
        reclaim_counters_ = counters;
    }

    // **Reclaim within the run** (BF-R9): the instance's statement-epoch
    // slots, which every statement head on this core publishes into, and
    // the reclaimer a committed drop is queued with. Null - every
    // hand-built dispatcher - publishes nothing and queues nothing, so a
    // drop is reclaimed at the next mount (BF-R8). Both must outlive this.
    void SetStatementEpochs(StatementEpochs* epochs) noexcept { epochs_ = epochs; }
    void SetReclaimQueue(PageReclaimer* reclaimer) noexcept { reclaim_queue_ = reclaimer; }
    // The mount's volume census for `sys.volume_census` (DV-S1); null where
    // the mount took none.
    void SetMountCensus(const VolumeCensus* census) noexcept { mount_census_ = census; }
    // The instance's checkpoint gate, for `SHOW META`'s idle-skip counters
    // (WAL-AG-001 R7); null - every hand-built dispatcher - prints none.
    void SetCheckpointGate(const wal::CheckpointGate* gate) noexcept { checkpoint_gate_ = gate; }
    // **The instance's heap placement hints** (DN, `exec::HeapSpace`): every
    // core's dispatcher is handed the one the instance owns; one never handed
    // any keeps its own, which is what a single-dispatcher test runs on.
    void SetHeapSpace(exec::HeapSpace* space) {
        heap_space_ = space;
        WatchHeapRollbacks();
    }
    // The manager's report of a rolled-back heap insert goes to this
    // dispatcher's heap space (DN-R2); withdrawn when it goes.
    void WatchHeapRollbacks() {
        if (txn_ == nullptr) return;
        exec::HeapSpace* space = &heap_space();
        txn_->SetHeapRetireObserver([space](std::uint32_t oid) { space->NoteDead(oid); });
    }
    ~CommandDispatcher() {
        if (txn_ != nullptr) txn_->SetHeapRetireObserver({});
    }

    // **One step of the heap slot release, unasked** (DN-R2; DD-S4's driver,
    // ruled into DN-S2): the relation a delete or a taken-back insert queued
    // (`HeapSpace::NoteDead`), `budget` pages or leaves of its job
    // (`exec::HeapSlotRelease`) under the relation's `IX` as a read holder,
    // never waiting. Core 0's `system` task calls it on a tick; a test calls
    // it until it answers false. Returns whether a job is still owed - a
    // running one or one queued. **The queued relations' jobs take their
    // steps in turn**: a job reads its relation and its indexes whole, and a
    // small relation whose rows come and go would otherwise keep its dead
    // slots, and the entries naming them, for as long as a large one's job
    // runs. A refused `IX` skips the job's turn. **A relation whose job failed
    // or only found slots a reader still holds waits before its next one**,
    // twice as many steps each time up to `kHeapReleaseMaxWait`, and one
    // failure met again and again is returned once.
    StatusOr<bool> StepHeapRelease(std::uint32_t budget);
    // The same tick's first half: the Keystone entries of the runs of heap
    // keys `DELETE`s left (`exec::HeapSpace::TakeDeadRuns`), removed where no
    // reader is owed them, so a window read at a queue's head does not wait
    // for the whole release. Returns the entries removed.
    StatusOr<std::uint64_t> PurgeDeadHeapKeys();
    // The last finished job's counts, for a test and `ANALYZE`-free checks.
    const exec::HeapReleaseCounts& last_heap_release() const noexcept {
        return last_heap_release_;
    }
    // **The unasked index purge** (DW; the protocol is
    // `exec/index_purge_driver.hpp`'s), built on the one dispatcher whose
    // tick drives it - core 0's - and only where `index_purge_driver` is on:
    // with none, the two calls below do nothing. `min_writes` is the
    // driver's floor, a test's and the simulator's to lower.
    void EnableIndexPurgeDriver(std::uint64_t min_writes = exec::IndexPurgeDriver::kMinWrites) {
        index_purge_.emplace(min_writes);
        count_key_updates_ = true;
    }
    // Whether this dispatcher's `UPDATE`s count the rows that appended an
    // index entry (`RelationActivity::key_updates`), the driver's signal:
    // on for every core's dispatcher of an instance that runs the driver,
    // and off - nothing counted - everywhere else (DW-R3).
    void CountKeyUpdates(bool on) noexcept { count_key_updates_ = on; }
    bool counts_key_updates() const noexcept { return count_key_updates_; }
    // Offers every relation's delete and key-update counts to the driver,
    // off the relation statistics' snapshot.
    void QueueIndexPurges();
    // One step of the driver's pass under the relation's `IX`, `budget`
    // leaves; a refused `IX` skips it. Returns whether a pass is still owed.
    StatusOr<bool> StepIndexPurge(std::uint32_t budget);
    const exec::IndexPurgeDriver* index_purge_driver() const noexcept {
        return index_purge_.has_value() ? &*index_purge_ : nullptr;
    }
    exec::HeapSpace& heap_space() noexcept {
        return heap_space_ != nullptr ? *heap_space_ : own_heap_space_;
    }

    // **The retire's notes** (KEY-AA-001-S3, `exec::RetireQueue`): the
    // instance's, handed to every core's dispatcher as the heap space is; a
    // dispatcher never handed one keeps its own.
    void SetRetireQueue(exec::RetireQueue* queue) noexcept { retire_queue_ = queue; }
    exec::RetireQueue& retire_queue() noexcept {
        return retire_queue_ != nullptr ? *retire_queue_ : own_retire_queue_;
    }
    // **One step of the btree retire, unasked** (proof RT1 to RT5, R4 as
    // restated): one relation a `DELETE` noted, up to `budget` of its noted
    // leaves, under the relation's `IX` as a read holder, never waiting - a
    // refused `IX` puts the note off and ends the step. Core 0's `system`
    // task calls it on a tick; a test calls it until it answers false.
    // Returns whether a note is still held. With no lock table or no
    // transaction manager there is no fence and no horizon to judge under,
    // and it does nothing (DD-R8).
    StatusOr<bool> StepTombstoneRetire(std::uint32_t budget);
    // **One step of the superseded values' release** (VHEAP-AA-001,
    // `txn/owed_values.hpp`): the queue moved on one stage, then up to
    // `budget` ready values released, relation by relation, each under its
    // relation's `IX` as a read holder - a refused `IX` leaves that relation's
    // for a later step - and ended at the first value that ends `kOwedStepNs`
    // or more after it began, or half of that after the releases did if that is
    // later. Core 0's `system` task calls it on a tick. Returns whether a value is still
    // held. With no queue, no lock table or no stamps it does nothing.
    //
    // **The freed slots' and emptied pages' step runs first, in half the time** (`StepPageReuse`,
    // `storage/varheap_reuse.hpp`).
    StatusOr<bool> StepOwedRelease(std::uint32_t budget);
    static constexpr sched::MonoTimeNs kOwedStepNs = 200'000;  // 0.2 ms, each 1 ms at most
    // Whether an `INSERT` retires the resolved tombstones it meets - the one
    // its key names (retire first) and a full leaf's (RT6). On; a test turns
    // it off to hold a tombstone for the path it pins.
    void SetRetireOnInsert(bool on) noexcept { retire_on_insert_ = on; }
    // **`unlink_emptied_leaves`** (BTREE-AB-001 F3, off here, on by default in
    // `Expeditor::Config`): whether
    // the step above unlinks a leaf its visit left with no keyed slot
    // (`exec::UnlinkEmptiedLeaf`). Set on the dispatcher whose tick drives
    // the retire - core 0's - at boot; a test's to set on its own.
    void SetUnlinkEmptiedLeaves(bool on) noexcept { unlink_emptied_leaves_ = on; }
    // **The instance's start stamps** (`sched/unit_stamps.hpp`): what an
    // unlink reads its `s_L` from and the free's gates 1 and 2 ask. Null - a
    // fixture's - leaves every unlinked leaf pending.
    void SetUnitStamps(sched::UnitStamps* stamps) noexcept { unit_stamps_ = stamps; }
    sched::UnitStamps* unit_stamps() const noexcept { return unit_stamps_; }
    // A test's seam between the driver's shared judgment of a leaf and its
    // exclusive retire (`exec::RetireLeafTombstones`' `between`).
    void SetRetireSeamForTest(std::function<void()> hook) {
        retire_seam_for_test_ = std::move(hook);
    }

    // **A statement head** (BF-R9): publishes `kEntering` in this core's
    // slot, revalidates the catalog, then publishes the word the cache was
    // revalidated at; the slot goes idle when the scope ends. A nested head
    // - a statement run from inside another's - leaves the outer one's
    // publication standing. Every `DispatchAndStage` is one; the KWP load
    // endpoint's two handlers, which bind outside it, take one each.
    class StatementEpochScope {
    public:
        explicit StatementEpochScope(CommandDispatcher& dispatcher);
        ~StatementEpochScope();
        StatementEpochScope(const StatementEpochScope&) = delete;
        StatementEpochScope& operator=(const StatementEpochScope&) = delete;

    private:
        CommandDispatcher& d_;
    };

    // **The head's settlement again, inside the statement**: the memo made
    // the instance's as it now stands and the epoch published at its word.
    // A DDL that commits after the head and before the statement's view is one
    // the view sees and the memo does not - an index entry or a child row
    // written since would be looked for where it is not - so what binds
    // after its view was minted settles first. **Only where nothing of the
    // statement holds a pointer into the memo**: a moved word drops it. A
    // suspended walk of this core holds its own pin and its own word.
    void SettleStatementHead();

    // **A seam in the statement head** (BF-R12), at one of three points:
    // inside `Revalidate`, just after it reads the word - the point that
    // tells "published before the read" from "after" -, between
    // `Revalidate` and the publish - the window a reclaim must treat as a
    // statement holding an old memo, seen as `kEntering` - or after the
    // publish, where the slot holds the word that memo was built at. Set
    // and cleared while no statement runs; empty in production.
    enum class EpochSeam { kAfterRead, kBeforePublish, kAfterPublish };
    void SetEpochSeamForTest(EpochSeam at, std::function<void()> hook) {
        epoch_seam_at_ = at;
        epoch_seam_for_test_ = std::move(hook);
    }


    // **A seam in `DROP TABLE`** (BF-Q11 (a)), between its first RESTRICT
    // ask and its `X` request: a foreign key created there must still
    // refuse the drop, through the second ask. Empty in production.
    void SetBeforeDropExclusiveForTest(std::function<void()> hook) {
        before_drop_exclusive_for_test_ = std::move(hook);
    }

    // **A seam in `DROP COLUMN`** between its RESTRICT ask and the catalog
    // door's write: a RENAME COLUMN landing there must not move the drop
    // onto another column. Empty in production.
    void SetBeforeDropColumnWriteForTest(std::function<void()> hook) {
        before_drop_column_write_for_test_ = std::move(hook);
    }

    // **A seam between a collection pass and the pass that claims**
    // (`WriteWalk::CollectTargets`): a holder's rollback landing there is the
    // one a locking read can meet. Empty in production.
    void SetAfterCollectForTest(std::function<void()> hook) {
        after_collect_for_test_ = std::move(hook);
    }

    // **A seam after an `UPDATE` wrote a row** (BJ-R9), handed the row's tuple key:
    // the application count a non-idempotent `SET` makes load-bearing. A
    // literal `SET` is idempotent, so a path that applied it twice to one
    // row was invisible; the cell counts the calls instead of reading a
    // value. The hook runs on the reactor of the statement, inside its walk.
    // Empty in production.
    void SetAfterUpdateRowAppliedForTest(std::function<void(std::uint64_t)> hook) {
        after_update_row_applied_for_test_ = std::move(hook);
    }
    // **A seam between `ViewFor`'s answer and the resolution it serves**
    // (`ResolveNames`): where another core's DDL opening lands in the
    // window the generation re-check closes. Empty in production.
    void SetAfterViewForTest(std::function<void()> hook) {
        after_view_for_test_ = std::move(hook);
    }
    // **`ViewFor`'s fast path kept over a stale memo** (KG-072's close
    // removed): a cell reaching a check behind the name cache - BF-R10's
    // root check, an `ALTER`'s re-resolution under its `X` - binds through
    // the memo it holds, from before a DDL that closed after its head.
    // False in production.
    void SetStaleMemoFastPathForTest(bool on) { stale_memo_fast_path_for_test_ = on; }
    // **Two seams at a write scope's open** (EN-S2), where another core's
    // commit lands in the window between a `READ COMMITTED` statement's view
    // and its claim: after the scope is open, any claim-first claim taken
    // and its view re-minted; and, on an owned scope, right after `Begin`
    // minted its view, before that claim. Empty in production.
    void SetAfterWriteScopeForTest(std::function<void()> hook) {
        after_write_scope_for_test_ = std::move(hook);
    }
    void SetAfterBeginForTest(std::function<void()> hook) {
        after_begin_for_test_ = std::move(hook);
    }

    // The access-batch setters (AT-S7) and R6-5's in-doubt ceiling (AT-S6)
    // retired; their history is at cf889b63. A writer's wait is the lock
    // family's, under `lock_wait_fault_net_ms`, and the old key is refused
    // at startup naming it.
    // **The instance lock table** (AO-R2), borrowed and null until an
    // expeditor hands one over. Every borrow, wait and wait-for edge this
    // dispatcher takes is in it; null - a fixture's shape - borrows nothing,
    // and only a transaction holding nothing waits (AO-S3's guard), so no
    // cycle can form without a detector.
    void set_locks(txn::LockTable* locks) noexcept { locks_ = locks; }

    // **DE: where a page read leaves this core** - the disk seam
    // (`sched/disk_queue.hpp`, IO-AA-001-S2). With one, a top-level `SELECT`
    // whose head is run inline is refused a page that would have to be
    // waited for, and is run again once the queue has read it
    // (`AwaitPageRead`). Null - the default, and every
    // dispatcher a test or a tool builds without one - reads every page
    // synchronously, as before DE.
    void set_disk_queue(sched::DiskQueue* queue) noexcept { disk_queue_ = queue; }
    const sched::DiskQueue* disk_queue() const noexcept { return disk_queue_; }
    // **How many runs of one statement may be refused a page** (DE-Q11): the
    // run after the last reads synchronously. Eight covers a clustered
    // descent and an index descent missed at every level.
    static constexpr std::uint32_t kMaxMissReruns = 8;
    // The statements `max_locks_per_txn` refused since this dispatcher was
    // built - a refusal, never a truncation (AO-S6c-c).
    std::uint64_t borrow_cap_stops() const noexcept { return borrow_cap_stops_; }
    // **How many committed-after-view losses in a row earn the claim-first
    // re-run** (EN-S4's remedy). Taken at the first loss, the re-run turns
    // every loss on a hot row into a lock-table handoff - a parked waiter
    // woken on another core - where a loser that retries at once barges
    // into the unit whoever runs next; at eight writers on one row the
    // handoff convoyed (EN's close: -27%, 3.4x the lock waits). So an
    // autocommit loser barges until it is starving. 4: OLD's eight-core hot
    // row refused 0.38 a statement, so 4 in a row is about 2% of statements
    // were losses independent - a lower bound, a hot row's losses being
    // correlated. The bound is on a statement whose loss is on the row it
    // claims first; a list's other rows keep the refusal (`txn.md` §5).
    static constexpr std::uint32_t kClaimFirstAfterLosses = 4;

    // **Relations declared** (AO-S6e-b; at the bind since AT-S1): one per
    // relation per statement that was granted the relation `IS` the read
    // borrow is made of - a join counts two, and a write counts its own
    // relation. Not a wire counter and not a `SHOW META` block - it is what
    // a cell reads to say the borrow was taken at all, since a local read
    // is synchronous and nothing else can observe it while it runs. A
    // relation refused is read on and not counted, which is the
    // distinction that matters: this counts declarations granted, not
    // reads performed.
    std::uint64_t read_borrows() const noexcept { return read_borrows_; }
    // DT: the pauses this dispatcher's write walks and key loops took at a
    // slice boundary, each one resume (no cold leaf parks: DT-S0's bar). A
    // test reads it; the run queue books the time (`sched.run_queue`).
    std::uint64_t write_walk_pauses() const noexcept { return write_walk_pauses_; }
    // EU P3-K: the executions this dispatcher answered from a named
    // statement's kept chain, no compile run (`exec/kept_chain.hpp`). A
    // test reads it.
    std::uint64_t kept_chains_served() const noexcept { return kept_chains_served_; }
    // The writes this dispatcher ran on what a template's statement kept
    // (`exec/kept_write.hpp`): an `UPDATE`'s compiled SET list, an `INSERT`'s
    // typed value expressions. A test reads it.
    std::uint64_t kept_writes_served() const noexcept { return kept_writes_served_; }
    // **A call's body statements run from their kept parses** (FQ-S3,
    // `exec/template_table.hpp`): how many times a body statement took its
    // AST from one (`NoteKeptParseServed`), and the switch the cells that compare the two
    // paths turn - off, every statement parses its bound text, as before
    // FQ-S3. On in every server.
    std::uint64_t template_parses_served() const noexcept { return template_parses_served_; }
    void set_template_parses_kept(bool kept) noexcept { template_parses_kept_ = kept; }
    // **`call_yields_to_durable_commit`** (SCHED-AA-001-S4, `template.md`
    // §4): a `CALL` body gives its core one turn at a statement boundary
    // where a commit of this core is parked on a durability point the
    // durable mark already covers. Off by default, and off, a body is the
    // one poll it was and no parked commit is named. Set once, before the
    // first statement.
    void SetCallYieldsToDurableCommit(bool on) noexcept { call_yields_to_durable_commit_ = on; }
    // Which table this dispatcher records its edges in, so an assembly cell
    // can name it (AO-S4b).
    const txn::LockTable* locks() const noexcept { return locks_; }

    // **The lock family's fault net**, from `lock_wait_fault_net_ms`: the
    // retired in-doubt ceiling's quantity, re-scoped (AT-0 item 7).
    sched::MonoTimeNs LockWaitFaultNetNs() const noexcept { return lock_wait_fault_net_ns_; }
    void set_lock_wait_fault_net_ns(sched::MonoTimeNs ns) noexcept {
        lock_wait_fault_net_ns_ = ns;
    }


    // The cabin optimizer's signal collector (workplan PHY01), a setter
    // for `set_aggregate_limits`'s reason. Null - every existing construction site,
    // and any configuration without the collector - records nothing and
    // costs one predicate per successful SELECT. **So does a collector
    // whose consumer is switched off** (`CollectorOn`).
    void set_optimizer_signals(stats::OptimizerSignals* signals) noexcept {
        optimizer_signals_ = signals;
    }
    // Whether a statement does anything for the collector: there is one and
    // the controller's switch is on. **A switched-off consumer collects
    // nothing** (`docs/rules/rules.md` §3a): with it off no identity, no
    // candidate and no note is made on the collector's behalf, and what a
    // statement pays is this one relaxed load (DL-R10).
    bool CollectorOn() const noexcept {
        return optimizer_signals_ != nullptr && cabin_optimizer_enabled();
    }

    // PO8's switch, boot half (workplan PHY05): the config key seeds it,
    // SET CABIN_OPTIMIZER flips it at runtime, SHOW META reports it. The
    // consumer is PHY04's cadence task, which reads it at every batch
    // boundary.
    void set_cabin_optimizer_enabled(bool enabled) noexcept {
        cabin_optimizer_on_->store(enabled, std::memory_order_relaxed);
    }
    bool cabin_optimizer_enabled() const noexcept {
        return cabin_optimizer_on_->load(std::memory_order_relaxed);
    }

    // The access statistics this dispatcher records into: the instance's
    // where a surface handed them, its own otherwise (DA-R6).
    stats::AccessStats& access_stats() noexcept { return *access_stats_; }

    // ---- Column statistics gathered behind the workload (PLAN-AE-002-S1;
    // `docs/spec/plan-stats.md` §10) ----------------------------------------
    //
    // **One load and a return where this core has no gather** (R7): what the
    // core's log-drain tick calls. Where it has one, it looks whether the
    // instance is quiet and submits at most one step, a `maintenance` task of
    // its own that holds nothing once it returns; no statement starts a step,
    // runs one or waits for one (R1).
    void TickColumnGather(sched::Scheduler& scheduler);
    // **What the engine asks for by itself** (R14, Q12, Q13), core 0's once a
    // second under `statistics_update = auto`: at most one request, and only
    // where none runs or waits and the instance is quiet.
    void OfferColumnGather(const sched::Scheduler& scheduler);
    stats::ColumnStatistics& column_statistics() noexcept { return *column_statistics_; }
    const WarmCounters& warm_counters() const noexcept { return *warm_counters_; }
    WarmRate& warm_rate() noexcept { return warm_counters_->rate; }
    // A step's rest: this many times what it took, so a gather has at most
    // half a per cent of its core, and never under the floor (CY-Q31's 2 ms).
    static constexpr std::uint64_t kGatherRest = 200;
    static constexpr std::uint64_t kGatherRestFloorNs = 2'000'000;
    static constexpr std::uint64_t kGatherRestCeilingNs = 1'000'000'000;
    // The next look after one that found the instance busy.
    static constexpr std::uint64_t kGatherBusyRestNs = 10'000'000;
    // No step in this long and the gather ends, nothing published (R4).
    static constexpr std::uint64_t kGatherNoQuietNs = 600'000'000'000;
    // The least gap between two of the engine's gathers of one relation; what
    // makes a statistic stale is `stats::IsStale` (Q12).
    static constexpr std::uint64_t kGatherGapNs = 600'000'000'000;

    // The instance's connection cap and its counts (DJ-S1,
    // `connection_limits.hpp`), for `sys.meta`'s `connections` section and
    // `SET MAX_CONNECTIONS` (FB-S4), and null on a dispatcher no instance is
    // behind, which prints no section: it has no answer, and zeroes would be
    // one.
    void set_connection_limits(ConnectionLimits* limits) noexcept {
        connection_limits_ = limits;
    }

    // Every piece of the optimizer surface at once, as an instance hands it
    // to each core (AT-S8, `OptimizerSurface`).
    void set_optimizer_surface(const OptimizerSurface& surface) noexcept {
        set_optimizer_signals(surface.signals);
        set_plan_stats(surface.plan_stats);
        if (surface.join_order != nullptr) join_order_ = surface.join_order;
        if (surface.captured_plans != nullptr) captured_plans_ = surface.captured_plans;
        if (surface.admin_plans != nullptr) admin_plans_ = surface.admin_plans;
        if (surface.templates != nullptr) templates_ = surface.templates;
        if (surface.plan_advices != nullptr) plan_advices_ = surface.plan_advices;
        if (surface.index_stats != nullptr) {
            index_stats_ = surface.index_stats;
            index_use_cache_ = {};  // pointers into the store it replaces
        }
        if (surface.access_stats != nullptr) access_stats_ = surface.access_stats;
        if (surface.column_statistics != nullptr) column_statistics_ = surface.column_statistics;
        if (surface.warm_counters != nullptr) warm_counters_ = surface.warm_counters;
        if (surface.cabin_optimizer_on != nullptr) cabin_optimizer_on_ = surface.cabin_optimizer_on;
        cabin_view_board_ = surface.view_board;
    }


    // What the mount's recovery did, for `SHOW META` (RC09). A pointer into
    // the report the mount owns - `Expeditor::recovery_`, which outlives this
    // dispatcher - and null everywhere that mounts nothing, where SHOW META
    // then omits the block rather than printing zeroes that read as "recovery
    // ran and found nothing".
    void set_recovery(const MountRecovery* recovery) noexcept { recovery_ = recovery; }

    // The instance's backup control (BR-S2), which `BACKUP` runs through and
    // `SHOW META` reads. `Expeditor`'s, outliving every dispatcher; null
    // where nothing mounts a volume, and `BACKUP` is then refused.
    void set_backup(BackupControl* backup) noexcept { backup_ = backup; }

    // The instance's WAL archive (BR-S4), null when archiving is off: its
    // counters go into `SHOW META`, and while it is failing with the WAL
    // filesystem near full every statement that writes the log is refused
    // (BR-Q2 (a)).
    void set_archiver(const WalArchiver* archiver) noexcept { archiver_ = archiver; }

    // This core's reactor: what `SHOW META`'s group-accounting block reads
    // (`docs/spec/sched.md` §4's last bullet) and where a `WARM` puts its
    // task (`RunWarm`). It outlives this dispatcher on
    // every core. Null wherever no reactor runs the dispatcher - every
    // socket-free test - and the block is then omitted rather than printed
    // as zeroes, the rule the recovery block already follows; a
    // `WARM` is then accepted and dropped.
    void set_scheduler(sched::Scheduler* scheduler) noexcept {
        scheduler_ = scheduler;
    }

    // The assertion registry, exposed for the two things only a mount does:
    // refilling it after recovery (RC07's `ResumeAssertionsAfterRecovery`) and
    // handing it to the checkpointer as AS6a's snapshot source. Every other
    // caller reaches assertions through the write paths on this class, which is
    // why this is the only accessor and why it is not const.
    exec::AssertionEnforcer& assertions() noexcept { return *enforcer_; }

    // **The instance's registry** (AT-S5d, AT-R15), borrowed the way the lock
    // table is: `Expeditor` owns one for every core and hands it here, so a
    // write on any core is checked against the one directory each assertion
    // has. Never called leaves this dispatcher its own, which is a fixture's
    // shape and a one-core instance's. `enforcer` must outlive the dispatcher,
    // and the swap happens before the first statement - nothing reserved into
    // the registry it replaces.
    void set_assertions(exec::AssertionEnforcer* enforcer) {
        if (enforcer != nullptr) {
            owned_enforcer_.reset();
            enforcer_ = enforcer;
        } else if (owned_enforcer_ == nullptr) {
            owned_enforcer_ = std::make_unique<exec::AssertionEnforcer>();
            enforcer_ = owned_enforcer_.get();
        }
        ArmAssertionRecordBudget();
    }


    // The view's two sources (workplan PHY06), a setter for
    // `set_optimizer_signals`'s reason. Both null - every construction
    // site without the controller - and `SHOW CABIN_OPTIMIZER` then
    // reports the surface as absent rather than printing zeros wearing a
    // fresh face (SHOW ASSERTIONS' rule).
    void set_cabin_optimizer_view(const stats::CabinOptimizer* controller,
                                  const exec::CabinOptimizerExecutor* executor) noexcept {
        cabin_controller_ = controller;
        cabin_executor_ = executor;
    }

private:
    // The fold's output description (wire types and fields), sent to the
    // sink before the walk; and its rows, emitted from `aggregator` after it.
    // Shared by the fold that runs in one turn and the one the sliced walk
    // runs, so the two describe and emit alike.
    Status DescribeAggregate(ResultSink& sink, const exec::StepChain& chain,
                             std::vector<std::uint32_t>& wire_types);
    Status EmitAggregate(ResultSink& sink, exec::Aggregator& aggregator,
                         std::span<const std::uint32_t> wire_types, std::uint64_t& rows);

    // The aggregated SELECT path (docs/spec/aggregate.md AG1): the same
    // execution, with an `Aggregator` in the sink and the fold's output
    // emitted after it. `header` is the column-heading line the caller
    // already built.
    //
    // A sibling of RunAnalyze rather than a branch inside the row loop: the
    // two differ only in what consumes the rows, and a per-row `if` would
    // be paid on every row of every statement.
    // `os` is the caller's buffer, already holding the column-heading line,
    // so no second `std::ostringstream` is built (measured as most of the
    // fold's per-statement overhead, AP03).
    // `sink` is where the rows go; `text_sink` is the same object when
    // nothing else was installed, and is what the reply is taken from.
    // `borrow` as on `RunAnalyze` above (AT-R1). The sort and the counters
    // each takes are the statement's pooled scratch (`SelectScratch`).
    DispatchOutcome RunAggregated(ResultSink& sink, TextResultSink& text_sink,
                                  const exec::StepChain& chain, exec::TrailCollector* trail,
                                  const exec::TrailReplay* replay,
                                  const std::optional<StatementIdentity>& identity,
                                  const txn::Snapshot& snapshot, exec::ExecStats& stats);

    // **The success-path recording point.** Three collectors observe the
    // same moment - a completed execution - and they are called from one
    // place so a fourth cannot be added to two of the three sites. Every
    // caller reaches here only after the execution succeeded; there is
    // deliberately no failure-path form (see RecordTrail).
    // Folds a planned block's complete run into the planner's statistics
    // (docs/spec/plan-stats.md PS2, PS3).
    void RecordPlanStats(const exec::StepChain& chain, const exec::ExecStats& stats);
    // What each index step of a recorded run did, into `sys.indexes`' usage
    // counts (DF-S3, `stats/index_stats.hpp`).
    void RecordIndexUse(const exec::StepChain& chain, const exec::ExecStats& stats);
    // "(a, b): (1, 2)": an embedded primary key's columns and a row's values
    // for them, as a refusal names a key (`exec::UniqueKeyText`'s shape).
    // `body` is the row's columns after the Keystone.
    static std::string EmbeddedKeyText(const catalog::TableAccess& ta,
                                       std::span<const parser::AstValue> body);

    // **An embedded relation's row names its id by its key** (DR-S3e): `id`
    // becomes the code of `body`'s key columns (`exec::EmbeddedKeyId`) and
    // `key_byte` the first key column's byte, where the row wrote no
    // `keyidentity`. Refuses a NULL or unstorable key value, the one key
    // the form cannot name, and a `keyidentity` (`named_by_row`, in `id`)
    // that is not the row's. Out of `InsertOneRow`'s body on purpose: a
    // relation with no such key pays a test and a branch for it (DR-R9).
    Status EmbeddedRowId(catalog::Oid oid, const catalog::TableAccess& ta,
                         std::span<const parser::AstValue> body, bool named_by_row,
                         std::uint64_t& id, std::uint32_t& key_byte);
    // The duplicate's refusal on an embedded relation, said as the key the
    // client wrote: a live row holds it, or a deleted one whose key is not
    // free yet (its deleter undecided).
    static Status EmbeddedKeyHeld(const catalog::TableAccess& ta,
                                  std::span<const parser::AstValue> body, std::uint64_t id,
                                  std::uint32_t key_byte);
    // This core's counts of `index_oid`, through `index_use_cache_`; null
    // where the core's part is full, which the store counts.
    stats::IndexUse* IndexUseOf(catalog::Oid index_oid);
    // **The tuple keys a write collects through an index before it writes
    // a row** (DU; DR-S3a): the entries of `ix` between each pair of
    // `ranges`' bounds (`exec::AppendIndexRangeTupleKeys`), less the entries
    // `tests` reject and the keys outside `bound` where one is given,
    // ascending and distinct - a superset of the rows the statement can
    // write. `first` says the statement's first collection, not a resume's.
    // Then:
    //
    // - **A collection of more than `max_locks_per_txn` entries is not
    //   written from** (DU-Q2 (a)): nullopt, its read stopped one entry past
    //   the cap, a rejected entry counted, and the caller's walk answers as
    //   it did before DU. The bound is on the first collection alone: a
    //   resume is of a key loop that was inside it (`WalkCursor::walked`).
    // - It is one use of the index (DR-Q23), a range's with `ranged` and a
    //   probe's otherwise, counted where the collection is written from:
    //   the entries read and the rows the write then descends for.
    //
    // Called holding no page.
    using IndexRange = std::pair<std::span<const std::byte>, std::span<const std::byte>>;
    StatusOr<std::optional<std::vector<std::uint64_t>>> CollectWriteKeys(
        const catalog::TableAccess::IndexRef& ix, std::span<const IndexRange> ranges,
        std::span<const exec::EntryTest> tests, bool ranged, const WalkBound* bound, bool first);
    // The tuple keys a write's whole unique key names (DR-S3a): the key's
    // run, by `CollectWriteKeys`.
    StatusOr<std::optional<std::vector<std::uint64_t>>> UniqueKeyRun(
        const exec::WriteIndexKey& by_key, bool first);
    // A heap's rows in the tuple key window `bound`, as its Keystone index
    // `keystone` names them (DU-S1): `CollectWriteKeys` over that index's
    // one range. nullopt, for the walk to answer, where the collection is
    // past its bound.
    StatusOr<std::optional<std::vector<std::uint64_t>>> KeystoneWindowKeys(
        const catalog::TableAccess& ta, const catalog::TableAccess::IndexRef& keystone,
        const WalkBound& bound, bool first);
    // The rows `arm`'s index names for a write's WHERE (DU-S2):
    // `CollectWriteKeys` over the arm's bounds - one pair, or a list's pair a
    // value - inside `bound`, where the statement has one.
    StatusOr<std::optional<std::vector<std::uint64_t>>> IndexArmKeys(
        const exec::WriteIndexArm& arm, const WalkBound* bound, bool first);
    // The rows an `OR`'s branches name for a write's WHERE (PLAN-AD-001-S2;
    // `exec::WriteUnionOf`): `CollectWriteKeys`' contract over every branch
    // together `[quiet-wrong]` - one ascending, distinct collection, so a row
    // two branches name is offered once - with one bound on what is read,
    // an entry, a leaf's slot and a tuple key asked for being one each. Each
    // branch's index counts its use; a key two branches name is the first's.
    // nullopt too where a branch's index is not the relation's.
    StatusOr<std::optional<std::vector<std::uint64_t>>> UnionArmKeys(
        const catalog::TableAccess& ta, std::span<const exec::UnionBranch> branches,
        const WalkBound* bound, bool first);
    // The most a write's first collection reads (DU-Q2); a resume's, no bound.
    std::size_t WriteCollectionCap(bool first) const;
    void RecordExecution(const std::optional<StatementIdentity>& identity,
                         exec::TrailCollector* trail, const exec::StepChain& chain,
                         const exec::ExecStats& stats);

    // Ends the Waystone opt-ins naming a relation whose drop committed.
    void EndOptInsNaming(catalog::Oid oid);
    // Hands a successful execution's trail to the recorder. Shared by the
    // row-returning path and ANALYZE so the two cannot come to disagree
    // about when a trail is written.
    void RecordTrail(const std::optional<StatementIdentity>& identity,
                     exec::TrailCollector* trail);

    // Counts one execution of every step's access shape. Shared by the
    // row-returning path and ANALYZE, for the reason RecordTrail is: two
    // call sites that could disagree about when a statistic is written
    // would make the statistic mean two things.
    void RecordAccessShapes(const exec::StepChain& chain, const exec::ExecStats& stats);

    // The cabin optimizer's S1/S2 (cabin-controller.md §II.2,
    // workplan PHY01): one decayed touch per successful fingerprinted
    // SELECT, carrying the statement's page count. Beside RecordTrail and
    // RecordAccessShapes because it is the same moment - a completed
    // execution - observed by a third collector.
    void RecordOptimizerSignals(const std::optional<StatementIdentity>& identity,
                                const exec::StepChain& chain, const exec::ExecStats& stats);

    // ---- The Cabin write hook (docs/spec/cabin.md §5) --------------------
    //
    // **This is what "observed ⇒ complete" costs**, and the whole reason a
    // Cabin can be authoritative where a Waystone trail cannot: absence has
    // a witness, and this is the witness. One directory probe per cabined
    // column per write - in-memory, O(1), and skipped entirely by the
    // empty `cabin_columns` test for a relation with no Cabin.
    //
    // Every mandatory action is an **append**. Nothing is ever removed here:
    // an older snapshot may still be entitled to match a row through the
    // undo chain, so eager removal is *incorrect* and not merely
    // unnecessary. The surplus is subtracted at read time by verification.
    //
    // `values[i]` is the value of column `first_col_pos + i`: INSERT passes
    // the row's body (`first_col_pos` 1, after the tuple key) and UPDATE the whole
    // decoded row (0). `tuple_key`, `page_id` and `slot` are the tuple's identity
    // and location, already in hand at both sites, so C6's hints cost
    // nothing to produce.
    //
    // `previous`, when non-empty, is the row **before** the write, indexed
    // the same way. It is what implements §5's third row - an UPDATE that
    // did not touch the key column does nothing - and it is not an
    // optimization: appending on every write is correct (the set stays a
    // superset) but unbounded, so a relation updated often enough would
    // grow one value's set until the cap un-observed it. INSERT passes
    // nothing, having no previous row.
    //
    // Never fails: a Cabin that cannot witness a write un-observes the value
    // instead, which returns it to the authoritative scan path (§1's
    // corollary) and is always legal.
    // Whether any Cabin witnesses `access`'s writes: `NoteCabinWrite`'s own
    // early return, and the UPDATE loop's once-per-statement skip of it -
    // one test, so the skip cannot drift from what the call would do.
    bool CabinsWitness(const catalog::TableAccess& access) const noexcept {
        return cabins_ != nullptr && (!access.cabin_columns.empty() || !access.expr_cabins.empty());
    }
    void NoteCabinWrite(const catalog::TableAccess& access,
                        std::span<const parser::AstValue> values, std::uint16_t first_col_pos,
                        std::uint64_t tuple_key, PageId page_id, std::uint16_t slot,
                        std::span<const parser::AstValue> previous = {});
    DispatchOutcome HandleUpdate(std::string_view line, Session& session);

    // `DELETE FROM <t> [WHERE ...]` (docs/spec/txn.md sections 4.3, 6).
    //
    // A **delete-mark**, never a physical removal: the slot keeps its bytes
    // and gains kSlotFlagDeleted, and the deleter's id goes in the tuple's
    // writer field. That pair is the whole of DELETE in the no-xmax model,
    // and it is why an older snapshot still reads the row - it steps back
    // over the kDeleteMark undo record and finds the tuple's own payload
    // unchanged.
    //
    // **The Cabin write hook is deliberately not called here.** By
    // cabin.md section 5 removal is forbidden: an older snapshot may
    // still be entitled to match the row through the undo chain, so
    // dropping its entry would break the superset invariant. The surplus is
    // subtracted at read time, which now includes the visibility predicate.
    DispatchOutcome HandleDelete(std::string_view line, Session& session);
    // The frame UPDATE and DELETE share: open the write scope and take the
    // snapshot, or re-enter the ones a mid-walk park left on the session
    // (AO-S3b); run the walk; park again, or finish through `FinishWrite`.
    DispatchOutcome RunWalkWrite(std::string_view line, Session& session, bool is_delete);
    // The `PURGE` head: `PURGE INDEX` and `PURGE DROPPED COLUMNS`, autocommit
    // only. `PURGE FROM` is no statement (KEY-AA-001-S4; the parser refuses
    // it): a deleted row is retired unasked (`StepTombstoneRetire`).
    DispatchOutcome HandlePurge(std::string_view line, Session& session);
    // `WAYSTONE ON <select>`, `WAYSTONE OFF <select>` and `WAYSTONE OFF
    // <fetch_id>` (CF-S1b): opts a shape in to trail recording and replay, by
    // example, or out of it. Autocommit only; answers once the state it
    // reports is as durable as the session's rung promises a commit.
    DispatchOutcome HandleWaystone(std::string_view line, Session& session);
    // `PURGE DROPPED COLUMNS FROM t` (CD-S2): one whole attempt under an
    // owned DDL transaction and the relation's `IX` - the statement-epoch
    // gate, then the relation walked in batches, each dirty row cleaned in
    // place by `exec::CleanDroppedCells`. A row whose writer is not resolved
    // for every reader, or a statement still on an older schema word, is
    // returned as `purge_wait`; the rows cleaned before it stay clean.
    DispatchOutcome HandlePurgeDroppedColumns(const parser::PurgeStmt& stmt, Session& session);
    // `PURGE INDEX <name>` (DD, `instructions/v3.5.0/workorder-dd-index-entry-purge.md`):
    // a `PurgeIndexRun`, one attempt a slice, yielding between them.
    DispatchOutcome HandlePurgeIndex(const parser::PurgeStmt& stmt, Session& session);
    // `resume_from` is where a parked walk of this statement stopped
    // (AO-S3b); an inactive cursor is a first run and starts at the head,
    // which is what every caller but `DispatchAsync`'s resume passes. Not
    // defaulted, for `VisitRelation`'s `span` reason alone: a caller that
    // starts from the head says so.
    //
    // The snapshot is the *same* one the first run minted - the resumed
    // statement must not re-mint it, or the rows it already wrote and the
    // rows it has yet to reach would be read under two views.
    DispatchOutcome DeleteInner(std::string_view line, WriteScope& scope,
                                const txn::Snapshot& snapshot, WalkCursor resume_from,
                                const exec::StatementContext& context);
    //
    // `subqueries` carries the statement's scalar-subquery answers (BJ-S7): empty
    // on the first run, which fills it, and handed back on a resume, which reads
    // it, so a subquery is run once for the whole statement however often it
    // is compiled.
    DispatchOutcome UpdateInner(std::string_view line, WriteScope& scope,
                                const txn::Snapshot& snapshot, WalkCursor resume_from,
                                const exec::StatementContext& context,
                                std::vector<exec::SubqueryResult>& subqueries);
    // `UpdateInner` past its parse. `arm_target`, when set, is the one row an
    // `ON CONFLICT DO UPDATE` arm writes (CG): it replaces the WHERE's tuple
    // key lookup, the WHERE must be empty, and a lookup that cannot answer
    // is refused rather than walked - a walk under an empty WHERE would
    // write every row.
    // `typed` is a kept statement's trees (`exec/kept_write.hpp`), or null.
    DispatchOutcome UpdateParsed(const parser::UpdateStmt& stmt, WriteScope& scope,
                                 const txn::Snapshot& snapshot, WalkCursor resume_from,
                                 const exec::StatementContext& context,
                                 std::vector<exec::SubqueryResult>& subqueries,
                                 std::optional<std::uint64_t> arm_target,
                                 std::string_view statement = {},
                                 exec::KeptWrite* typed = nullptr);

    // **A write's plan** (DU-S3, DU-Q4 (a)): the administrator's plan for
    // this `UPDATE`'s or `DELETE`'s shape - the statement's own fetch id and
    // its one relation - and the variant its arguments choose, asked as a
    // one-relation `SELECT`'s is (`exec::AdminPlans::any_single`, one
    // relaxed load where no such plan is enabled). `statement` is the
    // write's text, which the variant's rule reads. Empty for a statement
    // with no fetch id or no text in hand - an `ON CONFLICT` arm.
    struct WritePlan {
        std::shared_ptr<const exec::AdminPlan> plan;
        const exec::PlanVariant* variant = nullptr;
        // The statement's own clause (FO-S1), whose one variant `plan`
        // holds: `PLAN STRICT` where `strict`.
        const parser::PlanClause* clause = nullptr;
        // `PLAN STRICT` whose pin no arm met (FO-Q2 (a)): refused before a
        // row is written, as the walk has written none.
        Status Unmet(bool declined) const {
            if (!declined || clause == nullptr || !clause->strict) return Status::OK();
            return Status::PlanUnmet(
                "PLAN STRICT: no arm this write can take for these values is of the class its "
                "pin names (byte " + std::to_string(clause->byte_offset) + ")");
        }
        // The variant's pin on the relation, or null where it states none.
        const exec::ArmPin* pin() const noexcept {
            return variant != nullptr && !variant->access.empty() && variant->access[0].pins()
                       ? &variant->access[0]
                       : nullptr;
        }
    };
    WritePlan WritePlanFor(catalog::Oid oid, std::string_view statement, const Session* session);
    // **The plan a statement ran, as a clause** (FO-S1, FO-R4, §4.2):
    // `PLAN (ORDER (...) ACCESS ... BUILD ...)` over `stmt`'s bindings, which
    // pasted onto the statement asks for the same order and arm classes.
    std::string PlanClauseOf(const exec::StepChain& chain, const parser::SelectStmt& stmt);
    // **The write's own `PLAN (...)`** (FO-S1): the clause as a one-variant
    // plan over the statement's one relation, `table` its binding, refused
    // where it is wrong on its face (FO-R3) as `CREATE PLAN ... FOR <write>`
    // refuses a variant; else, `WritePlanFor`'s answer. `kept`, a template's
    // `UPDATE`'s, answers the clause it resolved over these columns before.
    StatusOr<WritePlan> StatementWritePlan(const std::optional<parser::PlanClause>& clause,
                                           const catalog::TableAccess& ta,
                                           const std::string& table, std::string_view statement,
                                           const Session* session,
                                           exec::KeptWrite* kept = nullptr);
    // What became of it, for `sys.statement_stats` and `ANALYZE`: served,
    // or declined for this statement (CX-R2), counted either way.
    void NoteWritePlan(const WritePlan& plan, bool declined);
    // `ANALYZE`'s arm of a write its WHERE's values leave no row
    // (`exec::EmptyBy`): none.
    void NoteEmptyWrite(const catalog::TableAccess& ta, const exec::EmptyConjuncts& empty);

    // **A scalar subquery in an UPDATE's SET value** (BJ-S7, BJ-Q6): run once,
    // before the walk, through the SELECT path under the session's view, and
    // answered as a single typed value (NULL for no row). More than one row or
    // column is refused, and so is a correlated one - a per-row sub-chain under
    // the write walk's exclusive leaf would be the page-latch cycle
    // `rules.md` §3's page latch row forbids, and the view would show it this
    // statement's own earlier rows.
    StatusOr<exec::SubqueryResult> RunScalarSubquery(const parser::Expr& node,
                                                     const parser::UpdateStmt& stmt,
                                                     WriteScope& scope,
                                                     const txn::Snapshot& snapshot,
                                                     const exec::StatementContext& context);
    DispatchOutcome HandleSync();
    // BR-Q2 (a)'s refusal while the WAL archive fails and its filesystem is
    // near full, or nothing; every path that writes the log asks it.
    std::optional<DispatchOutcome> ArchiveRefusal() const;
    // BACKUP START '<label>' | COPY TO '<dir>' | STOP TO '<dir>' | ABORT |
    // STATUS (BR-S2, S5).
    DispatchOutcome HandleBackup(std::string_view line, Session& session);



    // `SELECT ... FROM sys.<view>`. Answered without the compiler: a
    // catalog view is materialized from the catalog's typed readers, not
    // walked out of pages, so it is not a relation a step can read
    // (exec/catalog_view.hpp).
    DispatchOutcome HandleCatalogView(const parser::SelectStmt& stmt, Session& session);

    // `SHOW <target> [<arg>]` and `DESCRIBE <t>`: one `SELECT` over one
    // view each (SV1), built as an AST so an argument keeps its byte.
    DispatchOutcome HandleShow(std::string_view line, std::string_view target,
                               std::string_view arg, Session& session);

    // ---- The `sys` views (src/server/sys_views.cpp) ----------------------
    //
    // One builder per view; `ReadSysView` dispatches on the registry entry.
    // `key` is the view's key literal where the statement wrote one
    // (`sys_views.hpp`), null otherwise; a schema-object view reads under
    // `view` (BO-Q2), null for unfiltered; `byte` is the view name's, which a
    // refusal that is not about a literal names.
    StatusOr<exec::CatalogView> ReadSysView(const SysViewSpec& spec, Session& session,
                                            const parser::AstValue* key, std::uint32_t byte);
    StatusOr<exec::CatalogView> TablesView(const txn::ReadView* view);
    StatusOr<exec::CatalogView> ViewsView(const txn::ReadView* view);
    StatusOr<exec::CatalogView> ObjectsView(const txn::ReadView* view);
    StatusOr<exec::CatalogView> ColumnsView(const txn::ReadView* view,
                                            const parser::AstValue* rel_name,
                                            Session& session);
    StatusOr<exec::CatalogView> TypesView();
    StatusOr<exec::CatalogView> PatternsView();
    StatusOr<exec::CatalogView> NamespacesView(const txn::ReadView* view);
    StatusOr<exec::CatalogView> IndexesView(const txn::ReadView* view);
    StatusOr<exec::CatalogView> FkeysView(const txn::ReadView* view);
    StatusOr<exec::CatalogView> AccessStatsView();
    StatusOr<exec::CatalogView> RelationStatsView();
    StatusOr<exec::CatalogView> CabinsView();
    StatusOr<exec::CatalogView> AssertionsView();
    StatusOr<exec::CatalogView> TransitionsView();
    StatusOr<exec::CatalogView> PlansView();
    StatusOr<exec::CatalogView> ExtensionsView();  // FP-S2
    StatusOr<exec::CatalogView> TemplatesView();   // FQ-S1
    StatusOr<exec::CatalogView> FunctionsView();   // FP-S2
    StatusOr<exec::CatalogView> PlanAdviceView();
    StatusOr<exec::CatalogView> LeverLogView();
    StatusOr<exec::CatalogView> StatisticsView();
    StatusOr<exec::CatalogView> StatisticsHistoryView();
    StatusOr<exec::CatalogView> ColumnStatisticsView();
    StatusOr<exec::CatalogView> StatisticsGathersView();
    StatusOr<exec::CatalogView> CabinOptimizerView(std::uint32_t byte);
    StatusOr<exec::CatalogView> LockWaitsView();
    StatusOr<exec::CatalogView> AdvisoryLocksView();
    StatusOr<exec::CatalogView> StatementStatsView();
    StatusOr<exec::CatalogView> StatementHistogramView();
    StatusOr<exec::CatalogView> RefusalStatsView();
    StatusOr<exec::CatalogView> CheckpointsView();
    StatusOr<exec::CatalogView> VolumeCensusView();
    StatusOr<exec::CatalogView> WaitEventNamesView();
    StatusOr<exec::CatalogView> WaitStatsView();
    StatusOr<exec::CatalogView> WaitHistogramView();
    StatusOr<exec::CatalogView> CommitWaitSpansView();
    StatusOr<exec::CatalogView> CommitWaitSpanHistogramView();
    StatusOr<exec::CatalogView> RunQueueWaitsView();
    StatusOr<exec::CatalogView> RunQueueHistogramView();
    StatusOr<exec::CatalogView> TxnHistogramView();
    StatusOr<exec::CatalogView> SessionWaitsView();
    StatusOr<exec::CatalogView> AshView();
    StatusOr<exec::CatalogView> SessionStateView();
    StatusOr<exec::CatalogView> PageSlotsView(const parser::AstValue& page_id);
    StatusOr<exec::CatalogView> MetaView();
    // The clustered root a relation's anchor names, or its descriptor page.
    StatusOr<PageId> CurrentRootOf(const catalog::SysTableRow& row);
    // `sys.meta`'s fields: each section's `key=value` tokens.
    std::vector<std::pair<std::string_view, std::string>> MetaSections();

    // A full ordered scan of the relation, whichever storage it uses. Both
    // walk sibling/next links left to right, so the row order is identical.
    //
    // `page_access` must be kWrite whenever `fn` modifies a tuple - UPDATE
    // and DELETE scan through here - and kRead otherwise, which keeps a
    // SELECT from dirtying every page it reads (page_store.hpp). `fn`
    // returns storage::VisitControl: kStop ends the scan successfully.
    //
    // `cursor` is the resume position (AO-S3b): null for a walk that cannot
    // park (every read walk), otherwise in **and** out - read to start
    // where a parked walk stopped, written when this walk stops. Not
    // defaulted: a caller that cannot park says so by passing null.
    //
    // `bound`, where given, is the tuple keys the walk visits (DU-S1,
    // `WalkBound`): a btree's walk seeks to its low key and ends at the
    // first key at or past its high one, and `fn` is asked of no row
    // outside it. **A heap's walk ignores it** - its pages are in no key
    // order (invariant 4) - and visits every row, which is the same answer
    // because the bound is a superset of what `fn` can pass.
    //
    // `slice`, when set, is where the walk gives its core back (DT,
    // `WalkSlice`): it then needs `cursor`, which is where a pause leaves
    // the walk's place. `probe`, when set, is asked of each leaf before it
    // is fetched under `page_access` (`LeafProbe`), and of no row outside
    // `bound`.
    Status VisitRelation(
        const catalog::TableAccess& access, storage::PageAccess page_access,
        const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&,
                                                            std::uint16_t)>& fn,
        WalkCursor* cursor, const WalkBound* bound = nullptr, WalkSlice* slice = nullptr,
        const LeafProbe* probe = nullptr);

    // The btree walk behind `VisitRelation`, and its resume shape: a resume
    // descends by key rather than returning to a remembered leaf, which is
    // what makes it safe against a split that happened while the statement
    // was parked (`WalkCursor`, `session.hpp`).
    Status WalkBtreeLeaves(
        PageId root, storage::PageAccess page_access,
        const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&,
                                                            std::uint16_t)>& fn,
        WalkCursor* cursor, const WalkBound* bound = nullptr, WalkSlice* slice = nullptr,
        const LeafProbe* probe = nullptr);
    // A heap's walk (DN): its data pages from the head in page order, a
    // resume at the page and slot it stopped at.
    Status WalkHeapPages(
        const catalog::TableAccess& access, storage::PageAccess page_access,
        const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&,
                                                            std::uint16_t)>& fn,
        WalkCursor* cursor, WalkSlice* slice = nullptr, const LeafProbe* probe = nullptr);

    // Logs an insert **under the holds its placement handed out** (AT-S21,
    // `wal.md` §8-1), released here once the row's record is stamped - and
    // before an own transaction's commit, whose durability wait must not run
    // under a latch. The record set is the file header's: the spills, the
    // index entries, then the row (BTREE_INSERT, or one BTREE_SPLIT carrying
    // it; BD-R3 E2, BD-R12) -
    // spills before the row so replay never reaches a pointer that resolves
    // to nothing (rule-fixed-length-tuple.md §5). With no WAL it logs
    // nothing and a split's grown root is still published.
    //
    // `own_txn` false means a TransactionManager owns the transaction and
    // logged TXN_BEGIN; this emits only the page records and leaves
    // TXN_COMMIT and its durability wait to EndWrite(). `owner_oid` (page.md
    // §2a) rides every PAGE_INIT so redo re-stamps what the live path did.
    // `spills` is the manager-less path's: with a manager each spill was
    // noted and logged at its append (`SpillLogFor`).
    //
    // A failure is reported to the client and the tuple stays in the frame:
    // a lost write on a crash, not a wrong answer now.
    Status LogInsert(storage::InsertPlacement& placed,
                     std::span<const std::byte> tuple, std::uint64_t trx_id,
                     std::uint64_t owner_oid, PageId anchor_page_id,
                     const std::vector<exec::AppendedSpill>& spills,
                     const std::vector<exec::IndexWrite>& index_writes = {},
                     bool own_txn = true, bool heap_rel = false);

    // A clustered split's one BTREE_SPLIT record and, when it grew the tree
    // a level, the root's publication **inside that record**: the anchor's
    // slot is staged under the split's holds and imaged with its pages, then
    // adopted in memory once the record is appended. A log cut therefore
    // keeps the split and its root together or neither. With no log the
    // slot is still written and adopted.
    Status LogSplit(storage::InsertPlacement& placed, std::uint64_t txn_id, catalog::Oid oid,
                    PageId anchor_page_id);

    // The record both trees' splits take: `pages` as one BTREE_SPLIT and,
    // when `new_root` is set, the anchor staged into it and the root
    // adopted after the append (`index_oid` 0 is the clustered root).
    // `anchor_pin` is the split's pin on the anchor, released once staged;
    // `held` the pages the split still holds, imaged through those holds.
    Status LogTreeSplit(std::span<const PageId> pages, std::span<const storage::PageRef> held,
                        std::uint64_t txn_id,
                        catalog::Oid rel_oid, std::uint64_t index_oid, PageId new_root,
                        PageId anchor_page_id, storage::UnlatchedPin* anchor_pin);

    // What a `WHERE id = <const>` statement should do instead of scanning.
    // The three cases are distinct because the *authority* of the answer
    // differs:
    //
    //   kScan    no shortcut: the descent failed (a corrupt page). Scan; the
    //            scan reaches the leaves by their sibling links and is
    //            authoritative.
    //   kAt      look at this (page, slot) - a btree descent, which is
    //            authoritative - through `at.leaf`, held **exclusive** for
    //            a caller that writes the slot (btree.hpp `Location`) and
    //            shared under `kRead`, for the one that does not: a locking
    //            read's claim pass.
    //   kAbsent  **no such row**, on authority.
    struct TupleKeyLookup {
        enum class Kind { kScan, kAt, kAbsent };
        Kind kind = Kind::kScan;
        btree::Location at;
    };
    TupleKeyLookup LocateByTupleKey(const catalog::TableAccess& access, std::uint64_t tuple_key,
                                    storage::PageAccess leaf = storage::PageAccess::kWrite);

    // The row-relocation callback a rollback needs when a leaf division has
    // moved rows this transaction wrote (txn/manager.hpp's RowLocator).
    // Built per abort, never stored on the manager - see the definition.
    txn::TransactionManager::RowLocator RowLocatorForRollback();

    // Diagnostics. Levels are chosen so the default (info) is quiet under
    // load: DDL and SYNC are Info because they are rare and consequential,
    // a completed query is Debug, and the per-tuple heap events are Trace.
    // Enabling trace on a busy server costs a write() per tuple - it is a
    // development tool, not an operating mode.
    // Dispatch() wraps this to time it and log the outcome once, in one
    // place, rather than at every return of every handler.
    DispatchOutcome DispatchInner(std::string_view line, Session& session);

    bool logging(LogLevel level) const noexcept {
        return log_ != nullptr && log_->enabled(level);
    }
    sched::MonoTimeNs NowNs() const noexcept { return clock_ == nullptr ? 0 : clock_->Now(); }

    SuperBlock& superblock_;
    catalog::Catalog& catalog_;
    storage::PageStore& page_store_;


    // Whether the statement running right now can park (set by
    // `DispatchAsync`, never by `Dispatch`). One statement runs at a time
    // per core (sched.md §3), which is what makes a member the right place
    // for it - the same argument `pending_commit_lsn_` makes one line up.
    bool may_park_ = false;

    // Whether the running statement's entry point re-runs a structural
    // refusal without parking (`Dispatch`'s blocking BA-S14 loop, under
    // `RerunScope`), so `EndWrite` keeps the note for it as it does under
    // `may_park_`.
    bool reruns_structural_ = false;

    // **`EndWrite` withheld an explicit transaction's poison for a
    // structural re-run** (BA-S14). Read where the re-runs give up: only a
    // statement whose poison was withheld is poisoned there - a read never
    // poisons, so its refusal at the deadline must not either. Which
    // statements re-run at all is `EndWrite`'s call, made by clearing
    // `storage::StructuralRefusalNoted()` for any it ends otherwise.
    bool structural_poison_withheld_ = false;
    // KEY-AA-001-Q12 (a): the horizon an autocommit `INSERT` on a heap must
    // wait out before its named key is free; handed to its outcome's
    // `purge_wait` by `HandleInsert`, which resets it at every statement.
    std::optional<DispatchOutcome::PurgeWait> heap_rebind_wait_;
    sched::DiskQueue* disk_queue_ = nullptr;  // DE; see `set_disk_queue`

    // **`strict` commits parked before their publish** (BA-S7 part 2,
    // BA-Q3 (b)). A commit that may park stages its record for the writer
    // (`TransactionManager::CommitDeferred`), holds its marker, and leaves
    // its second half here; the statement then parks on durability like a
    // `group` commit. Whoever first finds the record durable runs the
    // second half - the parked statement on its kick, or `Dispatch`'s
    // synchronous wait on its own core's marker, which could otherwise wait
    // for a statement that cannot run until it returns. In LSN order, since
    // the writer's watermark only rises. This core's alone.
    //
    // **Each entry names the statement that staged it** (BA-S15): another
    // statement of this core can run inside a `SELECT`'s walk, or inside any
    // park, and stage its own; `DispatchAsync` parks on its own entry only.
    struct DeferredCommit {
        wal::Lsn lsn = wal::kNoLsn;
        txn::Transaction* txn = nullptr;
        std::uint64_t statement = 0;
    };
    std::vector<DeferredCommit> deferred_commits_;

    // **This core's commits parked on a durability point, each by the LSN
    // it waits for** (SCHED-AA-001-S4): what a `CALL` body asks at a
    // statement boundary (`ParkedCommitIsDurable`). Named only under
    // `call_yields_to_durable_commit`; read and written on this core's
    // reactor alone. Unordered - a park ends by its value - and as long as
    // the core has commits parked at once.
    std::vector<wal::Lsn> parked_commits_;
    bool call_yields_to_durable_commit_ = false;
    // A commit's park, named for its length: constructed before the wait
    // and destroyed at its resume, or with a frame dropped at the park
    // (`~CoreRuntime` discards its tasks while the dispatcher stands).
    class ParkedCommit {
    public:
        ParkedCommit(CommandDispatcher& owner, wal::Lsn lsn)
            : owner_(owner), lsn_(lsn), named_(owner.call_yields_to_durable_commit_) {
            if (named_) owner_.parked_commits_.push_back(lsn_);
        }
        ~ParkedCommit() {
            if (!named_) return;
            std::vector<wal::Lsn>& parked = owner_.parked_commits_;
            if (const auto at = std::find(parked.begin(), parked.end(), lsn_); at != parked.end()) {
                *at = parked.back();
                parked.pop_back();
            }
        }
        ParkedCommit(const ParkedCommit&) = delete;
        ParkedCommit& operator=(const ParkedCommit&) = delete;

    private:
        CommandDispatcher& owner_;
        wal::Lsn lsn_;
        bool named_;
    };
    // Whether a parked commit of this core would resume at its next poll:
    // the lowest LSN parked is durable, or the log has stopped and every
    // wait ends with its refusal. The wait's own predicate, asked of the
    // one park it is true of first.
    bool ParkedCommitIsDurable() const noexcept;
    // **A pause is its statement's only wait** (DT): a blocker or a relation
    // wait an earlier ask recorded is dropped, its wake with it, before the
    // statement's body returns a pause - the resume would overwrite the note
    // with its registration still in the table.
    void DropWaitNotesForPause();

    // Both commit arms' deferred tail: the statement parks on `lsn`, and
    // `FinishDeferredCommits` owns `txn` from here.
    void DeferCommit(txn::Transaction* txn, wal::Lsn lsn);

    // Whether a commit of `txn` here takes the deferred path: `strict`, a
    // statement that may park, an instance whose `strict` commits defer
    // (`WalManager::DefersStrictCommits`: above one core), and no catalog
    // write in the transaction, whose second half `EndDdlScope` owns.
    bool DefersCommit(std::uint64_t txn_id) const;
    // A refused durability wait's answer (EL-S1): `UnknownOutcome` unless
    // the wait staged no record of its own.
    static Status CommitDurabilityRefusal(const Status& refused, bool wrote_nothing);
    // EQ-R2: parks the statement until the log is durable up to `seen`, the
    // highest commit LSN a no-write transaction's views covered, at a rung
    // that promises durability.
    void AwaitSeenDurable(wal::Lsn seen);
    // E2 (KG-458): parks a statement answered off a key another commit
    // holds - an `AlreadyExists` refusal, a row `ON CONFLICT DO NOTHING`
    // skipped - until the log is durable up to the commit ceiling read
    // here, which is at or above every commit the answer rests on.
    void AwaitObservedCommitDurable();

    // Runs the second half of every deferred commit whose record is
    // durable, in order. Once the log is stopped, every one whose record is
    // not durable is aborted instead: D1 never publishes a commit that is
    // not durable, and a failed sync aborts on both paths (txn.md §6). The
    // statement answers with the refusal (`DispatchAsync`).
    void FinishDeferredCommits();

    // **The allowance, taken and given back structurally** (AO-S6d): a
    // hand-placed set/clear pair is silently wrong the day a `co_await` or
    // an early `co_return` lands between them, and the statement's dispatch
    // and re-runs sit beside suspension points. Restores rather than clears.
    class MayParkScope {
    public:
        // `statement` is the `DispatchAsync` call this window belongs to,
        // which a deferred commit staged inside it is stamped with.
        MayParkScope(CommandDispatcher& owner, bool allowed, std::uint64_t statement) noexcept
            : owner_(owner), saved_(owner.may_park_), saved_statement_(owner.parking_statement_) {
            owner_.may_park_ = allowed;
            owner_.parking_statement_ = statement;
        }
        ~MayParkScope() {
            owner_.may_park_ = saved_;
            owner_.parking_statement_ = saved_statement_;
        }
        MayParkScope(const MayParkScope&) = delete;
        MayParkScope& operator=(const MayParkScope&) = delete;

    private:
        CommandDispatcher& owner_;
        bool saved_;
        std::uint64_t saved_statement_;
    };
    // `reruns_structural_`, taken and given back the same way.
    class RerunScope {
    public:
        explicit RerunScope(CommandDispatcher& owner) noexcept
            : owner_(owner), saved_(std::exchange(owner.reruns_structural_, true)) {}
        ~RerunScope() { owner_.reruns_structural_ = saved_; }
        RerunScope(const RerunScope&) = delete;
        RerunScope& operator=(const RerunScope&) = delete;

    private:
        CommandDispatcher& owner_;
        bool saved_;
    };
    // BA-S14's re-run test, shared by both entry points: a structural
    // refusal of a statement `EndWrite` kept the note for, inside the
    // statement's one deadline (`deadline_ns`, set at the first refusal).
    // Counts the re-run it admits, and rewinds the session's result sink for
    // it (CE-A1); declines one whose rows a client may already have read
    // (CE-R4).
    // **DE: the park for `out->page_wait`, and the run after it.** Rewinds
    // the session's sink, hands the page to the disk queue, parks under
    // `io.page_read` until the read is made - or the statement's deadline
    // passes, or its cancel flag is raised, after either of which no later
    // run of this statement is refused a page - and runs `line` again.
    // Called only where `disk_queue_` is set and the statement may park.
    sched::Coro AwaitPageRead(std::string_view line, Session* session, DispatchOutcome* out,
                              sched::MonoTimeNs* statement_deadline_ns);
    // The bookkeeping both entry points share before a statement is run
    // again for a page: takes `out->page_wait`, rewinds the session's sink,
    // counts the refused run. Returns the page, or `kInvalidPageId` where a
    // row had already left - `*out` is then the refusal, and nothing is run.
    PageId BeginMissRerun(Session& waiting, DispatchOutcome* out);
    // **No wait is pending, so a park still on `waiting` is one nothing
    // will resume**: a re-run enters through `DispatchInner`, whose gates
    // answer before the handler whose resume branch takes the park back.
    // Its scope is ended here with the gate's refusal as the answer, on
    // either entry point - `Dispatch` parks too since DT, for a walk's pause.
    void EndStrandedPark(Session& waiting, DispatchOutcome* out);
    // **DT: a write's walk paused between two leaves, and here its
    // statement gives the core back** - one yield - then runs `line` again,
    // which resumes the walk from `Session::parked_write`. Takes
    // `out->walk_pause`.
    sched::Coro AwaitWalkPause(std::string_view line, Session* session, DispatchOutcome* out);
    // **A cancel taken at a write's pause** (DT §2.4): where `waiting`'s
    // flag is set it is taken - one cancel, one statement - the park's scope
    // is ended and `*out` becomes `Cancelled`. In autocommit the statement's
    // transaction is aborted; inside an explicit one the transaction is
    // failed, as a walking `SELECT`'s cancel leaves it. False where no
    // cancel is pending.
    bool CancelPausedWalk(Session& waiting, DispatchOutcome* out);
    // The slice a write's walk runs under for `scope` (`WalkSlice`): none
    // where there is no transaction to keep open across a pause, no lock
    // table to hold the relation by (DT-R7) or no driver that resumes one.
    WalkSlice WriteSliceFor(const WriteScope& scope, bool resumed) const;
    // What a paused walk's statement answers: the mid-walk park's outcome,
    // carrying the pause. **The relation's `IX` first** (DT-R7,
    // `[quiet-wrong]`): a walk that has claimed no row holds nothing a DDL
    // waits for, and it resumes by key. A refusal of that ask is the
    // statement's, which then wrote nothing.
    DispatchOutcome PausedWalk(const WriteScope& scope, catalog::Oid oid, WalkCursor cursor,
                               std::uint32_t rows_done);
    // Whether a `SELECT` body about to run inline for `session` may be
    // refused a page (DE-Q10's conditions the dispatcher can see): a reader
    // to hand the page to, a statement the caller can run again here, fewer
    // than `kMaxMissReruns` runs refused, and no row handed on yet.
    bool MissRefusalAdmitted(const Session& session) const noexcept;

    bool StructuralRerunDue(const DispatchOutcome& out, Session* session,
                            sched::MonoTimeNs& deadline_ns);
    // DX-S2's: a statement refused a frame (`DispatchOutcome::pool_wait`) is
    // re-run once a drain holding nothing has written something back,
    // inside the statement's deadline. `attempt` is the wait's `p1`.
    bool PoolRerunDue(const DispatchOutcome& out, Session* session,
                      sched::MonoTimeNs& deadline_ns, std::uint64_t attempt);
    // What both re-runs ask before they run again: no row has left, and the
    // statement's one deadline (set here on its first ask) is not past.
    // Admitted, it rewinds the session's sink: a re-run starts with no rows.
    bool RerunAdmitted(Session* session, sched::MonoTimeNs& deadline_ns);
    // The `DispatchAsync` call whose synchronous window is running, and the
    // last one issued (`MayParkScope`, `DeferredCommit::statement`).
    std::uint64_t parking_statement_ = 0;
    std::uint64_t last_statement_ = 0;
    Logger* log_;
    const sched::Clock* clock_;
    wal::WalManager* wal_;
    // The **server's** class - the bottom rung of §9's chain. Never read
    // by a commit path directly: `effective_durability_` below is what a
    // commit is owed, and it is this one only for a session that overrode
    // nothing.
    wal::DurabilityClass durability_;

    // The class the statement now in flight commits under
    // (`Session::EffectiveDurability`), stamped once at the top of
    // `DispatchInner` and read by every ack-timing site beneath it.
    //
    // A member because one statement runs at a time on a core (sched.md
    // §3), so `LogInsert` and `AwaitDdlDurability` need no `Session&` and
    // no second copy of the precedence chain. Initialised to the server's
    // class.
    wal::DurabilityClass effective_durability_ = durability_;

    // The per-statement work ceiling, from `max_rows_touched`. Held by
    // value and handed to each execution, which takes its own copy - so
    // one statement's spend never carries into the next.
    exec::Budget budget_;
    // `join_order` and the captured plans of `fixed` (CX-S0). **The
    // instance's** where an `OptimizerSurface` handed them - a `SET
    // JOIN_ORDER` on any core flips the one value every core's next compile
    // reads, and every core captures into and runs from the one table; a
    // dispatcher handed none points at its own.
    std::atomic<exec::JoinOrder> own_join_order_{exec::JoinOrder::kPlanned};
    std::atomic<exec::JoinOrder>* join_order_ = &own_join_order_;
    exec::CapturedPlans own_captured_plans_;
    exec::CapturedPlans* captured_plans_ = &own_captured_plans_;
    // The administrator's plans (CX-S1b), on the same terms.
    exec::AdminPlans own_admin_plans_;
    exec::AdminPlans* admin_plans_ = &own_admin_plans_;
    exec::TemplateTable own_templates_;  // FQ-S2; see `template_table`
    exec::TemplateTable* templates_ = &own_templates_;
    // `ADVISE PLAN`'s rows (CX-S7), on the same terms.
    exec::PlanAdvices own_plan_advices_;
    exec::PlanAdvices* plan_advices_ = &own_plan_advices_;
    // `sys.indexes`' usage counts (DF-S3), on the same terms.
    stats::IndexStats own_index_stats_;
    stats::IndexStats* index_stats_ = &own_index_stats_;
    // `sys.access_stats`' shapes (DA), on the same terms; a part allocates
    // its table at its first record, so the fallback costs nothing once the
    // instance's replaces it.
    stats::AccessStats own_access_stats_;
    stats::AccessStats* access_stats_ = &own_access_stats_;

    // The instance's column statistics, or this dispatcher's own; and the
    // gather this core runs, touched by its reactor alone: a gather never
    // moves between cores, so it lives where it runs.
    struct ColumnGatherRun {
        ColumnGatherRun(stats::GatherRequest request, std::uint32_t core)
            : gather(request.relation, request.columns) {
            record.request = std::move(request);
            record.core = core;
        }
        exec::ColumnGather gather;
        stats::GatherRecord record;
        std::vector<stats::ColumnStatistic> results;
        std::uint64_t writes_at = 0;
        std::uint64_t next_ns = 0;      // no step before this
        std::uint64_t advanced_ns = 0;  // when a step last got somewhere
        std::optional<sched::DiskQueue::Ticket> warm;
        bool step_queued = false;
        bool ended = false;  // its record is whole, and waits for the store
    };
    void StepColumnGather(const sched::Scheduler& scheduler);
    Status StepGatherPages(ColumnGatherRun& run, bool& advanced);
    void EndColumnGather(ColumnGatherRun& run, stats::GatherState state, std::string detail);
    std::optional<stats::GatherRequest> StaleColumns(catalog::Oid relation, std::uint64_t now_ns);
    stats::ColumnStatistics own_column_statistics_;
    stats::ColumnStatistics* column_statistics_ = &own_column_statistics_;
    std::size_t live_warms_ = 0;  // this core's `RunWarm` tasks
    WarmCounters own_warm_counters_;
    WarmCounters* warm_counters_ = &own_warm_counters_;
    std::unique_ptr<ColumnGatherRun> gather_run_;
    GatherLook gather_look_;
    // Core 0's walk of the relations, one list a round.
    GatherLook offer_look_;
    std::vector<catalog::Oid> offer_relations_;
    std::size_t offer_next_ = 0;
    std::uint64_t offer_round_ns_ = 0;
    // **This core's counts of the indexes it last read through**, direct
    // mapped by oid: a pointer into `index_stats_`'s part of this core, which
    // holds for the store's life (`stats/index_stats.hpp`), so a repeated
    // read of an index adds through it with no latch and no lookup. A slot
    // names another index after a collision and is filled again.
    struct IndexUseSlot {
        catalog::Oid oid = 0;
        stats::IndexUse* counts = nullptr;
    };
    std::array<IndexUseSlot, 8> index_use_cache_{};
    // `set_plan_stats`': the instance's store, and this core's view of it.
    stats::PlanStats* plan_stats_ = nullptr;
    stats::PlanStatsSource plan_source_;
    // This core's join order memo (CC-S4).
    exec::PlanMemo plan_memo_;

    // AG11's caps, handed to every fold this dispatcher runs, from the
    // `aggregate_max_groups` / `aggregate_max_distinct` config keys (spec
    // §6's defaults when unset). Held by value for `budget_`'s reason.
    exec::AggregateLimits aggregate_limits_;

    // The fold, **reused rather than constructed per statement** (AP03):
    // building one per statement cost about 4 us of server CPU on a tuple key
    // lookup, nearly all of it buffer allocation.
    //
    // `Reset` points it at each statement's spec and labels, which live on
    // that statement's chain - so between statements it holds pointers that
    // are not valid, and nothing may read it there. That is the same
    // contract the pooled trail collector has with `Clear()`.
    exec::Aggregator aggregator_;

    // `sort_max_rows` - how many rows one sort may hold before the
    // statement is refused. A cap, not a budget: it never truncates.
    std::size_t sort_max_rows_ = exec::kDefaultSortMaxRows;

    // Where a successful SELECT reports the tuples it found, or null when
    // nothing is recording - which is a valid production configuration
    // (`waystone_recording = off`) and the default here, so every
    // socket-free unit test stays recorder-free too.
    //
    stats::TrailRecorder* recorder_ = nullptr;

    // Whether a SELECT may be served from a previously recorded trail
    // (`waystone_replay`). Independent of `recorder_`: replaying trails
    // while recording no new ones is a legitimate configuration, and it is
    // one of the five the advisory-contract suite compares.
    //
    // **Turning this on cannot change a reply.** A trail supplies only a
    // location, which is then read and filtered by the same code a
    // descent's location would have been, and every entry is validated
    // first (invariants 8, 9). Defaults off.
    bool replay_enabled_ = false;

    // **A `SELECT`'s scratch, pooled rather than owned** (BA-S15). The
    // trail collector reserves a whole trail's worth of room - an 8 KB
    // malloc per query if built per statement - and the replay index, the
    // output sort and the per-step counters keep their buffers the same
    // way. They were one set of dispatcher members while one statement ran
    // at a time on a core; since BA-S15 several `SELECT` walks of one core
    // can be suspended at once, so each `SelectRun` borrows a set here and
    // gives it back when it ends. The pool grows to the most walks this
    // core has had suspended together and keeps them.
    //
    // The output sort (OB4) and the counters are here for the same reason:
    // `Reset` points the sort at one statement's keys, and between
    // statements it holds a buffer nothing may read; a statement that wrote
    // no `ORDER BY`, or whose order the compiler elided, leaves it inactive.
    struct SelectScratch {
        exec::TrailCollector trail{stats::kMaxTrailEntries};
        exec::TrailReplay replay;
        exec::OutputSort sorter;
        exec::ExecStats stats;
    };
    std::vector<std::unique_ptr<SelectScratch>> select_scratch_pool_;
    // **A fold that may give its core back owns its aggregator** (EH-R7):
    // `aggregator_` above serves the folds that run to their end in one
    // turn, and a fold handed to the sliced walk takes one of these, held by
    // its `SelectRun` and returned when it ends - reused, so a fold pays the
    // buffers' allocation once per pooled aggregator, not per statement.
    std::vector<std::unique_ptr<exec::Aggregator>> aggregator_pool_;
    friend class SelectRun;
    friend class SuspensionHold;
    friend class BuildRun;
    friend class IndexBuildRun;
    friend class DeclarationBuildRun;
    friend class GatherRun;
    friend class PurgeIndexRun;
    friend class PurgeColumnsRun;
    friend class ConvertColumnRun;
    template <typename Build>
    friend class DeclarationBuildRunOf;

    // Whether a successful SELECT records its access shapes
    // (`access_statistics`). Defaults **on**: a history that starts when
    // someone enables it does not exist when `SHOW ACCESS` or CREATE
    // CABIN's no-filter warning asks for it (docs/spec/heap-and-tuple.md §7).
    bool access_stats_enabled_;

    // The instance's Cabin store, or null when cabins are switched off
    // (`cabins = off`, and the default here), so "identical replies with
    // cabins on and off" is a property of the structure rather than of the
    // test data.
    stats::CabinStore* cabins_ = nullptr;

    // `SetReclaimCounters`'; null outside an assembled instance.
    const ReclaimCounters* reclaim_counters_ = nullptr;
    // BF-R9's two, null outside an assembled instance.
    StatementEpochs* epochs_ = nullptr;
    PageReclaimer* reclaim_queue_ = nullptr;
    const VolumeCensus* mount_census_ = nullptr;
    const wal::CheckpointGate* checkpoint_gate_ = nullptr;
    exec::HeapSpace* heap_space_ = nullptr;
    exec::HeapSpace own_heap_space_;
    exec::RetireQueue* retire_queue_ = nullptr;
    exec::RetireQueue own_retire_queue_;
    bool retire_on_insert_ = true;
    bool unlink_emptied_leaves_ = false;  // BTREE-AB-001 F3
    sched::UnitStamps* unit_stamps_ = nullptr;
    std::function<void()> retire_seam_for_test_;
    std::deque<exec::HeapSlotRelease> heap_releases_;  // front: the next step's
    exec::HeapReleaseCounts last_heap_release_;
    // A relation whose last job failed or gave nothing back (`StepHeapRelease`):
    // the steps it waits, the step its next job is due at, and the failure the
    // caller was told. Gone at the first job that gets something done.
    struct HeapReleaseWait {
        std::uint32_t steps = 0;
        std::uint64_t due = 0;
        StatusCode told = StatusCode::kOk;
    };
    static constexpr std::uint32_t kHeapReleaseMaxWait = 64;  // 3.2 s of the 50 ms tick
    std::unordered_map<std::uint32_t, HeapReleaseWait> heap_release_waits_;
    std::uint64_t heap_release_steps_ = 0;
    std::optional<exec::IndexPurgeDriver> index_purge_;
    bool count_key_updates_ = false;
    // Statement heads open on this core: only the outermost publishes.
    int epoch_depth_ = 0;
    // Whether a DDL was open anywhere when the last statement head read the
    // count, before it revalidated (`ViewFor`).
    bool ddl_open_at_head_ = false;
    EpochSeam epoch_seam_at_ = EpochSeam::kBeforePublish;
    std::function<void()> epoch_seam_for_test_;
    std::function<void()> before_drop_exclusive_for_test_;
    std::function<void()> before_drop_column_write_for_test_;
    std::function<void(std::uint64_t)> after_update_row_applied_for_test_;
    std::function<void()> after_collect_for_test_;
    std::function<void()> after_view_for_test_;
    bool stale_memo_fast_path_for_test_ = false;
    std::function<void()> after_write_scope_for_test_;
    std::function<void()> after_begin_for_test_;
    // **What an open transaction's drops owe** (BF-R9): recorded when the
    // drop's catalog write succeeds, queued by `EndDdlScopeById` at the
    // transaction's commit, and forgotten at its other endings.
    struct OwedDrop {
        std::uint64_t txn_id = 0;
        catalog::Oid oid = 0;
        catalog::PendingRoots roots;
        // A view's drop (DP-S2): it owes no page, only the plans, statistics
        // and opt-ins made through the view to forget.
        bool view = false;
    };
    std::vector<OwedDrop> owed_drops_;
    // **What an open transaction's index DDL may orphan** (BY-R2): a
    // `DROP INDEX`'s tree, queued at the transaction's commit, and a
    // `CREATE INDEX`'s logged tree, queued at any other ending. A create that
    // failed after its slot went down records nothing; the next mount's
    // owed-slot scan finds it (BY-R1).
    struct OwedIndex {
        std::uint64_t txn_id = 0;
        catalog::Oid rel_oid = 0;
        PageId anchor = kInvalidPageId;
        catalog::Oid index_oid = 0;
        bool created = false;  // queued at a rollback, not at a commit
    };
    std::vector<OwedIndex> owed_indexes_;
    // **What an open transaction's `CREATE TABLE` owes if it does not
    // stand** (DV-S2): the relation's roots, from the moment its anchor
    // exists, queued by `EndDdlScopeById` at every ending but a commit - and
    // at a commit too when the create itself failed, which no row names.
    struct OwedCreate {
        std::uint64_t txn_id = 0;
        catalog::Catalog::PendingReclaim made;
        bool failed = false;
    };
    std::vector<OwedCreate> owed_creates_;

    // The live assertions and their reservation bookkeeping (workplan
    // AST06/AST07): CREATE ASSERTION's build moves its LiveAssertion in
    // here, DROP evicts it, the three write paths check and reserve through
    // it, and the commit/abort hooks below settle what a transaction
    // reserved. **The instance's since AT-S5d** when `set_assertions` is
    // handed one, this dispatcher's own otherwise (assertion.md §6.1). The
    // entry *pages* are durable; this registry is the memory-resident half a
    // restart loses until recovery replays it (AST05's fold) - and SHOW
    // ASSERTIONS derives `enforcing` from its presence, so the loss reports
    // itself instead of hiding.
    std::unique_ptr<exec::AssertionEnforcer> owned_enforcer_ =
        std::make_unique<exec::AssertionEnforcer>();
    exec::AssertionEnforcer* enforcer_ = owned_enforcer_.get();

    // The commit a write path staged and did not wait for, read out at the
    // end of DispatchAndStage(). One statement runs at a time on a core, so
    // this cannot hold two.
    wal::Lsn pending_commit_lsn_ = wal::kNoLsn;
    // `DispatchOutcome::pending_wrote_nothing`, on the same terms.
    bool pending_wrote_nothing_ = false;
    // An `ON CONFLICT DO NOTHING` of this statement skipped a row for a key
    // that is held (E2, KG-458): cleared at the statement's head, read at
    // its end, and carried across a `CALL`'s dispatches by its run.
    bool conflict_skipped_ = false;

    // Per-statement members, on `pending_commit_lsn_`'s terms (one statement
    // at a time on a core), zeroed at the top of `DispatchAndStage` and read
    // out at its end. `blocking_writer_` is the undecided transaction that
    // refused this statement, `blocked_tuple_key_` the row it holds, and
    // `statement_trail_mark_` the transaction's trail length when this
    // statement's write scope opened - which says whether the statement
    // wrote anything before it was refused, so whether a re-run is a repeat
    // or a second application.
    std::uint64_t blocking_writer_ = 0;
    std::uint64_t blocked_tuple_key_ = 0;
    // The three blocker members back to "no blocker".
    void ClearBlocker() noexcept {
        blocking_writer_ = 0;
        blocked_tuple_key_ = 0;
        blocked_claim_first_.reset();
    }
    // EN-S2, on `blocking_writer_`'s terms: the claim a committed-after-view
    // refusal held, for the re-run to take before its view, and (CR-S1) the
    // commit it lost to, for the re-run to wait for the ceiling to cover.
    struct ClaimFirstNote {
        txn::LockKey unit;
        txn::LockMode mode;
        std::uint64_t commit_lsn;  // `txn::kNoCommitLsn`: none to wait for
    };
    std::optional<ClaimFirstNote> blocked_claim_first_ = std::nullopt;

    // EN-S2: the claim an owned scope takes in `BeginWrite` before it
    // re-mints its view, set and cleared around the one synchronous
    // `DispatchAndStage` of `AwaitWriteBlock`'s claim-first re-run.
    std::optional<std::pair<txn::LockKey, txn::LockMode>> claim_first_ = std::nullopt;

    // On `blocking_writer_`'s terms, the relation lock wait (AO-S6e-b): set
    // where the borrow is refused, read back out by `DispatchAndStage` into
    std::optional<DispatchOutcome::LockWait> lock_wait_ = std::nullopt;
    // **The wake a refused unit ask registered** (AX-S2b), on the same
    std::optional<DispatchOutcome::LockWait> blocking_wake_ = std::nullopt;
    // The woken registration a re-run carries (`CarryWake`); empty outside
    // that re-run.
    std::optional<txn::LockWake> carried_wake_ = std::nullopt;
    std::size_t statement_trail_mark_ = 0;
    // The running statement's `fetch_id`, set by the parse that has one and
    // copied onto its outcome by `DispatchAndStage` (BO-S5).
    std::uint64_t statement_fetch_id_ = 0;
    std::uint64_t statement_plan_id_ = 0;  // FO-S3, beside `statement_fetch_id_`
    std::uint64_t statement_pattern_id_ = 0;
    // What the running statement has bound so far (DI): every read borrow
    // of the statement declares into it (`read_borrow.hpp`), and it is
    // copied onto the outcome the same way.
    stats::StatementBinding statement_binding_;
    // The running `SELECT`'s plan source and plan, set by its compile and
    // copied onto its outcome the same way (CX-R11); a write's, set where
    // its plan is asked (`NoteWritePlan`).
    std::string_view statement_plan_source_;
    std::string statement_plan_label_;
    // **`ANALYZE` of a write** (DU-S3): set by `DispatchInner` for an
    // `ANALYZE UPDATE` or `ANALYZE DELETE`, whose statement then runs as
    // itself - every role, read-only and archive gate reads the write - and
    // is answered with how it found its rows instead of its count's
    // sentence (`AnalyzedWrite`). `arm` is the arm that answered, as
    // `WriteWalk` named it; `declined` the collections it read and did not
    // write from; `plan` its plan's line; `folded` the line naming its
    // constant null tests. Empty for every other statement, which then builds
    // none of it.
    struct WriteAnalysis {
        std::string arm;
        std::string declined;
        std::string plan;
        std::string folded;
        exec::AheadCounts ahead;  // its key loop's window (`page.md` §12.1)
    };
    std::optional<WriteAnalysis> write_analysis_;
    DispatchOutcome AnalyzedWrite(DispatchOutcome out, bool is_delete);
    // `ANALYZE` of a write with `RETURNING`: the reply is the plan, and the
    // rows would have no result set of their own.
    std::optional<Status> AnalyzeWithReturning(const parser::Returning& returning) const;
    // The running statement's head instant and, once its own chain is
    // compiled, the time to it (DF-S1); copied onto its outcome the same way.
    sched::MonoTimeNs statement_head_ns_ = 0;
    std::optional<std::uint64_t> statement_compile_ns_;

    // **The fault net every wait in this file is bounded by** but an
    // advisory lock's (`AwaitAdvisoryLock`), and the one thing
    // `lock_wait_fault_net_ms` sets; defaults to the constant.
    // **0 is a value, not an absence**: the other policy, a statement
    // refused at once instead of waiting.
    sched::MonoTimeNs lock_wait_fault_net_ns_ = txn::kLockWaitFaultNetNs;
    // `StatementLimits`' two.
    sched::MonoTimeNs advisory_lock_wait_ns_ = kDefaultAdvisoryLockWaitNs;
    sched::MonoTimeNs advisory_lock_wait_max_ns_ = kDefaultTxnLifetimeCeilingNs;
    // See `set_locks`. Null means no detector, so AO-S3's guard.
    txn::LockTable* locks_ = nullptr;

    // The transaction manager, or null in a socket-free test: every write
    // then stamps kBootstrapXid and every read sees everything.
    txn::TransactionManager* txn_ = nullptr;

    // ---- Core affinity (crosscore.md CC3/§6) ---------------------------
    //
    // Which core this dispatcher runs on; 0 is the system core and the only
    // value a single-core build has.
    std::uint32_t core_id_ = 0;

    // the borrow cap's refusal counter; the accessor above states its contract.
    std::uint64_t borrow_cap_stops_ = 0;

    // This core's sequence for `ReadHolderId` (`read_borrow.hpp`, the one
    // home of the layout). One per statement that declares - every read, every
    // write - since AT-S1. It wraps, and a wrap could only collide with a
    // borrow still held four billion statements later on the same core.
    std::uint32_t read_borrow_seq_ = 0;
    std::uint64_t NextReadHolder() noexcept;
    std::uint64_t read_borrows_ = 0;
    std::uint64_t write_walk_pauses_ = 0;  // DT; see `write_walk_pauses`
    std::uint64_t kept_chains_served_ = 0;  // EU; see `kept_chains_served`
    std::uint64_t kept_writes_served_ = 0;  // see `kept_writes_served`

    // **The last row this core's write placed or overwrote, as it stands on
    // its page**: what `RETURNING` reads of a statement that wrote one row, in
    // place of a descent to it. It answers for that key of that transaction
    // only, and only until the next write begins (`BeginWrite`, a resumed
    // walk): in between the row is under the transaction's claim, so no
    // other writer changes it. A `DELETE` writes no row and leaves none.
    struct WrittenRow {
        std::uint64_t txn_id = 0;  // 0: none
        catalog::Oid oid = 0;
        std::uint64_t key = 0;
        std::vector<std::byte> bytes;
    };
    WrittenRow written_row_;
    void NoteWrittenRow(const WriteScope& scope, catalog::Oid oid, std::uint64_t key,
                        std::vector<std::byte>& bytes) noexcept;
    std::uint64_t template_parses_served_ = 0;  // FQ-S3; see `template_parses_served`
    bool template_parses_kept_ = true;          // FQ-S3; see `set_template_parses_kept`

    // **The refusal the borrow cap raised on this statement, and the wire
    // detail that goes with it.** Carried as a member for
    // `blocking_writer_`'s reason - the refusal is raised deep inside a row
    // callback and the outcome is built at the top, with no return path
    // between them wide enough to hold it.
    //
    // **The `Status` and not only the detail**: `StatusFromErrorReply` would
    // fold the cap's line into `InvalidArgument` (`kErrorSpellings` has no
    // `ResourceExhausted`), and `protocol.md` §11's details are **per
    // category**, so `kLockCap` there would mean nothing.
    //
    // Cleared at the top of `DispatchAndStage` as well as at the bottom,
    // exactly as `blocking_writer_` is and for the same reason: a public
    // seam can set it and never reach the copy-out. `ExecuteInsert` is that
    // seam - `KwpLoadServer` drives it on the same dispatcher a session
    // uses - so without the top clear a load chunk's cap refusal would
    // label the next unrelated statement's failure.
    Status last_refusal_ = Status::OK();
    std::uint16_t last_refusal_detail_ = wire::kNoDetail;

    // The read-path index switch (`indexes`, default on). Read-path only:
    // maintenance is not switchable, because an index that stops being
    // maintained is wrong rather than slow.
    bool indexes_enabled_ = true;

    // BI3's per-statement row cap, from the `max_insert_rows` config key.
    // A refusal, never a truncation.
    std::uint64_t max_insert_rows_ = parser::kDefaultMaxInsertRows;

    // PHY01's collector. The per-statement counters that feed its S2 are
    // `SelectScratch::stats`, pooled for the aggregator's reason: `For()`
    // sizes a vector, and reuse makes the ordinary SELECT allocate nothing
    // for its counting.
    stats::OptimizerSignals* optimizer_signals_ = nullptr;
    // §II.6's switch, off by default and experimental. **The instance's
    // since AT-S8** (`OptimizerSurface::cabin_optimizer_on`): a `SET` on any
    // core flips the one flag the controller's cadence reads. A dispatcher
    // handed none points at its own.
    std::atomic<bool> own_cabin_optimizer_on_{false};
    std::atomic<bool>* cabin_optimizer_on_ = &own_cabin_optimizer_on_;
    // Where the controller's views are read from (DL-S3): the copy core 0's
    // cadence published. Null where one thread owns the controller and this
    // dispatcher - a fixture - and the views then read it where it stands.
    const exec::CabinOptimizerViewBoard* cabin_view_board_ = nullptr;
    // What `sys.cabin_optimizer` and `sys.meta` show of the controller: the
    // published copy, or - with no board - one built here. Null where there
    // is nothing to show yet.
    std::shared_ptr<const exec::CabinOptimizerViewData> ControllerView() const;
    const MountRecovery* recovery_ = nullptr;  // RC09, set_recovery()
    ConnectionLimits* connection_limits_ = nullptr;  // DJ-S1, set_connection_limits()
    // DJ-S3: this statement's `Begin` was refused for want of a slot; read
    // into `DispatchOutcome::slot_wait` by `StageStatement`, cleared there.
    bool slot_refused_ = false;
    // DX-S2: `EndWrite` found this statement refused a frame before it wrote
    // anything, under `may_park_`; read into `DispatchOutcome::pool_wait` by
    // `StageStatement`, cleared there.
    bool pool_refused_ = false;
    BackupControl* backup_ = nullptr;          // BR-S2, set_backup()
    const WalArchiver* archiver_ = nullptr;    // BR-S4, set_archiver()

    // PHY06's view sources: the controller's managed table and decision
    // log, the executor's applied-action counters. Read-only - the view
    // renders, it never drives - and null wherever the controller was
    // never constructed (`cabins = off`, or a test that wired neither).
    const stats::CabinOptimizer* cabin_controller_ = nullptr;
    const exec::CabinOptimizerExecutor* cabin_executor_ = nullptr;

    // This core's reactor, set_scheduler(); null off a reactor.
    sched::Scheduler* scheduler_ = nullptr;

    // Statement shipping and cross-owner 2PC retired (AT-S6); their history
    // is at cf889b63.

    // The local commit and rollback - the whole of both.
    DispatchOutcome CommitLocal(Session& session);
    // `cause` is the end the rollback is counted under (DF-Q13 (a)).
    DispatchOutcome RollbackLocal(Session& session, stats::TxnEnd cause);
    // **The one way an explicit transaction leaves its session**: its life,
    // from the head of its `BEGIN`, goes to `sys.txn_histogram` (DF-S2) -
    // a dispatcher with no clock measures nothing and records nothing - and
    // then `Session::Finish`, which forgets when it began.
    void FinishExplicitTxn(Session& session, bool read_only) noexcept;



    // **The one refusal left before a write touches a page** (AT-S9): a
    // relation under an assertion the instance cannot
    // enforce refuses its writes on every core. Every write verb asks it
    // once per statement.
    Status CheckWriteAdmission(const catalog::TableAccess& access);

    txn::IsolationLevel default_isolation_ = txn::IsolationLevel::kReadCommitted;

    Session autocommit_session_;

    // Implicit-transaction ids for the inserts `LogInsert` logs with no
    // TransactionManager (`own_txn`). Process-local, restarting from 1 every
    // boot, so two boots' ids can collide in one stream - a known gap of the
    // manager-less path, which no assembled instance takes.
    std::uint64_t next_txn_id_ = 1;

    // The write slice's age (`WalkSlice`'s comment says why it is here and
    // why last).
    mutable exec::SliceClock write_slice_clock_;
    // The var-heap pages a write's rows read their vectors from and its slice
    // has not counted yet (TYPE-AC-001, R8); a key loop's, since its slice began.
    mutable std::uint32_t write_vector_pages_ = 0;
    // What a walk's finished leaf adds to its slice: itself and those pages.
    std::uint32_t TakeWalkStep() noexcept { return 1 + std::exchange(write_vector_pages_, 0); }

    // **What a write's or a locking read's row walk judged** (FE-S1,
    // KG-217, KG-355): every row `WriteWalk::Qualify` was asked of - the
    // leaf's look before its write fetch included, less a wanted leaf's -
    // and the pages they sat on, a page counted as the
    // walk moves onto it (a frame's bytes, so an empty leaf counts none).
    // The leaf's look counts the rows it judges, and gives a wanted leaf's
    // back to the visit that judges them again (`looked_*`).
    // Reset at the statement's head, carried across a park on the session
    // (`Session::ParkedWrite`), and handed to the statement's record as
    // `DispatchOutcome::examined`, which `sys.statement_stats` sums.
    // **A dispatcher member, after the slice clock**, for that clock's
    // reason: no walk's frame grows and no other member's place moves.
    struct WriteExamined {
        std::uint64_t rows = 0;
        std::uint64_t pages = 0;
        const std::byte* last_page = nullptr;
        const std::byte* looked_page = nullptr;
        std::uint64_t looked_rows = 0;
    };
    WriteExamined write_examined_;
    DispatchOutcome::Examined WriteExaminedSoFar() const noexcept {
        return {write_examined_.rows, write_examined_.pages};
    }
};

}  // namespace kds::server
