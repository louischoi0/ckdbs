#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/exec/functions.hpp"
#include "kds/exec/read_ahead.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/exec/template_catalog.hpp"
#include "kds/exec/template_table.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/server/priority.hpp"
#include "kds/server/result_sink.hpp"
#include "kds/server/role.hpp"
#include "kds/stats/statement_binding.hpp"
#include "kds/stats/txn_stats.hpp"
#include "kds/txn/manager.hpp"

// One client connection's transaction state (docs/spec/txn.md sections 1, 5, 6).
//
// ---- Why this type has to exist ------------------------------------------
//
// One dispatcher serves every connection on a core, so "this connection is
// inside a transaction" lives here: which read view a statement takes,
// whether a write joins an open transaction or commits on its own, and
// whether a failed statement poisons what follows.
//
// A Session is owned by the connection and outlives no statement boundary
// it should not. It holds a `txn::Transaction*` borrowed from the manager,
// which is why `Finish()` exists: the manager keeps an ended transaction
// standing until the holder drops it, so the reply can still name its id.
//
// ---- The state machine (section 10-8) ------------------------------------
//
//   kIdle       autocommit. Every statement is its own transaction.
//   kInTxn      an explicit transaction is open (BEGIN was accepted).
//   kFailedTxn  a statement inside an explicit transaction failed. Only
//               ROLLBACK / ABORT / SYNC / STOP / PING are admitted until
//               the client rolls back.
//
// **kFailedTxn has two shapes.** Poisoned by a failed statement, it still
// holds its transaction, and the client's ROLLBACK is what undoes it.
// Expired by the lifetime sweep (`Expire`, AN-R14, docs/spec/txn.md §1),
// the server has already rolled it back and holds nothing; the state stays
// failed so the client learns it at its next statement and its ROLLBACK
// ends nothing but the state. One wire state for both (`S_READY.txn_state`
// is this enum's numbering), because the client's next move is the same.
//
// **Failure atomicity is per transaction, not per statement** (section 6).
// An UPDATE that fails on row 7 of 10 inside an explicit transaction leaves
// rows 1-6 written and the session in kFailedTxn; the client must ROLLBACK,
// which undoes all six. In autocommit the abort is automatic, so behaviour
// is statement-atomic there. That deviates from SQL, which needs savepoints
// or a statement-level trail high-water mark - a non-goal the trail's shape
// supports additively.
//
// ---- Concurrency ----------------------------------------------------------
//
// One connection's, touched by one core at a time: a session with no
// transaction open may move whole to another core at a transaction's head
// (BL-S3, `load_placer.hpp`), and a transaction never crosses. Two sessions
// never touch each other's state - they interact only through the
// manager's live set, which is what makes their read views differ.

namespace kds::parser {
struct BoundStatement;  // `parser/kept_parse.hpp`
}  // namespace kds::parser

namespace kds::server {

// Where a write walk stopped, so the same walk can be resumed after a park
// (AO-S3b). `active` false is "from the head", which is what an unset
// cursor means and what every first walk carries.
//
// **A walk resumes by key, and `tuple_key` is that key.** A clustered btree
// leaf splits by moving its upper half to a new right sibling, so a split
// whose midpoint fell below a remembered `(page, slot)` would carry rows this
// walk had already written into a page it had yet to visit, and it would
// write them twice. The resume **descends afresh** to whichever leaf now
// holds `tuple_key` and skips every key below it, so wherever a split moved
// a row, one this walk has finished sorts below `tuple_key` and one it has
// not sorts at or above. A row another session inserted while this one was
// parked is invisible to its snapshot, minted before the park, so skipping
// it changes no answer.
//
// Lives here rather than on `CommandDispatcher` because the state it
// positions is the *session's*: two sessions on one reactor can be parked
// at once (that is what a deadlock cell needs), so a dispatcher member
// would be one cursor shared by both.
struct WalkCursor {
    // The key the walk stopped **at** - the row it is waiting for, which it
    // has not written - so a resume offers that same key again rather than
    // stepping past it.
    std::uint64_t tuple_key = 0;
    // **A heap's walk stops at a place, not a key** (DN): its rows are in no
    // key order but never move, so the page and slot it stopped at are where
    // it resumes, that slot offered again.
    PageId page = kInvalidPageId;
    std::uint16_t slot = 0;
    bool active = false;
    // **The walk stopped here, not a key loop** (DU-S2): set where a walk of
    // the relation parks, on either storage. A statement that reaches its
    // walk - no key arm, a descent that declined, a collection past its
    // bound - resumes in that walk, so no arm it did not take the first
    // time is asked again with rows already written.
    bool walked = false;
    // **How many rows the statement has written so far**, carried because
    // the count a client is told is the *statement's* and the resume is a
    // fresh call with a fresh counter. Without it a ten-row UPDATE that
    // parked at row 7 answers `UPDATED 4` - the rows the resume wrote -
    // which is a wrong answer rather than a slow one. Not touched by the
    // walk itself; the caller that owns the counter seeds it and writes it
    // back.
    std::uint32_t rows_done = 0;
    // **The rows a write collected before its first write**, by tuple key:
    // set when its WHERE holds a subquery, so the WHERE is evaluated once,
    // under no write hold, over the relation as it stood and never over the
    // statement's own writes. Carried so a resume writes none but
    // these rows rather than re-evaluating over what it already wrote.
    // **Mapped to whether the version the statement's view sees matched**:
    // false where only a version of a writer the view cannot see did, a row
    // that is no target once that writer's rollback takes the version back.
    std::shared_ptr<const std::unordered_map<std::uint64_t, bool>> targets;
    // **The tuple keys a write's key loop collected through an index**,
    // ascending, with what `ANALYZE` names the arm by: set where the loop
    // stopped at a slice boundary (DT), so the resume takes the loop up at
    // `tuple_key` from this collection and reads no index again. Not set by
    // a held row's park, whose resume collects again (DU-S2). A first
    // collection holds at most `max_locks_per_txn` keys - past it, it is not
    // written from - but a held row's resume collects again whole, uncapped
    // (DU-Q2), and a pause after that resume carries what it read.
    struct CollectedKeys {
        std::vector<std::uint64_t> keys;
        std::string arm;
        std::string declined;
    };
    std::shared_ptr<const CollectedKeys> collected;
    // **The key loop's window** (`exec::AheadWindow`): pages were asked for past
    // the place it stopped at, so the resume goes on asking; and what it asked for so far.
    bool reading_ahead = false;
    exec::AheadCounts ahead;
};

class Session {
public:
    enum class State : std::uint8_t {
        kIdle = 0,
        kInTxn = 1,
        kFailedTxn = 2,
    };

    explicit Session(txn::IsolationLevel default_isolation =
                         txn::IsolationLevel::kReadCommitted) noexcept
        : isolation_(default_isolation), default_isolation_(default_isolation) {}

    // ---- What a session's settings are, and their defaults (DJ-S2) -------
    //
    // **The settings a client can leave behind on a connection**: the
    // isolation level a `SET ISOLATION LEVEL` set, the namespace a `USE`
    // set, the durability rung a `SET DURABILITY` set and the level a
    // `SET PRIORITY` set. Each changes what the *next* statement on the
    // connection means, so a connection a pool hands from one borrower to
    // the next hands them on: a borrower who inherits `SET DURABILITY
    // RELAXED` commits at a rung it did not ask for.
    //
    // **`AtDefaults` and `ResetToDefaults` are one list, read twice**
    // (DJ-R8): a setting added to this class joins both or the session
    // reads as clean with it left behind. `RESET SESSION`
    // (`CommandDispatcher::HandleReset`) is the reset's one caller, and it
    // refuses inside a transaction, so neither is asked with one open.
    //
    // Not settings, and not touched: the role (who the session is), the
    // acknowledged-commit bound (BA-R1c: a reset must not let the next
    // statement miss this session's own commit), the wait statistics, the
    // placement words and the cancel flag.
    bool AtDefaults() const noexcept {
        return state_ == State::kIdle && isolation_ == default_isolation_ &&
               default_namespace_ == catalog::kNamespacePublic && !durability_.has_value() &&
               priority_.level() == Priority::kNormal;
    }
    void ResetToDefaults() noexcept {
        isolation_ = default_isolation_;
        default_namespace_ = catalog::kNamespacePublic;
        durability_.reset();
        priority_.set(Priority::kNormal);
    }

    // The wait statistics this session accumulates (CJ WE05), made on its
    // first statement and dropped with its last owner. The statement's
    // submitter hands the pointer to its task, so whichever core runs it
    // books here.
    sched::SessionWaitStats* WaitStats() {
        if (wait_stats_ == nullptr) wait_stats_ = sched::MakeSessionWaitStats();
        return wait_stats_.get();
    }
    // The same where they exist, and null for a session nothing has made
    // them for: a reader that must not register the session by asking.
    const sched::SessionWaitStats* wait_stats() const noexcept { return wait_stats_.get(); }

    State state() const noexcept { return state_; }
    bool in_explicit_txn() const noexcept { return state_ != State::kIdle; }
    bool failed() const noexcept { return state_ == State::kFailedTxn; }
    // The id of the transaction the lifetime sweep rolled back, or 0 when
    // the session was not expired - or when the expired transaction was
    // `READ ONLY`, which has none (`expired()` tells the two apart).
    std::uint64_t expired_trx_id() const noexcept { return expired_trx_id_.value_or(0); }
    // The lifetime sweep rolled this session's transaction back. Its own
    // flag beside the id, because a `READ ONLY` transaction has no id and
    // is expired all the same (CS).
    bool expired() const noexcept { return expired_trx_id_.has_value(); }

    // **Which explicit transaction is open**, as a number that moves at
    // every `BEGIN` of either kind; 0 when none is held. The lifetime
    // sweep's stamp is keyed on it (`TcpServer::Connection`), so a `COMMIT`
    // and the next `BEGIN` cannot leave one transaction timed from
    // another's start - and a `READ ONLY` one, which has no id to key on,
    // is timed too.
    std::uint64_t open_txn_seq() const noexcept {
        return (txn_ != nullptr || read_only_.has_value()) ? txn_seq_ : 0;
    }

    // The level the *next* BEGIN will use. Set from the server config at
    // construction and by `SET ISOLATION LEVEL`; a `BEGIN ISOLATION LEVEL`
    // overrides it for that transaction only, which is the same three-level
    // precedence chain `durability` uses.
    txn::IsolationLevel isolation() const noexcept { return isolation_; }
    void set_isolation(txn::IsolationLevel level) noexcept { isolation_ = level; }

    // ---- The namespace an unqualified relation name means (`USE`) -------
    //
    // namespace.md NS8: `public` until a `USE <namespace>`, which sets it
    // for every later statement of the connection. Session state, not
    // transactional: a `ROLLBACK` does not undo a `USE`. A namespace
    // dropped after the `USE` leaves the session in an oid that resolves
    // nothing, and every unqualified name answers NotFound until the next.
    catalog::Oid default_namespace() const noexcept { return default_namespace_; }
    void set_default_namespace(catalog::Oid oid) noexcept { default_namespace_ = oid; }

    // ---- Durability, the same three rungs (docs/spec/protocol.md §9) ----
    //
    // **The chain `isolation`'s comment above already names**, now with the
    // rung it was describing: server config (the dispatcher's own
    // `durability_`), then `SET DURABILITY` for this connection, then
    // `BEGIN ... DURABILITY <class>` - or KWP's `C_TXN_BEGIN{durability}`,
    // which is the same rung reached over a frame - for one transaction.
    //
    // Two optionals rather than two values, because absence is what "take
    // the rung below" means: a session that never issued `SET DURABILITY`
    // must follow the server's setting as it changes, not a copy of it
    // taken when the connection opened.
    //
    // `txn_durability_` is cleared by `Finish()` with everything else the
    // transaction owned: a class chosen for one transaction is not the
    // next one's.
    std::optional<wal::DurabilityClass> durability() const noexcept { return durability_; }
    void set_durability(wal::DurabilityClass durability) noexcept { durability_ = durability; }

    std::optional<wal::DurabilityClass> txn_durability() const noexcept {
        return txn_durability_;
    }
    void set_txn_durability(wal::DurabilityClass durability) noexcept {
        txn_durability_ = durability;
    }

    // What this session's *next* commit is owed, given a server default.
    // One function so no call site re-derives the precedence - the failure
    // that would produce is a commit acked under a class the client did
    // not ask for, which no test of either rung alone would catch.
    wal::DurabilityClass EffectiveDurability(wal::DurabilityClass server_default) const noexcept {
        if (state_ != State::kIdle && txn_durability_.has_value()) return *txn_durability_;
        if (durability_.has_value()) return *durability_;
        return server_default;
    }

    // **The acknowledged-commit bound** (BA-R1c, `instance_visibility.hpp`'s
    // note): this session's last commit LSN - or, after an advisory lock's
    // grant, the commits its earlier holders made (`txn.md` §5a) - until a
    // snapshot covers it, then `wal::kNoLsn` again. Survives `Finish()`: the
    // next statement reads it.
    wal::Lsn acknowledged_commit_lsn() const noexcept { return acknowledged_commit_lsn_; }
    void set_acknowledged_commit_lsn(wal::Lsn lsn) noexcept { acknowledged_commit_lsn_ = lsn; }

    // ---- Where this connection's result rows go (result_sink.hpp) ------
    //
    // Null - the default, and every caller that predates KWP - means the
    // newline protocol's rendering, written into the reply the statement
    // returns. `KwpSession` installs one for the statement it is running
    // and clears it afterwards.
    //
    // **On the session and not on the dispatcher**, which was the first
    // shape and was wrong for a reason the dispatcher's own hoisted
    // aggregator already documents (AG3): a statement can *park* - a lock
    // wait, a group commit's wait - and
    // while it is parked the reactor runs another connection's statement on
    // the same core and the same dispatcher. A per-dispatcher pointer would
    // then be the other connection's by the time the parked one resumed,
    // and its rows would be encoded into a stranger's session. One sink per
    // connection cannot be clobbered by another connection.
    ResultSink* result_sink() const noexcept { return result_sink_; }
    void set_result_sink(ResultSink* sink) noexcept { result_sink_ = sink; }

    // **The running statement's kept parse, bound** (EA-S1,
    // `parser/kept_parse.hpp`): set by the KWP session for the portal it
    // executes and cleared at the statement's end, null for every other
    // statement. On the session for the sink's reason above. The dispatcher
    // takes the AST from it, in place of a parse, only for the text it was
    // bound for (`CommandDispatcher::KeptFor`).
    const std::shared_ptr<const parser::BoundStatement>& bound_statement() const noexcept {
        return bound_statement_;
    }
    void set_bound_statement(std::shared_ptr<const parser::BoundStatement> bound) noexcept {
        bound_statement_ = std::move(bound);
    }

    // **§10's cancel flag** (docs/spec/protocol.md, BA-S15). Set from any
    // core - a cancel connection's, through `CancelRegistry`, or this
    // connection's own teardown - and taken by whoever observes it first:
    // a `SELECT`'s walk or a build's at its slice boundary, a walked
    // `UPDATE` or `DELETE` where it gives its core back (DT), an advisory
    // lock's wait, or the KWP session at its next frame. Taken, so one
    // cancel cancels one statement. Shared so a cancel racing this session's close sets a flag that is still there.
    const std::shared_ptr<std::atomic<bool>>& cancel_flag() const noexcept { return cancel_; }
    void RequestCancel() noexcept { cancel_->store(true, std::memory_order_release); }
    bool TakeCancel() noexcept { return cancel_->exchange(false, std::memory_order_acq_rel); }

    // What this connection may do (role.hpp), checked once per statement
    // by the dispatcher. **kAdmin by default, and that is the auth-off
    // contract**: an unauthenticated instance is the operator's own
    // process, and every in-process construction (tests, tools) predates
    // roles. The auth gate stamps the real role at the moment its
    // exchange succeeds (tcp_server.cpp), which is the only code that
    // ever learns one.
    Role role() const noexcept { return role_; }
    // A bare rank: the grant is that rank and no capability.
    void set_role(Role role) noexcept { set_grant(Grant{role, 0}); }
    // The rank with its capabilities (FR-S1): what the dispatcher's one
    // check reads, stamped by the gate.
    Grant grant() const noexcept { return Grant{role_, capabilities_}; }
    void set_grant(Grant grant) noexcept {
        role_ = grant.role;
        capabilities_ = grant.capabilities;
    }
    // Who the session is (FR-S2): the name the gate authenticated, stamped
    // with the grant, and empty where no gate ran (`auth = off`, an
    // in-process session). What a plan's `creator` is and what FR-R3's
    // ownership compares; it reaches no other decision.
    const std::string& user() const noexcept { return user_; }
    void set_user(std::string user) { user_ = std::move(user); }

    // The open transaction, or null in autocommit. Borrowed from the
    // manager, never owned.
    txn::Transaction* transaction() const noexcept { return txn_; }

    // Called by BEGIN once the manager has started one.
    void Adopt(txn::Transaction* txn) noexcept {
        txn_ = txn;
        txn->NoteAdopted();
        state_ = State::kInTxn;
        ++txn_seq_;
    }

    // ---- A `READ ONLY` transaction (CS, docs/spec/txn.md §1) -------------
    //
    // **The other kind of explicit transaction**: a read view held across
    // statements and the lease that registers it with the horizon, and
    // nothing of a writer's - no id, no record, no in-flight slot, no
    // `live_` entry, no borrows. `in_explicit_txn()` answers true for both
    // kinds and `transaction()` answers null for this one; a write
    // statement is refused before it reaches anything that would read the
    // null (CS-R1: `CommandDispatcher::DispatchInner`'s read-only gate, and
    // `BeginWrite`'s second line).
    //
    // The lease is released on whichever path ends the transaction -
    // `Finish`, `Expire`, the session's destruction - on the core whose
    // manager issued it: a transaction never crosses (sched.md).
    struct ReadOnlyTxn {
        txn::ReadView view{};
        txn::IsolationLevel isolation = txn::IsolationLevel::kReadCommitted;
        txn::ReaderLease lease;
    };
    bool in_read_only_txn() const noexcept { return read_only_.has_value(); }
    ReadOnlyTxn* read_only_txn() noexcept {
        return read_only_.has_value() ? &*read_only_ : nullptr;
    }
    void AdoptReadOnly(ReadOnlyTxn ro) noexcept {
        read_only_ = std::move(ro);
        state_ = State::kInTxn;
        ++txn_seq_;
    }

    // ---- A write statement parked in the middle of its walk (AO-S3b) ----
    //
    // Everything the resume needs that the coroutine above it does not
    // have: the scope it must **keep open** (the rows already written live
    // in that transaction and nothing may unwind them), the snapshot the
    // first run minted, and where the walk stopped.
    //
    // **The scope is the reason this exists.** Every other park in the
    // dispatcher re-runs the statement whole; this one cannot, because a
    // statement that has written rows is not re-runnable - there are no
    // savepoints, so an explicit transaction's rows cannot be rolled back
    // to a statement boundary.
    struct ParkedWrite {
        txn::Transaction* txn = nullptr;
        // The scope owned the transaction (autocommit). Carried because
        // `session.transaction()` is null on that arm and the resume's
        // `EndWrite` must still commit what it opened.
        bool owned = false;
        txn::Snapshot snapshot{};
        WalkCursor cursor{};
        // R6-5's `statement_trail_mark_`, which is a property of the
        // statement and so must survive its park: another statement runs
        // on this core while this one waits, and the mark is a dispatcher
        // member.
        std::size_t trail_mark = 0;
        // Which handler to re-enter. The statement text is the coroutine's
        // and is re-parsed on the resume, so this is only the fork.
        bool is_delete = false;
        // The statement's constants, for the reason the snapshot is carried:
        // `NOW()` is one instant for the whole statement, and the resume
        // compiles it again (AP-S4).
        exec::StatementContext context{};
        // The answers of the statement's scalar subqueries (BJ-S7), in the order
        // they were run. A subquery is run once, before the walk; the resume
        // compiles the statement again and must read what the first run did,
        // or the rows after the park would be set from another state of the
        // database than the rows before it.
        std::vector<exec::SubqueryResult> subqueries{};
        // What the statement had bound when it parked (DI,
        // `stats/statement_binding.hpp`), carried for the subqueries'
        // reason: the resume reads their answers and does not run them
        // again, so their relations would be declared by no one, and the
        // resumed statement would be recorded as another statement than
        // the one that never parked.
        stats::StatementBinding binding{};
        // What its walk had judged when it parked (FE-S1,
        // `CommandDispatcher::write_examined_`): the resume counts on from
        // it, so the statement's record is its whole run's.
        std::uint64_t examined_rows = 0;
        std::uint64_t examined_pages = 0;
    };

    // DE (`storage/miss_refusal.hpp`): how many runs of the statement now
    // running were discarded for a page. The dispatcher's, cleared at a
    // statement's first run and compared with
    // `CommandDispatcher::kMaxMissReruns`; the session's because it is what
    // a statement keeps across its parks.
    std::uint32_t miss_refusals() const noexcept { return miss_refusals_; }
    void set_miss_refusals(std::uint32_t n) noexcept { miss_refusals_ = n; }

    const std::optional<ParkedWrite>& parked_write() const noexcept { return parked_write_; }
    void set_parked_write(ParkedWrite parked) noexcept { parked_write_ = std::move(parked); }
    void clear_parked_write() noexcept { parked_write_.reset(); }

    // ---- A templated transaction's call in flight (FQ-S1) ----------------
    //
    // A `CALL` is one dispatched statement that begins a transaction, runs
    // its body's statements and commits (`docs/spec/template.md` §4). A body
    // statement parks, pauses and is run again as any statement of an
    // explicit transaction is - by the dispatcher dispatching the same line
    // once more - so what the call has done is kept here across those
    // dispatches: the line it is, the body with its arguments, the statement
    // to run next. Set once the call's transaction is open and cleared where
    // the call commits or is rolled back, and never left set at a
    // statement's end (`CommandDispatcher::EndUnfinishedCall`).
    struct TemplateCallRun {
        std::string line;  // the `CALL` as dispatched
        // The template as the instance's table handed it out (FQ-S2):
        // immutable, and the call's for its whole length whatever a DDL
        // does to the table meanwhile.
        std::shared_ptr<const exec::KeptTemplate> kept;
        const exec::TemplateDef& def() const noexcept { return kept->def; }
        // One per name of the definition (`TemplateDef::names()`): the
        // call's literals, then a `?` for each carried name - a carried
        // value is never written into a statement's text (GB-R4).
        std::vector<exec::TemplateArgument> arguments;
        // One per parameter: its argument as a hole's value, or null where
        // it is none (`NULL`, `TRUE`, `FALSE`) - lexed once a call, and
        // refused, or sent to the text path, only by a hole that reads it.
        std::vector<std::optional<parser::HoleValue>> hole_values;
        // **A carried name's value** (GB-S2, `template.md` §4a): the cell of
        // the one row its statement held and that column's type as the
        // statement described it, set when the statement ran and read by
        // every later statement that names it.
        struct Carried {
            bool bound = false;
            parser::AstValue cell;
            std::uint32_t type_val = 0;
            std::uint32_t type_mod = 0;
        };
        std::vector<Carried> carried;  // one per `def().carried`
        std::vector<std::string> bound;   // each statement's text, its holes filled
        // Each statement's kept parse bound with this call's arguments
        // (FQ-S3), or null: the statement then parses `bound`'s text. A
        // statement that reads a carried name is bound where it is
        // dispatched, its carried values known only then, and has no text
        // to fall back on.
        std::vector<std::shared_ptr<const parser::BoundStatement>> kept_bound;
        // Whether the statement at `next` took its AST from its kept parse
        // and nothing has read its bound text since: what a refusal's byte
        // is a byte of (`CommandDispatcher::EndUnfinishedCall`). Set where
        // the kept parse is served, cleared where the query layer reads the
        // text and where the call moves to its next statement - never at a
        // dispatch's head, so a statement that paused keeps it.
        mutable bool from_kept_parse = false;
        std::size_t next = 0;             // the body statement to run
        std::vector<std::uint64_t> rows;  // per statement run, its row count
        // Statements skipped for reading a name an `OPTIONAL` statement left
        // unbound (TMPL-AA-001-S2): each counts 0 rows in `rows`.
        std::uint32_t skipped = 0;
        // A body statement's `ON CONFLICT DO NOTHING` skipped a row for a
        // held key (`CommandDispatcher::conflict_skipped_`), kept here
        // because the call can be dispatched more than once.
        bool conflict_skipped = false;
        // One past the boundary the call last gave its core at for a parked
        // commit (`call_yields_to_durable_commit`, `template.md` §4), 0
        // before any: the statement at that boundary runs before the call
        // gives the core again, so a call yields at most once a statement
        // however often the durable mark moves.
        std::size_t yielded_before = 0;
    };
    TemplateCallRun* template_call() noexcept { return template_call_.get(); }
    const TemplateCallRun* template_call() const noexcept { return template_call_.get(); }
    void set_template_call(std::unique_ptr<TemplateCallRun> run) noexcept {
        template_call_ = std::move(run);
    }
    std::unique_ptr<TemplateCallRun> take_template_call() noexcept {
        return std::move(template_call_);
    }

    // **The `DispatchAsync` statement whose one claim-first re-run is spent**
    // (EN-S2, `txn.md` §5): a committed-after-view refusal of that statement
    // is its answer, whichever wait re-dispatched it. A session runs one
    // statement at a time, so one word is the whole record; zeroed at each
    // statement's start, for the number is one core's and a session moves,
    // and after each body statement of a `CALL`, which has its own.
    std::uint64_t claim_first_spent() const noexcept { return claim_first_spent_; }
    void set_claim_first_spent(std::uint64_t statement) noexcept { claim_first_spent_ = statement; }

    // Autocommit write statements refused one after another because their
    // row was committed after their view, zeroed by a commit
    // (`CommandDispatcher::kClaimFirstAfterLosses`).
    std::uint32_t committed_after_view_losses() const noexcept {
        return committed_after_view_losses_;
    }
    void set_committed_after_view_losses(std::uint32_t n) noexcept {
        committed_after_view_losses_ = n;
    }

    // A statement inside an explicit transaction failed. In autocommit this
    // is not called: there is no transaction to poison, and the statement's
    // own abort already happened.
    void Poison() noexcept {
        if (state_ == State::kInTxn) state_ = State::kFailedTxn;
    }

    // ---- What the session holds open, for the statistics (DF-S2) ---------
    //
    // Three instants on the dispatcher's clock, each the head of the
    // statement that did it, and none of them read by the engine (DF-R3).
    // `txn_began_ns` is kept here for the life recorded at the transaction's
    // end (`stats::TxnStats::RecordLife`); it and the view's are published
    // on the session's wait statistics, where those exist, for
    // `sys.session_state`. 0 is "none", and what a dispatcher with no clock
    // stamps.
    std::uint64_t txn_began_ns() const noexcept { return txn_began_ns_; }
    // `BEGIN` of either kind: the transaction, and the view it took.
    void NoteTxnBegan(std::uint64_t ns) noexcept {
        txn_began_ns_ = ns;
        if (wait_stats_ != nullptr) {
            wait_stats_->txn_began_ns.set(ns);
            wait_stats_->view_minted_ns.set(ns);
        }
    }
    // The session's statement minted the view it holds now.
    void NoteViewMinted(std::uint64_t ns) noexcept {
        if (wait_stats_ != nullptr) wait_stats_->view_minted_ns.set(ns);
    }
    // An autocommit statement ended: the view it held is gone with it. A
    // transaction's view is its own to give up, at `Finish` or `Expire`.
    void EndStatementView() noexcept {
        if (state_ == State::kIdle && wait_stats_ != nullptr) wait_stats_->view_minted_ns.set(0);
    }

    // **Why the next `ROLLBACK` ends the transaction**, where it is not the
    // client's (DF-Q13 (a)): the listener's lifetime sweep, a connection's
    // close and a load stream's failure dispatch the client's own text, so
    // each names its cause here first. Dropped with the transaction
    // (`Finish`, `Expire`), so it names one rollback.
    void set_rollback_cause(stats::TxnEnd cause) noexcept { rollback_cause_ = cause; }
    stats::TxnEnd rollback_cause() const noexcept { return rollback_cause_; }

    // The transaction ended (committed or aborted). Returns the handle so
    // the caller can Release() it against the manager after replying.
    txn::Transaction* Finish() noexcept {
        txn::Transaction* ended = txn_;
        txn_ = nullptr;
        read_only_.reset();
        state_ = State::kIdle;
        expired_trx_id_.reset();
        ClearHeldStamps();
        // The class this transaction was begun under belongs to the
        // transaction, not the connection: `BEGIN ... DURABILITY strict`
        // binds one transaction, and a session whose next statement is
        // autocommit must fall back to
        // its own default rather than inherit a stricter class silently -
        // or, worse, a laxer one.
        txn_durability_.reset();
        return ended;
    }

    // The lifetime sweep rolled the transaction back
    // (`TcpServer::ExpireOverdueTransactions`). Failed, not idle: an idle
    // session would run the client's next statement in autocommit, and the
    // writes it believes pending would be silently missing from its COMMIT.
    void Expire(std::uint64_t trx_id) noexcept {
        txn_ = nullptr;
        read_only_.reset();
        state_ = State::kFailedTxn;
        expired_trx_id_ = trx_id;
        txn_durability_.reset();
        ClearHeldStamps();
    }

    // The home core, the ship identity and the participant list retired
    // (AT-S6, AT-S9); their history is at cf889b63. A transaction is one
    // core's, whole.

    // **When BL's balancer last moved this session** (BL-R4's dwell,
    // `load_placer.hpp`), on the instance's clock; 0 for never. Kept on the
    // session because the session is what travels and the placer is every
    // core's.
    std::uint64_t moved_at_ns() const noexcept { return moved_at_ns_; }
    void set_moved_at_ns(std::uint64_t ns) noexcept { moved_at_ns_ = ns; }

    // **The level this session declared** (`SET PRIORITY`, `priority.hpp`),
    // `normal` until it declares one; read at its next head by the placer
    // and by each walk for its slice.
    Priority priority() const noexcept { return priority_.level(); }
    void set_priority(Priority p) noexcept { priority_.set(p); }
    // The load window this session was last counted active in (its core's
    // `window_end_ns` then, `sched/core_load.hpp`), so a session is counted
    // once a window however many statements it runs.
    std::uint64_t counted_in_window() const noexcept { return counted_in_window_; }
    void set_counted_in_window(std::uint64_t w) noexcept { counted_in_window_ = w; }

    // Which commands a poisoned session still answers (section 10-8).
    // Deliberately a whitelist rather than a blacklist: a new statement
    // must be refused inside a failed transaction by default, and admitting
    // it should be a decision someone made.
    static bool AdmittedWhileFailed(std::string_view cmd) noexcept {
        return IEqualsAscii(cmd, "ROLLBACK") || IEqualsAscii(cmd, "ABORT") ||
               IEqualsAscii(cmd, "SYNC") || IEqualsAscii(cmd, "STOP") ||
               IEqualsAscii(cmd, "PING");
    }

private:
    // A local fold rather than the dispatcher's: this header must not
    // depend on the dispatcher, which depends on it.
    static bool IEqualsAscii(std::string_view a, std::string_view b) noexcept {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            char x = a[i];
            char y = b[i];
            if (x >= 'a' && x <= 'z') x = static_cast<char>(x - 'a' + 'A');
            if (y >= 'a' && y <= 'z') y = static_cast<char>(y - 'a' + 'A');
            if (x != y) return false;
        }
        return true;
    }

    // The transaction and its view are gone: nothing is held (DF-S2).
    void ClearHeldStamps() noexcept {
        txn_began_ns_ = 0;
        rollback_cause_ = stats::TxnEnd::kRollback;
        if (wait_stats_ != nullptr) {
            wait_stats_->txn_began_ns.set(0);
            wait_stats_->view_minted_ns.set(0);
        }
    }

    State state_ = State::kIdle;
    std::uint64_t txn_began_ns_ = 0;                            // DF-S2
    stats::TxnEnd rollback_cause_ = stats::TxnEnd::kRollback;  // DF-Q13 (a)
    std::shared_ptr<sched::SessionWaitStats> wait_stats_;
    txn::IsolationLevel isolation_ = txn::IsolationLevel::kReadCommitted;
    // The level this session began at - the server's `isolation` - which is
    // what `RESET SESSION` returns it to (DJ-S2).
    txn::IsolationLevel default_isolation_ = txn::IsolationLevel::kReadCommitted;
    catalog::Oid default_namespace_ = catalog::kNamespacePublic;
    ResultSink* result_sink_ = nullptr;
    std::shared_ptr<const parser::BoundStatement> bound_statement_;
    std::shared_ptr<std::atomic<bool>> cancel_ = std::make_shared<std::atomic<bool>>(false);
    std::optional<wal::DurabilityClass> durability_;      // SET DURABILITY
    std::optional<wal::DurabilityClass> txn_durability_;  // BEGIN ... DURABILITY
    wal::Lsn acknowledged_commit_lsn_ = wal::kNoLsn;      // BA-R1c
    Role role_ = Role::kAdmin;
    std::uint8_t capabilities_ = 0;
    std::string user_;
    txn::Transaction* txn_ = nullptr;
    std::optional<ReadOnlyTxn> read_only_;  // CS; see `ReadOnlyTxn`
    // AN-R14's sweep; see `Expire`. Set, with 0, for a `READ ONLY` one.
    std::optional<std::uint64_t> expired_trx_id_;
    std::uint64_t txn_seq_ = 0;  // see `open_txn_seq`
    // AO-S3b. Absent on every session that is not parked mid-walk, which
    // is every session almost all of the time.
    std::optional<ParkedWrite> parked_write_ = std::nullopt;
    std::unique_ptr<TemplateCallRun> template_call_;  // FQ-S1; see `template_call`
    std::uint64_t claim_first_spent_ = 0;  // `claim_first_spent()`
    std::uint32_t committed_after_view_losses_ = 0;
    std::uint32_t miss_refusals_ = 0;  // DE; see `miss_refusals`
    std::uint64_t moved_at_ns_ = 0;
    std::uint64_t counted_in_window_ = UINT64_MAX;
    PrioritySeat priority_;
};

}  // namespace kds::server
