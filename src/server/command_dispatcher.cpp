#include "kds/server/command_dispatcher.hpp"
#include "kds/sched/ash_sampler.hpp"
#include "kds/server/backup.hpp"
#include "kds/server/wal_archive.hpp"
#include "kds/server/page_reclaim.hpp"
#include "kds/server/statement_epoch.hpp"
#include "kds/server/load_placer.hpp"
#include "kds/storage/miss_refusal.hpp"
#include "kds/server/read_borrow.hpp"

#include "kds/txn/lock_table.hpp"

#include "kds/sched/checkpoint_census.hpp"
#include "kds/stats/leaf_stats.hpp"
#include "kds/stats/refusal_stats.hpp"
#include "kds/sched/core_load.hpp"
#include "kds/base/contention.hpp"
#include "kds/base/current_core.hpp"

#include "kds/exec/heap_store.hpp"
#include "kds/exec/type_literals.hpp"
#include "kds/storage/anchor_page.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/tagged_cell.hpp"  // varchar(N)'s bounds are the cell width's
#include "kds/server/mount_recovery.hpp"  // SHOW META's recovery block (RC09)
#include "kds/sched/scheduler.hpp"       // SHOW META's group accounting (sched.md 4)

#include "kds/stats/optimizer_signals.hpp"
#include "kds/stats/trail_store.hpp"
#include "kds/stats/waystone_dir.hpp"
#include "kds/stats/statement_stats.hpp"
#include "kds/stats/relation_stats.hpp"
#include "kds/stats/checkpoint_log.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstring>
#include <charconv>
#include <ctime>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <thread>
#include <variant>

#include <vector>

#include "kds/catalog/foreign_key.hpp"
#include "kds/catalog/keystone_budget.hpp"
#include "kds/exec/query_layer.hpp"
#include "kds/exec/catalog_view.hpp"
#include "kds/exec/chain_frame.hpp"
#include "kds/exec/fk_check.hpp"
#include "kds/exec/assertion_catalog.hpp"
#include "kds/exec/transition.hpp"
#include "kds/exec/index_ddl.hpp"
#include "kds/exec/index_purge.hpp"
#include "kds/exec/embedded_key.hpp"
#include "kds/exec/hashed_key.hpp"
#include "kds/exec/index_maintain.hpp"
#include "kds/exec/pagination.hpp"
#include "kds/exec/clean_dropped.hpp"
#include "kds/exec/plan_ddl.hpp"
#include "kds/exec/purge_key.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/exec/view_absorb.hpp"
#include "kds/exec/step_vm.hpp"
#include "kds/exec/tuple_verify.hpp"
#include "kds/wal/log_page_init.hpp"
#include "kds/exec/wal_row_log.hpp"
#include "kds/storage/log_page_image.hpp"
#include "kds/storage/index/index_tree.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/parser/kept_parse.hpp"
#include "kds/parser/lexer.hpp"
#include "kds/parser/parser.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/wal/payload.hpp"

namespace kds::server {

// `SelectRun`'s, defined beside it below: `DispatchAndStage` stamps the head's
// start on a walk it hands on, so the walk's log line times the statement.
void SetSelectRunStart(SelectRun& run, sched::MonoTimeNs started_ns) noexcept;
// `BuildRun`'s, on the same terms.
void SetBuildRunStart(BuildRun& run, sched::MonoTimeNs started_ns) noexcept;

namespace {

// Every `(SELECT ...)` written as a value under `expr`, in written order
// (BJ-S7's scalar subquery; the query grammar's forms carry no statement).
// The tree's height is the parser's bound (`kMaxExprHeight`).
void CollectSubqueries(const parser::Expr* expr, std::vector<const parser::Expr*>* out) {
    if (expr == nullptr) return;
    if (expr->kind == parser::Expr::Kind::kSubquery) {
        if (expr->subquery != nullptr) out->push_back(expr);
        return;
    }
    CollectSubqueries(expr->lhs.get(), out);
    CollectSubqueries(expr->rhs.get(), out);
    for (const auto& arg : expr->args) CollectSubqueries(arg.get(), out);
}

// The statement's constants (`exec/functions.hpp`) for a statement the
// session runs: `NOW()`'s instant and the namespace an unqualified relation
// name means (`USE`, namespace.md NS8).
exec::StatementContext StatementContextFor(const Session& session) {
    exec::StatementContext context = exec::StatementContextNow();
    context.default_namespace = session.default_namespace();
    return context;
}

std::string_view Trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

// Who a waiter is held by, in words (AO-S6e-b). A read borrow, and a
// `PURGE INDEX` slice (DD), hold under an id from a space of their own
// (`txn::kReadHolderBit`) and are no transaction.
std::string HolderName(std::uint64_t holder) {
    return txn::IsReadHolder(holder) ? std::string("a positioned reader or an index purge")
                                     : "transaction " + std::to_string(holder);
}

// A relation refused at the relation unit, in the one spelling every such
// refusal takes - a DDL's `X` meeting a writer or a reader, a writer's `IX`
// meeting a DDL.
Status RelationHeld(catalog::Oid oid, std::uint64_t holder) {
    return Status::TxnConflict("relation oid " + std::to_string(oid) + " is held by " +
                               HolderName(holder));
}

bool IEquals(std::string_view a, std::string_view b) {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) ==
                      std::tolower(static_cast<unsigned char>(y));
           });
}

// True when a written column name resolves to the tuple key column (position
// 0) and to nothing else, under the compiler's rule
// (`catalog::Schema::FindColumn`). A name that also matches another live
// column ignoring case - possible only on a relation created before names
// were unique ignoring case - is not the tuple key's: the fast paths decline
// it and the compiler - or, for PURGE, which has none, `PurgeConjunctRefusal`
// - refuses it as ambiguous, rather than probing the key
// for a name the statement may have meant as another column.
bool NamesTupleKey(const catalog::Schema& schema, std::string_view name) {
    auto found = schema.FindColumn(name, 0);
    return found.ok() && found.value() != nullptr && found.value()->pos == 0;
}

// Splits `line` into the first whitespace-delimited token and "the rest"
// (trimmed), so multi-word commands like "SHOW META"/"FIND TABLE x" can
// be matched one token at a time without pulling in a real tokenizer.
std::pair<std::string_view, std::string_view> SplitFirstToken(std::string_view line) {
    line = Trim(line);
    // The token ends at any byte `Trim` and the lexer call whitespace: KWP
    // hands SQL over verbatim, and `SELECT\n  id ...` is the statement
    // `SELECT id ...` is. Ending it at space and tab alone routed the verb
    // as `SELECT\n`, which matches nothing.
    std::size_t sp = 0;
    while (sp < line.size() && !std::isspace(static_cast<unsigned char>(line[sp]))) ++sp;
    if (sp == line.size()) return {line, std::string_view{}};
    return {line.substr(0, sp), Trim(line.substr(sp + 1))};
}

// `COMMIT`, `ROLLBACK` and `ABORT` end the whole transaction and take one
// optional noise word, `TRANSACTION` or `WORK`, and nothing else
// (docs/spec/txn.md §9); `SAVEPOINT` and `RELEASE` name nothing that exists.
// `word` is the refused word, a view into `line`, and `what` the refusal.
Status RefuseWhole(std::string_view line, std::string_view word, const std::string& what) {
    return Status::Unsupported(what + " (byte " + std::to_string(word.data() - line.data()) +
                               "): there are no savepoints or chained transactions, and a "
                               "transaction commits or rolls back whole (docs/spec/txn.md §9)");
}

// A refusal's position suffix: the byte `token` - a view into `line` -
// starts at, and a missing token (`SplitFirstToken`'s empty rest has no
// address in `line`) the line's end.
std::string AtByte(std::string_view line, std::string_view token) {
    const std::size_t byte =
        token.empty() ? line.size() : static_cast<std::size_t>(token.data() - line.data());
    return " (byte " + std::to_string(byte) + ")";
}

// A transaction id as a reply names it: `none` for a `READ ONLY`
// transaction, which draws none (CS-Q6), and the number otherwise.
std::string TrxIdText(std::uint64_t id) { return id == 0 ? "none" : std::to_string(id); }

// What a `READ ONLY` transaction admits (CS-R1), on `DispatchInner`'s
// routing token: the reads, the session statements, and the verbs that end
// or steer the transaction. Everything else - every write, every DDL, and
// every statement added later - is refused inside one.
bool ReadOnlyAdmits(std::string_view cmd) {
    for (std::string_view admitted :
         {"SELECT", "WITH", "ANALYZE", "SHOW", "DESCRIBE", "DESC", "PING", "USE", "SET",
          "RESET", "BEGIN", "START", "COMMIT", "ROLLBACK", "ABORT", "SAVEPOINT", "RELEASE", "SYNC",
          "STOP", "BACKUP"}) {
        if (IEquals(cmd, admitted)) return true;
    }
    return false;
}

// The refusal of any word after an ending's noise word, or OK.
//
// **A refused rollback form poisons an open transaction.** The client asked
// to undo part of its work; left open, a following `COMMIT` would make that
// work durable. Poisoned, only `ROLLBACK` ends it. A refused `COMMIT` form
// leaves the transaction as it was: nothing the client meant to undo is at
// stake, and a plain `COMMIT` is still the client's to send.
Status RefuseTxnEndTail(std::string_view line, std::string_view cmd, std::string_view rest,
                        Session& session) {
    std::string_view word = SplitFirstToken(rest).first;
    if (IEquals(word, "TRANSACTION") || IEquals(word, "WORK")) {
        word = SplitFirstToken(SplitFirstToken(rest).second).first;
    }
    if (word.empty()) return Status::OK();
    const Status s = RefuseWhole(line, word, std::string(cmd) + " takes no '" +
                                                 std::string(word) + "'");
    if (IEquals(cmd, "COMMIT") || !session.in_explicit_txn()) return s;
    if (session.expired()) {
        // The lifetime sweep already rolled it back (`Session::Expire`).
        return s.WithMessage(s.message() +
                             "; the server already rolled this transaction back at "
                             "txn_lifetime_ceiling_ms, and ROLLBACK ends it");
    }
    session.Poison();
    return s.WithMessage(s.message() +
                         "; nothing was rolled back, and the transaction is failed until ROLLBACK");
}

}  // namespace

// ---- The error surface (docs/spec/txn.md section 5, protocol.md section 11) ---
//
// A conflict is not an ordinary error: financial client libraries build
// retry loops on the `retryable` bit, so its spelling is part of the
// compatibility surface rather than a diagnostic. Every path that can
// report one goes through here, so the shape cannot drift between them.
//
//     ERR TXN_CONFLICT retryable=1 row id=42 was written by transaction 118
//
// The `ERR ` prefix stays, because it is what drives the dispatcher's
// Warn-vs-Debug logging one level up.
namespace {

// **The spellings, written once and read both ways.** `ErrorReply` renders
// from this table and `StatusFromErrorReply` recovers through it, so a code
// added to one is a code added to both - which is the whole point, because a
// spelling that reached only the renderer would come back through the bare
// arm and lose its `retryable` bit on the way (SS3's round trip,
// command_dispatcher.hpp). The rationale for each entry is on the entry.
struct ErrorSpelling {
    StatusCode code;
    std::string_view token;  // including the trailing space
};
inline constexpr ErrorSpelling kErrorSpellings[] = {
    // The only retryable code (status.hpp): a race the statement lost.
    {StatusCode::kTxnConflict, "TXN_CONFLICT retryable=1 "},
    // A constraint the statement *broke*, as opposed to a race it lost.
    // Given a spelling of its own for the same reason TXN_CONFLICT has one -
    // a client library switches on it - and carrying `retryable=0`
    // explicitly rather than by omission, so the two look alike where they
    // are read.
    {StatusCode::kFkViolation, "FK_VIOLATION retryable=0 "},
    // The third constraint spelling (docs/spec/assertion.md §4.4, AS9),
    // shaped exactly like FK_VIOLATION and for its reason.
    {StatusCode::kAssertionViolation, "ASSERTION_VIOLATION retryable=0 "},
    // The fourth (BV-Q3), shaped exactly like the two above.
    {StatusCode::kTransitionViolation, "TRANSITION_VIOLATION retryable=0 "},
    // A write the transaction's `READ ONLY` declaration refused (CS): a
    // token of its own, because a client must tell it from the statement
    // being wrong - outside the transaction it would run.
    {StatusCode::kReadOnlyTransaction, "READ_ONLY_TRANSACTION retryable=0 "},
    // Statement shipping, this spelling's producer, retired (AT-S6); its
    // history is at cf889b63. The spelling stays because the wire pins it. Its own spelling
    // because it is the one refusal here that does **not** mean "nothing
    // happened": the statement may have committed. A client must be able to
    // tell it from the bare `ERR` it would otherwise wear, because the
    // correct response is to read the data back - not to retry, which
    // against engine-issued tuple keys would insert twice.
    {StatusCode::kUnknownOutcome, "UNKNOWN_OUTCOME retryable=0 "},
    // The refusal pair (status.hpp carries the test that separates them),
    // spelled because the distinction pays only at the client: "can I
    // rewrite this?" versus "should I ask a newer server?".
    {StatusCode::kUnsupported, "UNSUPPORTED retryable=0 "},
    {StatusCode::kNotImplemented, "NOT_IMPLEMENTED retryable=0 "},
};

}  // namespace

std::string ErrorReply(const Status& status) {
    for (const ErrorSpelling& spelling : kErrorSpellings) {
        if (status.code() == spelling.code) {
            return "ERR " + std::string(spelling.token) + status.message();
        }
    }
    return "ERR " + status.message();
}

Status DeadlockVictim(const std::string& waited_for) {
    return Status::TxnConflict(
        "deadlock: this transaction waited for " + waited_for +
        ", which is itself waiting on a row this transaction holds. This transaction closed "
        "the cycle, so its statement is the one refused; ROLLBACK to release its rows and let "
        "the other proceed");
}

namespace {

constexpr std::string_view kErrorPrefix = "ERR ";

// The spelling a rendered refusal's body - the line after its `ERR ` - opens
// with, or null for the bare arm.
const ErrorSpelling* SpellingOf(std::string_view body) noexcept {
    for (const ErrorSpelling& spelling : kErrorSpellings) {
        if (body.rfind(spelling.token, 0) == 0) return &spelling;
    }
    return nullptr;
}

// The code `OutcomeStatus` carries for a refused statement, with no `Status`
// built: `sys.statement_stats`' record allocates nothing (DF-R2). A refusal
// built from a bare message is `InvalidArgument`, as its line reads back.
StatusCode RefusalCodeOf(const DispatchOutcome& outcome) noexcept {
    if (!outcome.status.ok()) return outcome.status.code();
    std::string_view body = outcome.response;
    if (body.rfind(kErrorPrefix, 0) == 0) body.remove_prefix(kErrorPrefix.size());
    const ErrorSpelling* const spelling = SpellingOf(body);
    return spelling != nullptr ? spelling->code : StatusCode::kInvalidArgument;
}

}  // namespace

Status StatusFromErrorReply(std::string_view reply) {
    if (reply.rfind(kErrorPrefix, 0) != 0) return Status::OK();
    reply.remove_prefix(kErrorPrefix.size());

    if (const ErrorSpelling* const spelling = SpellingOf(reply)) {
        reply.remove_prefix(spelling->token.size());
        return Status::FromWire(static_cast<std::uint32_t>(spelling->code), std::string(reply));
    }
    // The bare arm. kInvalidArgument stands for every code that renders
    // bare - which is what makes this lossy, and harmless: `ErrorReply`
    // renders all of them identically, so the line the client is handed is
    // the line the dispatcher wrote whichever of them it was.
    return Status::InvalidArgument(std::string(reply));
}

Status OutcomeStatus(const DispatchOutcome& outcome) {
    return !outcome.status.ok() ? outcome.status : StatusFromErrorReply(outcome.response);
}

namespace {

// A statement's refusal: the line and the `Status` it was rendered from,
// so no site carries one without the other.
DispatchOutcome Refused(const Status& status) { return {ErrorReply(status), false, 0, status}; }

// What a statement's own chain examined, for its outcome (DF-S1): the rows
// and the pages of every step. `pages_fetched` is exact on a walk and one a
// keyed access (`exec::StepStats`).
DispatchOutcome::Examined ExaminedBy(const exec::ExecStats& stats) noexcept {
    const exec::StepStats total = stats.Total();
    return {total.rows_examined, total.pages_fetched};
}

// The catalog's bound on a name (`catalog::CheckNameFits`), refused at the
// name's byte: a name its fixed-width field cannot hold is never stored
// truncated. Three statements write one - a relation's, a column's, an
// index's - and each asks here, so they cannot word it three ways.
Status NameFitsAt(std::string_view what, std::string_view name, std::uint32_t byte_offset) {
    Status fits = catalog::CheckNameFits(what, name);
    if (fits.ok()) return fits;
    return Status::InvalidArgument(fits.message() + " (byte " + std::to_string(byte_offset) + ")");
}

}  // namespace

stats::LockWaitRecord CommandDispatcher::LockWaitRow(const txn::LockKey& key,
                                                    txn::LockMode mode, std::uint64_t waiter,
                                                    std::uint64_t holder) const {
    stats::LockWaitRecord row;
    row.core = core_id_;
    // The wall instant `NOW()` reads, so a row compares against it.
    row.started_us = exec::StatementContextNow().now_us;
    row.unit = key.unit;
    row.mode = mode;
    row.rel_oid = key.rel_oid;
    row.key = key.unit == txn::LockUnit::kRelation ? 0 : key.lo;
    row.waiter_trx = waiter;
    // A read borrow's id names no transaction (`IsReadHolder`).
    row.holder_trx = txn::IsReadHolder(holder) ? 0 : holder;
    return row;
}

sched::Coro CommandDispatcher::AwaitWriteBlock(std::string_view line, Session* session,
                                               DispatchOutcome* out,
                                               sched::MonoTimeNs* statement_deadline_ns) {
    // ---- R6-5: D5's bounded wait on an undecided row --------------------
    //
    // A writer of a row held by an undecided transaction **blocks**, with a
    // bounded ceiling ending in a named refusal, rather than being refused
    // up front with an internal state it can only spin on (D5; any
    // undecided holder since AO-S3, on any core since AX-S1).
    //
    // **The wait is on the statement, not on the row**, because there is
    // nowhere inside a write path to park: a conflict is found under a page
    // span in a row callback (`CheckWriteConflictBlocking` says so at the
    // site). So the statement is refused, nothing having been written -
    // which `EndWrite` is what establishes - this coroutine parks until the
    // doubt clears, and the statement runs again from the top. What the
    // client sees is one statement that took a while, which is what
    // "blocks" means to it.
    //
    // **Bounded once, not once per blocker.** The deadline is taken before
    // the first wait and every later one shares it, so a statement that is
    // blocked, freed, and blocked again by a *second* undecided transaction
    // still ends within one ceiling. That is what makes HP3's "no hang is
    // reachable" true of a shape that would otherwise be a loop with a
    // bounded body.
    //
    // **The discriminator is at the recording site**: `CheckWriteConflictBlocking`
    // notes a blocker only under `may_park_` and a live clock. The tests
    // below repeat it because they guard a dereference and a deadline
    // (`NowNs()` answers 0 with no clock, which would make the wait
    // unbounded), and so the deadline never starts for a caller with
    // nothing to wait on.
    //
    // **What the waiter is held by, in words** (AO-S6e-c). A tuple key of 0 is not
    // a row (`kFirstRowId` is 1): it is what an assertion's admission
    // records, whose contended resource is a *group*.
    const auto held_name = [](std::uint64_t tuple_key) {
        return tuple_key != 0 ? "row id=" + std::to_string(tuple_key)
                       : std::string("a bound assertion's group");
    };
    if (out->write_block.has_value() && txn_ != nullptr && clock_ != nullptr) {
        // **The bound is a fault net, not a ceiling** (AO-R8, AR2-R10): the
        // wait ends when the holder decides, and this bound fires only when
        // something is broken - reported as a fault below, never as busy.
        //
        // **Taken once for the statement, not once per entry** (AO-S6d,
        // item 16): a foreign-key probe's resume can open a wait of its own,
        // and a re-taken deadline would multiply the net by the rounds.
        if (*statement_deadline_ns == 0) {
            *statement_deadline_ns =
                NowNs() + lock_wait_fault_net_ns_;
        }
        const sched::MonoTimeNs deadline_ns = *statement_deadline_ns;
        // **The waiter's identity for the wait-for graph** (AO-S4a). Zero
        // means "no edge": a statement holding nothing can be in no cycle.
        // An explicit transaction holds rows, and so does an autocommit
        // statement parked mid-walk (AO-S3b), whose open scope can be the
        // other half of a cycle - a waiter the graph cannot name would be a
        // deadlock only the fault net ends (AR2-R10).
        Session& waiting_session = session != nullptr ? *session : autocommit_session_;
        // **Re-read every turn**: an autocommit statement refused before
        // writing, re-run, can write rows and park mid-walk, so its identity
        // appears mid-loop.
        const auto waiter_now = [&waiting_session]() -> std::uint64_t {
            if (const std::optional<Session::ParkedWrite>& parked =
                    waiting_session.parked_write();
                parked.has_value() && parked->txn != nullptr) {
                return parked->txn->id();
            }
            return waiting_session.transaction() != nullptr
                       ? waiting_session.transaction()->id()
                       : 0;
        };
        std::uint64_t waiter_id = waiter_now();
        bool deadlocked = false;
        while (out->write_block.has_value()) {
            const DispatchOutcome::WriteBlock block = *out->write_block;
            // **EN-S2: no wait, a re-run that claims first.** The holder has
            // decided; what the re-run owes is the claim before its view,
            // and the statement's one such re-run is spent by it.
            if (block.claim_first.has_value()) {
                // Bounded by the statement's fault net, as every other
                // re-run here is: a refused pre-claim gives the re-run back
                // (`BeginWrite`), so without the net a row committed to
                // in every window would re-run the statement for ever.
                if (NowNs() >= deadline_ns) {
                    RefuseParkedWrite(*out, waiting_session,
                                      out->status.ok()
                                          ? Status::TxnConflict(held_name(block.tuple_key) +
                                                                " was written by transaction " +
                                                                std::to_string(block.trx_id))
                                          : out->status);
                    break;
                }
                if (logging(LogLevel::kDebug)) {
                    log_->Debug("lock", "core " + std::to_string(core_id_) + ": " +
                                            held_name(block.tuple_key) +
                                            " was committed by transaction " +
                                            std::to_string(block.trx_id) +
                                            " after the statement's view; running it again, "
                                            "claiming the row first");
                }
                // No wake travels with it: the arm requires a granted claim,
                // and a refused pre-claim drops its own (`BeginWrite`).
                assert(block.slot == nullptr);
                ++claim_first_reruns_;
                const MayParkScope parking(*this, /*allowed=*/true, out->statement);
                waiting_session.set_claim_first_spent(out->statement);
                claim_first_.emplace(*block.claim_first, block.mode);
                *out = DispatchAndStage(line, session);
                claim_first_.reset();
                continue;
            }
            // An identity that changed leaves the old one's edge behind,
            // and a stale edge is a false cycle for the next waiter to
            // close against - so it goes with the identity it named.
            const std::uint64_t was = waiter_id;
            waiter_id = waiter_now();
            if (was != waiter_id && was != 0 && locks_ != nullptr) locks_->ClearWaitFor(was);
            if (NowNs() >= deadline_ns) break;
            // The holder released above the snapshot ceiling
            // (`WaitForRowWriter`'s grant arm carries the argument).
            const bool on_ceiling = block.ceiling_lsn != txn::kNoCommitLsn;
            // **The edge, and the cycle test in the same breath.** A cycle
            // can only close at the instant a waiter adds the edge that
            // closes it, so the waiter that would close one is the victim
            // and is refused rather than parked - AO-R7's rule, applied
            // where it is exactly true instead of up to a cadence later.
            // None for a ceiling wait: what it waits on is a commit past
            // its decide, which waits for no lock and closes no cycle.
            // No edge to a read holder - a reader or `PURGE INDEX` - which
            // never waits, so it can close no cycle (`lock_table.hpp`).
            if (locks_ != nullptr && waiter_id != 0 && !on_ceiling &&
                !txn::IsReadHolder(block.trx_id) &&
                locks_->NoteWaitFor(waiter_id, block.trx_id)) {
                deadlocked = true;
                // A victim's row by the park's rule: a slot, not yet flipped.
                if (block.slot != nullptr && !txn::LockWaitReady(block.slot)) {
                    stats::LockWaitRecord row =
                        LockWaitRow(block.key, block.mode, waiter_id, block.trx_id);
                    row.outcome = stats::LockWaitOutcome::kDeadlock;
                    stats::LockWaitLog::Record(row);
                }
                break;
            }
            // **`sys.lock_waits`' row** (BO-S3): a wait on the unit's slot,
            // from the park to its end; a poll with no slot is not one, and
            // neither is a slot already flipped - the re-run is immediate.
            std::optional<stats::PendingLockWait> row;
            if (block.slot != nullptr && !txn::LockWaitReady(block.slot)) {
                row.emplace(clock_, LockWaitRow(block.key, block.mode, waiter_id, block.trx_id));
            }
            // **On the unit's slot where the refused ask handed one back**
            // (AX-S2b): the release flips it and kicks this core, whichever
            // core released, so the re-run comes after the release - not
            // in the window between the holder's decide and its release,
            // where it would be refused. Where there is no slot the wait
            // settles the moment the transaction is decided, whichever way
            // - a committed one releases the row to a re-read, an aborted
            // one puts the old version back - on a poll that nothing kicks
            // (`known-gaps.md`, Locks). On the ceiling, the marker's lift
            // kicks this core.
            const auto freed = [this, &block, on_ceiling] {
                if (on_ceiling) return txn_->CeilingCovers(block.ceiling_lsn);
                return block.slot != nullptr ? txn::LockWaitReady(block.slot)
                                             : !txn_->IsInFlight(block.trx_id);
            };
            const std::function<bool()> released = [this, &freed, deadline_ns] {
                return freed() || NowNs() >= deadline_ns;
            };
            {
                // Counted in before the wait's first read of the ceiling,
                // the order `CeilingWait` states.
                std::optional<txn::TransactionManager::CeilingWait> counted;
                if (on_ceiling) counted.emplace(*txn_);
                sched::WaitScope wait(on_ceiling ? stats::WaitEvent::kCommitCeilingWait
                                                 : stats::WaitEvent::kAppLockWait,
                                      on_ceiling ? block.ceiling_lsn : block.trx_id);
                co_await sched::WaitUntil{&released};
            }
            const bool settled = freed();
            if (row.has_value()) {
                row->End(settled ? stats::LockWaitOutcome::kGranted
                                 : stats::LockWaitOutcome::kFaultNet);
            }
            // Dropped however the wait ended, as `AwaitRelationLock` drops
            // its own - and cleared on the outcome, so an exit below that
            // refuses the statement has nothing left to drop.
            if (block.slot != nullptr) {
                locks_->DropWake(block.key, block.slot);
                out->write_block->slot.reset();
            }
            if (!settled) break;  // the net, not the decision
            if (logging(LogLevel::kDebug)) {
                log_->Debug("lock", "core " + std::to_string(core_id_) + " held a write of " +
                                        held_name(block.tuple_key) + " until transaction " +
                                        std::to_string(block.trx_id) +
                                        (on_ceiling ? "'s commit was under the snapshot ceiling"
                                                    : " decided") +
                                        ", and is running it again");
            }
            const MayParkScope parking(*this, /*allowed=*/true, out->statement);
            *out = DispatchAndStage(line, session);
        }
        // However the wait ended - granted, victim, or the net - this
        // transaction is no longer waiting for anything, and an edge left
        // behind would be a false cycle for the next waiter to close
        // against.
        //
        // **The one exit this line does not cover is the decide's**, and
        // that is deliberate rather than missed. A coroutine destroyed *at*
        // the suspend point - a session dropped mid-wait - never runs this,
        // so the edge outlives its statement. It cannot outlive its
        // *transaction*: `TransactionManager::Commit` and `Abort` clear it
        // with the borrows (AO-R6), and a stale edge matters only while the
        // transaction it names is still in flight: a waiter is recorded
        // against a holder `IsInFlight` admits, or since AY-S3 against a
        // decided one its unit's wake names - which waits for nothing and
        // whose release clears its edges, so it can close no cycle. An RAII guard
        // here would be the wrong shape: the table is instance-scoped and a
        // destructor running during teardown would reach it after its
        // owner is gone.
        if (locks_ != nullptr && waiter_id != 0) locks_->ClearWaitFor(waiter_id);

        if (deadlocked) {
            // **The victim** (AO-R7). `TxnConflict` because that is the one
            // retryable code and a deadlock genuinely is retryable - the
            // transaction that survives will have released by the time this
            // one comes back - and the message names deadlock, because an
            // operator meeting a conflict needs to know whether to look for
            // contention or for a lock-order bug in the application.
            //
            // The waiter is the victim and the holder is untouched (R1: a
            // detector aborts the waiter, never revokes a holder), which is
            // what makes the outcome deterministic rather than a race
            // between two transactions to notice.
            const DispatchOutcome::WriteBlock block = *out->write_block;
            const std::string held = held_name(block.tuple_key);
            // **What is aborted is the statement; the transaction is
            // poisoned and still holds its rows.** Saying "the other
            // proceeds" without saying when would be the convenient
            // sentence rather than the true one: the survivor's wait ends
            // when this client rolls back, which is the same contract every
            // other failed statement inside a transaction has (PostgreSQL
            // holds locks to transaction end too).
            RefuseParkedWrite(*out, waiting_session,
                              DeadlockVictim(held + ", held by transaction " +
                                             std::to_string(block.trx_id)));
        }
        if (out->write_block.has_value()) {
            // **The fault net fired: a defect report, not an outcome** (AO-R8,
            // AR2-R10 as AR2-A amends it) - a detector that missed a cycle, or
            // a holder that is stuck. `TxnConflict` because `IsRetryable`
            // admits exactly that code, and **not** `UnknownOutcome`: this
            // statement plainly did nothing. The message names the net.
            const DispatchOutcome::WriteBlock block = *out->write_block;
            const std::string held = held_name(block.tuple_key);
            // **A ceiling wait names what it waited for**: its holder has
            // decided, so "has not decided" would be false of it.
            const bool on_ceiling = block.ceiling_lsn != txn::kNoCommitLsn;
            // **For a bound assertion's group it means contention, not a
            // defect** (AO-S6e-c): every writer touching one group serialises
            // on it, so the message says so. Whether a group wait should have
            // a shorter bound of its own is undecided (AO-0 item 22).
            const std::string why =
                on_ceiling
                    ? std::string(
                          "Another commit has held the snapshot ceiling below that commit for "
                          "that long, so reaching the net means a commit's sync is slow or "
                          "stuck - not that the row was busy")
                : block.tuple_key != 0
                    ? std::string(
                          "A wait ends when the holder decides, so reaching the net means a "
                          "deadlock went undetected or a holder is stuck - not that the row "
                          "was busy")
                    : std::string(
                          "A bound assertion's group is held for a transaction's length, so "
                          "reaching the net here means the group is contended rather than that "
                          "anything is stuck - retry, or narrow the assertion's grouping");
            RefuseParkedWrite(
                *out, waiting_session,
                Status::TxnConflict(
                    held + (on_ceiling ? " was written by transaction " : " is held by transaction ") +
                    std::to_string(block.trx_id) +
                    (on_ceiling ? ", whose commit no new snapshot covers after "
                                : ", which has not decided after ") +
                    std::to_string(lock_wait_fault_net_ns_ / 1'000'000) +
                    " ms; the write hit the lock-wait fault net and was refused. " + why));
        }
    }
    co_return Status::OK();
}

sched::Coro CommandDispatcher::AwaitStatementWaits(std::string_view line, Session* session,
                                                   DispatchOutcome* out,
                                                   sched::MonoTimeNs* statement_deadline_ns) {
    // **One loop over both waits** (AO-S6e-a): each re-run is a fresh
    // statement and can meet what the other waits for, so two sequential
    // arms would refuse what a wait could get past (item 16). Both waits
    // are deadline-bounded and clear their own field on every exit. One
    // function, so the first dispatch and a foreign-key probe's resume
    // cannot diverge.
    for (;;) {
        // DE: a discarded run carries nothing but its page; the run after
        // the read is a fresh statement and can meet either wait below.
        if (out->page_wait.has_value()) {
            co_await AwaitPageRead(line, session, out, statement_deadline_ns);
            continue;
        }
        // DT: a write's walk paused between two leaves; the resume is the
        // same statement and can meet any wait here.
        if (out->walk_pause) {
            co_await AwaitWalkPause(line, session, out);
            continue;
        }
        if (out->write_block.has_value()) {
            co_await AwaitWriteBlock(line, session, out, statement_deadline_ns);
            continue;
        }
        if (out->lock_wait.has_value()) {
            co_await AwaitRelationLock(line, session, out, statement_deadline_ns);
            continue;
        }
        break;
    }
    // **No wait is pending, so a park still on the session is one nothing
    // will resume.** A re-run enters through `DispatchInner`, whose gates
    // (the archive's, closed by another thread at any moment) answer before
    // the handler whose resume branch takes the park back. Its scope is
    // ended here, with the gate's refusal as the answer; otherwise an owned
    // transaction would never decide and the session's next UPDATE would
    // resume this statement's walk.
    EndStrandedPark(session != nullptr ? *session : autocommit_session_, out);
    // ---- BA-S15: a `SELECT`'s walk runs here, sliced --------------------
    //
    // After the waits, which re-run a statement whole and so may replace a
    // head's reply - a reply carrying a walk carries no wait - and before
    // anything after a dispatch reads the outcome: every dispatch
    // `DispatchAsync` makes is followed by this function.
    if (out->select_run != nullptr) co_await CompleteSelect(line, out);
    // ---- A1 stage 2: a relation-X build's walk, sliced, then its tail ---
    //
    // Here for the walk's reason: a head that handed a build on carries no
    // wait, and nothing after a dispatch reads the outcome before this.
    if (out->build_run != nullptr) co_await CompleteBuild(line, out);
    co_return Status::OK();
}

bool CommandDispatcher::MissRefusalAdmitted(const Session& session) const noexcept {
    if (page_reader_ == nullptr || session.miss_refusals() >= kMaxMissReruns) return false;
    // A caller with nowhere to park runs the statement again only inside
    // `Dispatch`'s loop, and only where the read is made at the request - a
    // reader with no thread. One with threads would have this thread wait
    // for another's read, which is the wait a synchronous read already is.
    if (!may_park_ && (!reruns_structural_ || page_reader_->threaded())) return false;
    const ResultSink* const sink = session.result_sink();
    return sink == nullptr || !sink->Streamed();
}

PageId CommandDispatcher::BeginMissRerun(Session& waiting, DispatchOutcome* out) {
    const PageId page = *out->page_wait;
    out->page_wait.reset();
    ResultSink* const sink = waiting.result_sink();
    // **Never after a row has left** (CE-R4, `[quiet-wrong]`). A guard, and
    // nothing reaches it today: an armed body is a descent, which meets no
    // slice boundary and so hands no row on before it returns, and the arm
    // is dropped where a sink first does (`WireResultSink::TakeSealed`). A
    // refusal noted before a hand-on would be answered as BA-S14 answers
    // its own - retryable, and by the protocol's rule rows followed by an
    // error are no result.
    if (sink != nullptr && sink->Streamed()) {
        const Status refused = Status::TxnConflict(
            "a page this statement read would have had to be waited for after rows had been "
            "sent; the statement was not run again - retry it");
        const stats::StatementBinding binding = out->binding;
        *out = DispatchOutcome{ErrorReply(refused), false, 0, refused};
        out->binding = binding;
        return kInvalidPageId;
    }
    // The run after the read starts with no rows, as BA-S14's does (CE-A1).
    if (sink != nullptr) sink->Rewind();
    waiting.set_miss_refusals(waiting.miss_refusals() + 1);
    Contention::Add(Tally::kMissReruns);
    return page;
}

sched::Coro CommandDispatcher::AwaitPageRead(std::string_view line, Session* session,
                                             DispatchOutcome* out,
                                             sched::MonoTimeNs* statement_deadline_ns) {
    // ---- DE: a read leaves this reactor ---------------------------------
    //
    // The statement's body was refused a page the device could not hand
    // over at once, and `StageStatement` discarded it. Nothing of it is
    // held: its view, its borrow and its pins ended with the run. The page
    // goes to the reader, whose thread waits for the device; this task
    // parks, so every other session of the core runs; then the statement is
    // run again from the top and finds the page where a read that does not
    // wait can take it.
    Session& waiting = session != nullptr ? *session : autocommit_session_;
    const std::uint64_t statement = out->statement;
    const PageId page = BeginMissRerun(waiting, out);
    if (page == kInvalidPageId) co_return Status::OK();

    // One deadline for the statement, the fault net, as every wait here.
    if (*statement_deadline_ns == 0) *statement_deadline_ns = NowNs() + lock_wait_fault_net_ns_;
    const sched::MonoTimeNs deadline_ns = *statement_deadline_ns;
    const storage::PageReader::Ticket ticket = page_reader_->Submit(page, core_id_);
    const std::atomic<bool>* const cancel = waiting.cancel_flag().get();
    const std::function<bool()> read = [this, &ticket, deadline_ns, cancel] {
        return ticket.done() || NowNs() >= deadline_ns ||
               (cancel != nullptr && cancel->load(std::memory_order_relaxed));
    };
    {
        // DE-R9: the read's event, a suspension here where it was a
        // synchronous scope. The run below books none for this page.
        sched::WaitScope wait(stats::WaitEvent::kIoPageRead, page);
        co_await sched::WaitUntil{&read};
    }
    // **A wait that ended without its read ends the refusals** (DE-R7): the
    // deadline passed, or the client cancelled. Every later run of this
    // statement reads synchronously - a slow answer, never a refused one -
    // and a cancel is then taken where the statement would have taken it.
    if (!ticket.done()) waiting.set_miss_refusals(kMaxMissReruns);

    // The park was this page's one `io.page_read` only if its read was made
    // (DE-R9): after a deadline or a cancel the run below reads it itself,
    // and that read is the event.
    const storage::ParkedReadScope parked(ticket.done() ? page : kInvalidPageId);
    const MayParkScope parking(*this, /*allowed=*/true, statement);
    *out = DispatchAndStage(line, session);
    co_return Status::OK();
}

void CommandDispatcher::EndStrandedPark(Session& waiting, DispatchOutcome* out) {
    if (!waiting.parked_write().has_value()) return;
    Status refused = OutcomeStatus(*out);
    // Never OK: `EndWrite` would commit an owned scope half written. No
    // gate answers without an error today; `TxnConflict` as the fault
    // net's refusal is, the statement being unwound and safe to retry.
    if (refused.ok()) {
        refused = Status::TxnConflict(
            "a parked write's re-run was answered without reaching its handler; the "
            "statement was refused and what it had written is undone");
    }
    RefuseParkedWrite(*out, waiting, refused);
}

CommandDispatcher::WalkSlice CommandDispatcher::WriteSliceFor(const WriteScope& scope) const {
    WalkSlice slice;
    if (scope.txn == nullptr || scope.session == nullptr || locks_ == nullptr ||
        !(may_park_ || reruns_structural_)) {
        return slice;
    }
    // The walking session's level sets the slice, as a `SELECT`'s (DT-Q2 (a)).
    slice.leaves = PagesPerSlice(scope.session->priority());
    return slice;
}

DispatchOutcome CommandDispatcher::PausedWalk(const WriteScope& scope, catalog::Oid oid,
                                              WalkCursor cursor, std::uint32_t rows_done) {
    if (std::optional<Status> held = BorrowOrWait(scope, txn::LockKey::Relation(oid),
                                                  RepeatableReadWait::kCapable)) {
        return Refused(*held);
    }
    // **A pause is the statement's only wait.** No wait an earlier ask
    // recorded stands at a leaf boundary - a held row stops the walk inside
    // its leaf, a refused relation ends the statement - but a note left on
    // these members would travel beside the pause and be overwritten by the
    // resume with its registration still in the table. `StageStatement`
    // drops a wake no blocker carries.
    ClearBlocker();
    if (lock_wait_.has_value()) {
        if (locks_ != nullptr) locks_->DropWake(lock_wait_->key, lock_wait_->slot);
        lock_wait_.reset();
    }
    ++write_walk_pauses_;
    DispatchOutcome parked;
    parked.parked_mid_walk = true;
    cursor.rows_done = rows_done;
    parked.walk_cursor = std::move(cursor);
    parked.walk_pause = true;
    return parked;
}

sched::Coro CommandDispatcher::AwaitWalkPause(std::string_view line, Session* session,
                                              DispatchOutcome* out) {
    // ---- DT: a write gives its core back ---------------------------------
    //
    // The walk stopped between two leaves and its body returned: no latch,
    // no pin and no no-refuse window is held (DT-R1; the suspend audit
    // checks). What the statement keeps is on the session - its transaction
    // and so its lock units and the relation's `IX` (DT-R7), its snapshot,
    // its cursor (`Session::ParkedWrite`) - as a mid-walk park's is. Every
    // other session of the core runs; then `line` is dispatched again and
    // `RunWalkWrite`'s resume branch carries the walk on.
    const std::uint64_t statement = out->statement;
    // One turn of the run queue, booked there (`sched.run_queue`), as a
    // `SELECT`'s slice boundary is.
    //
    // **And where a cancel is taken** (DT §2.4, `protocol.md` §10): before
    // the yield and again after it, as a walking `SELECT`'s boundary takes
    // one. A `C_CANCEL` and a connection closed under its statement set the
    // same flag (`TcpServer::CloseClient`), so either ends the write here
    // instead of at its last row.
    Session& waiting = session != nullptr ? *session : autocommit_session_;
    if (CancelPausedWalk(waiting, out)) co_return Status::OK();
    co_await sched::Yield{};
    if (CancelPausedWalk(waiting, out)) co_return Status::OK();
    const MayParkScope parking(*this, /*allowed=*/true, statement);
    *out = DispatchAndStage(line, session);
    co_return Status::OK();
}

bool CommandDispatcher::CancelPausedWalk(Session& waiting, DispatchOutcome* out) {
    if (!waiting.TakeCancel()) return false;
    // The park's scope ends as a refused resume's does: an owned
    // transaction is aborted, so no row of the statement stays written, and
    // an explicit one keeps its rows and is failed - the client's `ROLLBACK`
    // undoes them (`RefuseParkedWrite`).
    const CurrentCoreGuard as_this_core(core_id_);
    RefuseParkedWrite(*out, waiting, Status::Cancelled("cancelled by request"));
    out->walk_pause = false;
    return true;
}

sched::Coro CommandDispatcher::AwaitRelationLock(std::string_view line, Session* session,
                                                 DispatchOutcome* out,
                                                 sched::MonoTimeNs* statement_deadline_ns) {
    // ---- AO-S6e-b: DDL waits for a positioned reader ---------------------
    //
    // The ask was made inside the DDL body, before its first catalog write,
    // and the body returned its refusal - so nothing of this statement is
    // on a page and the re-run below is a whole fresh statement.
    //
    // **What it still holds depends on whose transaction it is**, and the
    // edge below turns on exactly that: an autocommit drop's transaction
    // was unwound by `InDdlStatement` before this ran, so it holds nothing
    // and can be no half of a cycle; inside an explicit transaction it
    // holds everything that transaction has written, and `EndWrite`
    // deliberately withheld the poison so this wait could happen at all.
    //
    // **What is waited on is the slot, not the holder's decide.** The
    // holder may be a read borrow, which no in-flight table holds, and for
    // a transaction the slot flips at the release rather than the retire.
    // The release flips it from whichever core releases; the kick is
    // AU-S2's. `locks_` and the slot are non-null by construction: the
    // field is set only where a `TryAcquire` asked for a wake and got one.
    const DispatchOutcome::LockWait wait = *out->lock_wait;
    out->lock_wait.reset();

    // Bounded once for the statement, by the lock family's own fault net -
    // the same bound and the same variable as the write-block wait, because
    // a statement that waits for a row and then for a relation has waited
    // once (AO-S6d, item 16).
    if (*statement_deadline_ns == 0) {
        *statement_deadline_ns = NowNs() + lock_wait_fault_net_ns_;
    }

    // **The edge, for the one waiter here that can be half of a cycle.**
    // An autocommit DDL holds nothing while it waits - `InDdlStatement`
    // unwound its transaction before this ran - so it registers none, which
    // is the write-block loop's own rule for the same reason. **Inside an
    // explicit transaction it holds everything the transaction has
    // written**, and the holder it waits for need not be a reader: a
    // relation `X` is refused by the `IX` of any writer of that relation,
    // and that writer can be waiting for a row this transaction holds. So
    // the edge is drawn, and a registration that would close a cycle makes
    // this statement the victim (AO-R7) rather than a wait the fault net
    // ends.
    Session& waiting_session = session != nullptr ? *session : autocommit_session_;
    const std::uint64_t waiter_id = waiting_session.transaction() != nullptr
                                        ? waiting_session.transaction()->id()
                                        : 0;
    const std::shared_ptr<txn::LockWaitSlot> slot = wait.slot;
    // **Only against a holder that is a transaction**: a read borrow's id
    // is not one, it never decides, and it never waits - so an edge to it
    // is an entry the walk can only ever pass through on its way to
    // nothing. The graph holds transactions, which is what its contract
    // says.
    // (Holder 0 is `BorrowChain`'s stale-memo re-run, which waits on nobody.)
    if (waiter_id != 0 && wait.holder != 0 && !txn::IsReadHolder(wait.holder) &&
        locks_->NoteWaitFor(waiter_id, wait.holder)) {
        // A victim's row by the park's rule: a slot not yet flipped.
        if (!txn::LockWaitReady(slot)) {
            stats::LockWaitRecord row = LockWaitRow(wait.key, wait.mode, waiter_id, wait.holder);
            row.outcome = stats::LockWaitOutcome::kDeadlock;
            stats::LockWaitLog::Record(row);
        }
        locks_->DropWake(wait.key, slot);
        locks_->ClearWaitFor(waiter_id);
        RefuseParkedWrite(*out, waiting_session,
                          DeadlockVictim(std::string(txn::LockUnitName(wait.key.unit)) + " oid " +
                                         std::to_string(wait.key.rel_oid) + ", held by " +
                                         HolderName(wait.holder)),
                          wait.poisons);
        co_return Status::OK();
    }

    // `sys.lock_waits`' row (BO-S3), unless the slot was flipped before the
    // park: a stale memo's re-run or an ask granted after its refusal, which
    // wait for nothing.
    std::optional<stats::PendingLockWait> row;
    if (!txn::LockWaitReady(slot)) {
        row.emplace(clock_, LockWaitRow(wait.key, wait.mode, waiter_id, wait.holder));
    }
    // **A holder that reports progress is not stuck** (`holder_progress.hpp`):
    // a relation-`X` build's waiter reaching the net asks whether the build
    // advanced since it last looked, and if so restarts the statement's one
    // bound rather than refusing. The net then fires only on a net's length
    // of silence - a holder that registered nothing, or stopped advancing.
    std::optional<std::uint64_t> holder_seen = locks_->progress().Read(wait.holder);
    const std::function<bool()> freed = [this, slot, statement_deadline_ns,
                                         holder = wait.holder, &holder_seen] {
        if (txn::LockWaitReady(slot)) return true;
        const sched::MonoTimeNs now = NowNs();
        if (now < *statement_deadline_ns) return false;
        const std::optional<std::uint64_t> count = locks_->progress().Read(holder);
        if (!count.has_value() || count == holder_seen) return true;
        holder_seen = count;
        *statement_deadline_ns = now + lock_wait_fault_net_ns_;
        return false;
    };
    {
        sched::WaitScope lock_wait(stats::WaitEvent::kAppLockWait, wait.holder);
        co_await sched::WaitUntil{&freed};
    }
    if (row.has_value()) {
        row->End(txn::LockWaitReady(slot) ? stats::LockWaitOutcome::kGranted
                                          : stats::LockWaitOutcome::kFaultNet);
    }
    if (waiter_id != 0) locks_->ClearWaitFor(waiter_id);
    // Dropped however the wait ended. A registration left behind outlives
    // the statement that made it and would keep its entry alive with a
    // waiter nobody flips a second time - and the re-run cannot reclaim it,
    // because it asks under a new id and this record is addressable only by
    // its slot.
    locks_->DropWake(wait.key, slot);

    if (!txn::LockWaitReady(slot)) {
        // **The net fired, and that is a defect report** (AO-R8): the
        // refusal already in `out` is the one the ask produced, rendered
        // once, at the site that knew what it asked for.
        if (logging(LogLevel::kWarn)) {
            log_->Warn("lock", "core " + std::to_string(core_id_) + " refused a statement after " +
                                   std::to_string(lock_wait_fault_net_ns_ / 1'000'000) +
                                   " ms waiting for " + txn::LockUnitName(wait.key.unit) + " oid " +
                                   std::to_string(wait.key.rel_oid) + ", held by " +
                                   HolderName(wait.holder));
        }
        // **The poison `EndWrite` withheld for this wait**, restored at the
        // one exit nothing else restores it on (the victim arm has
        // `RefuseParkedWrite`, a re-run `EndWrite`); without it the failed
        // transaction would commit (§6's failure atomicity). Not for a
        // statement that poisons nothing - a `CREATE ASSERTION`'s build.
        if (waiting_session.in_explicit_txn() && wait.poisons) waiting_session.Poison();
        co_return Status::OK();
    }
    if (logging(LogLevel::kDebug)) {
        log_->Debug("lock", "core " + std::to_string(core_id_) + " held a statement until " +
                                HolderName(wait.holder) + " released " +
                                txn::LockUnitName(wait.key.unit) + " oid " +
                                std::to_string(wait.key.rel_oid) + ", and is running it again");
    }
    // **A wake is not a grant** (`lock_table.hpp`): the unit may have been
    // taken again between the flip and this line - by another reader, which
    // never waits and so never queues behind this asker. The re-run asks
    // again and parks again if it must, and the statement's one deadline is
    // what bounds the sequence rather than each turn of it.
    const MayParkScope parking(*this, /*allowed=*/true, out->statement);
    *out = DispatchAndStage(line, session);
    co_return Status::OK();
}

sched::Coro CommandDispatcher::DispatchAsync(std::string_view line, Session* session,
                                             DispatchOutcome* out) {
    // A deferred `strict` commit this statement leaves behind (BA-S7 part 2)
    // is parked on below even if a re-run's outcome no longer names it: an
    // entry nobody parks on would hold its marker, and so cap every
    // snapshot on the instance, until some other statement's park ran it.
    // Found by this call's number, not by the queue's length: another
    // statement of this core stages its own inside this one's parks and
    // walk (BA-S15), and this statement must not wait out that one's sync.
    const std::uint64_t statement = ++last_statement_;
    // `sys.statement_stats` times the statement from here to its reply
    // (BO-S5); a frame destroyed at a park never replies and is no call.
    const sched::MonoTimeNs began_ns = NowNs();
    const StatementHead head = BeginStatement(session);
    out->statement = statement;
    // DE: this statement's refused runs are counted from here.
    (session != nullptr ? *session : autocommit_session_).set_miss_refusals(0);
    // The shape ASH samples this statement under (CJ WE07): none until the
    // dispatch below names it, so a sample of the waits before it (the run
    // queue, BA-R1c's ceiling) does not carry the previous statement's.
    sched::SessionWaitStats* const ash_stats =
        (session != nullptr ? session : &autocommit_session_)->WaitStats();
    ash_stats->fingerprint.set(0);
    // The pattern id's one reader is the controller's wait signal, through
    // the sampler: published for it only while its switch is on (`rules.md`
    // §3a). A statement that began before a switch-on keeps the word an
    // earlier one left, and a wait of it sampled then is counted to that
    // shape - a count's difference at the flip (DL-R10).
    const bool for_collector = CollectorOn();
    if (for_collector) ash_stats->pattern_id.set(0);
    // Every statement runs on the core its session is on (AT-S9). What
    // suspends here is a statement's own wait - a lock, a blocking writer,
    // the group commit - never a stage on another core.

    // ---- BA-R1c: the session's own last commit, before any mint ----------
    //
    // Another core's commit marker can hold the snapshot ceiling below a
    // commit this session was already acknowledged - for a whole `strict`
    // sync - and a statement minted under it misses its own session's row.
    // So the statement waits here, at the boundary, holding nothing, until
    // the markers below its bound lift; the last lift kicks this core
    // (`instance_visibility.hpp`'s "acknowledged-commit bound" note). Not a
    // mint at the bound instead: that covers a commit whose entry is not in.
    if (const wal::Lsn bound = UncoveredCommit(session); bound != wal::kNoLsn) {
        const txn::TransactionManager::CeilingWait waiting(*txn_);
        const std::function<bool()> covered = [this, bound] { return txn_->CeilingCovers(bound); };
        sched::WaitScope wait(stats::WaitEvent::kCommitCeilingWait, bound);
        co_await sched::WaitUntil{&covered};
    }

    // **The statement may park from here**, which is the whole difference
    // between this entry point and `Dispatch()` - and the condition every
    // wait below is admitted under. Set and cleared around
    // the synchronous half, which takes no suspension point, so it never
    // spans a park and never describes another statement.
    {
        // **RAII** (AO-S6d): a leaked `may_park_` grants a parking
        // allowance, and the guard keeps that structural should a
        // `co_return` or `co_await` ever appear inside a window.
        const MayParkScope parking(*this, /*allowed=*/true, statement);
        *out = DispatchAndStage(line, session);
    }
    // Kept from the first run: every re-run is the same text, and a reply
    // rebuilt below (a refused commit, a walk's end) need not carry it.
    const std::uint64_t fetch_id = out->fetch_id;
    // And what it bound, for a re-run that is answered before its bind: the
    // fetch id above would otherwise be recorded beside no binding.
    const stats::StatementBinding first_binding = out->binding;
    ash_stats->fingerprint.set(fetch_id);
    if (for_collector) ash_stats->pattern_id.set(out->pattern_id);

    // ---- R6-5: D5's bounded wait on an undecided row --------------------
    //
    // `AwaitWriteBlock` is the whole of it, reached through
    // `AwaitStatementWaits` over what the statement's own dispatch
    // produced. The frame is allocated only where there is something to
    // wait for.
    //
    // **The deadline is the statement's** and is threaded through both
    // callers for the reason the function states.
    sched::MonoTimeNs statement_deadline_ns = 0;
    co_await AwaitStatementWaits(line, session, out, &statement_deadline_ns);

    // ---- DJ-S3: a transaction's head waits for an in-flight slot ---------
    //
    // **A wait in place of a refusal** (DJ-Q9 (a)). `Begin` refuses once
    // its core publishes `kInFlightSlotsPerCore` transactions, before it
    // issues an id; the statement it refused - a `BEGIN`, or an autocommit
    // write opening its own scope - had written nothing, so it parks until
    // the core has a slot and runs again whole. Bounded by the lock family's
    // fault net, counted from the first refusal; at it the last run's
    // refusal is the answer, as before. A slot frees when a transaction of
    // this core decides, which runs on this reactor, so the level-triggered
    // poll sees it at the next turn and nothing needs a kick. No move to
    // another core: the statement is past its head, and the placer reads no
    // slot count (DJ-S0). **Before the structural re-run and the PURGE
    // wait**, so the run a slot admits still has both: placed after them,
    // an admitted write's stale descent reached the client and an admitted
    // PURGE answered its horizon refusal unwaited.
    if (out->slot_wait && txn_ != nullptr && clock_ != nullptr) {
        const sched::MonoTimeNs deadline_ns = NowNs() + lock_wait_fault_net_ns_;
        while (out->slot_wait && NowNs() < deadline_ns) {
            const std::function<bool()> freed = [this, deadline_ns] {
                return !txn_->InFlightFull() || NowNs() >= deadline_ns;
            };
            {
                sched::WaitScope wait(stats::WaitEvent::kResTxnSlot, core_id_);
                co_await sched::WaitUntil{&freed};
            }
            {
                const MayParkScope parking(*this, /*allowed=*/true, statement);
                *out = DispatchAndStage(line, session);
            }
            co_await AwaitStatementWaits(line, session, out, &statement_deadline_ns);
        }
        out->slot_wait = false;
    }

    // ---- BA-S14: a structural refusal waits a turn and runs again --------
    //
    // **A stale descent's `TxnConflict` stops reaching the client** (BA-R11,
    // BA-Q10). Seven sites give up a descent whose path another core's split
    // or root growth made stale; until BA-S14 that refusal went to the client
    // as `retryable=1`, and BA-S4's census counted 20 of them. A statement
    // that wrote nothing before the refusal is re-run here from the top,
    // after one yield so the core that split runs on: the re-run re-reads
    // the root, which a growth moved through the schema word. Bounded by the
    // statement's one deadline, the fault net, like every other wait in
    // this function; the refusal that outlasts it is answered, and poisons
    // an explicit transaction where a write's refusal would have (a read's
    // never does). A statement that wrote rows first keeps today's refusal
    // (`txn.md` §9: no statement-level rollback) - `EndWrite` clears the
    // note for it. No B-link move-right (BA-Q10).
    //
    // **A statement refused a buffer-pool frame runs again the same way**
    // (DX-S2), after a drain of the pool's dirty queue taken here, holding
    // nothing (`PoolRerunDue`): its refusal was raised with its leaf held,
    // so the wait cannot be taken there. Re-run only if the drain wrote
    // something; a statement that wrote a row first keeps the refusal
    // (DX-R1), and so does a synchronous dispatcher (DX §2.3).
    for (std::uint64_t pool_reruns = 0;;) {
        if (!StructuralRerunDue(*out, session, statement_deadline_ns) &&
            !PoolRerunDue(*out, session, statement_deadline_ns, ++pool_reruns)) {
            break;
        }
        co_await sched::Yield{};
        {
            const MayParkScope parking(*this, /*allowed=*/true, statement);
            *out = DispatchAndStage(line, session);
        }
        co_await AwaitStatementWaits(line, session, out, &statement_deadline_ns);
    }
    // The poison `EndWrite` withheld for a re-run is owed by whatever ends
    // the re-runs as a refusal - the deadline, or a last run whose outcome
    // is no longer the structural refusal. Read off the outcome, not the
    // member: another statement of this core may have run since (BA-S15).
    if (out->poison_withheld) (session != nullptr ? *session : autocommit_session_).Poison();

    // ---- BH: a `PURGE` waits out a key it may not free yet (PU4, PU5) ----
    //
    // **Polled, and bounded by `kPurgeHorizonWaitNs`, not the fault net**
    // (BH-Q3): an open older snapshot is the ordinary case, and nothing
    // kicks this core when the horizon advances (`known-gaps.md`, "what
    // still polls"). Each re-run is a whole attempt with a fresh owned
    // transaction, so the attempt that finally writes judged under a view
    // minted after the wait (BH-R5). At the bound the last attempt's
    // refusal stands - the `TxnConflict` naming the key.
    if (out->purge_wait.has_value() && txn_ != nullptr && clock_ != nullptr) {
        const sched::MonoTimeNs deadline_ns = NowNs() + exec::kPurgeHorizonWaitNs;
        while (out->purge_wait.has_value() && NowNs() < deadline_ns) {
            const DispatchOutcome::PurgeWait wait = *out->purge_wait;
            // The waiter's own epoch slot is idle here: its statement
            // returned, and the re-run below publishes afresh (CD-S0 P4).
            const std::function<bool()> cleared = [this, wait, deadline_ns] {
                const bool settled =
                    wait.epoch != 0 ? epochs_->AllAtLeast(wait.epoch)
                    : wait.horizon ? txn_->ResolvedForEveryReader(wait.trx_id)
                                   : !txn_->IsInFlight(wait.trx_id);
                return settled || NowNs() >= deadline_ns;
            };
            {
                sched::WaitScope horizon(stats::WaitEvent::kAppHorizonWait, wait.trx_id);
                co_await sched::WaitUntil{&cleared};
            }
            {
                const MayParkScope parking(*this, /*allowed=*/true, statement);
                *out = DispatchAndStage(line, session);
            }
            // A re-run is a whole statement and can meet what any statement
            // meets - a DDL that took the relation's `X` during the wait -
            // so its own waits are waited out here, and their registrations
            // dropped, before the purge's is asked again (BH-S3's review, C1).
            co_await AwaitStatementWaits(line, session, out, &statement_deadline_ns);
        }
        out->purge_wait.reset();
    }

    // The foreign-key probe park (AT-S5f), the shipped-statement park and
    // cross-owner commit (AT-S6) and the remote step park (AT-S9) retired;
    // their history is at cf889b63. A foreign-key statement parks the way
    // every other statement does: on a row it cannot have yet, through
    // `AwaitStatementWaits` above, and it is re-run rather than resumed. A
    // transaction is this core's, whole, and its `COMMIT` is the local one.

    if (out->pending_lsn == wal::kNoLsn) {
        for (auto it = deferred_commits_.rbegin(); it != deferred_commits_.rend(); ++it) {
            if (it->statement == statement) {
                out->pending_lsn = it->lsn;
                break;
            }
        }
    }
    if (out->pending_lsn != wal::kNoLsn) {
        // **The group commit.** Parking here rather than syncing inside the
        // statement is the whole change: every other runnable connection
        // gets to stage its own commit before the reactor's post-task hook
        // syncs once for all of them (Scheduler::SetPostTaskHook). Nothing
        // is held across this - the statement finished above, its page
        // spans with it.
        const wal::Lsn lsn = out->pending_lsn;
        // A fail-stopped log (`wal/stream.hpp`) never syncs again, so the
        // wait ends there too and the commit is answered with the refusal
        // rather than parked until the restart.
        const std::function<bool()> durable = [this, lsn] {
            return wal_->IsDurable(lsn) || wal_->stopped();
        };
        // Counted in before the wait's first read, so the writer kicks this
        // core when the watermark passes (BA-R4 part 1).
        const wal::WalManager::DurableWait waiting(*wal_, core_id_);
        {
            // CJ WE03: the commit's wait for its record to be durable. The
            // group size (p3) is not recorded: the writer keeps no count of
            // the commits one sync covers.
            sched::WaitScope wait(stats::WaitEvent::kCommitWalFlush, lsn,
                                  static_cast<std::uint32_t>(effective_durability_));
            co_await sched::WaitUntil{&durable};
        }
        // A deferred `strict` commit publishes here, after its record is
        // durable (BA-S7 part 2) - this statement's and any other this
        // core parked that the same sync covered.
        FinishDeferredCommits();
        out->pending_lsn = wal::kNoLsn;
        if (Status refused = wal_->EnsureDurable(lsn); !refused.ok()) {
            const std::optional<std::uint64_t> compile_ns = out->compile_ns;
            const stats::StatementBinding binding = out->binding;
            *out = {ErrorReply(refused), out->should_stop, 0, refused};
            out->compile_ns = compile_ns;
            out->binding = binding;
            // A refused commit is no bound: a deferred one was aborted, so
            // no ceiling would ever cover it. The session's earlier bound
            // was covered before this statement ran (BA-R1c).
            (session != nullptr ? *session : autocommit_session_)
                .set_acknowledged_commit_lsn(wal::kNoLsn);
        }
    }
    out->fetch_id = fetch_id;
    if (out->binding.none()) out->binding = first_binding;
    RecordStatement(line, *out, began_ns, head, session);
    co_return Status::OK();
}

bool CommandDispatcher::StructuralRerunDue(const DispatchOutcome& out, Session* session,
                                           sched::MonoTimeNs& deadline_ns) {
    if (out.status.code() != StatusCode::kTxnConflict || !storage::StructuralRefusalNoted() ||
        txn_ == nullptr || clock_ == nullptr) {
        return false;
    }
    if (!RerunAdmitted(session, deadline_ns)) return false;
    Contention::Add(Tally::kStructuralReruns);
    return true;
}

bool CommandDispatcher::PoolRerunDue(const DispatchOutcome& out, Session* session,
                                     sched::MonoTimeNs& deadline_ns, std::uint64_t attempt) {
    // The code as well as the note, as the structural re-run asks: a refusal
    // a caller recovered from leaves the note set, and the statement may then
    // fail for another reason, which a drain does nothing for.
    if (!out.pool_wait || out.status.code() != StatusCode::kResourceExhausted ||
        clock_ == nullptr) {
        return false;
    }
    if (!RerunAdmitted(session, deadline_ns)) return false;
    // **Holding nothing**: the statement has ended, its leaf and window let
    // go, so the drain needs no page of anyone's. On this reactor, as the
    // tick's drain is; the wait it takes on the log is the one a park would.
    StatusOr<std::size_t> drained = std::size_t{0};
    {
        sched::WaitScope wait(stats::WaitEvent::kResEvictionRetry, attempt);
        drained = page_store_.DrainForPressure();
    }
    // Nothing changed, or the drain itself ran the statement out of time.
    return drained.ok() && drained.value() > 0 && NowNs() < deadline_ns;
}

bool CommandDispatcher::RerunAdmitted(Session* session, sched::MonoTimeNs& deadline_ns) {
    // **Not once a row has left** (CE-R4, `[quiet-wrong]`): a client that
    // read the first attempt's rows would read the re-run's too. The
    // refusal is answered, as it was before BA-S14.
    ResultSink* const sink = (session != nullptr ? *session : autocommit_session_).result_sink();
    if (sink != nullptr && sink->Streamed()) return false;
    if (deadline_ns == 0) deadline_ns = NowNs() + lock_wait_fault_net_ns_;
    if (NowNs() >= deadline_ns) return false;
    // **The re-run starts with no rows** (CE-A1, `[quiet-wrong]`). A walk
    // refused after it emitted - a join whose inner probe met a stale
    // descent - left them in a sink that outlives the run (the KWP
    // portal's), and the re-run would append its own after them. Rewound
    // here even where the pool's re-run then declines: the refusal it
    // answers makes any row before it no result.
    if (sink != nullptr) sink->Rewind();
    return true;
}

CommandDispatcher::StatementEpochScope::StatementEpochScope(CommandDispatcher& dispatcher)
    : d_(dispatcher) {
    const bool outermost = d_.epoch_depth_++ == 0;
    // Published before the word is read (BF-R9): `kEntering` and a fence,
    // so a reclaimer either sees this statement or the statement sees the
    // drop's word.
    const auto seam = [this](EpochSeam at) {
        if (d_.epoch_seam_for_test_ && d_.epoch_seam_at_ == at) d_.epoch_seam_for_test_();
    };
    if (outermost && d_.epochs_ != nullptr) d_.epochs_->Enter(d_.core_id_);
    // **The count before the word** (`ViewFor`): a closing DDL moves the word
    // and then uncounts, so a head that read the word before the move and the
    // count after the uncount would keep a cache filled while the DDL was
    // open and still take the fast path. Read first, a count of zero means
    // the word read below is past every move a closed DDL made.
    d_.ddl_open_at_head_ = d_.txn_ != nullptr && d_.txn_->visibility().AnyDdlOpen();
    d_.catalog_.Revalidate(d_.epoch_seam_for_test_
                               ? std::function<void()>([&] { seam(EpochSeam::kAfterRead); })
                               : std::function<void()>{});
    seam(EpochSeam::kBeforePublish);
    if (outermost && d_.epochs_ != nullptr) {
        d_.epochs_->Publish(d_.core_id_, d_.catalog_.cache_built_at());
    }
    seam(EpochSeam::kAfterPublish);
}

CommandDispatcher::StatementEpochScope::~StatementEpochScope() {
    if (--d_.epoch_depth_ == 0 && d_.epochs_ != nullptr) d_.epochs_->Leave(d_.core_id_);
}

DispatchOutcome CommandDispatcher::DispatchAndStage(std::string_view line, Session* session) {
    // Read only when something might report it; a dispatcher with no
    // logger does no clock reads at all.
    const sched::MonoTimeNs started_ns = log_ == nullptr ? 0 : NowNs();

    DispatchOutcome outcome =
        StageStatement(session, [&](Session& active) { return DispatchInner(line, active); });

    // A `SELECT` whose walk has not run yet is logged when it ends
    // (`CompleteSelect`), with this head's start; a build whose walk has
    // not, likewise (`CompleteBuild`).
    if (outcome.select_run != nullptr) {
        SetSelectRunStart(*outcome.select_run, started_ns);
        return outcome;
    }
    if (outcome.build_run != nullptr) {
        SetBuildRunStart(*outcome.build_run, started_ns);
        return outcome;
    }
    // A run discarded for a page (DE) is not the statement's answer and is
    // not logged as one; the run that answers is. Nor is a walk's pause
    // (DT), which a long write takes once a slice.
    if (!outcome.page_wait.has_value() && !outcome.walk_pause) {
        LogStatement(line, outcome, started_ns);
    }
    return outcome;
}

template <typename Body>
DispatchOutcome CommandDispatcher::StageStatement(Session* session, Body&& body) {
    // BA-S14's two per-statement facts, cleared before the statement runs.
    structural_poison_withheld_ = false;
    slot_refused_ = false;
    pool_refused_ = false;
    storage::ClearStructuralRefusal();
    storage::ClearPoolRefusal();
    // **No statement starts armed** (DE, `storage/miss_refusal.hpp`). The
    // arm is set and dropped around one body (`SelectRun::Execute`), and no
    // path leaves it set today; one that did - a frame destroyed between the
    // two - would have the next statement's fetches refused, a write's in
    // the middle of its mutation. One thread-local store a statement.
    storage::DisarmMissRefusal();
    // The statement boundary is where the catalog asks whether the schema
    // moved (AT-S2; `Catalog::Revalidate`): before this statement resolves
    // anything and after the previous one released everything it held. And
    // where this core publishes its statement epoch (BF-R9), around that
    // revalidation, for as long as the statement runs.
    const StatementEpochScope epoch(*this);
    // **This statement runs as this dispatcher's core** (AM-S2 step 3,
    // `base/current_core.hpp`). On a reactor thread it repeats what
    // `Scheduler::RunOnce` declared; off one - a fixture driving several
    // cores' dispatchers from the test thread - it is what makes the
    // identity true for its readers (the page store's per-core WAL gate,
    // the lock table's waiter core, the WAL manager's owner check). One
    // statement is one core's work, so this is the seam.
    const CurrentCoreGuard as_this_core(core_id_);

    // A caller with no session of its own gets this dispatcher's, which is
    // permanently in autocommit unless that caller opens a transaction on
    // it. That is what makes `Dispatch(line)` mean exactly what it meant
    // before transactions existed.
    Session& active = session != nullptr ? *session : autocommit_session_;

    pending_commit_lsn_ = wal::kNoLsn;
    ClearBlocker();
    lock_wait_.reset();
    last_refusal_ = Status::OK();
    last_refusal_detail_ = wire::kNoDetail;
    statement_trail_mark_ = 0;
    statement_fetch_id_ = 0;
    statement_pattern_id_ = 0;
    statement_binding_ = {};
    statement_plan_source_ = {};
    statement_plan_label_.clear();
    write_analysis_.reset();
    statement_head_ns_ = NowNs();
    statement_compile_ns_.reset();

    DispatchOutcome outcome = body(active);
    // ---- DE: the body was refused a page (DE-Q10, `[quiet-wrong]`) -------
    //
    // **The note decides, never the outcome.** The store noted the refusal
    // on this thread where it made it; between there and here a caller may
    // have turned it into any answer. So the body's outcome is dropped
    // whole and replaced by the refusal, carrying the page: `DispatchAsync`
    // and `Dispatch` have the page read and run the statement again. Read
    // and cleared here, before this statement's task can yield and before
    // another statement of the thread runs.
    if (storage::MissRefusalNoted()) {
        const Status refused = Status::NotResident(
            "page " + std::to_string(storage::MissRefusalPage()) +
            " would have had to be waited for; the statement is run again once it is read");
        outcome = DispatchOutcome{ErrorReply(refused), false, 0, refused};
        outcome.page_wait = storage::MissRefusalPage();
        // Cleared where it was read, so the thread carries no note into the
        // statement it runs next; the arm was dropped as the body returned
        // (`SelectRun::Execute`).
        storage::ClearMissRefusal();
    }
    // DJ-S3: a refusal for a slot is the statement's answer only once its
    // wait has run out; a statement that recovered from one is not parked.
    outcome.slot_wait = std::exchange(slot_refused_, false) && !outcome.status.ok();
    // DX-S2, on the same terms: `EndWrite` decided the statement may run again.
    outcome.pool_wait = std::exchange(pool_refused_, false) && !outcome.status.ok();
    outcome.fetch_id = std::exchange(statement_fetch_id_, 0);
    outcome.pattern_id = std::exchange(statement_pattern_id_, 0);
    outcome.binding = std::exchange(statement_binding_, {});
    outcome.plan_source = std::exchange(statement_plan_source_, {});
    outcome.plan_label = std::exchange(statement_plan_label_, {});
    outcome.compile_ns = std::exchange(statement_compile_ns_, std::nullopt);
    // Read back out of the member the write paths set: threading it through
    // InsertInner/UpdateInner/EndWrite and every handler between would be a
    // parameter on a dozen signatures for one number, and one statement runs
    // at a time on a core (sched.md section 3), so there is no second value
    // to confuse it with.
    outcome.pending_lsn = pending_commit_lsn_;
    pending_commit_lsn_ = wal::kNoLsn;
    // R6-5's, on the same terms. `EndWrite` has already dropped the blocker
    // where the statement is not re-runnable, so a value here means "this
    // statement wrote nothing and a wait could get it past".
    //
    // **Never beside a relation wait** (AT-S5e): a
    // statement can record a busy parent's writer before it asks its
    // relation `IX`, and a write-block re-run would overwrite the outcome
    // and drop the relation's wake without a `DropWake`. The relation
    // re-run re-resolves the parent anyway.
    if (blocking_writer_ != 0 && !lock_wait_.has_value()) {
        outcome.write_block = DispatchOutcome::WriteBlock{blocking_writer_, blocked_tuple_key_};
        if (blocked_claim_first_.has_value()) {
            outcome.write_block->claim_first = blocked_claim_first_->first;
            outcome.write_block->mode = blocked_claim_first_->second;
        }
        // The unit's wake travels with the block (AX-S2b). Its holder is
        // the blocker recorded: every `NoteBlockingWriter` that can follow
        // a refused `BorrowChain` is handed that ask's own blocker, and
        // every refused `BorrowChain` ends the statement.
        if (blocking_wake_.has_value()) {
            outcome.write_block->key = blocking_wake_->key;
            outcome.write_block->slot = std::move(blocking_wake_->slot);
            outcome.write_block->mode = blocking_wake_->mode;
            outcome.write_block->ceiling_lsn = blocking_wake_->ceiling_lsn;
        }
    } else if (blocking_wake_.has_value()) {
        // Handed to no wait - `NoteBlockingWriter` declined (a futile
        // repeatable-read wait, a relation wait already carried), `EndWrite`
        // dropped the blocker, or a relation wait stands beside it - so
        // it leaves the table here.
        locks_->DropWake(blocking_wake_->key, blocking_wake_->slot);
    }
    blocking_wake_.reset();
    // **The refusal, installed where the path that raised it could not
    // carry one.** A path that renders its refusal and leaves `status` OK
    // would otherwise have the cap's category recovered by parsing the line
    // - and `kErrorSpellings` cannot recover `ResourceExhausted`, so it
    // becomes `InvalidArgument` with the cap's detail attached to it.
    // `InsertOneRow` carried its refusal as a rendered string until BB-S3
    // and carries the `Status` now. Only installed over an OK status: a path
    // that carried its own has already said something more specific.
    if (!last_refusal_.ok() && outcome.status.ok()) outcome.status = last_refusal_;
    outcome.resource_detail = std::exchange(last_refusal_detail_, wire::kNoDetail);
    last_refusal_ = Status::OK();
    // AO-S6e-b's, on the same terms, and exclusive with the blocker above:
    // `NoteBlockingWriter` records none once a relation wait is set, and
    // the blocker is not installed when one recorded earlier meets it.
    if (lock_wait_.has_value()) outcome.lock_wait = std::move(lock_wait_);
    lock_wait_.reset();
    ClearBlocker();
    outcome.poison_withheld = structural_poison_withheld_;
    outcome.statement = parking_statement_;
    return outcome;
}

void CommandDispatcher::LogStatement(std::string_view line, const DispatchOutcome& outcome,
                                     sched::MonoTimeNs started_ns) const {
    if (log_ == nullptr) return;

    // A failed command reports at Warn and a successful one at Debug, so
    // the level has to be decided *before* the enabled() test - gating the
    // whole block on Debug would silently drop every error at any threshold
    // above it, which is exactly the threshold an operator runs at.
    const bool failed = outcome.response.rfind("ERR ", 0) == 0;
    const LogLevel level = failed ? LogLevel::kWarn : LogLevel::kDebug;
    if (!log_->enabled(level)) return;

    // The reply is summarized, not echoed: a SELECT response carries every
    // matching row, and a log that reproduces result sets is a log that
    // cannot be kept. An error is the exception - its whole content is the
    // reason, which is the thing worth having.
    std::string msg =
        "\"" + std::string(line) + "\" -> " +
        (failed ? outcome.response : std::to_string(outcome.response.size()) + "B reply");
    if (clock_ != nullptr) {
        msg += " in " + std::to_string((NowNs() - started_ns) / 1000) + "us";
    }
    log_->Log(level, "query", msg);
}

// ---- The durability wait (docs/spec/wal.md D2) --------------------------------
//
// Two entry points, one statement path, and the difference is only *how the
// wait is taken*. `Dispatch()` blocks on this thread, because its callers -
// tests, tools, anything without a reactor - have nowhere to park.
// `DispatchAsync()` parks, which is what lets the next connection's
// statement run and stage its commit into the same device sync. The
// statement itself is finished either way before this runs, so nothing is
// held across the wait.

bool CommandDispatcher::DefersCommit(std::uint64_t txn_id) const {
    return effective_durability_ == wal::DurabilityClass::kStrict && may_park_ &&
           wal_ != nullptr && wal_->KicksDurableWaiters() &&
           std::find(ddl_txns_.begin(), ddl_txns_.end(), txn_id) == ddl_txns_.end();
}

void CommandDispatcher::DeferCommit(txn::Transaction* txn, wal::Lsn lsn) {
    pending_commit_lsn_ = lsn;
    deferred_commits_.push_back({lsn, txn, parking_statement_});
}

void CommandDispatcher::FinishDeferredCommits() {
    std::size_t done = 0;
    for (; done < deferred_commits_.size(); ++done) {
        const DeferredCommit& d = deferred_commits_[done];
        if (wal_->IsDurable(d.lsn)) {
            txn_->FinishDeferredCommit(*d.txn);
        } else if (wal_->stopped()) {
            (void)txn_->Abort(*d.txn, RowLocatorForRollback());
            // A commit whose sync never came (DF-Q13 (a)).
            stats::TxnStats::Count(core_id_, stats::TxnEnd::kAbort);
        } else {
            break;
        }
        txn_->Release(*d.txn);
    }
    deferred_commits_.erase(deferred_commits_.begin(),
                            deferred_commits_.begin() + static_cast<std::ptrdiff_t>(done));
}

wal::Lsn CommandDispatcher::UncoveredCommit(Session* session) {
    Session& bound_session = session != nullptr ? *session : autocommit_session_;
    const wal::Lsn bound = bound_session.acknowledged_commit_lsn();
    if (bound == wal::kNoLsn || txn_->CeilingCovers(bound)) {
        bound_session.set_acknowledged_commit_lsn(wal::kNoLsn);
        return wal::kNoLsn;
    }
    return bound;
}

DispatchOutcome CommandDispatcher::Dispatch(std::string_view line, Session* session) {
    const sched::MonoTimeNs began_ns = NowNs();
    const StatementHead head = BeginStatement(session);
    DispatchOutcome outcome = DispatchInternal(line, session);
    RecordStatement(line, outcome, began_ns, head, session);
    return outcome;
}

CommandDispatcher::StatementHead CommandDispatcher::BeginStatement(Session* session) {
    StatementHead head;
    // Asked, never made: a session no task books to has no statistics, and
    // making them here would list it in `sys.session_state` for asking.
    const sched::SessionWaitStats* const waits =
        (session != nullptr ? session : &autocommit_session_)->wait_stats();
    if (sched::RunningTaskBooksTo(waits)) {
        // The open ON_CPU segment is the session's time before this
        // statement: booked now, so the end's sample less this one is the
        // statement's own.
        sched::FlushOnCpu();
        head.booked_to = waits;
        head.sample = sched::SampleSessionCost(*waits);
    }
    return head;
}

void CommandDispatcher::RecordStatement(std::string_view line, const DispatchOutcome& out,
                                        sched::MonoTimeNs began_ns, const StatementHead& head,
                                        Session* session) {
    // Once per statement, at its end, the statement whole: a re-run, a wait
    // and the group commit are inside it (§3.1). A refusal is a call too.
    // An autocommit statement's view ended with it (`sys.session_state`'s
    // `view_age_us`); a transaction's is its own.
    (session != nullptr ? session : &autocommit_session_)->EndStatementView();
    // From here to the return this is the statement's record of itself: it
    // takes no latch but by a try and fetches no page (`rules.md` §3a).
    const StatisticsRecordScope recording("a statement's record");
    const sched::MonoTimeNs now_ns = NowNs();
    const bool refused = !out.status.ok() || out.response.rfind("ERR", 0) == 0;
    const std::int64_t now_us = exec::StatementContextNow().now_us;

    stats::StatementCost cost;
    if (refused) {
        // The code the client is told.
        const StatusCode code = RefusalCodeOf(out);
        cost.conflict = code == StatusCode::kTxnConflict;
        stats::RefusalStats::Record(core_id_, static_cast<std::uint16_t>(wire::CategoryOf(code)),
                                    now_us);
    } else {
        cost.rows = out.rows_affected + out.rows_returned;
    }
    if (out.examined.has_value()) {
        cost.executed = true;
        cost.rows_examined = out.examined->rows;
        cost.pages = out.examined->pages;
    }
    if (out.compile_ns.has_value()) {
        cost.compiled = true;
        cost.compile_ns = *out.compile_ns;
    }
    // **The time split, the page reads and the log are the session's
    // statistics now less at the head** (DF-Q6 (a), DF-Q12 (a)), where the
    // statement ran inside a task of its own session from its head to here;
    // anywhere else the session's statistics do not hold them and the call
    // is in no sum (DF-R7).
    if (head.booked_to != nullptr && sched::RunningTaskBooksTo(head.booked_to)) {
        sched::FlushOnCpu();
        cost.timed = sched::SampleSessionCost(*head.booked_to) - head.sample;
    }
    // A binding holds as many relations as a captured order's key does, so
    // a planned block's binding never goes over where its plan's key fits.
    static_assert(stats::StatementBinding::kMaxRelations == exec::kMaxPlannedRelations);
    // **The binding whatever the fetch id**: a `SELECT` the native grammar
    // does not parse has none (`parser.hpp`, a parse that stopped in the
    // middle), and its row at fetch id 0 is still one binding's. A kind
    // with no fingerprint declares nothing into the binding, so it stays
    // one row.
    const std::uint64_t elapsed_us = now_ns > began_ns ? (now_ns - began_ns) / 1000 : 0;
    // Nothing more than the record: a full part drops and counts the shape
    // (`statement_stats.hpp`).
    stats::StatementStats::Record(core_id_, out.fetch_id, line, refused, elapsed_us, now_us,
                                  out.plan_source, out.plan_label, cost, out.binding);
}

DispatchOutcome CommandDispatcher::DispatchInternal(std::string_view line, Session* session) {
    // `DispatchAsync`'s BA-R1c wait, blocking, as this path's group commit
    // is below: no other task on this core can hold a marker meanwhile,
    // because a commit holds one only inside its synchronous body. **That
    // premise ends with BA-Q3 (b)**, which holds a `strict` commit's marker
    // across a park: this loop must become a park before it lands, or it
    // spins on its own core's marker for good.
    if (const wal::Lsn bound = UncoveredCommit(session); bound != wal::kNoLsn) {
        const txn::TransactionManager::CeilingWait waiting(*txn_);
        while (!txn_->CeilingCovers(bound)) {
            // **This core's own parked `strict` commits hold markers too**
            // (BA-S7 part 2), and their statements cannot run while this
            // wait holds the reactor: make their records durable and
            // publish them here, or this loop waits for itself.
            if (!deferred_commits_.empty()) {
                (void)wal_->EnsureDurable(deferred_commits_.back().lsn);
                FinishDeferredCommits();
                continue;
            }
            std::this_thread::yield();
        }
    }
    // `DispatchAsync`'s BA-S14 re-run, blocking: a structural refusal of a
    // statement that wrote nothing is run again after a yield, under the
    // fault net, and the poison withheld for it is owed by whatever ends the
    // re-runs. Without it this path answered a refusal no client of the
    // server sees.
    DispatchOutcome outcome;
    {
        const RerunScope rerunning(*this);
        Session& waiting = session != nullptr ? *session : autocommit_session_;
        waiting.set_miss_refusals(0);
        outcome = DispatchAndStage(line, session);
        sched::MonoTimeNs deadline_ns = 0;
        bool paused = false;  // DT: this call resumed a walk's pause
        for (;;) {
            // `DispatchAsync`'s DE park, with nowhere to park: armed only
            // where the reader has no thread (`MissRefusalAdmitted`), so the
            // request reads the page on this thread and the run after it
            // finds it. Bounded by `kMaxMissReruns`, after which no run is
            // refused.
            if (outcome.page_wait.has_value()) {
                const PageId page = BeginMissRerun(waiting, &outcome);
                if (page == kInvalidPageId) break;
                {
                    // The read itself, made on this thread: the page's one
                    // `io.page_read` (DE-R9), as the park is `DispatchAsync`'s.
                    sched::WaitScope wait(stats::WaitEvent::kIoPageRead, page);
                    (void)page_reader_->Submit(page, core_id_);
                }
                const storage::ParkedReadScope parked(page);
                outcome = DispatchAndStage(line, session);
                continue;
            }
            // `DispatchAsync`'s DT pause, with nowhere to give the core to:
            // the walk is resumed at once, as a `SELECT`'s yield is under
            // `RunInline`, so it crosses the boundaries a served walk does.
            if (outcome.walk_pause) {
                // A cancel is taken here too, as `RunInline`'s boundary takes
                // a `SELECT`'s.
                if (CancelPausedWalk(waiting, &outcome)) break;
                paused = true;
                outcome = DispatchAndStage(line, session);
                continue;
            }
            if (!StructuralRerunDue(outcome, session, deadline_ns)) break;
            std::this_thread::yield();
            outcome = DispatchAndStage(line, session);
        }
        // A pause whose resume a gate answered first (`AwaitStatementWaits`).
        // Only a park this call left: the session may be the dispatcher's
        // own, on which a served statement of another caller can be parked.
        if (paused) EndStrandedPark(waiting, &outcome);
    }
    if (outcome.poison_withheld) (session != nullptr ? *session : autocommit_session_).Poison();
    if (outcome.pending_lsn == wal::kNoLsn) return outcome;

    // Inline, on this thread: the batch is whatever happened to be staged
    // already, which with no scheduler is this commit alone.
    Status s = wal_->DrainOnce();
    if (s.ok()) s = wal_->EnsureDurable(outcome.pending_lsn);
    if (!s.ok()) {
        // The `Status` with the line, as `DispatchAsync`'s arm carries it: a
        // typed caller reads `status`, and the bare line folds to
        // `InvalidArgument`, which a failed device sync is not.
        DispatchOutcome refused{ErrorReply(s), outcome.should_stop, 0, s};
        refused.binding = outcome.binding;
        refused.fetch_id = outcome.fetch_id;  // still this shape's call (BO-S5)
        return refused;
    }
    outcome.pending_lsn = wal::kNoLsn;
    return outcome;
}

namespace {

// The statement-class → role table (role.hpp's model, docs/spec/protocol.md
// §14). Keyed on exactly the tokens DispatchInner routes on, and
// *total*: a command absent from every readonly/readwrite line below is
// admin's - including commands that do not exist, so a statement added
// later is refused by default rather than admitted by omission, the
// posture Session::AdmittedWhileFailed set.
Role RequiredRole(std::string_view cmd, std::string_view rest) {
    // The readonly floor: reads, liveness, and transaction control -
    // BEGIN/COMMIT are admissible because a REPEATABLE READ transaction
    // is how a readonly session gets one view across statements; any
    // write *inside* it is judged as itself.
    if (IEquals(cmd, "PING") || IEquals(cmd, "SELECT") || IEquals(cmd, "WITH") ||
        IEquals(cmd, "ANALYZE") || IEquals(cmd, "SHOW") || IEquals(cmd, "DESCRIBE") ||
        IEquals(cmd, "DESC") || IEquals(cmd, "BEGIN") ||
        IEquals(cmd, "START") || IEquals(cmd, "USE") || IEquals(cmd, "RESET") ||
        IEquals(cmd, "COMMIT") || IEquals(cmd, "ROLLBACK") || IEquals(cmd, "ABORT") ||
        IEquals(cmd, "SAVEPOINT") || IEquals(cmd, "RELEASE")) {
        // SAVEPOINT and RELEASE are refused for every role; at this floor a
        // readonly session is told why rather than that it lacks a role.
        return Role::kReadOnly;
    }
    // `DELETE STATISTICS` (CY-S4) is the statistics surface's, so admin's,
    // as every statistics statement is; `DELETE FROM` is the row write.
    if (IEquals(cmd, "DELETE") && IEquals(SplitFirstToken(rest).first, "STATISTICS")) {
        return Role::kAdmin;
    }
    if (IEquals(cmd, "INSERT") || IEquals(cmd, "UPDATE") || IEquals(cmd, "DELETE")) {
        return Role::kReadWrite;
    }
    if (IEquals(cmd, "SET")) {
        // A session may steer its own reads and its own commits; the
        // server is the admin's. `DURABILITY` joins `ISOLATION` at the
        // readonly floor because it binds **this connection's** commits
        // and no one else's - the same reasoning, and deliberately not the
        // reasoning that keeps `SYNC` admin's (§14): SYNC forces
        // device-wide I/O for every session, and a durability class asks
        // only for the acknowledgement this session is owed. A class is
        // not a way to weaken anyone else's guarantee.
        // `PRIORITY` too: a level places this session's own transactions,
        // and the one level that could take from others, `transactional`,
        // is checked against the admin role by its handler (BL-R8).
        const std::string_view target = SplitFirstToken(rest).first;
        return (IEquals(target, "ISOLATION") || IEquals(target, "DURABILITY") ||
                IEquals(target, "PRIORITY"))
                   ? Role::kReadOnly
                   : Role::kAdmin;
    }
    // DDL in every spelling, STOP, SYNC - and everything unclassified.
    return Role::kAdmin;
}

}  // namespace

void CommandDispatcher::StampStatement(Session& session) {
    // A new statement: the next reader to need a view takes the boundary
    // (see `EnsureStatementBoundary`). A plain member, cleared by every
    // statement before it runs: another statement of this core runs inside
    // a suspended one (sched.md §3), which stamps again when it resumes.
    statement_boundary_taken_ = false;

    // And the class this statement's commit will be acked under - §9's
    // three rungs resolved once, here, rather than at each of the four
    // sites below that time an acknowledgement. Stamped **before** the
    // routing, so `SET DURABILITY` itself runs under the class that was in
    // force when it arrived and takes effect from the next statement, the
    // same "applies to the next one" rule `SET ISOLATION LEVEL` states.
    effective_durability_ = session.EffectiveDurability(durability_);
}

DispatchOutcome CommandDispatcher::DispatchInner(std::string_view line, Session& session) {
    StampStatement(session);

    auto [cmd, rest] = SplitFirstToken(line);

    // **`ANALYZE` of a write** (DU-S3): the prefix comes off here, above
    // everything that reads the statement's first word, so the write is
    // judged as the write it is - its role, a `READ ONLY` transaction's
    // refusal, the archive's gate - and runs by its own route, park and
    // resume included. The reply is `AnalyzedWrite`'s. `DELETE STATISTICS`
    // is no row write and keeps `ANALYZE`'s own refusal.
    //
    // **A byte a refusal names is counted from the write's first word**, as
    // `ANALYZE` of a `SELECT` counts from the `SELECT`: every layer below
    // sees the stripped text (`sql.md`, `ANALYZE`).
    write_analysis_.reset();
    if (IEquals(cmd, "ANALYZE")) {
        const auto [verb, verb_rest] = SplitFirstToken(rest);
        if (IEquals(verb, "UPDATE") ||
            (IEquals(verb, "DELETE") && !IEquals(SplitFirstToken(verb_rest).first, "STATISTICS"))) {
            write_analysis_.emplace();
            line = Trim(rest);
            cmd = verb;
            rest = verb_rest;
        }
    }

    if (cmd.empty()) {
        return {"ERR empty command", false};
    }

    // ---- Authorization (role.hpp; docs/spec/protocol.md §14) -----------------
    //
    // One check, on the same tokens the routing below reads, before
    // anything else interprets the line. An admin never fails it, so a
    // typo still answers "unknown command" to the one role for which a
    // permission message would be a misdiagnosis.
    if (Role required = RequiredRole(cmd, rest); !RoleCovers(session.role(), required)) {
        return {"ERR permission: " + std::string(cmd) + " needs " +
                    std::string(RoleName(required)) + "; this connection is " +
                    std::string(RoleName(session.role())),
                false};
    }

    // ---- The archive's fail-closed gate (BR-Q2 (a), `wal_archive.hpp`) -------
    //
    // Reads, transaction control and the admin verbs that end the condition
    // (BACKUP, SYNC, STOP) still run; a statement that writes the log does not.
    // `WAYSTONE` writes a `sys.patterns` row (CF-S1b); since it went, no
    // `SELECT` does.
    if (IEquals(cmd, "INSERT") || IEquals(cmd, "UPDATE") || IEquals(cmd, "DELETE") ||
        IEquals(cmd, "CREATE") || IEquals(cmd, "DROP") || IEquals(cmd, "ALTER") ||
        IEquals(cmd, "PURGE") || IEquals(cmd, "REINDEX") || IEquals(cmd, "WAYSTONE")) {
        if (auto refused = ArchiveRefusal(); refused.has_value()) return *refused;
    }

    // ---- The failed-txn gate (docs/spec/txn.md section 10-8) -----------------
    //
    // A statement inside an explicit transaction failed, so the transaction
    // can no longer be committed. Everything but the ways out is refused -
    // a whitelist, so a statement added later is refused by default rather
    // than admitted by omission.
    if (session.failed() && !Session::AdmittedWhileFailed(cmd)) {
        if (session.expired()) {
            // **Already rolled back, and the client has to be told so**
            // (AN-R14, docs/spec/txn.md §1): the generic text below says
            // "aborted" and leaves a reader to assume ROLLBACK will undo
            // something. Its own detail, because the fix is a shorter
            // transaction - COMMIT included, which must never quietly
            // succeed over writes that are already gone.
            Status s = Status::ResourceExhausted(
                "transaction trx_id=" + TrxIdText(session.expired_trx_id()) +
                " exceeded the transaction lifetime ceiling (txn_lifetime_ceiling_ms) and was "
                "rolled back by the server; " +
                std::string(session.expired_trx_id() != 0
                                ? "its writes are undone"
                                : "it was READ ONLY, so only its snapshot is released") +
                ". ROLLBACK to end it");
            last_refusal_detail_ =
                static_cast<std::uint16_t>(wire::ResourceDetail::kTxnLifetimeCeiling);
            return Refused(s);
        }
        return {"ERR current transaction is aborted; commands are ignored until ROLLBACK",
                false};
    }

    // ---- The read-only gate (CS-R1, `[quiet-wrong]`) -------------------------
    //
    // A `READ ONLY` transaction holds no `txn::Transaction`, so a write that
    // reached a write path would find a null scope and write under
    // `kBootstrapXid` (`WriterId`), which every view answers as always
    // visible and no rollback undoes. Refused
    // here, on the routing tokens and before anything is read or borrowed.
    // An allowlist, as the failed-txn gate's is: a statement added later is
    // refused inside one by default rather than admitted by omission.
    if (session.in_read_only_txn() && !ReadOnlyAdmits(cmd)) {
        ++read_only_write_refusals_;
        // CS-Q7 (a): not poisoned - nothing was written and the view is
        // the one the transaction held.
        return Refused(Status::ReadOnlyTransaction(
            std::string(cmd) + " is not admitted in a READ ONLY transaction (byte " +
            std::to_string(cmd.data() - line.data()) +
            "); the transaction is unchanged - COMMIT or ROLLBACK it, then write in autocommit "
            "or under BEGIN READ WRITE"));
    }

    // ---- Transaction control --------------------------------------------
    if (IEquals(cmd, "BEGIN") || IEquals(cmd, "START")) {
        // `START TRANSACTION` is the SQL spelling; both reach one handler,
        // which strips the noise word.
        return HandleBegin(line, rest, session);
    }
    if (IEquals(cmd, "COMMIT") || IEquals(cmd, "ROLLBACK") || IEquals(cmd, "ABORT")) {
        if (Status s = RefuseTxnEndTail(line, cmd, rest, session); !s.ok()) {
            return Refused(s);
        }
        return IEquals(cmd, "COMMIT") ? HandleCommit(session) : HandleRollback(session);
    }
    if (IEquals(cmd, "SAVEPOINT") || IEquals(cmd, "RELEASE")) {
        const Status s = RefuseWhole(line, cmd, std::string(cmd) + " is not supported");
        return Refused(s);
    }
    if (IEquals(cmd, "USE")) return HandleUse(line, rest, session);
    if (IEquals(cmd, "RESET")) return HandleReset(line, rest, session);
    if (IEquals(cmd, "SET")) {
        auto [sub, sub_rest] = SplitFirstToken(rest);
        if (IEquals(sub, "ISOLATION")) return HandleSetIsolation(sub_rest, session);
        if (IEquals(sub, "DURABILITY")) return HandleSetDurability(sub_rest, session);
        if (IEquals(sub, "PRIORITY")) return HandleSetPriority(line, sub_rest, session);
        if (IEquals(sub, "CABIN_OPTIMIZER")) return HandleSetCabinOptimizer(sub_rest);
        if (IEquals(sub, "JOIN_ORDER")) return HandleSetJoinOrder(line, sub_rest);
        if (IEquals(sub, "ASH")) return HandleSetAsh(line, sub_rest);
        return {"ERR unknown SET target; SET ISOLATION LEVEL, SET DURABILITY, SET PRIORITY, "
                "SET CABIN_OPTIMIZER, SET JOIN_ORDER and SET ASH are supported",
                false};
    }
    if (IEquals(cmd, "PING")) {
        return {"PONG", false};
    }
    if (IEquals(cmd, "STOP")) {
        return {"OK bye", true};
    }
    // Every sub-target under SHOW (and DESCRIBE below) is readonly by
    // RequiredRole's whole-command classification. That is only true
    // while every one of them *reads*: a mutating sub-target added here
    // would be admitted to every rank silently - the one way the role
    // model fails open. Such a command must take the SET branch's shape
    // in RequiredRole (sub-token classified, admin by default).
    if (IEquals(cmd, "SHOW")) {
        auto [sub, sub_rest] = SplitFirstToken(rest);
        return HandleShow(line, sub, sub_rest, session);
    }
    if (IEquals(cmd, "DESCRIBE") || IEquals(cmd, "DESC")) {
        return HandleShow(line, cmd, rest, session);
    }
    // **A DDL runs where the session is** (AT-S5, AT-R5): every core writes
    // the catalog's pages under the page latch, the DDL's own relation `X`
    // (AO) keeps a statement from being overtaken, and the schema word
    // (AT-S2) carries the change to every other core's memo. §5d's purge
    // runs on core 0's tick (BP-S4), gated on `ResolvedForEveryReader`
    // (`ddl-transactional.md` §5d, `catalog.md` CT6). A write's admission
    // asks `CheckWriteAdmission`'s one assertion question, and what keeps
    // two cores off one page's bytes is the page latch.
    // The peer DDL refusal, DDL shipping and the write-affinity gate retired
    // (AT-S5, AT-S9, AT-S18); their history is at cf889b63.
    if (IEquals(cmd, "CREATE")) {
        auto [sub, sub_rest] = SplitFirstToken(rest);
        if (IEquals(sub, "CABIN")) {
            return HandleCabin(Trim(line), session);
        }
        if (IEquals(sub, "ASSERTION")) {
            return HandleAssertion(Trim(line), session);
        }
        if (IEquals(sub, "TRANSITION")) {
            return HandleTransition(Trim(line), session);
        }
        if (IEquals(sub, "PLAN")) {
            return HandleCreatePlan(Trim(line), session);
        }
        // `CREATE UNIQUE INDEX` (BX); `UNIQUE` before anything else is
        // refused by the parser at that word's byte.
        if (IEquals(sub, "INDEX") || IEquals(sub, "UNIQUE")) {
            return HandleIndex(Trim(line), session);
        }
        if (IEquals(sub, "NAMESPACE")) {
            return HandleNamespace(Trim(line), session);
        }
        if (IEquals(sub, "VIEW")) {
            return HandleView(Trim(line), session);
        }
        // DP-Q6 (a) and §6: a view's body never changes under its oid, and no
        // view stores rows. Refused at the word, which is the statement's
        // second.
        if (IEquals(sub, "OR") || IEquals(sub, "MATERIALIZED")) {
            const std::string_view head = Trim(line);
            const std::size_t byte = static_cast<std::size_t>(sub.data() - head.data());
            return Refused(Status::NotImplemented(
                std::string(IEquals(sub, "OR")
                                ? "CREATE OR REPLACE is not supported: a view's body never "
                                  "changes under its oid - DROP VIEW, then CREATE VIEW"
                                : "a materialized view is not supported") +
                " (byte " + std::to_string(byte) + ")"));
        }
        if (IEquals(sub, "TABLE")) {
            // Disambiguate the bare-name form ("CREATE TABLE foo")
            // from the SQL form ("CREATE TABLE foo (col type, ...)"): the
            // bare form's argument is just a name, so it never contains
            // '(' - the SQL grammar always does (ast.hpp: a column list is
            // mandatory). Route on that rather than trying to parse both
            // ways and see which succeeds.
            if (sub_rest.find('(') != std::string_view::npos) {
                return HandleCreateTableSql(Trim(line), session);
            }
            return HandleCreateTable(sub_rest, session);
        }
        return {"ERR unknown CREATE target", false};
    }
    if (IEquals(cmd, "ALTER")) {
        // `ALTER PLAN` is the plan DDL's (`exec/plan_ddl.hpp`); every other
        // ALTER is the parser's `ALTER TABLE`.
        if (IEquals(SplitFirstToken(rest).first, "PLAN")) {
            return HandleAlterPlan(Trim(line), session);
        }
        return HandleAlter(Trim(line), session);
    }
    if (IEquals(cmd, "ADVISE")) {
        if (IEquals(SplitFirstToken(rest).first, "PLAN")) {
            return HandleAdvisePlan(Trim(line), session);
        }
        const std::string_view head = Trim(line);
        const std::string_view target = Trim(SplitFirstToken(head).second);
        return Refused(Status::InvalidArgument(
            "only ADVISE PLAN FOR <select> is supported (byte " +
            std::to_string(target.data() - head.data()) + ")"));
    }
    if (IEquals(cmd, "DROP")) {
        auto [sub, sub_rest] = SplitFirstToken(rest);
        // Cabins, indexes, assertions and tables can be dropped, and the
        // catalog is append-only apart from those paths. Routed by name so
        // an unroutable object gets a truthful refusal rather than a syntax
        // error pointing at its name. `PATTERN` was one of these until
        // 2026-08-31, when the operator withdrew declared patterns.
        if (IEquals(sub, "CABIN")) {
            return HandleCabin(Trim(line), session);
        }
        if (IEquals(sub, "INDEX")) {
            return HandleIndex(Trim(line), session);
        }
        if (IEquals(sub, "ASSERTION")) {
            return HandleAssertion(Trim(line), session);
        }
        if (IEquals(sub, "TRANSITION")) {
            return HandleTransition(Trim(line), session);
        }
        if (IEquals(sub, "PLAN")) {
            return HandleDropPlan(Trim(line), session);
        }
        if (IEquals(sub, "NAMESPACE")) {
            return HandleNamespace(Trim(line), session);
        }
        if (IEquals(sub, "VIEW")) {
            return HandleView(Trim(line), session);
        }
        if (IEquals(sub, "TABLE")) {
            return HandleDropTable(Trim(line), session);
        }
        return {"ERR only DROP TABLE, DROP VIEW, DROP NAMESPACE, DROP CABIN, DROP INDEX, DROP "
                "ASSERTION, DROP TRANSITION and DROP PLAN are supported",
                false};
    }
    if (IEquals(cmd, "INSERT")) {
        return HandleInsert(Trim(line), session);
    }
    if (IEquals(cmd, "SELECT")) {
        return HandleSelect(Trim(line), session, /*analyze=*/false, /*pinned=*/nullptr,
                            /*context=*/nullptr, /*top_level=*/true);
    }
    // ANALYZE is a dispatcher prefix, not a parser keyword: it is stripped
    // here and the remainder goes down the ordinary SELECT path with stats
    // collection on. Two consequences are the reason it is done this way.
    // The run being described is the run that actually happened - same
    // parse, same compile, same executor - and the statement text every
    // layer below sees is the *stripped* text, so a fingerprint (and the
    // sys.patterns row and Waystone trail keyed on it) is identical
    // whether or not a client typed ANALYZE.
    if (IEquals(cmd, "ANALYZE")) {
        if (rest.empty()) {
            return {"ERR ANALYZE needs a statement to analyze", false};
        }
        // **The DB-time line** (CJ's WE10, the order's §2.8): the session's wait
        // statistics before and after the run, the open ON_CPU segment booked
        // first so the statement's own CPU is in the second reading. Printed
        // only when the task being polled books to this session; a run with no
        // such task (a synchronous caller) would print a false 0, so it prints
        // no line.
        sched::SessionWaitStats* waits = session.WaitStats();
        const bool measured = sched::RunningTaskBooksTo(waits);
        sched::FlushOnCpu();
        const sched::SessionWaitStats before = *waits;
        DispatchOutcome out = HandleSelect(rest, session, /*analyze=*/true);
        if (measured && out.status.ok() && out.response.rfind("analyze ", 0) == 0) {
            sched::FlushOnCpu();
            out.response += "\\n" + sched::FormatDbTimeLine(before, *waits);
        }
        return out;
    }
    // **The Waystone opt-in** (CF-S1b, `workorder-cf-waystone-premise.md`
    // §8.3): a dispatcher prefix beside ANALYZE, so it needs no grammar
    // production and no reserved word, and moves no fingerprint. Unclassified
    // in `RequiredRole`, so admin's: it decides what the instance records.
    if (IEquals(cmd, "WAYSTONE")) {
        return HandleWaystone(Trim(line), session);
    }
    if (IEquals(cmd, "UPDATE")) {
        return AnalyzedWrite(HandleUpdate(Trim(line), session), /*is_delete=*/false);
    }
    // **The statistics statements** (CY-S1b, CY-S4): dispatcher verbs as
    // `WAYSTONE` is, so they need no grammar production, reserve no word and
    // move no fingerprint. Each takes `STATISTICS` second (`DISCARD PENDING
    // STATISTICS` third); unclassified in `RequiredRole`, so admin's, and
    // `DELETE STATISTICS` named there.
    {
        const std::string_view second = SplitFirstToken(rest).first;
        const bool statistics_second = IEquals(second, "STATISTICS");
        if ((statistics_second &&
             (IEquals(cmd, "GATHER") || IEquals(cmd, "LOCK") || IEquals(cmd, "UNLOCK") ||
              IEquals(cmd, "PUBLISH") || IEquals(cmd, "RESTORE") || IEquals(cmd, "EXPORT") ||
              IEquals(cmd, "IMPORT") || IEquals(cmd, "DELETE"))) ||
            (IEquals(cmd, "DISCARD") && IEquals(second, "PENDING")) ||
            IEquals(cmd, "GATHER")) {
            return HandleStatistics(Trim(line), session);
        }
    }
    if (IEquals(cmd, "DELETE")) {
        return AnalyzedWrite(HandleDelete(Trim(line), session), /*is_delete=*/true);
    }
    // Unclassified in `RequiredRole`, so admin's (BH-Q10): it lifts an
    // identity guarantee, which is not a read-write session's decision.
    if (IEquals(cmd, "PURGE")) {
        return HandlePurge(Trim(line), session);
    }
    // Unclassified in `RequiredRole`, so admin's, as every DDL is (BY).
    if (IEquals(cmd, "REINDEX")) {
        return HandleIndex(Trim(line), session);
    }
    if (IEquals(cmd, "SYNC")) {
        return HandleSync();
    }
    // Unclassified in `RequiredRole`, so admin's: a backup pins the log and
    // writes the server's files.
    if (IEquals(cmd, "BACKUP")) {
        return HandleBackup(Trim(line), session);
    }
    // WITH is routed to the SELECT path rather than falling through to
    // "unknown command": the parser answers it with the truthful "CTEs
    // are not supported, subqueries are allowed in predicate position
    // only" and an exact position (spec §2). Dispatching on the first
    // word alone would hide that behind a generic refusal, and a client
    // would have no idea whether the word was unrecognized or declined.
    if (IEquals(cmd, "WITH")) {
        return HandleSelect(Trim(line), session, /*analyze=*/false, /*pinned=*/nullptr,
                            /*context=*/nullptr, /*top_level=*/true);
    }
    return {"ERR unknown command", false};
}

namespace {

// BACKUP's words, read by hand: the statement never reaches the SQL parser,
// as SET, SHOW and SYNC do not. Each word carries its byte offset so a
// refusal can name it.
struct BackupWord {
    std::string text;
    std::size_t at = 0;
    bool quoted = false;
};

StatusOr<std::vector<BackupWord>> SplitBackupWords(std::string_view line) {
    std::vector<BackupWord> words;
    std::size_t i = 0;
    while (i < line.size()) {
        if (line[i] == ' ' || line[i] == '\t') {
            ++i;
            continue;
        }
        BackupWord word;
        word.at = i;
        if (line[i] == '\'') {
            word.quoted = true;
            ++i;
            bool closed = false;
            while (i < line.size()) {
                if (line[i] == '\'') {
                    if (i + 1 < line.size() && line[i + 1] == '\'') {
                        word.text.push_back('\'');
                        i += 2;
                        continue;
                    }
                    ++i;
                    closed = true;
                    break;
                }
                word.text.push_back(line[i++]);
            }
            if (!closed) {
                return Status::InvalidArgument("BACKUP: unterminated string (byte " +
                                               std::to_string(word.at) + ")");
            }
        } else {
            while (i < line.size() && line[i] != ' ' && line[i] != '\t' && line[i] != ';') {
                word.text.push_back(line[i++]);
            }
            if (word.text.empty()) {  // a bare ';' ends the statement
                ++i;
                continue;
            }
        }
        words.push_back(std::move(word));
    }
    return words;
}

}  // namespace

DispatchOutcome CommandDispatcher::HandleBackup(std::string_view line, Session& session) {
    const auto answer = [&](StatusOr<std::string> r) {
        return r.ok() ? DispatchOutcome{r.value(), false} : Refused(r.status());
    };
    auto split = SplitBackupWords(line);
    if (!split.ok()) return Refused(split.status());
    const std::vector<BackupWord>& w = split.value();
    const std::size_t verb_at = w.size() > 1 ? w[1].at : line.size();
    const std::string verb = w.size() > 1 ? w[1].text : std::string();
    if (backup_ == nullptr || wal_ == nullptr) {
        return Refused(Status::Unsupported(
            "BACKUP needs a mounted volume with a log, and this dispatcher has none (byte 0)"));
    }
    if (IEquals(verb, "STATUS") && w.size() == 2) {
        return {backup_->StatusLine(), false};
    }
    if (session.in_explicit_txn()) {
        return Refused(Status::NotImplemented(
            "BACKUP inside a transaction is not implemented; run it in autocommit (byte 0)"));
    }
    // `<verb> '<arg>'` or `<verb> TO '<arg>'`: the one argument, quoted.
    const auto quoted_arg = [&](bool to) -> StatusOr<std::string> {
        const std::size_t at = to ? 3 : 2;
        if (to && (w.size() < 3 || !IEquals(w[2].text, "TO") || w[2].quoted)) {
            return Status::InvalidArgument("BACKUP " + verb + " expects TO '<directory>' (byte " +
                                           std::to_string(w.size() > 2 ? w[2].at : line.size()) +
                                           ")");
        }
        if (w.size() <= at || !w[at].quoted) {
            return Status::InvalidArgument(
                "BACKUP " + verb + " expects a quoted " + (to ? "directory" : "label") +
                " (byte " + std::to_string(w.size() > at ? w[at].at : line.size()) + ")");
        }
        if (w.size() > at + 1) {
            return Status::InvalidArgument("BACKUP " + verb + ": unexpected `" + w[at + 1].text +
                                           "` (byte " + std::to_string(w[at + 1].at) + ")");
        }
        if (to && w[at].text.empty()) {
            return Status::InvalidArgument("BACKUP " + verb + ": an empty directory (byte " +
                                           std::to_string(w[at].at) + ")");
        }
        return w[at].text;
    };
    const auto now_unix = static_cast<std::uint64_t>(std::time(nullptr));
    if (IEquals(verb, "START")) {
        auto label = quoted_arg(/*to=*/false);
        if (!label.ok()) return Refused(label.status());
        return answer(backup_->Start(label.value(), *wal_));
    }
    if (IEquals(verb, "COPY")) {
        auto dir = quoted_arg(/*to=*/true);
        if (!dir.ok()) return Refused(dir.status());
        return answer(backup_->Copy(dir.value()));
    }
    if (IEquals(verb, "STOP")) {
        auto dir = quoted_arg(/*to=*/true);
        if (!dir.ok()) return Refused(dir.status());
        return answer(backup_->Stop(dir.value(), *wal_, now_unix));
    }
    if (IEquals(verb, "ABORT") && w.size() == 2) {
        return answer(backup_->Abort());
    }
    return Refused(Status::InvalidArgument(
        "BACKUP expects START '<label>', COPY TO '<directory>', STOP TO '<directory>', ABORT "
        "or STATUS (byte " + std::to_string(w.size() > 2 ? w[2].at : verb_at) + ")"));
}

DispatchOutcome CommandDispatcher::HandleSync() {
    // The log first, and unconditionally. The store's gate syncs it only
    // as far as the pages it is about to write need, so a relaxed commit
    // whose pages are already clean would survive a SYNC unsynced - and
    // SYNC's whole promise is that it does not.
    if (wal_ != nullptr) {
        if (Status s = wal_->SyncAll(); !s.ok()) {
            if (logging(LogLevel::kError)) {
                log_->Error("wal", "client SYNC failed to sync the log: " + s.message());
            }
            return Refused(s);
        }
    }
    if (Status s = page_store_.Sync(); !s.ok()) {
        if (logging(LogLevel::kError)) {
            log_->Error("storage", "client SYNC failed: " + s.message());
        }
        return Refused(s);
    }
    // Info, not Debug: a client-forced sync is rare and it is a durability
    // point, so it is one of the few things worth having in a default log.
    if (logging(LogLevel::kInfo)) log_->Info("storage", "client SYNC: store persisted");
    return {"OK synced", false};
}

// The meta view's fields (`sys.meta`, BO-Q4): each section's `key=value`
// tokens, space-separated, in print order. A section whose source is absent
// - the absent-rather-than-zeroed rule - has empty text and so no row.
std::vector<std::pair<std::string_view, std::string>> CommandDispatcher::MetaSections() {
    std::vector<std::pair<std::string_view, std::string>> sections;
    std::ostringstream os;
    const auto section = [&](std::string_view name) {
        if (!sections.empty()) sections.back().second = os.str();
        os.str("");
        sections.emplace_back(name, std::string());
    };
    section("volume");
    os << "version=" << superblock_.version() << " create_time=" << superblock_.create_time()
       << " last_mount_time=" << superblock_.last_mount_time()
       // The archive lineage (BR-R10): the history this volume's log is,
       // fresh at creation and at every restore.
       << " wal_lineage=" << superblock_.lineage_id()
       // **What the volume's log is** (AR0 M0). Always `single` -
       // `SuperBlock::Decode` refuses every other topology - and kept
       // because it is a durable *format* fact a client reads off the
       // volume, not a setting that varies. A literal, because there is no
       // field to read it from.
       << " wal_topology=single"
       // The core serving this session (PW6, docs/inflight/in-progress/workplan-peer-writer.md).
       // Every core listens (AT-S8), so the kernel picks the accepting core and
       // a client cannot choose it (PW5), so a client that needs to know -
       // the per-core writer benchmark, an operator reading a refusal - must
       // be able to ask. Constant per transaction; per session too unless a
       // transaction placer moves it between transactions (BL-S2).
       << " core=" << core_id_
       // §5d: delete-marked catalog rows the horizon-gated purge retired
       // *this* mount. Its sibling `catalog_marks_finalized` below counts a
       // previous mount's leftovers, and is part of the recovery report;
       // this one is live dispatcher state and prints unconditionally.
       << " catalog_marks_purged=" << catalog_marks_purged_
       << " catalog_purge_sweeps=" << catalog_purge_sweeps_;

    // **The Cabin controller's own numbers** (PHY06), which `SHOW
    // CABIN_OPTIMIZER`'s header printed; its managed entries are
    // `sys.cabin_optimizer`'s rows. The switch is always printed; the rest
    // only where an instance runs a controller, from the copy its tick
    // published (DL-S3). The executor's counters are what it applied,
    // beside what the controller decided.
    section("cabin_optimizer");
    os << " cabin_optimizer=" << (cabin_optimizer_enabled() ? "on" : "off");
    if (optimizer_signals_ != nullptr) {
        // Notes the collector lost (DL-R2): one that met the tick's copy of
        // its core's part, and one its part had no room for.
        const stats::OptimizerSignals::Drops lost = optimizer_signals_->drops();
        os << " cabin_optimizer_notes_busy=" << lost.busy
           << " cabin_optimizer_notes_full=" << lost.full;
    }
    // The controller's fields are the copy its tick published (DL-S3): a
    // `SHOW META` waits for no tick, and so for no Cabin's build.
    if (const auto view = ControllerView(); view != nullptr) {
        if (view->has_controller) {
            os << " cabin_optimizer_managed=" << view->managed
               << " cabin_optimizer_pages_committed=" << view->pages_committed
               << " cabin_optimizer_page_budget=" << view->page_budget;
        }
        if (view->has_executor) {
            const exec::CabinOptimizerExecutor::Counters& c = view->counters;
            os << " cabin_optimizer_ticks=" << c.ticks << " cabin_optimizer_creates=" << c.creates
               << " cabin_optimizer_extends=" << c.extends << " cabin_optimizer_heals=" << c.heals
               << " cabin_optimizer_drops=" << c.drops
               << " cabin_optimizer_drops_restricted=" << c.drops_restricted
               << " cabin_optimizer_deferred=" << c.builds_deferred
               << " cabin_optimizer_failures=" << c.build_failures;
        }
    }

    // **Waystone's ceilings and what sits under them** (CF-S1b): nothing
    // records until an operator opts a pattern in, so `waystone_recording =
    // on` in a config means less than it used to, and this says so under the
    // keys' own names. `waystone_opted` is the instance's opted count
    // (CF-S1c), one load: set from the chain at the boot and moved by every
    // `WAYSTONE ON`/`OFF` that changed a current row's bit.
    section("waystone");
    os << " waystone_recording=" << (recorder_ != nullptr ? "on" : "off")
       << " waystone_replay=" << (replay_enabled_ ? "on" : "off")
       << " waystone_opted=" << catalog_.opted_patterns();

    // **The join planner's statistics** (plan-stats.md §6): what the
    // published snapshot holds and what the steward has done. Absent where
    // the dispatcher has no store (a hand-built one).
    if (plan_stats_ != nullptr) {
        section("plan_stats");
        const std::shared_ptr<const stats::PlanStatsSnapshot> snapshot = plan_source_.Pin();
        const stats::PlanStats::Counters c = plan_stats_->counters();
        os << " plan_stats_generation=" << (snapshot != nullptr ? snapshot->generation() : 0)
           << " plan_stats_relations=" << (snapshot != nullptr ? snapshot->relations() : 0)
           << " plan_stats_posteriors=" << (snapshot != nullptr ? snapshot->posteriors() : 0)
           << " plan_stats_part_drops=" << c.part_drops
           << " plan_stats_part_busy=" << c.part_busy << " plan_stats_seeds=" << c.seeds
           << " plan_stats_seed_pages=" << c.seed_pages
           << " plan_stats_publishes=" << c.publishes
           << " plan_stats_steward_us_max=" << c.steward_ns_max / 1000;
    }
    // This core's order memo (plan-stats.md PS6): the answering core's
    // counts, not the instance's.
    section("plan_memo");
    os << " plan_memo_hits=" << plan_memo_.hits() << " plan_memo_misses=" << plan_memo_.misses();
    // **`join_order` and the captured plans of `fixed`** (CX-S0): the value
    // in force, and the instance's one table - the shapes it holds, the
    // compiles that ran a captured order, and the blocks that ran without
    // one, by reason: `deferred` searched and not captured, for want of a
    // relation's prior or under an open DDL; `unkeyed`, `over_ceiling` and
    // `declined` ran their written order.
    section("join_order");
    os << " join_order=" << exec::JoinOrderName(join_order())
       << " captured_plans=" << captured_plans_->shapes()
       << " captured_served=" << captured_plans_->served()
       << " capture_deferred=" << captured_plans_->deferred()
       << " capture_unkeyed=" << captured_plans_->unkeyed()
       << " capture_over_ceiling=" << captured_plans_->over_ceiling()
       << " capture_declined=" << captured_plans_->declined()
       // `sys.plans`' side (CX-S1a): captures waiting for the persisting
       // task, rows it wrote in this run, and captures the mount loaded.
       << " captured_pending=" << captured_plans_->pending()
       << " captured_persisted=" << captured_plans_->persisted()
       << " captured_loaded=" << captured_plans_->loaded()
       // The administrator's plans (CX-S1b): how many the table holds and
       // how many are enabled, the compiles that found one, and the
       // variants declined for a statement, which ran its written order.
       << " admin_plans=" << admin_plans_->plans()
       << " admin_plans_enabled=" << admin_plans_->enabled()
       << " plan_served=" << admin_plans_->served()
       << " plan_declined=" << admin_plans_->declined();

    // **The Cabin store's instance-wide half** (cabin.md §6a), which `SHOW
    // CABINS`' header printed and no `sys.cabins` row can carry: a walk
    // declines to bank a set while its view could still be contradicted,
    // and that is the transaction's property, not a Cabin's. With the cap's
    // refusals they separate "nobody probed this column" from "every probe
    // that would have recorded was refused". Absent where no store runs.
    section("cabins");
    if (cabins_ != nullptr) {
        // Every core's words summed as they stand; no latch (DL-S1).
        const stats::CabinStore::Stats totals = cabins_->stats();
        os << " cabins_unbankable_views=" << totals.unbankable_views
           << " cabins_cap_refusals=" << totals.cap_refusals
           << " cabins_use_dropped=" << cabins_->use_dropped();
    }

    // FM10 (docs/inflight/in-progress/workplan-multi-free-map.md): what the allocation map
    // costs, printed unconditionally because a one-region database's `1`
    // is the answer that says the multi-page map is costing nothing here.
    // `map_pages_resident` below twice `map_regions` is FM6's saving made
    // visible: a database with no Waystone directory builds no headerless
    // bitmap at all, and `headerless_pages=0` is the fact that lets
    // IsHeaderless answer with no lookup on the fault, write-back and
    // WAL-gate paths.
    section("map");
    const auto map = page_store_.map_residency();
    os << " map_regions=" << map.regions << " map_pages_resident=" << map.resident_pages
       << " map_coverage_ids=" << map.coverage_ids
       << " headerless_pages=" << (map.has_headerless ? 1 : 0);

    // **DROP TABLE page reclamation** (BF-R11): the store's counts, beside
    // the map's, and the reclaim's own where an instance runs one. A
    // plateau in `pages_allocated` with `pages_reused` rising is what says
    // a create-drop workload reuses rather than grows - the undo pages'
    // precedent below.
    section("allocation");
    const auto allocation = page_store_.allocation_counters();
    os << " pages_allocated=" << allocation.allocated << " pages_freed=" << allocation.freed
       << " pages_reused=" << allocation.reused;
    if (reclaim_counters_ != nullptr) {
        os << " reclaim_pending=" << reclaim_counters_->pending.load(std::memory_order_relaxed)
           << " reclaim_deferred=" << reclaim_counters_->deferred.load(std::memory_order_relaxed)
           << " reclaim_skipped=" << reclaim_counters_->skipped.load(std::memory_order_relaxed)
           << " reclaim_refused=" << reclaim_counters_->refused.load(std::memory_order_relaxed);
    }
    // The unasked index purge (DW), on the dispatcher that runs it and only
    // where it is switched on: a session on another core reads none.
    if (index_purge_.has_value()) {
        section("index_purge");
        const exec::IndexPurgeDriverCounts& purge = index_purge_->counts();
        os << " index_purge_passes=" << purge.passes << " index_purge_queued="
           << index_purge_->queued() << " index_purge_entries_read=" << purge.read
           << " index_purge_entries_removed=" << purge.removed
           << " index_purge_rows_skipped=" << purge.skipped;
    }
    // The buffer pool (BE-R2, `eviction.md` EV9): its budget and what it
    // holds, then what reclaim has cost. `pool_batch_steps` over
    // `pool_batches_inline` is the inline walk's mean, which BE-R2 bounds;
    // it and `pool_batch_steps_background` over `pool_slots` are the
    // hand's laps (BG-S1).
    section("pool");
    const auto pool = page_store_.pool_counters();
    os << " pool_budget=" << pool.budget << " pool_resident=" << pool.resident
       << " pool_slots=" << pool.slots << " pool_hits=" << pool.hits
       << " pool_misses=" << pool.misses << " pool_reclaimed_inline=" << pool.reclaimed_inline
       << " pool_reclaimed_background=" << pool.reclaimed_background
       << " pool_batches_inline=" << pool.batches_inline
       << " pool_batches_background=" << pool.batches_background
       << " pool_batches_partial=" << pool.batches_partial
       << " pool_batch_steps=" << pool.batch_steps
       << " pool_batch_steps_background=" << pool.batch_steps_background
       << " pool_dirty_queued=" << pool.dirty_queued
       << " pool_dirty_drained=" << pool.dirty_drained << " pool_refused=" << pool.refused
       // DB-R6, DH-R6: the write fetch's images and the log bytes their
       // records took, as appended.
       << " pool_fetch_images=" << pool.fetch_images
       << " pool_fetch_image_bytes=" << pool.fetch_image_bytes
       << " pool_would_wait=" << pool.would_wait;

    // The undo purge's two numbers (docs/inflight/in-progress/workplan-undo-purge.md UP3):
    // live pages plateauing under a write-heavy loop is the feature, and
    // the recycle count is what proves the plateau came from reuse rather
    // than idleness. Absent without a manager, like the transaction rows.
    section("undo");
    if (txn_ != nullptr) {
        os << " undo_pages_live=" << txn_->undo().LivePages()
           << " undo_pages_recycled=" << txn_->undo().PagesRecycled();
    }

    // **This core's `READ ONLY` transactions** (CS-Q8 (a), `txn.md` §1):
    // begun, and the write statements refused inside one. Per core, like
    // the catalog purge's two; absent without a manager, which serves no
    // transaction of either kind.
    section("txn");
    if (txn_ != nullptr) {
        os << " read_only_begins=" << read_only_begins_
           << " read_only_write_refusals=" << read_only_write_refusals_;
        // **How this core's read-write transactions ended** (DF-Q13 (a),
        // `stats/txn_stats.hpp`): six counts, each counted where its cause
        // is known, so they partition the transactions this core decided.
        const auto ends = stats::TxnStats::CountsOf(core_id_);
        for (std::size_t i = 0; i < ends.size(); ++i) {
            os << ' ' << stats::TxnEndFieldName(static_cast<stats::TxnEnd>(i)) << '=' << ends[i];
        }
        // **The read horizon, the instance's** (DF-Q8 (a)): the oldest
        // snapshot LSN a live view holds on any core, the core holding it
        // and how long ago that view was minted - `none` with no view held,
        // and for the age of a view nobody stamped. The statement that reads
        // this holds a view of its own while it runs, so with nothing older
        // held it reads its own.
        const txn::InstanceVisibility::HorizonHolder held = txn_->visibility().HorizonHeldBy();
        if (held.lsn == txn::kUnboundedBound) {
            os << " read_horizon_lsn=none read_horizon_core=none read_horizon_age_us=none";
        } else {
            os << " read_horizon_lsn=" << held.lsn << " read_horizon_core=" << held.core
               << " read_horizon_age_us=";
            const sched::MonoTimeNs now_ns = NowNs();
            if (held.minted_ns == txn::kNoMintStamp || clock_ == nullptr) {
                os << "none";
            } else {
                os << (now_ns > held.minted_ns ? (now_ns - held.minted_ns) / 1000 : 0);
            }
        }
    }

    // **The device syncs, read off counters that already increment** (XD0,
    // `instructions/v2.7.1/measurement-xd.md`; no atomic and no path added).
    //
    // `wal_syncs` is the total: the manager's own syncs plus the writer
    // thread's. Under one stream a peer performs none - it flushes through
    // core 0's stream and waits on core 0's writer - so its `wal_syncs` and
    // `wal_interval_syncs` are structurally 0 (AR0 M0) and the instance's
    // sync cost reads on core 0. `wal_sync_failures` is not: a peer's flush
    // of the shared ring and its wait on the writer can fail, and a failed
    // wait counts on core 0 too.
    //
    // `wal_interval_syncs` counts D3's loss-window ticks on both arms
    // (handed to the writer, or inline where there is none), so one rule
    // holds on every core: `wal_syncs - wal_interval_syncs` is the part
    // somebody was parked on. On core 0 the interval count is *requests*
    // and the writer's *completions*, so they differ by the sync in flight
    // and any pair the writer coalesced - bounded and small.
    //
    // Absent where the dispatcher has no WAL - the absent-rather-than-
    // zeroed rule - which is an in-process dispatcher, never a served core.
    section("wal");
    if (wal_ != nullptr) {
        const wal::WalStats& wal_stats = wal_->stats();
        // The log's durable end - the instance's one stream, so every core
        // prints the same number. What a point-in-time restore's target is
        // written in (BR-S7): an LSN noted before an operation to undo.
        os << " wal_durable_lsn=" << wal_->durable_lsn()
           << " wal_syncs=" << (wal_stats.syncs + wal_->writer_syncs())
           << " wal_interval_syncs=" << wal_stats.interval_syncs
           << " wal_sync_failures="
           << (wal_stats.sync_failures + wal_->writer_sync_failures());
        // **Fail-stop** (`wal.md` §6-5), on every core - the stream is the
        // instance's - and only once it has happened: an absent field is the
        // running log, a present one is why every write is refused.
        if (wal_->stopped()) os << " wal_stopped=1";
        // **Recycling** (BC-R6), on core 0 alone, the `wal_syncs` rule: the
        // removal is core 0's writer's, so a peer has no number to give.
        if (!wal_->attached()) {
            // **What the device syncs covered** (ET-Q3): the live segments
            // they looked at and the ones they synced, totalled - so a
            // window's `wal_sync_synced` delta over its syncs is the
            // `fdatasync`s a sync issued, and `wal_sync_segments` the live
            // run beside it. Core 0's, the recycling rule: the stream's.
            const wal::WalStream::SyncTotals totals = wal_->stream()->ReadSyncTotals();
            os << " wal_sync_segments=" << totals.segments
               << " wal_sync_synced=" << totals.synced;
            os << " wal_first_segment=" << wal_->stream()->device()->first_segment()
               << " wal_segments_removed=" << wal_->stream()->device()->segments_removed()
               << " wal_remove_failures=" << wal_->recycle_failures();
        }

        // **How many commits this core's fsyncs are amortised over** (AF-T5):
        // one sync resolves a batch, and a core with one committing session
        // pays a sync per commit (`kds.conf.sample`: "a batch of one is a
        // batch"). The batch is the fact; a session count is only a proxy.
        //
        // Printed as the two counters plus their quotient rather than the
        // quotient alone: an operator reading a live server needs to see
        // whether the batches are few and large or many and small, and a
        // mean over a whole uptime hides a phase change. `1.000` is the
        // cliff - every D2 commit paid its own device sync. The mean counts
        // a batch's staged `strict` commits too (`WalStats::batched_commits`),
        // so above one core it is not `wal_group_commits / wal_group_batches`.
        //
        // Per core, like every other row in this reply: `SHOW META` answers
        // from the dispatcher the session is on, so reading a peer's batch
        // needs a session there (the kernel picks which core) - said out loud
        // because the same limitation is what stopped `wal_syncs` from
        // answering this question, and it has not gone away.
        os << " wal_group_commits=" << wal_stats.group_commits
           << " wal_group_batches=" << wal_stats.group_batches
           << " wal_mean_group_batch=" << std::fixed << std::setprecision(3)
           << wal_stats.mean_group_batch_size() << std::defaultfloat
           // The spread beside the mean, because the mean cannot say
           // whether the amortisation was the same every time - and that
           // is the whole question about D2's measured `n/2`
           // (`manager.hpp`'s `group_batch_max`). `min` is over non-empty
           // batches, so `min == max` is a batch that never varied.
           << " wal_group_batch_max=" << wal_stats.group_batch_max
           << " wal_group_batch_min=" << wal_stats.group_batch_min;

        // **The ring's backpressure, and it is per core even though the
        // ring is not** (AR0 M0). Under one stream every core appends into
        // the same ring, so a stall here was caused by the instance's
        // producers together - but it was *paid* by this core's appender,
        // on its own reactor thread, and that is the quantity an operator
        // is reading for. Summing the cores gives the instance's stalls;
        // the spread across them says whether one core is starving.
        //
        // Two counters rather than one, because they are two events (see
        // `manager.hpp`): `wal_ring_full` is a stall the appender paid a
        // flush for and got through, `wal_ring_full_refusals` an append
        // that ran out of attempts and was refused. The first is a load
        // reading, the second a sizing bug.
        os << " wal_ring_full=" << wal_stats.ring_full_drains
           << " wal_ring_full_refusals=" << wal_stats.ring_full_refusals;

        // **The segment roll** (BQ-S1, `workorder-bq-wal-segment-roll.md`):
        // the instance's totals, printed on every core like `wal_stopped`,
        // since the stream is one object - so they are never summed across
        // cores. `wal_append_lsn` is the stream's byte position; its delta
        // over a window is the log volume written in it.
        const wal::WalStream& stream = *wal_->stream();
        os << " wal_append_lsn=" << stream.append_lsn();
        for (std::size_t i = 0; i < wal::kRollStatCount; ++i) {
            const std::string_view name = wal::kRollStatNames[i];
            const std::uint64_t v = stream.roll_stat(static_cast<wal::RollStat>(i));
            os << ' ' << name << '=' << (name.ends_with("_us") ? v / 1000 : v);
        }
    }

    // The id-lease, cross-owner commit, shipping, 2PC, access-batch,
    // ownership, range-split and Cabin-scope counter blocks retired with
    // their events (AT-S6, AT-S7, AT-S9, AT-S10, AT-S10b); their history is at cf889b63.

    // Group accounting against wall time (`docs/spec/sched.md` §4's last bullet;
    // `sched/scheduler.hpp`'s accessors carry the argument for why there are
    // two counters per group). `sched_wall_us - sum(sched_*_polled_us)` is
    // the reactor time charged to no group: the idle block, the WAL drain's
    // `fdatasync`, timer callbacks, the io drain. Absent rather than zeroed
    // where no reactor is attached, the rule the recovery block follows.
    section("sched");
    if (scheduler_view_ != nullptr) {
        os << " sched_wall_us=" << scheduler_view_->run_wall_ns() / 1000
           << " sched_iterations=" << scheduler_view_->iterations()
           // The wake path and the park rule, from this reactor's side
           // (§7). `sched_idle_blocks` is how often it slept with the flag
           // raised, and `sched_parked_idle_blocks` the blocks taken with
           // tasks still queued, every one of which was a spin before
           // "parked is not ready".
           << " sched_idle_blocks=" << scheduler_view_->idle_blocks()
           << " sched_parked_idle_blocks=" << scheduler_view_->parked_idle_blocks()
           // The block's *duration*, and the wake traffic around it (D7 of
           // `instructions/v2.3.0-reactor-wake.md`). With
           // `sched_idle_block_us` present,
           // `sched_wall_us - sum(sched_*_polled_us) - sched_idle_block_us`
           // is the time charged to nobody that was not sleep - which is
           // the reading the group-accounting gap actually needs, and the
           // one the field above could not give on its own.
           //
           // `sched_wakes_sent` is the whole instance's, so it repeats on
           // every core and equals the sum of their `sched_wakes_received`.
           << " sched_idle_block_us=" << scheduler_view_->idle_block_ns() / 1000
           << " sched_wakes_sent=" << scheduler_view_->wakes_sent()
           << " sched_wakes_received=" << scheduler_view_->wakes_received();
        // Indexed by the enum, not paired with it: a fourth group would
        // then fail to compile here rather than print as two.
        static constexpr const char* kGroupNames[sched::kNumSchedulingGroups] = {
            "foreground", "maintenance", "system"};
        for (int i = 0; i < sched::kNumSchedulingGroups; ++i) {
            const auto group = static_cast<sched::SchedulingGroup>(i);
            os << " sched_" << kGroupNames[i]
               << "_polled_us=" << scheduler_view_->polled_ns_total(group) / 1000
               << " sched_" << kGroupNames[i]
               << "_polls=" << scheduler_view_->polls_total(group)
               << " sched_" << kGroupNames[i]
               << "_consumed_us=" << scheduler_view_->consumed_ns(group) / 1000
               << " sched_" << kGroupNames[i]
               << "_longest_poll_us=" << scheduler_view_->longest_poll_ns(group) / 1000
               << " sched_" << kGroupNames[i]
               << "_polls_over_10ms=" << scheduler_view_->polls_over_10ms(group)
               << " sched_" << kGroupNames[i]
               << "_polls_over_100ms=" << scheduler_view_->polls_over_100ms(group);
        }
        // BI-S1: how long one iteration held this reactor, apart for the
        // iterations a checkpoint run of this core overlapped.
        const auto print_holds = [&os](const char* where, const sched::Scheduler::IterationHolds& h) {
            os << " sched_hold_" << where << "_longest_us=" << h.longest_ns / 1000
               << " sched_hold_" << where << "_over_10ms=" << h.over_10ms
               << " sched_hold_" << where << "_over_100ms=" << h.over_100ms
               << " sched_hold_" << where << "_over_1s=" << h.over_1s;
        };
        print_holds("in_run", scheduler_view_->holds_inside_run());
        print_holds("out_run", scheduler_view_->holds_outside_run());
        os << " sched_longest_unpolled_us=" << scheduler_view_->longest_unpolled_ns() / 1000
           << " sched_unpolled_over_100ms=" << scheduler_view_->unpolled_over_100ms();
    }

    // BI-S1's run record for this core (`sched/checkpoint_census.hpp`): the
    // runs it took and its last run whole, per phase.
    section("checkpoint");
    {
        const CheckpointCensus::Slot& ckpt = CheckpointCensus::Of(core_id_);
        const auto load = [](const std::atomic<std::uint64_t>& v) {
            return v.load(std::memory_order_relaxed);
        };
        os << " checkpoint_runs=" << load(ckpt.run_edges) / 2
           << " checkpoint_start_refused=" << load(ckpt.start_refused)
           << " checkpoint_last_completed=" << (ckpt.last_completed.load(std::memory_order_relaxed) ? 1 : 0)
           << " checkpoint_last_wall_us=" << load(ckpt.last_wall_ns) / 1000
           << " checkpoint_last_step_max_us=" << load(ckpt.last_step_max_ns) / 1000
           << " checkpoint_last_step_page_write_max_us="
           << load(ckpt.last_step_page_write_max_ns) / 1000
           << " checkpoint_last_steps=" << load(ckpt.last_steps)
           << " checkpoint_last_pages=" << load(ckpt.last_pages)
           << " checkpoint_last_dirty_at_start=" << load(ckpt.last_dirty_at_start)
           << " checkpoint_last_gate_parks=" << load(ckpt.last_gate_parks)
           << " checkpoint_last_end_parks=" << load(ckpt.last_end_parks);
        for (std::size_t i = 0; i < kCheckpointPhaseCount; ++i) {
            os << " checkpoint_last_" << kCheckpointPhaseNames[i]
               << "_sum_us=" << load(ckpt.last_sum_ns[i]) / 1000 << " checkpoint_last_"
               << kCheckpointPhaseNames[i] << "_max_us=" << load(ckpt.last_max_ns[i]) / 1000;
        }
    }

    // **Every core's load, from any core** (BL-S1, `sched/core_load.hpp`):
    // the one block here that does not describe only the asking session's
    // core. `load_c<k>_*` for each of the instance's cores; none at one core,
    // where nothing writes them (BL-R9).
    section("load");
    // **The partition** (BL-R2, `load_placer.hpp`): the live batch-level
    // sessions - active while above zero - and which cores are batch then.
    if (const std::uint32_t cores = sched::CoreLoad::Cores(); cores > 1) {
        os << " batch_sessions="
           << sched::CoreLoad::BatchSessions().load(std::memory_order_relaxed) << " batch_cores=";
        const char* sep = "";
        for (std::uint32_t k = 0; k < cores; ++k) {
            if (!LoadPlacer::IsBatchCore(k, cores)) continue;
            os << sep << k;
            sep = ",";
        }
    }
    for (std::uint32_t k = 0; k < sched::CoreLoad::Cores(); ++k) {
        const sched::CoreLoad::Slot& s = sched::CoreLoad::Of(k);
        const auto r = [](const auto& v) { return v.load(std::memory_order_relaxed); };
        os << " load_c" << k << "_busy_ppm=" << r(s.busy_ppm) << " load_c" << k
           << "_foreground_ppm=" << r(s.foreground_ppm) << " load_c" << k
           << "_queued_foreground=" << r(s.queued_foreground) << " load_c" << k
           << "_sessions=" << r(s.sessions) << " load_c" << k << "_active_sessions="
           << r(s.active_sessions) << " load_c" << k << "_heads=" << r(s.heads)
           << " load_c" << k << "_inside=" << r(s.inside) << " load_c" << k
           << "_moves_out=" << r(s.moves_out) << " load_c" << k
           << "_partition_moves_out=" << r(s.partition_moves_out);
        // **What the core waited on** (BL-S1's holder split): the contention
        // block's per-core slot (`base/contention.hpp`), which that block
        // prints summed. Only the latches it waited on; slot 0 also carries
        // the threads that declared no core (the WAL writer among them).
        const detail::ContentionSlot& c = detail::g_contention[k % detail::kContentionSlots];
        for (std::size_t i = 0; i < kLatchKindCount; ++i) {
            const std::uint64_t ns = r(c.wait_ns[i]);
            if (ns == 0) continue;
            os << " load_c" << k << "_waited_" << kLatchKindNames[i] << "_us=" << ns / 1000;
        }
        // BQ-S1's per-core share of the stream latch: the drain's part of
        // `_waited_wal_stream_us`, and the waits a segment roll covered;
        // BM-S1's window lookups (`LookupCommit`, a scan beside a writer's
        // per-row question among them).
        for (const Tally t : {Tally::kWalDrainLatchWaitNs, Tally::kWalRollBlockedWaits,
                              Tally::kWalRollBlockedWaitNs, Tally::kWindowLookups}) {
            const std::uint64_t v = r(c.tallies[static_cast<std::size_t>(t)]);
            if (v == 0) continue;
            os << " load_c" << k << '_' << kTallyNames[static_cast<std::size_t>(t)] << '='
               << (IsNsTally(t) ? v / 1000 : v);
        }
    }

    // The last recovery, for the operator who has to answer "what did the
    // restart do" (RC09, `docs/spec/wal.md` §13). Absent rather than zeroed when no
    // report is installed - a dispatcher built without one (every socket-free
    // test) has not "recovered nothing", it has no answer, and printing zeroes
    // would be an answer.
    // **The instance's sessions against its cap** (DJ-S1,
    // `connection_limits.hpp`): one count for every core, so this block,
    // like `load`, does not describe the asking session's core alone.
    section("connections");
    if (connection_limits_ != nullptr) {
        const ConnectionLimits& c = *connection_limits_;
        os << "max_connections=" << c.max_connections
           << " reserved_admin_connections=" << c.reserved_admin_connections
           << " connection_sessions=" << c.seats.load(std::memory_order_relaxed)
           << " connection_refusals=" << c.refused.load(std::memory_order_relaxed)
           << " idle_session_closes=" << c.idle_closes.load(std::memory_order_relaxed);
    }

    section("recovery");
    if (recovery_ != nullptr) {
        // **Where the pass ran** (AR0 M0). Printed only where it was not
        // here: on core 0 its absence means "these numbers are mine".
        if (!recovery_->ran) {
            os << " recovery_by=core0";
        }
        os << " recovery_records=" << recovery_->records
           << " recovery_committed=" << recovery_->winners
           << " recovery_rolled_back=" << recovery_->transactions_rolled_back
           << " recovery_compensations=" << recovery_->compensations
           << " recovery_redo_applied=" << recovery_->redo_applied
           << " recovery_pages_healed=" << recovery_->pages_healed
           << " recovery_torn_tail=" << (recovery_->torn_tail ? 1 : 0);
        // **Redo's floor** (BC-R2), printed only when it raised the start:
        // the two LSNs say how far below the anchor analysis had reached,
        // and that redo did not go there.
        if (recovery_->redo_start_floored_from != 0) {
            os << " recovery_redo_start=" << recovery_->redo_start
               << " recovery_redo_start_recomputed=" << recovery_->redo_start_floored_from;
        }
        // **A restore this mount completed** (BR-R2), absent when none was
        // owed: which backup, where its replay started, and the stop it
        // passed - the mount refuses to open short of it, so a printed stop
        // is a stop reached. Core 0's: a peer recovered nothing.
        if (recovery_->restore_backup_id != 0) {
            os << " recovery_restore_backup=" << recovery_->restore_backup_id
               << " recovery_restore_start=" << recovery_->restore_redo_start
               << " recovery_restore_stop=" << recovery_->restore_stop_lsn;
        }
        if (recovery_->timings.timed) {
            os << " recovery_analysis_us=" << recovery_->timings.analysis_ns / 1000
               << " recovery_redo_us=" << recovery_->timings.redo_ns / 1000
               << " recovery_high_water_us=" << recovery_->timings.high_water_ns / 1000
               << " recovery_undo_us=" << recovery_->timings.undo_ns / 1000
               << " recovery_checkpoint_us=" << recovery_->checkpoint_ns / 1000;
        }
        // Catalog mutations log the ordinary record types and DDL runs under
        // a real transaction (RV3), so `catalog_recovered` is 1;
        // `relations_missing_pages` stays as the audit, and reads 0.
        os << " recovery_relations_checked=" << recovery_->relations_checked
           << " recovery_relations_missing_pages=" << recovery_->relations_missing_pages
           << " catalog_recovered=1"
           // DT10: delete-marked catalog rows a previous mount left
           // behind, retired before the listener bound. Since D2 every
           // DROP is transactional, so a non-zero here means the previous
           // mount ended - cleanly or not - with marks some reader or a
           // crash kept the §5d purge from retiring.
           << " catalog_marks_finalized=" << recovery_->catalog_marks_finalized
           // Transactional (DT7) and durable (RV3): a committed DDL survives
           // a crash by redo, an uncommitted one is rolled back by the
           // catalog hook's undo records. A list of statement names rather
           // than `=1`, so a statement that leaves it can be seen to.
           << " ddl_transactional=create-table,drop-table,create-index,drop-index"
           << " ddl_durable=1";
        // RC07: what the mount could resume enforcing, and the honest
        // remainder. A surviving declaration whose directory could not be
        // rebuilt is counted here and left *out* of the registry, so
        // SHOW ASSERTIONS reports `enforcing=0` for it rather than a
        // constraint that would admit every write. Core 0's mount resumes
        // the instance's registry (AT-S5d), so on a peer both are 0 for
        // `recovery_by=core0`'s reason.
        os << " recovery_assertions_enforcing=" << recovery_->assertions_enforcing
           << " recovery_assertions_unrecovered=" << recovery_->assertions_unrecovered;
    }
    // **The backup block** (BR): the instance's one control, so every core
    // prints the same state; absent where nothing mounted a volume.
    section("backup");
    if (backup_ != nullptr) backup_->AppendMeta(os);
    if (archiver_ != nullptr) archiver_->AppendMeta(os);
    // **`sys.lock_waits`' store** (BO-S3): the instance's, summed over every
    // core's part, as the contention block below is. `overwritten` is the
    // rows a full ring gave up for newer ones, `dropped` the rows no ring
    // could take and `busy` the rows that met a reader's copy of their part
    // (DL-R2) - what the view no longer holds, and why.
    section("lock_waits");
    {
        const stats::LockWaitLog::Totals waits = stats::LockWaitLog::Read();
        os << " lock_waits_recorded=" << waits.recorded
           << " lock_waits_overwritten=" << waits.overwritten
           << " lock_waits_dropped=" << waits.dropped << " lock_waits_busy=" << waits.busy;
    }
    // **`sys.statement_stats`' store** (BO-S5), the instance's: new shapes
    // a full part could not take, which the view therefore never shows.
    section("statement_stats");
    // `_busy`: records that met a reader's copy of their part (DL-R2), apart
    // from `_dropped`, the new shapes a full part could not take.
    os << " statement_stats_dropped=" << stats::StatementStats::Dropped()
       << " statement_stats_busy=" << stats::StatementStats::Busy();
    // **`sys.relation_stats`' activity store** (BO-S6), the instance's: new
    // relations a full part could not take, whose counts the view lacks.
    section("relation_stats");
    os << " relation_stats_dropped=" << stats::RelationStats::Dropped();
    // **`sys.indexes`' usage store** (DF-S3), the instance's: new indexes a
    // full part could not take, whose counts the view lacks.
    section("index_stats");
    os << " index_stats_dropped=" << index_stats_->Dropped();
    // **`sys.access_stats`' store** (DA), the instance's: new shapes a full
    // part could not take, and what one core's part admits.
    section("access_stats");
    os << " access_stats_dropped=" << access_stats_->Dropped()
       << " access_stats_shapes_per_core=" << access_stats_->ShapesPerCore();
    // **The leaf division and compaction counts** (DF-S4), the process's:
    // trees a full part could not take.
    section("leaf_stats");
    os << " leaf_stats_dropped=" << stats::LeafStats::Dropped();
    // **`sys.checkpoints`' store** (BO-S7), the instance's, as `lock_waits`'
    // above: what the view no longer holds, and why.
    section("checkpoints");
    {
        const stats::CheckpointLog::Ring::Totals runs = stats::CheckpointLog::Read();
        os << " checkpoints_recorded=" << runs.recorded
           << " checkpoints_overwritten=" << runs.overwritten
           << " checkpoints_dropped=" << runs.dropped << " checkpoints_busy=" << runs.busy;
    }
    // **`sys.ash`' rings**, every core's summed: samples written, samples no
    // ring could be allocated for, and samples that met a reader's copy of
    // their ring and were not taken (DL-R2).
    section("ash");
    {
        std::uint64_t recorded = 0, dropped = 0, busy = 0;
        for (std::uint32_t core = 0; core < sched::kWaitCores; ++core) {
            const auto ring = sched::AshRingOfCore(core);
            if (ring == nullptr) continue;
            recorded += ring->recorded();
            dropped += ring->dropped();
            busy += ring->busy();
        }
        os << " ash_recorded=" << recorded << " ash_dropped=" << dropped << " ash_busy=" << busy;
    }
    // **BA's census block** (BA-R0, BA-S2; `base/contention.hpp`): the
    // instance's, summed over every core when read - unlike the WAL block
    // above, which is this core's. Every latch kind is printed, `other`
    // included, so a latch no row describes still shows its waits; each
    // count is the contended acquisitions only.
    section("contention");
    const Contention::Snapshot contention = Contention::Read();
    for (std::size_t i = 0; i < kLatchKindCount; ++i) {
        os << " contention_" << kLatchKindNames[i] << "_waits=" << contention.waits[i]
           << " contention_" << kLatchKindNames[i] << "_wait_us=" << contention.wait_ns[i] / 1000;
    }
    for (std::size_t i = 0; i < kTallyCount; ++i) {
        const bool ns = IsNsTally(static_cast<Tally>(i));
        os << " contention_" << kTallyNames[i] << "="
           << (ns ? contention.tallies[i] / 1000 : contention.tallies[i]);
    }
    for (std::size_t i = 0; i < kLongestCount; ++i) {
        os << " contention_" << kLongestNames[i] << "=" << contention.longest_ns[i] / 1000;
    }
#ifdef KDS_LATCH_HOLD_CENSUS
    // The census build's holds (DO-Q1 (a)): every acquisition, uncontended
    // ones included, and how long each kind was held.
    for (std::size_t i = 0; i < kLatchKindCount; ++i) {
        os << " contention_" << kLatchKindNames[i] << "_holds=" << contention.holds[i]
           << " contention_" << kLatchKindNames[i] << "_hold_ns=" << contention.hold_ns[i]
           << " contention_" << kLatchKindNames[i]
           << "_hold_longest_us=" << contention.hold_longest_ns[i] / 1000;
    }
#endif
    sections.back().second = os.str();
    return sections;
}

DispatchOutcome CommandDispatcher::HandleSetCabinOptimizer(std::string_view rest) {
    // PO8's runtime kill switch (workplan PHY05). Non-destructive in both
    // directions by construction: PHY04's cadence task reads this flag at
    // every batch boundary - before the tick's snapshot, between actions,
    // and between a build's pages - so OFF lands mid-build and the build
    // discards cleanly, nothing having been committed. An optional '=' is
    // accepted because both spellings read naturally on a terminal.
    auto [value, extra] = SplitFirstToken(Trim(rest));
    if (IEquals(value, "=")) std::tie(value, extra) = SplitFirstToken(Trim(extra));
    if (!Trim(extra).empty()) {
        return {"ERR SET CABIN_OPTIMIZER takes exactly one value, on or off", false};
    }
    if (IEquals(value, "ON")) {
        set_cabin_optimizer_enabled(true);
    } else if (IEquals(value, "OFF")) {
        set_cabin_optimizer_enabled(false);
    } else {
        return {"ERR SET CABIN_OPTIMIZER takes on or off, not '" + std::string(value) + "'",
                false};
    }
    return {std::string("OK cabin_optimizer=") + (cabin_optimizer_enabled() ? "on" : "off"),
            false};
}

DispatchOutcome CommandDispatcher::HandleSetJoinOrder(std::string_view line,
                                                      std::string_view rest) {
    // CX-R10: `SET JOIN_ORDER [=] planned | fixed | written`, the run-time
    // half of the `join_order` key. Admin (`RequiredRole`): it changes how
    // every session's joins are planned. It flips the instance's one value,
    // which every core's next compile reads, and writes nothing - a restart
    // reads the boot key again (CX-Q15). **Non-destructive in every
    // direction** (CX-Q18): leaving `fixed` keeps the captured plans, unread,
    // and coming back reads them again; a shape with none is captured at its
    // next compile from the statistics of that moment.
    auto [value, extra] = SplitFirstToken(Trim(rest));
    if (IEquals(value, "=")) std::tie(value, extra) = SplitFirstToken(Trim(extra));
    // A refusal names the offending token's byte; a missing one is the line's end.
    const auto refuse = [&](const std::string& message, std::string_view at) {
        const std::size_t byte = at.data() == nullptr || at.empty()
                                     ? line.size()
                                     : static_cast<std::size_t>(at.data() - line.data());
        return Refused(
            Status::InvalidArgument(message + " (byte " + std::to_string(byte) + ")"));
    };
    if (value.empty() || !Trim(extra).empty()) {
        return refuse("SET JOIN_ORDER takes exactly one value: planned, fixed or written",
                      Trim(extra));
    }
    std::string lowered(value);
    for (char& c : lowered) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const std::optional<exec::JoinOrder> parsed = exec::ParseJoinOrder(lowered);
    if (!parsed.has_value()) {
        return refuse("SET JOIN_ORDER takes planned, fixed or written, not '" +
                          std::string(value) + "'",
                      value);
    }
    set_join_order(*parsed);
    return {"OK join_order=" + std::string(exec::JoinOrderName(*parsed)), false};
}

namespace {

// What a plan DDL answers while another holds the claim: retryable, as
// every "wait and retry" is.
Status PlanDdlBusy() {
    return Status::TxnConflict(
        "another CREATE PLAN, ALTER PLAN or DROP PLAN is running; retry (byte 0)");
}

}  // namespace

DispatchOutcome CommandDispatcher::HandleDropPlan(std::string_view line, Session& session) {
    // CX-S1a, CX-Q17: `DROP PLAN <name>` removes the plan's `sys.plans` row
    // and forgets its shape in the instance's table, so the shape's next
    // compile under `fixed` captures again from the statistics of that
    // moment - the one way a captured plan is re-armed, and an explicit act.
    // An administrator's plan's shape falls to the captured order beneath
    // it, or to the search (CX-R9).
    // Admin (`RequiredRole`). Autocommit only: a declaration relation's
    // delete is physical and outside every transaction
    // (`declaration_relation.hpp`), so a `ROLLBACK` could not bring the row
    // back. Answered once durable at the session's rung.
    const auto refuse = [&](Status s, std::string_view at) {
        const std::size_t byte = at.data() == nullptr || at.empty()
                                     ? line.size()
                                     : static_cast<std::size_t>(at.data() - line.data());
        return Refused(s.WithMessage(s.message() + " (byte " + std::to_string(byte) + ")"));
    };
    if (session.in_explicit_txn()) {
        return Refused(Status::NotImplemented(
            "DROP PLAN inside a transaction is not implemented; run it in autocommit (byte 0)"));
    }
    std::string_view rest = SplitFirstToken(SplitFirstToken(line).second).second;  // past DROP PLAN
    while (!rest.empty() && rest.back() == ';') rest = Trim(rest.substr(0, rest.size() - 1));
    const auto [name, extra] = SplitFirstToken(Trim(rest));
    if (name.empty() || !parser::IsIdentifier(name)) {
        return refuse(Status::InvalidArgument("DROP PLAN takes a plan's name"), name);
    }
    if (!Trim(extra).empty()) {
        return refuse(Status::InvalidArgument("DROP PLAN takes one name and nothing after it"),
                      Trim(extra));
    }
    // The plan DDL's claim (`exec/admin_plans.hpp`), held for the write and
    // let go before the durability wait.
    const auto drop = [&]() -> StatusOr<exec::PlanRow> {
        const exec::PlanDdlClaim claim(*admin_plans_);
        if (!claim.held()) return PlanDdlBusy();
        return exec::DropPlan(catalog_, page_store_, wal_, *captured_plans_, *admin_plans_, name);
    };
    auto dropped = drop();
    if (!dropped.ok()) {
        if (dropped.status().code() == StatusCode::kNotFound) {
            return refuse(Status::NotFound("no plan named \"" + std::string(name) + "\""), name);
        }
        return Refused(dropped.status());
    }
    if (Status s = AwaitDdlDurability(); !s.ok()) return Refused(s);
    if (logging(LogLevel::kInfo)) log_->Info("ddl", "dropped plan '" + dropped.value().name + "'");
    return {"DROPPED PLAN name=" + dropped.value().name +
                " plan_id=" + std::to_string(dropped.value().id),
            false};
}

DispatchOutcome CommandDispatcher::HandleSetAsh(std::string_view line, std::string_view rest) {
    // CJ's WE09: `SET ASH {ENABLED | INTERVAL_MS | CAPTURE_ARG_HASH} [=] value`,
    // the runtime half of `kds.ash.*` (`ring_bytes_per_core` is restart-only and
    // has no statement). The kill switch stops the sampler and keeps its ring;
    // every core's sampler reads the new value at its next turn. Admin.
    auto [key, tail] = SplitFirstToken(Trim(rest));
    auto [value, extra] = SplitFirstToken(Trim(tail));
    if (IEquals(value, "=")) std::tie(value, extra) = SplitFirstToken(Trim(extra));
    // A refusal names the offending token's byte; a missing one is the line's end.
    const auto refuse = [&](const Status& s, std::string_view at) {
        const std::size_t byte = at.data() == nullptr ? line.size() : static_cast<std::size_t>(at.data() - line.data());
        const Status located = s.WithMessage(s.message() + " (byte " + std::to_string(byte) + ")");
        return Refused(located);
    };
    if (key.empty() || value.empty() || !Trim(extra).empty()) {
        return refuse(Status::InvalidArgument("SET ASH takes a setting and one value: ENABLED on|off, "
                                              "INTERVAL_MS n, CAPTURE_ARG_HASH on|off"),
                      value.empty() ? std::string_view{} : Trim(extra));
    }
    const bool is_enabled = IEquals(key, "ENABLED");
    if (is_enabled || IEquals(key, "CAPTURE_ARG_HASH")) {
        if (!IEquals(value, "ON") && !IEquals(value, "OFF")) {
            return refuse(Status::InvalidArgument("SET ASH " + std::string(key) + " takes on or off, not '" +
                                                  std::string(value) + "'"),
                          value);
        }
        const bool on = IEquals(value, "ON");
        if (is_enabled) {
            sched::SetAshEnabled(on);
        } else {
            sched::SetAshCaptureArgHash(on);
        }
        return {std::string("OK ash_") + (is_enabled ? "enabled" : "capture_arg_hash") + "=" + (on ? "on" : "off"),
                false};
    }
    if (IEquals(key, "INTERVAL_MS")) {
        std::uint64_t ms = 0;
        const auto [end, ec] = std::from_chars(value.data(), value.data() + value.size(), ms);
        if (ec != std::errc{} || end != value.data() + value.size()) {
            return refuse(Status::InvalidArgument("SET ASH INTERVAL_MS takes a number of milliseconds, not '" +
                                                  std::string(value) + "'"),
                          value);
        }
        if (const Status s = sched::SetAshIntervalMs(ms); !s.ok()) return refuse(s, value);
        return {"OK ash_interval_ms=" + std::to_string(ms), false};
    }
    return refuse(Status::InvalidArgument("unknown SET ASH setting '" + std::string(key) +
                                          "'; ENABLED, INTERVAL_MS and CAPTURE_ARG_HASH are supported"),
                  key);
}


// `t` or `ns.t` in a **raw argument** (AF-T3). The debug surface's commands
// take a bare token rather than a parse - `DESCRIBE`, the
// bare `CREATE TABLE <name>` form - and a qualifier has to mean the same
// thing there as in the grammar, or the two surfaces disagree about what a
// name is. One dot deep, exactly as `Parser::ParseQualifiedName`.
//
// A trailing or leading dot is left alone: the halves come back as written
// and the catalog refuses the empty one by name, which beats this helper
// inventing a syntax error for a surface that has no byte offsets.
std::pair<std::string_view, std::string_view> SplitQualifiedArg(std::string_view arg) {
    const std::size_t dot = arg.find('.');
    if (dot == std::string_view::npos) return {std::string_view{}, arg};
    return {arg.substr(0, dot), arg.substr(dot + 1)};
}

DispatchOutcome CommandDispatcher::HandleCreateTable(std::string_view args,
                                                     Session& session) {
    // The form writes nothing - every arm below is a reply. It stays a DDL
    // statement so its refusal is handled as every other DDL's is: inside
    // an explicit transaction, the failed statement is the transaction's.
    return InDdlStatement(session, [&](WriteScope&) -> DispatchOutcome {
        if (args.empty()) {
            return {"ERR CREATE TABLE requires a name", false};
        }
        // AF-T3: the same qualifier the SQL form takes, so `CREATE TABLE
        // orders.t` means one thing on both surfaces.
        const auto [qualifier, name] = SplitQualifiedArg(args);

        // Before the collision check, for `HandleCreateTableSql`'s reason:
        // the `EXISTS` arm below would otherwise answer a statement whose
        // namespace does not exist, absorbing the qualifier instead of
        // verifying it.
        auto create_ns = ResolveNames(session, [&](const txn::ReadView* v) {
            return ResolveCreateNamespace(qualifier, /*byte_offset=*/0, session, v);
        });
        if (!create_ns.ok()) {
            return Refused(create_ns.status());
        }

        if (auto exists = ExistingRelationReply(create_ns.value(), name);
            exists.has_value()) {
            return *exists;
        }

        // **The form names no column, and a relation with none is refused**:
        // the refusal `Catalog::CreateTable` opens with, asked here directly.
        // Handing it an empty schema opened a DDL scope - an undo hook, a
        // memo invalidation at the statement's end - for a create that
        // could not happen, and kept a `CREATED` reply nothing reached.
        const Status no_columns = catalog::CheckKeystoneColumn(catalog::Schema{});
        return Refused(no_columns);
    });
}

namespace {

// The one spelling of a successful CREATE INDEX (docs/spec/client-manual.md).
// `entries=0` is a literal the manual documents, and the backfill over a
// populated relation makes it false; it stays until the field is dropped or
// counted - either is client-visible, so neither is done in passing.
std::string CreatedIndexReply(std::string_view name, std::string_view table,
                              catalog::Oid index_oid, PageId root, std::uint16_t key_width,
                              std::uint16_t entry_width, const std::vector<std::string>& warnings) {
    std::ostringstream os;
    os << "CREATED INDEX name=" << name << " on=" << table << " index_oid=" << index_oid
       << " root_page=" << root << " key_width=" << key_width << " entry_width=" << entry_width
       << " entries=0";
    for (const std::string& warning : warnings) os << "\\n" << "WARN " << warning;
    return os.str();
}

}  // namespace

// ---- What a statement suspended past its head holds of its core's catalog --
//
// **This core's statement epoch at the word the head revalidated against,
// and a pin on the catalog memo** (BA-S15, A1 stage 2), so neither a later
// head's revalidation nor a drop's reclaim frees what a suspended statement
// points into. Taken by the head as it hands the statement on, while it
// still publishes that word; given back when the run is destroyed.
class SuspensionHold {
public:
    explicit SuspensionHold(CommandDispatcher& d) : d_(d), pin_(d.catalog_) {
        if (d_.epochs_ != nullptr) {
            word_ = d_.catalog_.cache_built_at();
            d_.epochs_->Hold(d_.core_id_, word_);
            held_ = true;
        }
    }
    ~SuspensionHold() {
        if (held_) d_.epochs_->Release(d_.core_id_, word_);
    }
    SuspensionHold(const SuspensionHold&) = delete;
    SuspensionHold& operator=(const SuspensionHold&) = delete;

private:
    CommandDispatcher& d_;
    catalog::Catalog::MemoPin pin_;
    std::uint64_t word_ = 0;
    bool held_ = false;
};

// ---- A1 stage 2: a relation-X build whose walk outlives its head -----------
//
// **Everything a build holds from its head to its decide, owned in one
// place**, so its walk of the relation can run after the head returns and
// yield its core between slices (`sched.md` §3), as `SelectRun` lets a
// `SELECT`'s walk: `CREATE INDEX` and `REINDEX INDEX` (`IndexBuildRun`),
// `CREATE ASSERTION` and `CREATE TRANSITION` (`DeclarationBuildRun`). The
// head fills one under the relation `X` - or, for an online `CREATE INDEX`
// (CI), `IS` with its row announced; where the statement cannot park, or
// holds neither, it runs here whole, and where it can (`DispatchAsync`) it
// is handed on in `DispatchOutcome::build_run`.
//
// What it holds across a suspension, and why each is safe to hold: the `X` -
// no writer and no positioned reader of the relation runs until the decide,
// so the leaf the walk resumes at is as it was left - or the online build's
// `IS`, under which writers run but a leaf keeps its id and lower half and
// rows only move right (CI §3.5 A2), so resuming at a leaf id misses no row
// that existed at the drain; the build (the next leaf
// and what it has built, no page); the progress registration a slice
// advances (`holder_progress.hpp`); and this core's statement epoch and a pin
// on the catalog memo, for the relation's `TableAccess` the build reads.
//
// **A cancel is taken at each slice boundary**, and once before the first
// (`protocol.md` §10): the build fails `CANCELLED` as a refused build fails,
// and an open transaction is left failed.
class BuildRun : public std::enable_shared_from_this<BuildRun> {
public:
    virtual ~BuildRun() = default;
    BuildRun(const BuildRun&) = delete;
    BuildRun& operator=(const BuildRun&) = delete;

    // The head's last step, once the build exists. Handed on - taking its
    // `SuspensionHold` - only where the statement may park and its relation
    // is held (`fenced`: the `X`, or an online build's `IS`): without a hold
    // nothing keeps the relation's leaves in place, so a dispatcher with no
    // lock table runs it whole
    // here, as a synchronous caller does.
    DispatchOutcome HandOn(bool fenced);

    // The walk, yielding every `slice.pages_per_slice` leaves, then the tail
    // and the decide in a statement frame of their own; the reply is written
    // over `*out`.
    sched::Coro Execute(DispatchOutcome* out);

    sched::MonoTimeNs started_ns = 0;

protected:
    BuildRun(CommandDispatcher& d, Session& session) : d_(d), session_(session) {
        slice_.cancel = session.cancel_flag().get();
    }

    // Walks up to `leaves` more relation leaves; a refusal ends the build.
    virtual Status Step(std::uint32_t leaves) = 0;
    virtual bool walked() const = 0;
    // What the build left, as the statement's reply. Decides nothing.
    virtual DispatchOutcome Tail(const Status& ran) = 0;
    // `Tail` with whatever decides the statement, in the frame `Execute`
    // runs it in.
    virtual DispatchOutcome FramedTail(Session& active, const Status& ran) = 0;

    // The registration a slice advances; null without a lock table.
    virtual txn::HolderProgress::Scope* progress_scope() = 0;

    // What runs before the first slice; nothing but for an online
    // `CREATE INDEX`, whose drain it is (CI-Q3 (b)). A refusal is left in
    // `*ran` and ends the build as a slice's would.
    virtual sched::Coro Drain(Status* ran) {
        (void)ran;
        co_return Status::OK();
    }

    // Whether the run was handed on.
    bool handed() const noexcept { return hold_.has_value(); }

    CommandDispatcher& d_;
    // The statement's session, which outlives it: a connection is torn
    // down only once its statement has ended (`TcpServer::CloseClient`).
    Session& session_;
    exec::SlicePolicy slice_;
    // The least a slice and the wait after it take, or 0: a gather's
    // (CY-Q31 (a)); a DDL build yields and goes on.
    sched::MonoTimeNs pace_ns_ = 0;
    bool decided_ = false;

private:
    // A base member, so it is given back after every derived one: the build
    // reads the relation's `TableAccess` through the pin.
    std::optional<SuspensionHold> hold_;
};

void SetBuildRunStart(BuildRun& run, sched::MonoTimeNs started_ns) noexcept {
    run.started_ns = started_ns;
}

DispatchOutcome BuildRun::HandOn(bool fenced) {
    if (!d_.may_park_ || !fenced) return Tail(Step(std::numeric_limits<std::uint32_t>::max()));
    hold_.emplace(d_);
    DispatchOutcome handed;
    handed.build_run = shared_from_this();
    return handed;
}

sched::Coro BuildRun::Execute(DispatchOutcome* out) {
    // A cancel already pending - sent while the head waited for its borrow -
    // is taken before the first slice.
    Status ran = slice_.TakeCancel();
    if (ran.ok()) co_await Drain(&ran);
    while (ran.ok() && !walked()) {
        const sched::MonoTimeNs slice_began = d_.NowNs();
        {
            // The slice writes pages as this dispatcher's core, as
            // `DispatchAndStage` runs - and only the slice: across the yield
            // another statement of this core runs, or on a fixture's thread
            // another core's.
            const CurrentCoreGuard as_this_core(d_.core_id_);
            ran = Step(slice_.pages_per_slice);
        }
        if (!ran.ok() || walked()) break;
        // ---- The slice boundary: no pin, no span (the suspend audit) ----
        if (ran = slice_.TakeCancel(); !ran.ok()) break;
        // **A paced run** (`pace_ns_`, a gather's, CY-Q31 (a)) parks until its
        // slice's interval has passed, so its page rate has a ceiling; every
        // other run yields. The predicate is re-asked, never kicked, so the
        // park ends at the deadline or at the core's idle-block ceiling.
        // **The clock test is load-bearing**: with no clock `NowNs()` is 0
        // and the predicate would never hold.
        const sched::MonoTimeNs resume_at = slice_began + pace_ns_;
        if (pace_ns_ > 0 && d_.clock_ != nullptr && d_.NowNs() < resume_at) {
            const std::function<bool()> due = [this, resume_at] {
                return d_.NowNs() >= resume_at ||
                       (slice_.cancel != nullptr &&
                        slice_.cancel->load(std::memory_order_acquire));
            };
            sched::WaitScope wait(stats::WaitEvent::kIdleBackground);
            co_await sched::WaitUntil{&due};
        } else {
            co_await sched::Yield{};
        }
        // **Reported at the resume**: the waiters' net measures the holder's
        // silence, and a build waiting its turn on its core is not stuck -
        // the count moves each time the core comes back to it, however long
        // the statements between took (`known-gaps.md`, Statement
        // scheduling, says what can still outlast the net).
        if (txn::HolderProgress::Scope* p = progress_scope(); p != nullptr) p->Advance();
        ran = slice_.TakeCancel();
    }
    // **The tail is a statement of its own to the dispatcher**: the head's
    // frame closed when it handed the build on, and other statements of this
    // core have run since. It parks nowhere and is never re-run - a refusal
    // here is answered - and a commit it stages is the group wait
    // `DispatchAsync` takes next. `StageStatement` stamps it with this
    // `DispatchAsync` call's number, which `MayParkScope` sets.
    const CommandDispatcher::MayParkScope parking(d_, /*allowed=*/false, out->statement);
    *out = d_.StageStatement(&session_, [&](Session& active) {
        d_.StampStatement(active);
        // The head took the statement's boundary; a second would re-mint an
        // explicit transaction's view mid-statement.
        d_.statement_boundary_taken_ = true;
        DispatchOutcome reply = FramedTail(active, ran);
        // A cancelled statement leaves an open transaction failed
        // (`protocol.md` §10), whatever the build's own refusals leave - a
        // declaration's own refusals poison nothing (the operator's ruling of
        // 2026-10-21).
        if (ran.code() == StatusCode::kCancelled) active.Poison();
        decided_ = true;
        return reply;
    });
    co_return Status::OK();
}

// ---- `CREATE INDEX` and `REINDEX INDEX` --------------------------------------
//
// Under the statement's write scope, whose transaction holds the `X` - or,
// online (CI), the `IS`, the row announced and the tree owed. **Not
// the catalog's undo hook**: it is the dispatcher's, so `InDdlStatement`
// uninstalls it before the first yield and the tail installs it again.
class IndexBuildRun final : public BuildRun {
public:
    IndexBuildRun(CommandDispatcher& d, Session& session) : BuildRun(d, session) {}
    ~IndexBuildRun() override;

    // The head's last step, once the build exists. `relation` is the one the
    // head borrowed: `X`, or for an online build `IS` with its row already
    // announced (H3).
    DispatchOutcome Start(const CommandDispatcher::WriteScope& scope,
                          CommandDispatcher::DdlScope ddl, catalog::Oid relation,
                          std::unique_ptr<exec::IndexBuild> build);

    // The build's report to its waiters' fault net, registered by the head
    // before its `X` ask, so no waiter parks on this holder before it.
    // Declared first, so it is withdrawn last - after the decide has
    // released the `X`: a waiter never finds the holder silent while it
    // still holds.
    std::optional<txn::HolderProgress::Scope> progress;

private:
    Status Step(std::uint32_t leaves) override;
    bool walked() const override { return build_->walked(); }
    DispatchOutcome Tail(const Status& ran) override;
    DispatchOutcome FramedTail(Session& active, const Status& ran) override;
    txn::HolderProgress::Scope* progress_scope() override {
        return progress.has_value() ? &*progress : nullptr;
    }
    sched::Coro Drain(Status* ran) override;

    CommandDispatcher::WriteScope scope_;
    CommandDispatcher::DdlScope ddl_;
    catalog::Oid relation_ = 0;
    std::unique_ptr<exec::IndexBuild> build_;
    // Online: the backfill's appends log as a writer's do, under the
    // build's transaction and the holds that placed them (CI-Q4 (a),
    // AT-S21); null with no log, where a grown root is published in place.
    exec::IndexWriteLog log_;
    // The drain's wake registration, a member so a frame destroyed while
    // the drain is parked on it still gives it back (`~IndexBuildRun`).
    txn::LockWake drain_wake_;
};

IndexBuildRun::~IndexBuildRun() {
    // **Handed on and never decided**: the frame destroyed at a suspension,
    // a core torn down with the statement queued (`CoreRuntime`'s
    // `DiscardTasks`). The tree goes back with the build - or, online, stays
    // owed through its slot, noted at H3 - and an autocommit scope is
    // aborted as a refused build's is - directly, not through `EndWrite`,
    // which reads the members of whatever statement ran last. An explicit
    // transaction's scope is its session's, ended by its ROLLBACK or its
    // close.
    if (handed() && !decided_) {
        const CurrentCoreGuard as_this_core(d_.core_id_);
        if (drain_wake_.slot != nullptr) d_.locks_->DropWake(drain_wake_.key, drain_wake_.slot);
        build_.reset();
        if (scope_.owned && scope_.txn != nullptr) {
            const std::uint64_t id = scope_.txn->id();
            (void)d_.AbortOwnedScope(scope_, /*reported=*/Status::OK());
            d_.EndDdlScopeById(id, wal::kNoLsn);
        }
    }
}

DispatchOutcome IndexBuildRun::Start(const CommandDispatcher::WriteScope& scope,
                                     CommandDispatcher::DdlScope ddl, catalog::Oid relation,
                                     std::unique_ptr<exec::IndexBuild> build) {
    scope_ = scope;
    ddl_ = std::move(ddl);
    relation_ = relation;
    build_ = std::move(build);
    if (build_->online() && d_.wal_ != nullptr) {
        const std::uint64_t txn_id = scope_.txn->id();
        CommandDispatcher* d = &d_;
        log_ = [d, txn_id](const exec::IndexWrite& write) {
            return d->LogIndexWrite(write, txn_id);
        };
    }
    // Resumable at a leaf id where a lock table and a transaction exist: the
    // `X` is the scope's, or an online build's `IS` with rows only ever
    // moving right and leaves never freed (CI §3.5 A2).
    return HandOn(d_.locks_ != nullptr && scope_.txn != nullptr);
}

Status IndexBuildRun::Step(std::uint32_t leaves) {
    if (!build_->online()) return build_->Step(leaves);
    // CI-Q8 (b): the build's own view re-minted per slice - its scope runs at
    // READ COMMITTED for this - so the snapshot bound its core announces
    // moves between slices. The backfill reads no view (it asks
    // `ResolvedForEveryReader`), and the transaction's view is read only by
    // the write-conflict check of its own catalog rows.
    const sched::MonoTimeNs now_ns = d_.NowNs();
    (void)d_.txn_->StartStatement(*scope_.txn, now_ns);
    if (scope_.session != nullptr) scope_.session->NoteViewMinted(now_ns);
    return build_->Step(leaves, log_ ? &log_ : nullptr);
}

sched::Coro IndexBuildRun::Drain(Status* ran) {
    if (!build_->online()) co_return Status::OK();
    // **CI-Q3 (b), after H3's word move**: the head moved it before handing
    // the run on. Every writer granted the relation's `IX` before the move
    // may have resolved the index list without this index, so it is waited
    // out; one granted after it either is in this snapshot or meets the
    // moved word at its first intention and runs again (CI-R2). A relation
    // `IX` is held to the decide, so the set only shrinks.
    txn::LockTable& locks = *d_.locks_;
    const std::uint64_t self = scope_.txn->id();
    const txn::LockKey relation = txn::LockKey::Relation(relation_);
    std::vector<std::uint64_t> waiting;
    txn::LockWake& wake = drain_wake_;
    std::size_t seen = std::numeric_limits<std::size_t>::max();
    sched::MonoTimeNs deadline = 0;
    Status drained = Status::OK();
    for (bool first = true;; first = false) {
        {
            // The wake is registered for the core whose reactor polls it,
            // which a decide on any core kicks (AU-S2). The first read is
            // the snapshot; every later one keeps only its members.
            const CurrentCoreGuard as_this_core(d_.core_id_);
            waiting = locks.IntentionWriters(relation, self, first ? nullptr : &waiting, &wake);
        }
        if (waiting.empty()) break;
        // The net is the lock family's, restarted each time a writer the
        // drain waits on decides: a drain that makes progress is not stuck.
        if (waiting.size() < seen) {
            seen = waiting.size();
            deadline = d_.NowNs() + d_.lock_wait_fault_net_ns_;
            if (progress.has_value()) progress->Advance();
        }
        // The edge to the writer waited on, so a cycle through it - that
        // writer's transaction asking the relation `X` the build's `IS`
        // refuses - is refused as a deadlock rather than a wait the net
        // ends (AO-R7): whichever edge closes it names the victim, the
        // build here or that writer at its own ask. One edge, to the front
        // of the set: a cycle through another member is found once the
        // front decides, or by the net.
        if (locks.NoteWaitFor(self, waiting.front())) {
            drained = DeadlockVictim("an online index build's drain of relation oid " +
                                     std::to_string(relation_) + ", held by " +
                                     HolderName(waiting.front()));
            break;
        }
        if (d_.NowNs() >= deadline) {
            drained = Status::TxnConflict(
                "an online index build waited " +
                std::to_string(d_.lock_wait_fault_net_ns_ / 1'000'000) +
                " ms for the writers of relation oid " + std::to_string(relation_) +
                " that began before it, and " + HolderName(waiting.front()) +
                " has not decided");
            break;
        }
        const std::shared_ptr<txn::LockWaitSlot> slot = wake.slot;
        CommandDispatcher& d = d_;
        std::atomic<bool>* const cancel = slice_.cancel;
        const std::function<bool()> freed = [slot, &d, deadline, cancel] {
            return txn::LockWaitReady(slot) || d.NowNs() >= deadline ||
                   (cancel != nullptr && cancel->load(std::memory_order_acquire));
        };
        {
            sched::WaitScope wait(stats::WaitEvent::kAppLockWait, waiting.front());
            co_await sched::WaitUntil{&freed};
        }
        if (drained = slice_.TakeCancel(); !drained.ok()) break;
    }
    locks.ClearWaitFor(self);
    if (wake.slot != nullptr) locks.DropWake(wake.key, wake.slot);
    wake = txn::LockWake{};
    *ran = drained;
    co_return Status::OK();
}

DispatchOutcome IndexBuildRun::FramedTail(Session& active, const Status& ran) {
    if (scope_.txn != nullptr) d_.InstallDdlUndoHook(scope_.txn);
    DispatchOutcome reply = Tail(ran);
    d_.FinishDdlStatement(active, scope_, reply);
    return reply;
}

DispatchOutcome IndexBuildRun::Tail(const Status& ran) {
    catalog::CatalogRowRef created_row;
    auto result = build_->Finish(ran, ddl_.txn != nullptr ? &created_row : nullptr, d_.wal_);
    const parser::IndexStmt& stmt = build_->stmt();
    // Before the status is read: a create that failed after the catalog
    // row went down still left it there. Online, the head noted the row and
    // the owed tree at H3, once (CI-R4).
    d_.NoteRowWritten(ddl_, created_row);
    if (!result.ok()) return Refused(result.status());
    if (stmt.reindex) {
        const catalog::Oid old_oid = result.value().replaced_oid;
        d_.NoteOwedIndex(scope_, relation_, old_oid, /*created=*/false);
        d_.NoteOwedIndex(scope_, relation_, result.value().index_oid, /*created=*/true);
        if (d_.logging(LogLevel::kInfo)) {
            d_.log_->Info("ddl", "rebuilt index '" + stmt.index_name + "'");
        }
        std::ostringstream os;
        os << "REINDEXED INDEX name=" << stmt.index_name
           << " index_oid=" << result.value().index_oid << " replaced=" << old_oid
           << " root=" << result.value().root_page_id;
        return {os.str(), false};
    }
    if (!build_->online()) {
        d_.NoteOwedIndex(scope_, relation_, result.value().index_oid, /*created=*/true);
    }
    if (d_.logging(LogLevel::kInfo)) {
        d_.log_->Info("ddl", "created index '" + stmt.index_name + "' on " + stmt.table_name);
    }
    return {CreatedIndexReply(stmt.index_name, stmt.table_name, result.value().index_oid,
                              result.value().root_page_id, result.value().key_width,
                              result.value().entry_width, result.value().warnings),
            false};
}

// ---- `CREATE ASSERTION` and `CREATE TRANSITION` -------------------------------
//
// Under a transaction of the statement's own (`DdlBuildLock`, AT-0 item 13):
// it writes nothing and is rolled back when the statement ends, so a refused
// build poisons nothing - a cancelled one leaves an open transaction failed,
// as every cancelled statement does (`BuildRun::Execute`). The lock is the
// run's from its head, so a build handed on keeps the `X` until its tail has
// published and synced, and the release is the tail's last act (T-R4's
// order, `transition.md`).
//
// **Each slice reads under views minted for it**: the slice's check view -
// `MintCheckView` is never held across a park, and under the `X` a later view
// can only see decided what an earlier one saw in flight - and the holder's
// own, re-minted at the slice's start, so the snapshot bound its core
// announces advances between slices rather than staying at the head's for
// the whole build.
class DeclarationBuildRun : public BuildRun {
public:
    // The relation `X`, taken by the head into the run (`TakeDdlBuildLock`).
    CommandDispatcher::DdlBuildLock lock;

protected:
    using BuildRun::BuildRun;
    ~DeclarationBuildRun() override {
        // Handed on and never decided: after the leaf's build is gone (a
        // derived member, destroyed first), the `X` is released as the
        // statement's end would release it - as this core.
        if (handed() && !decided_) {
            const CurrentCoreGuard as_this_core(d_.core_id_);
            lock.End();
        }
    }

    // A fresh check view for the slice, the holder's view re-minted first.
    txn::ReadView SliceView() {
        if (lock.txn != nullptr) (void)d_.txn_->StartStatement(*lock.txn, d_.NowNs());
        return d_.SettledView();
    }

private:
    DispatchOutcome FramedTail(Session&, const Status& ran) override {
        DispatchOutcome reply = Tail(ran);
        lock.End();
        return reply;
    }
    txn::HolderProgress::Scope* progress_scope() override {
        return lock.progress.has_value() ? &*lock.progress : nullptr;
    }
};

// One declaration's run: `exec::AssertionBuild` or `exec::TransitionBuild`,
// which differ only in their publish (`Publish`).
template <typename Build>
class DeclarationBuildRunOf final : public DeclarationBuildRun {
public:
    DeclarationBuildRunOf(CommandDispatcher& d, Session& session)
        : DeclarationBuildRun(d, session) {}
    ~DeclarationBuildRunOf() override {
        // A build destroyed before its publish discards what it built (an
        // assertion's marker), as this core.
        if (handed() && !decided_) {
            const CurrentCoreGuard as_this_core(d_.core_id_);
            build.reset();
        }
    }

    std::unique_ptr<Build> build;

private:
    Status Step(std::uint32_t leaves) override { return build->Step(leaves, SliceView()); }
    bool walked() const override { return build->walked(); }
    // The publish's reply, or the build's refusal; then the sync the
    // transactionless declaration owes before its acknowledgement.
    DispatchOutcome Tail(const Status& ran) override {
        DispatchOutcome reply = Publish(ran);
        if (!reply.status.ok()) return reply;
        // After the publish, deliberately: a sync failure then answers ERR
        // with the declaration already in force - over-enforcing until the
        // operator retries, where the other order left a durably created
        // constraint unenforced on the running instance.
        if (Status s = d_.AwaitDdlDurability(); !s.ok()) return Refused(s);
        return reply;
    }
    DispatchOutcome Publish(const Status& ran);
};

using AssertionBuildRun = DeclarationBuildRunOf<exec::AssertionBuild>;
using TransitionBuildRun = DeclarationBuildRunOf<exec::TransitionBuild>;

template <>
DispatchOutcome AssertionBuildRun::Publish(const Status& ran) {
    const parser::AssertionStmt& stmt = build->stmt();
    // Through ErrorReply, not a bare "ERR ": the build can refuse with the
    // two coded spellings - ASSERTION_VIOLATION for data already past the
    // bound, TXN_CONFLICT for an unsettled relation - and both are
    // compatibility surfaces a client switches on.
    auto created = build->Finish(ran, *d_.enforcer_, d_.after_assertion_publish_run_for_test_);
    if (!created.ok()) return Refused(created.status());
    const exec::AssertionDdlResult& result = created.value();
    // A freshly created assertion **is** enforcing (AST07): a create that
    // returns was adopted inside `AssertionBuild::Finish` (AZ-S2). SHOW
    // derives its answer from the registry, because after a restart the row
    // can outlive enforcement - a mount that finds no whole snapshot run
    // brings the assertion up unenforcing (AY-S8, `assertion.md` §8.1).
    std::ostringstream os;
    os << "CREATED ASSERTION name=" << stmt.name << " assertion_id=" << result.assertion_id
       << " on=" << stmt.table_name << " cabin_root=" << result.cabin_root
       << " rows=" << result.rows_incorporated << " groups=" << result.group_count
       << " enforcing=1";
    if (d_.logging(LogLevel::kInfo)) {
        d_.log_->Info("ddl", "created assertion '" + stmt.name + "' on '" + stmt.table_name +
                                 "' (built, enforcing)");
    }
    return {os.str(), false};
}

template <>
DispatchOutcome TransitionBuildRun::Publish(const Status& ran) {
    const parser::TransitionStmt& stmt = build->stmt();
    auto created = build->Finish(ran);
    if (!created.ok()) return Refused(created.status());
    if (d_.logging(LogLevel::kInfo)) {
        d_.log_->Info("ddl", "created transition '" + stmt.name + "' on '" + stmt.table_name + "'");
    }
    return {"CREATED TRANSITION name=" + stmt.name +
                " transition_id=" + std::to_string(created.value().transition_id) +
                " on=" + stmt.table_name + " column=" + stmt.column +
                " rows=" + std::to_string(created.value().rows_checked),
            false};
}

// ---- `GATHER STATISTICS ON <relation>` (CY-S1b) ------------------------------
//
// A `BuildRun` with no transaction and no `X`: the walk (`stats::
// RelationGather`) reads pages, not rows, so it holds no view and no purge
// horizon (CY-Q7 (a), CY-Q26 (a)). **The relation's `IS` per slice, released
// at each yield** (CY-Q21 (a)): a read borrow taken at the slice's start and
// given back at its end, so a DDL waiting for the relation `X` passes between
// two slices. What keeps a leaf the walk resumes at in place across a yield
// is what keeps every reader's (`read_borrow.hpp`): the statement epoch the
// run's `SuspensionHold` holds, under which no page of a dropped relation is
// freed. Each slice re-resolves the relation first; a relation dropped since
// the head stops the gather with nothing published.
//
// **Behind OLTP** (CY-R10): `kGatherLeavesPerSlice` leaves a slice, the
// `analytic` level's slice, whatever level the session declared.
class GatherRun final : public BuildRun {
public:
    static constexpr std::uint32_t kGatherLeavesPerSlice = PagesPerSlice(Priority::kAnalytic);
    // CY-Q31 (a): a slice of 16 leaves takes at least 2 ms with its wait, so
    // a gather reads at most 8,000 leaves a second (64 MiB/s of 8 KiB pages)
    // whatever the device could give it. **A floor, not a period**: nothing
    // wakes the park at its deadline, so on a core with no other work it
    // ends at the reactor's idle-block ceiling (`max_idle_block_ms`, 10 ms) -
    // about 1,600 leaves a second, a million-leaf relation in some ten
    // minutes. Its close measurement found an unpaced loop of gathers
    // slowing OLTP on another core by up to 48 % at p99.
    static constexpr sched::MonoTimeNs kGatherSliceIntervalNs = 2'000'000;

    GatherRun(CommandDispatcher& d, Session& session, catalog::Oid oid, std::string label,
              bool pending, bool force)
        : BuildRun(d, session),
          gather_(oid),
          label_(std::move(label)),
          pending_(pending),
          force_(force) {
        slice_.pages_per_slice = kGatherLeavesPerSlice;
        pace_ns_ = kGatherSliceIntervalNs;
    }

    DispatchOutcome Start() { return HandOn(/*fenced=*/true); }

private:
    Status Step(std::uint32_t leaves) override {
        // This slice's `IS`, given back when the slice returns.
        const ReadBorrow borrow(d_.locks_, d_.NextReadHolder(), &d_.read_borrows_, nullptr, gather_.oid(), 0);
        // The pinned memo still resolves a relation dropped since the head;
        // what refuses that gather's result is the store (`Forget`).
        auto access = d_.catalog_.InitTableAccess(gather_.oid());
        if (!access.ok()) {
            return access.status().WithContext("the gather of " + label_ +
                                               " stopped and published nothing");
        }
        if (!gather_.started()) {
            if (Status s = gather_.Start(d_.page_store_, *access.value()); !s.ok()) return s;
        }
        return gather_.Step(d_.page_store_, leaves);
    }
    bool walked() const override { return gather_.done(); }
    DispatchOutcome Tail(const Status& ran) override {
        if (!ran.ok()) return Refused(ran);
        stats::RelationStatistic stat;
        stat.origin = stats::StatisticsOrigin::kGathered;
        stat.rows = gather_.rows();
        stat.leaves = gather_.leaves();
        stat.made_us = exec::StatementContextNow().now_us;
        auto stored = d_.plan_stats_->managed().Store(gather_.oid(), stat, pending_, force_);
        if (!stored.ok()) return Refused(stored.status());
        if (!pending_) d_.plan_stats_->RepublishManaged();
        if (d_.logging(LogLevel::kInfo)) {
            d_.log_->Info("statistics", "gathered " + label_ + " version " +
                                            std::to_string(stored.value().version) +
                                            (pending_ ? " (pending)" : ""));
        }
        return {"GATHERED STATISTICS relation=" + label_ +
                    " version=" + std::to_string(stored.value().version) +
                    " rows=" + std::to_string(stat.rows) +
                    " leaves=" + std::to_string(stat.leaves) +
                    " state=" + (pending_ ? "pending" : "published"),
                false};
    }
    DispatchOutcome FramedTail(Session&, const Status& ran) override { return Tail(ran); }
    txn::HolderProgress::Scope* progress_scope() override { return nullptr; }

    stats::RelationGather gather_;
    std::string label_;
    bool pending_;
    bool force_;
};

namespace {

// Every borrow a read holder took in a scope, given back at its end: a slice
// of `PURGE INDEX`, a step of the heap release and a step of the unasked
// index purge each hold nothing past their return.
struct ReleaseAtScopeEnd {
    txn::LockTable& locks;
    std::uint64_t holder;
    txn::LockHoldings& holdings;
    ~ReleaseAtScopeEnd() { locks.Release(holder, holdings); }
};

}  // namespace

// ---- `PURGE INDEX <name>` (DD) ---------------------------------------------
//
// A `BuildRun` with no transaction (`instructions/v3.2.0/workorder-dd-index-entry-purge.md`,
// DD-S3's remedy): **each slice is one attempt** - the relation's `IX` and
// every row unit it takes under one holder of its own, all given back when
// the slice returns - **and the run yields between slices**, so a statement
// of this core runs between two, a DDL of this core waiting for the relation
// `X` among them. **A DDL on another core is not queued for**: its `X` is
// granted only if it asks inside the gap between one slice's release and
// the next one's `IX`, so a long purge can hold it to its fault net and a
// retryable refusal (`known-gaps.md`). The close measured the statement run whole on its
// reactor holding a writer of its own core for its whole length (243-283 ms
// at n = 100,000), longer than the `REINDEX` stall it removes.
//
// **No transaction is needed and none is held**: the judge reads latest
// state and asks the horizon (`ResolvedForEveryReader`), never a view, so
// the run holds no view and keeps no purge horizon down. The holder is a
// read holder's id (`ReadHolderId`): it takes what is free and never
// waits, so it is never the waiting half of a wait-for edge, which is the
// lock table's whole condition on such an id (`lock_table.hpp`). A refused
// `IX` - a DDL holds the relation - skips the slice and asks again after
// the yield, until the lock family's fault net, then refuses retryably with
// what it removed.
//
// Across a yield the run's `SuspensionHold` holds the statement epoch and a
// pin on the catalog memo, so no page of a dropped tree is freed under it.
// Each slice re-reads the relation's indexes through that memo: an index
// this core dropped stops the run, and one another core dropped or rebuilt
// is purged as the dropped tree it is - harmless, since an oid is never
// reissued, no reader reaches the tree and its pages wait for the epoch.
// **The reply is not a durability point**: the images are at `kNoTxnId`
// and no commit follows them, so a crash can lose a purge that answered,
// which leaves the entries in place (`index.md` §2.2).
//
// **Behind OLTP**: `kPurgeIndexLeavesPerSlice` leaves a slice, the
// `analytic` level's slice.
class PurgeIndexRun final : public BuildRun {
public:
    static constexpr std::uint32_t kPurgeIndexLeavesPerSlice = PagesPerSlice(Priority::kAnalytic);

    PurgeIndexRun(CommandDispatcher& d, Session& session, catalog::Oid rel_oid,
                  catalog::Oid index_oid, std::string name, std::uint32_t name_byte)
        : BuildRun(d, session),
          rel_oid_(rel_oid),
          index_oid_(index_oid),
          name_(std::move(name)),
          name_at_(" (byte " + std::to_string(name_byte) + ")") {
        slice_.pages_per_slice = kPurgeIndexLeavesPerSlice;
    }

    DispatchOutcome Start() { return HandOn(/*fenced=*/true); }

private:
    Status Step(std::uint32_t leaves) override {
        const std::uint64_t holder = d_.NextReadHolder();
        txn::LockHoldings holdings;
        const ReleaseAtScopeEnd give_back{*d_.locks_, holder, holdings};
        // DD-R10: the relation's `IX` for the slice.
        auto took = d_.locks_->TryAcquire(holder, txn::LockKey::Relation(rel_oid_),
                                          txn::LockMode::kIntentionExclusive, holdings);
        if (!took.ok()) return took.status();
        if (!took.value()) {
            const sched::MonoTimeNs now = d_.NowNs();
            if (blocked_since_ == 0) blocked_since_ = now;
            // A run that cannot park asks once, as a synchronous caller.
            if (!handed() || d_.clock_ == nullptr ||
                now - blocked_since_ >= d_.LockWaitFaultNetNs()) {
                return Status::TxnConflict(
                    "PURGE INDEX could not take the relation of index '" + name_ +
                    "': a statement holds it exclusive" + name_at_);
            }
            return Status::OK();  // asked again after the yield
        }
        blocked_since_ = 0;
        auto access = d_.catalog_.InitTableAccess(rel_oid_);
        if (!access.ok()) return access.status();
        const catalog::TableAccess& ta = *access.value();
        const catalog::TableAccess::IndexRef* ix = nullptr;
        for (const auto& candidate : ta.indexes) {
            if (candidate.index_oid == index_oid_) ix = &candidate;
        }
        if (ix == nullptr) {
            return Status::TxnConflict("index '" + name_ + "' was dropped while the statement ran" +
                                       name_at_);
        }
        // DD-R8: an online build's backfill appends to its own index with no
        // row unit (DD-S0's census), so that index is not purged until its
        // build ends.
        if (ix->building) {
            return Status::TxnConflict("index '" + name_ +
                                       "' is still being built; PURGE INDEX can be run once its "
                                       "CREATE INDEX finishes" +
                                       name_at_);
        }
        exec::IndexPurgeAttempt attempt;
        const storage::DrainOnPressure drain(d_.page_store_);
        const Status ran = exec::PurgeIndexLeaves(d_.page_store_, d_.catalog_, ta, d_.txn_,
                                                  d_.wal_, *d_.locks_, holder, holdings, *ix,
                                                  resume_, leaves, attempt);
        // Counted whatever the answer: a refused attempt keeps every leaf it
        // rewrote (DD-R9).
        removed_ += attempt.removed;
        skipped_ += attempt.skipped;
        ++attempts_;
        if (!ran.ok()) return ran;
        resume_ = std::move(attempt.resume);
        walked_ = resume_.empty();
        return Status::OK();
    }
    bool walked() const override { return walked_; }
    DispatchOutcome Tail(const Status& ran) override {
        if (!ran.ok()) {
            if (removed_ == 0) return Refused(ran);
            return Refused(ran.WithMessage(ran.message() + "; this PURGE INDEX removed " +
                                           std::to_string(removed_) + " entr" +
                                           (removed_ == 1 ? "y" : "ies") +
                                           " before it, and running it again goes on"));
        }
        return {"PURGED INDEX name=" + name_ + " entries=" + std::to_string(removed_) +
                    " skipped_rows=" + std::to_string(skipped_) +
                    " attempts=" + std::to_string(attempts_),
                false, removed_};
    }
    DispatchOutcome FramedTail(Session&, const Status& ran) override { return Tail(ran); }
    txn::HolderProgress::Scope* progress_scope() override { return nullptr; }

    catalog::Oid rel_oid_;
    catalog::Oid index_oid_;
    std::string name_;
    std::string name_at_;
    std::vector<std::byte> resume_;
    bool walked_ = false;
    sched::MonoTimeNs blocked_since_ = 0;
    std::uint64_t removed_ = 0;
    std::uint64_t skipped_ = 0;
    std::uint32_t attempts_ = 0;
};

namespace {

// **The export document** (CY-Q9 (a), CY-Q29 (a)): one line, versioned in its
// first two words, the relation object's fields as `key=value`. `relation=`
// names where it came from and is informational: an `IMPORT` writes into the
// relation its `ON` names.
constexpr std::string_view kStatisticsDocumentMagic = "KDS-STATISTICS";
constexpr std::string_view kStatisticsDocumentVersion = "1";

struct ImportedStatistic {
    std::uint64_t rows = 0;
    std::uint64_t leaves = 0;
};

// Parses a document; a refusal names the byte inside it.
StatusOr<ImportedStatistic> ParseStatisticsDocument(std::string_view doc, std::size_t& bad_at) {
    std::size_t at = 0;
    const auto next = [&]() -> std::string_view {
        while (at < doc.size() && doc[at] == ' ') ++at;
        const std::size_t start = at;
        while (at < doc.size() && doc[at] != ' ') ++at;
        bad_at = start;
        return doc.substr(start, at - start);
    };
    if (next() != kStatisticsDocumentMagic) {
        return Status::InvalidArgument("a statistics document starts with KDS-STATISTICS");
    }
    if (const std::string_view v = next(); v != kStatisticsDocumentVersion) {
        return Status::NotImplemented("statistics document version '" + std::string(v) +
                                      "' is not one this build reads (it reads 1)");
    }
    if (const std::string_view kind = next(); !IEquals(kind, "RELATION")) {
        return Status::NotImplemented(
            "a statistics document of kind '" + std::string(kind) +
            "' is not implemented; only a relation object is (column statistics, CY-S2, are "
            "not built)");
    }
    ImportedStatistic out;
    bool rows_seen = false;
    std::vector<std::string_view> seen;
    for (std::string_view field = next(); !field.empty(); field = next()) {
        const std::size_t eq = field.find('=');
        const std::string_view key = field.substr(0, eq);
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
            return Status::InvalidArgument("a statistics document names '" + std::string(key) +
                                           "' twice");
        }
        seen.push_back(key);
        const std::string_view value = eq == std::string_view::npos ? "" : field.substr(eq + 1);
        const auto number = [&](std::uint64_t& into) -> Status {
            const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), into);
            if (value.empty() || ec != std::errc() || ptr != value.data() + value.size()) {
                return Status::InvalidArgument("'" + std::string(key) +
                                               "' takes an unsigned integer");
            }
            return Status::OK();
        };
        if (key == "rows") {
            if (Status s = number(out.rows); !s.ok()) return s;
            rows_seen = true;
        } else if (key == "leaves") {
            if (Status s = number(out.leaves); !s.ok()) return s;
        } else if (key == "origin" || key == "version" || key == "made_at" || key == "relation") {
            // Where the object came from: carried by the document, not taken.
        } else {
            return Status::InvalidArgument("a statistics document has no field '" +
                                           std::string(key) + "'");
        }
    }
    if (!rows_seen) {
        bad_at = doc.size();
        return Status::InvalidArgument("a relation's statistics document needs rows=");
    }
    return out;
}

}  // namespace

std::string StatisticsDocument(std::string_view label, const stats::RelationStatistic* stat,
                               std::uint64_t observed_rows) {
    std::string doc(kStatisticsDocumentMagic);
    doc.append(" ").append(kStatisticsDocumentVersion).append(" RELATION");
    if (stat != nullptr) {
        doc.append(" rows=").append(std::to_string(stat->rows));
        doc.append(" leaves=").append(std::to_string(stat->leaves));
        doc.append(" origin=").append(stats::StatisticsOriginName(stat->origin));
        doc.append(" version=").append(std::to_string(stat->version));
        doc.append(" made_at=").append(std::to_string(stat->made_us));
    } else {
        doc.append(" rows=").append(std::to_string(observed_rows));
        doc.append(" origin=observed");
    }
    doc.append(" relation=").append(label);
    return doc;
}

void CommandDispatcher::EndOptInsNaming(catalog::Oid oid) {
    // **A dropped relation ends the Waystone opt-ins that name it** (DI-S3,
    // DI-Q13 (a)): its oid is never reissued, so the shapes can bind it no
    // more. After the drop has committed, never inside it - a drop that
    // rolls back keeps its opt-ins. A write that fails leaves the rows for
    // the next mount's renewal to end, which costs a directory page until
    // then and no answer (invariant 8).
    if (auto ended = catalog_.EndPatternsNaming(oid); !ended.ok() && log_ != nullptr &&
                                                      log_->enabled(LogLevel::kWarn)) {
        log_->Warn("waystone", "the opt-ins naming dropped relation " + std::to_string(oid) +
                                   " were not ended: " + ended.status().message());
    }
}

void CommandDispatcher::ForgetRelationStatistics(catalog::Oid oid) {
    if (plan_stats_ == nullptr) return;
    // A DDL's forget, not a statistics statement: it waits for neither the
    // store's latch nor an install (`rules.md` §3a; DL-Q19).
    plan_stats_->ForgetRelation(oid);
}

DispatchOutcome CommandDispatcher::HandleStatistics(std::string_view line, Session& session) {
    // `<VERB> STATISTICS ON <relation> [options]`, `DISCARD PENDING
    // STATISTICS ON <relation>`. Every refusal names its byte.
    const auto byte_at = [&](std::string_view at) {
        return at.data() == nullptr || at.empty() ? line.size()
                                                  : static_cast<std::size_t>(at.data() - line.data());
    };
    const auto refuse = [&](Status s, std::string_view at) {
        return Refused(s.WithMessage(s.message() + " (byte " + std::to_string(byte_at(at)) + ")"));
    };
    const auto [verb, after_verb] = SplitFirstToken(Trim(line));
    std::string spelled(verb);
    for (char& c : spelled) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    std::string_view rest = after_verb;
    if (spelled == "DISCARD") {
        const auto [pending, r] = SplitFirstToken(rest);
        if (!IEquals(pending, "PENDING")) {
            return refuse(Status::InvalidArgument("DISCARD takes PENDING STATISTICS ON <relation>"),
                          pending);
        }
        spelled = "DISCARD PENDING";
        rest = r;
    }
    const auto [statistics, after_statistics] = SplitFirstToken(rest);
    if (!IEquals(statistics, "STATISTICS")) {
        return refuse(Status::InvalidArgument(spelled + " takes STATISTICS ON <relation>"),
                      statistics);
    }
    if (plan_stats_ == nullptr) {
        return refuse(Status::NotImplemented("this dispatcher keeps no planner statistics"), verb);
    }
    if (session.in_explicit_txn()) {
        // CY-R8: the managed store is outside every transaction - a
        // `ROLLBACK` could not take an act back.
        return refuse(Status::NotImplemented(spelled +
                                             " STATISTICS inside a transaction is not "
                                             "implemented; run it in autocommit"),
                      verb);
    }
    const auto [on, after_on] = SplitFirstToken(after_statistics);
    if (!IEquals(on, "ON")) {
        return refuse(Status::InvalidArgument(spelled + " STATISTICS takes ON <relation>"), on);
    }
    std::string_view tail = Trim(after_on);
    while (!tail.empty() && tail.back() == ';') tail = Trim(tail.substr(0, tail.size() - 1));
    // The relation's name ends at a space or at a column list's `(`.
    std::size_t name_end = 0;
    while (name_end < tail.size() && tail[name_end] != ' ' && tail[name_end] != '\t' &&
           tail[name_end] != '(') {
        ++name_end;
    }
    const std::string_view written = tail.substr(0, name_end);
    std::string_view options = Trim(tail.substr(name_end));
    if (written.empty()) {
        return refuse(Status::InvalidArgument(spelled + " STATISTICS ON takes a relation"),
                      written);
    }
    // W13: column and column-group statistics (CY-S2, CY-S3) are not built.
    if (const std::string_view first = SplitFirstToken(options).first;
        !options.empty() && (options.front() == '(' || IEquals(first, "ALL") ||
                             IEquals(first, "GROUP") || IEquals(first, "SAMPLE"))) {
        return refuse(Status::NotImplemented(
                          "column and column-group statistics are not built (CY-S2 and CY-S3, "
                          "the operator's ruling of 2026-11-18); a relation's statistics "
                          "object is"),
                      options);
    }
    const std::size_t dot = written.find('.');
    const std::string_view qualifier =
        dot == std::string_view::npos ? std::string_view{} : written.substr(0, dot);
    const std::string_view name = dot == std::string_view::npos ? written : written.substr(dot + 1);
    if (name.empty() || !parser::IsIdentifier(name) ||
        (!qualifier.empty() && !parser::IsIdentifier(qualifier))) {
        return refuse(Status::InvalidArgument("'" + std::string(written) +
                                              "' is not a relation name"),
                      written);
    }
    auto oid = ResolveRelationName(session, qualifier, name);
    if (!oid.ok()) return refuse(oid.status(), written);
    if (oid.value() < catalog::kUserOidStart) {
        return refuse(Status::Unsupported("statistics are kept for user relations; '" +
                                          std::string(written) + "' is a catalog relation"),
                      written);
    }
    const std::string label(written);

    // ---- The options: each verb's words, each at most once ------------------
    bool pending = false;
    bool force = false;
    std::optional<std::uint64_t> to_version;
    std::optional<std::string> document;
    std::size_t document_at = 0;
    // Each document character's byte past `document_at`, the opening quote:
    // an escaped `''` is two bytes and one character.
    std::vector<std::size_t> document_bytes;
    const bool takes_force = spelled == "GATHER" || spelled == "IMPORT" ||
                             spelled == "RESTORE" || spelled == "PUBLISH" || spelled == "DELETE";
    const bool takes_pending = spelled == "GATHER" || spelled == "IMPORT";
    while (!options.empty()) {
        const auto [word, after_word] = SplitFirstToken(options);
        if (IEquals(word, "PENDING") && takes_pending && !pending) {
            pending = true;
        } else if (IEquals(word, "FORCE") && takes_force && !force) {
            force = true;
        } else if (IEquals(word, "TO") && spelled == "RESTORE" && !to_version.has_value()) {
            const auto [version_word, r] = SplitFirstToken(after_word);
            const auto [n, r2] = SplitFirstToken(r);
            std::uint64_t v = 0;
            const auto [ptr, ec] = std::from_chars(n.data(), n.data() + n.size(), v);
            if (!IEquals(version_word, "VERSION") || n.empty() || ec != std::errc() ||
                ptr != n.data() + n.size()) {
                return refuse(Status::InvalidArgument("RESTORE STATISTICS takes TO VERSION <n>"),
                              version_word);
            }
            to_version = v;
            options = Trim(r2);
            continue;
        } else if (IEquals(word, "FROM") && spelled == "IMPORT" && !document.has_value()) {
            std::string_view q = Trim(after_word);
            if (q.empty() || q.front() != '\'') {
                return refuse(Status::InvalidArgument(
                                  "IMPORT STATISTICS takes FROM '<document>', a quoted string"),
                              q);
            }
            document_at = byte_at(q);
            document_bytes.clear();
            std::string text;
            std::size_t i = 1;
            bool closed = false;
            for (; i < q.size(); ++i) {
                if (q[i] == '\'') {
                    if (i + 1 < q.size() && q[i + 1] == '\'') {
                        text.push_back('\'');
                        document_bytes.push_back(i);
                        ++i;
                        continue;
                    }
                    closed = true;
                    break;
                }
                text.push_back(q[i]);
                document_bytes.push_back(i);
            }
            document_bytes.push_back(i);  // the document's end, its closing quote
            if (!closed) {
                return refuse(Status::InvalidArgument("the document's quote is not closed"), q);
            }
            document = std::move(text);
            options = Trim(q.substr(i + 1));
            continue;
        } else {
            return refuse(Status::InvalidArgument("'" + std::string(word) + "' is not an option of " +
                                                  spelled + " STATISTICS here"),
                          word);
        }
        options = Trim(after_word);
    }
    if (spelled == "RESTORE" && !to_version.has_value()) {
        return refuse(Status::InvalidArgument("RESTORE STATISTICS takes TO VERSION <n>"), tail.substr(tail.size()));
    }
    if (spelled == "IMPORT" && !document.has_value()) {
        return refuse(Status::InvalidArgument("IMPORT STATISTICS takes FROM '<document>'"),
                      tail.substr(tail.size()));
    }

    stats::ManagedStatistics& managed = plan_stats_->managed();
    const auto version_reply = [&](std::string_view tag, const stats::RelationStatistic& stat,
                                   std::string_view state) -> DispatchOutcome {
        if (state == "published") plan_stats_->RepublishManaged();
        if (logging(LogLevel::kInfo)) {
            log_->Info("statistics", std::string(tag) + " " + label + " version " +
                                         std::to_string(stat.version));
        }
        return {std::string(tag) + " relation=" + label + " version=" +
                    std::to_string(stat.version) + " rows=" + std::to_string(stat.rows) +
                    " leaves=" + std::to_string(stat.leaves) + " state=" + std::string(state),
                false};
    };
    const auto answered = [&](const Status& s, std::string reply) -> DispatchOutcome {
        if (!s.ok()) return refuse(s, written);
        return {std::move(reply), false};
    };

    if (spelled == "GATHER") {
        // Asked here too, so a locked relation is not walked for nothing; the
        // tail's store asks again.
        if (!pending) {
            if (Status s = managed.CheckPublishable(oid.value(), force); !s.ok()) {
                return refuse(s, written);
            }
        }
        // Every user relation is a clustered tree since BZ; a catalog chain
        // was refused above.
        auto run = std::make_shared<GatherRun>(*this, session, oid.value(), label, pending, force);
        return run->Start();
    }
    if (spelled == "LOCK") {
        return answered(managed.Lock(oid.value()), "LOCKED STATISTICS relation=" + label);
    }
    if (spelled == "UNLOCK") {
        return answered(managed.Unlock(oid.value()), "UNLOCKED STATISTICS relation=" + label);
    }
    if (spelled == "DISCARD PENDING") {
        return answered(managed.DiscardPending(oid.value()),
                        "DISCARDED PENDING STATISTICS relation=" + label);
    }
    if (spelled == "DELETE") {
        const Status s = managed.Delete(oid.value(), force);
        if (s.ok()) plan_stats_->RepublishManaged();
        return answered(s, "DELETED STATISTICS relation=" + label);
    }
    if (spelled == "PUBLISH") {
        auto published = managed.PublishPending(oid.value(), force);
        if (!published.ok()) return refuse(published.status(), written);
        return version_reply("PUBLISHED STATISTICS", published.value(), "published");
    }
    if (spelled == "RESTORE") {
        auto restored = managed.Restore(oid.value(), *to_version, force);
        if (!restored.ok()) return refuse(restored.status(), written);
        return version_reply("RESTORED STATISTICS", restored.value(), "published");
    }
    if (spelled == "IMPORT") {
        std::size_t bad_at = 0;
        auto parsed = ParseStatisticsDocument(*document, bad_at);
        if (!parsed.ok()) {
            return Refused(parsed.status().WithMessage(parsed.status().message() +
                                                       " (byte " +
                                                       std::to_string(document_at +
                                                                      document_bytes[bad_at]) +
                                                       ")"));
        }
        stats::RelationStatistic stat;
        stat.origin = stats::StatisticsOrigin::kImported;
        stat.rows = parsed.value().rows;
        stat.leaves = parsed.value().leaves;
        stat.made_us = exec::StatementContextNow().now_us;
        auto stored = managed.Store(oid.value(), stat, pending, force);
        if (!stored.ok()) return refuse(stored.status(), written);
        return version_reply("IMPORTED STATISTICS", stored.value(),
                             pending ? "pending" : "published");
    }
    // EXPORT: one `SELECT` over `sys.statistics` (SV1), the rows the planner
    // reads for the relation - each carrying its document.
    parser::SelectStmt stmt;
    stmt.from.schema = std::string(exec::kCatalogSchema);
    stmt.from.table_name = "statistics";
    stmt.from.byte_offset = static_cast<std::uint32_t>(byte_at(written));
    parser::ColumnName column;
    column.name = "document";
    column.byte_offset = stmt.from.byte_offset;
    stmt.projection.push_back(std::move(column));
    const auto where_int = [&](std::string_view col, std::uint64_t v) {
        parser::Condition cond;
        cond.kind = parser::PredicateKind::kCompareValue;
        cond.op = parser::CompareOp::kEq;
        cond.rhs_kind = parser::RhsKind::kLiteral;
        cond.col.name = std::string(col);
        cond.col.byte_offset = stmt.from.byte_offset;
        cond.val.byte_offset = stmt.from.byte_offset;
        cond.val.type = parser::ValueType::kInt;
        cond.val.int_val = static_cast<std::int64_t>(v);
        stmt.where.push_back(std::move(cond));
    };
    where_int("relation_oid", oid.value());
    where_int("used", 1);
    return HandleCatalogView(stmt, session);
}

sched::Coro CommandDispatcher::CompleteBuild(std::string_view line, DispatchOutcome* out) {
    // Owned by this frame for the build's life, as `CompleteSelect` owns
    // its walk's run.
    const std::shared_ptr<BuildRun> run = std::move(out->build_run);
    co_await run->Execute(out);
    LogStatement(line, *out, run->started_ns);
    co_return Status::OK();
}

DispatchOutcome CommandDispatcher::HandleIndex(std::string_view line,
                                               Session& session) {
    // Parsed before the DDL scope exists: a statement that does not parse
    // costs no transaction id (PW4's philosophy - refuse before resources),
    // and the parse is pure.
    parser::Parser parser(line);
    auto parsed = parser.Parse();
    if (!parsed.ok()) {
        return Refused(parsed.status());
    }
    if (!std::holds_alternative<parser::IndexStmt>(parsed.value())) {
        return {"ERR expected a CREATE INDEX or DROP INDEX statement", false};
    }
    const parser::IndexStmt stmt = std::get<parser::IndexStmt>(std::move(parsed.value()));
    // A new index's name must fit the catalog's field (the audit's G28;
    // `Catalog::CheckIndexDef` refuses it too, this is the byte). A `DROP`
    // or a `REINDEX` of such a spelling names no stored index and answers
    // that it found none, which is true.
    if (!stmt.drop && !stmt.reindex) {
        if (Status s = NameFitsAt("index", stmt.index_name, stmt.byte_offset); !s.ok()) {
            return Refused(s);
        }
    }
    // BY-Q4 (a): autocommit only. Refused before a scope opens, so an
    // explicit transaction is not poisoned by asking - `PURGE`'s shape.
    if (stmt.reindex && session.in_explicit_txn()) {
        const Status s = Status::NotImplemented(
            "REINDEX inside a transaction is not implemented; run it in autocommit (byte 0)");
        return Refused(s);
    }

    // **CI: an online build** (`instructions/v3.2.0/workorder-ci-online-index-build.md`)
    // for a plain `CREATE INDEX` in autocommit, where a drain can park: it
    // holds the relation `IS`, announces its row flagged building before the
    // walk, and lets writers run. A unique index (CI-Q6 (a)), `REINDEX`
    // (CI-Q9 (a)), a create inside `BEGIN` (CI-Q1 (b)) and a dispatcher
    // that cannot park, has no lock table, or has no clock - the drain's
    // fault net reads it, and `NowNs()` answers 0 without one - keep the `X`
    // build.
    const bool online = !stmt.drop && !stmt.reindex && !stmt.unique &&
                        !session.in_explicit_txn() && locks_ != nullptr && txn_ != nullptr &&
                        clock_ != nullptr && may_park_;

    // Outside the scope, so the progress it registers is withdrawn after
    // the decide (`IndexBuildRun::progress`).
    const auto run = std::make_shared<IndexBuildRun>(*this, session);
    return InDdlStatement(session, [&](WriteScope& scope) -> DispatchOutcome {
        // ---- AT-S5e: the relation `X`, for every statement but CI's ------
        //
        // An online `CREATE INDEX` takes `IS` instead, and closes the same
        // window by its drain (CI-R2): writers granted `IX` before its
        // announce are waited out, and every later one maintains the index.
        //
        // **Taken before the first catalog write, on whichever core the
        // session is**, as `DROP TABLE` has taken it since AO-S6e-b. A
        // writer of the relation holds its `IX` from before it decides
        // anything from the relation's indexes (`InsertParsed`,
        // `DeclaredWriteBorrow`) until its transaction decides, so the grant
        // is the moment no writer is mid-statement, and every writer that
        // arrives afterwards parks on the table's slot until this decides -
        // then re-runs, asks the schema word at its task boundary, and
        // resolves the index list this statement left. Without the hold, a row
        // written on another core during a `CREATE INDEX` backfill would be
        // missing from the finished index.
        //
        // A name that does not resolve takes no borrow: a create is refused
        // below, a drop falls through to the refusal `exec::DropIndex` owns,
        // with its byte position. An index name is a resolution route like a
        // relation's: an index another transaction's open `CREATE INDEX`
        // wrote is not found, so no drop delete-marks a row nobody decided.
        std::optional<catalog::Oid> relation;
        Status miss;  // why a create's relation did not resolve
        if (stmt.drop || stmt.reindex) {
            // A read of `sys.indexes` that failed is refused as itself, here
            // as in `exec`'s second lookup: read as "no such index" it would
            // take no borrow and answer that the index does not exist (the
            // audit's G35).
            auto named = ResolveNames(
                session,
                [&](const txn::ReadView* v) -> StatusOr<std::optional<catalog::Oid>> {
                    auto ix = catalog_.LookupIndexByName(stmt.index_name, v);
                    if (!ix.ok()) return ix.status();
                    if (!ix.value().has_value()) return std::optional<catalog::Oid>();
                    return std::optional<catalog::Oid>(ix.value()->table_oid);
                });
            if (!named.ok()) {
                return Refused(named.status());
            }
            relation = named.value();
        } else {
            auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
                return catalog_.ResolveRelation(stmt.schema, stmt.table_name,
                                                session.default_namespace(),
                                                stmt.table_byte_offset, v);
            });
            if (oid.ok()) {
                relation = oid.value();
            } else {
                miss = oid.status();
            }
        }
        if (relation.has_value()) {
            if (locks_ != nullptr && scope.txn != nullptr) {
                run->progress.emplace(&locks_->progress(), scope.txn->id());
            }
            if (std::optional<Status> held = BorrowRelationForDdl(
                    scope.txn, *relation, /*poisons=*/true,
                    online ? txn::LockMode::kIntentionShared : txn::LockMode::kExclusive);
                held.has_value()) {
                return Refused(*held);
            }
            // The memo made current under the borrow, as `RENAME` makes it:
            // the boundary settled it before the grant, and a column change
            // another core committed in between would be missing from what
            // `PrepareIndexDef` checks (CI §3.5 A10).
            catalog_.Revalidate();
        }
        txn::HolderProgress::Scope* const build_progress =
            run->progress.has_value() ? &*run->progress : nullptr;

        // The name asked again under the `X`, at latest state with this
        // DDL's own id: another transaction's open create is still not found,
        // this transaction's own is, and a drop that committed during the
        // wait reads as gone. The statement's view would be older than the
        // wait and answer "being dropped" about a drop already committed.
        const auto latest_name_view = [&](const DdlScope& ddl) -> std::optional<txn::ReadView> {
            if (txn_ == nullptr) return std::nullopt;
            return txn_->MintCheckView(ddl.txn != nullptr ? ddl.trx_id : txn::kNoTrxId);
        };

        if (stmt.reindex) {
            // **A drop and a create in one transaction, under the `X` above**
            // (BY-R6): the old row delete-marked, the new one written under
            // the same name (BY-R8), and both trees settled at the decide -
            // the old one queued at commit, the new one at any other ending
            // (BY-R2). Only an index on the relation held above is rebuilt
            // (`exec::DropIndex`'s contract).
            DdlScope ddl = DdlScopeFor(scope);
            catalog::CatalogRowChange change;
            const std::optional<txn::ReadView> name_view = latest_name_view(ddl);
            auto build = exec::IndexBuild::ForReindex(
                catalog_, page_store_, stmt, relation,
                name_view.has_value() ? &*name_view : nullptr, ddl.trx_id,
                ddl.txn != nullptr ? &change : nullptr, txn_, build_progress);
            NoteIndexRowDropped(ddl, change);
            if (!build.ok()) return Refused(build.status());
            return run->Start(scope, std::move(ddl), *relation, std::move(build.value()));
        }

        if (stmt.drop) {
            // **Isolated on every core since AT-S5e.** DT5 shipped this as
            // atomic *and isolated* on the strength of `SHOW INDEXES`
            // filtering, which was wrong - index maintenance reads the list
            // with a null view, so another session's INSERT wrote no entry
            // for an index whose drop had not committed - and DT9 closed it
            // at the read: an unfiltered catalog read counts a delete-mark
            // only once its deleter is no longer in flight (`catalog.cpp`'s
            // `ScanAll`). A writer on any core
            // resolves the index while the drop is open since AX-S2; the
            // relation `X` above keeps it from writing until the drop
            // decides, and the decide moving the schema word before it
            // releases (`Transaction::NoteWroteCatalog`) makes it re-resolve
            // against whichever way the drop went.
            DdlScope ddl = DdlScopeFor(scope);
            catalog::CatalogRowChange change;
            const std::optional<txn::ReadView> name_view = latest_name_view(ddl);
            // Only an index on the relation held above (`exec::DropIndex`'s
            // contract): a name that took no hold, or that another
            // transaction moved since, writes nothing.
            // CX-Q4 (a): an enabled administrator's plan that pins this
            // index is a declaration on it. Asked under the relation `X`,
            // which a plan DDL's `IS` on the relation waits out.
            if (relation.has_value()) {
                if (const auto plan =
                        admin_plans_->EnabledPinningIndex(*relation, stmt.index_name);
                    plan.has_value()) {
                    return DispatchOutcome{"ERR plan '" + *plan +
                                               "' pins this index; DROP PLAN or ALTER PLAN " +
                                               *plan + " DISABLE first (byte " +
                                               std::to_string(stmt.byte_offset) + ")",
                                           false};
                }
            }
            auto index_oid = exec::DropIndex(catalog_, stmt, relation,
                                             name_view.has_value() ? &*name_view : nullptr,
                                             ddl.trx_id, ddl.txn != nullptr ? &change : nullptr);
            NoteIndexRowDropped(ddl, change);
            if (!index_oid.ok()) {
                return Refused(index_oid.status());
            }
            NoteOwedIndex(scope, *relation, index_oid.value(), /*created=*/false);
            std::ostringstream os;
            os << "DROPPED INDEX name=" << stmt.index_name << " index_oid=" << index_oid.value();
            if (logging(LogLevel::kInfo)) {
                log_->Info("ddl", "dropped index '" + stmt.index_name + "'");
            }
            return {os.str(), false};
        }

        // **Refused here, not by `PrepareIndexDef`'s own lookup**: an index
        // is built only over the relation borrowed above. A later lookup
        // could find one created since, which holds no borrow of this
        // statement's.
        if (!relation.has_value()) return Refused(miss);
        DdlScope create_ddl = DdlScopeFor(scope);
        // Resolved under the session's view (spec §5's rule: an index is a
        // schema object and CREATE INDEX is a resolution route). An index
        // must not be built against a relation the caller cannot see. The
        // view is taken after the scope opened, which counted this DDL, so
        // it is a minted one wherever a manager runs.
        const std::optional<txn::ReadView> build_view = ViewFor(session);
        auto build = exec::IndexBuild::ForCreate(
            catalog_, page_store_, stmt, session.default_namespace(),
            build_view.has_value() ? &*build_view : nullptr, create_ddl.trx_id, txn_,
            build_progress, *relation, online, wal_);
        if (!build.ok()) return Refused(build.status());
        if (online) {
            // **H3, in the head**, under the undo hook `DdlScopeFor`
            // installed, so a rollback retires the row: the slot, the row
            // flagged building, the word moved. The row and the owed tree are
            // noted here and only here, so every ending after this queues the
            // tree exactly once (CI-R4).
            catalog::CatalogRowRef row;
            bool owed = false;
            const Status announced = build.value()->Announce(
                create_ddl.txn != nullptr ? &row : nullptr, &owed);
            NoteRowWritten(create_ddl, row);
            if (owed) {
                NoteOwedIndex(scope, *relation, build.value()->index_oid(), /*created=*/true);
            }
            if (!announced.ok()) return Refused(announced);
        }
        return run->Start(scope, std::move(create_ddl), *relation, std::move(build.value()));
    }, online ? std::optional<txn::IsolationLevel>(txn::IsolationLevel::kReadCommitted)
              : std::nullopt);
}

DispatchOutcome CommandDispatcher::HandleCabin(std::string_view line, Session& session) {
    auto parsed = parser::Parse(line);
    if (!parsed.ok()) {
        return Refused(parsed.status());
    }
    if (!std::holds_alternative<parser::CabinStmt>(parsed.value())) {
        return {"ERR expected a CREATE CABIN or DROP CABIN statement", false};
    }
    const auto& stmt = std::get<parser::CabinStmt>(parsed.value());
    if (stmt.shape == catalog::kCabinShapeColumn) return RunCabinDdl(stmt, session.default_namespace());

    // ---- AQ-S1: an expression or predicate Cabin takes the relation `X` --
    //
    // `CREATE INDEX`'s hold (AT-S5e), for two reasons of its own. `DROP
    // COLUMN` decides under the `X` whether a Cabin's key reads the column,
    // and a create compiled against the column on another core must not land
    // its text after that answer - the text would name a dropped column and
    // fail every fill of the relation. And a writer holds its `IX` from before
    // it reads the relation's Cabins until it decides, so a Cabin appears
    // only between writers, never under one that compiled without it.
    return InDdlStatement(session, [&](WriteScope& scope) -> DispatchOutcome {
        const std::optional<catalog::Oid> relation =
            ResolveNames(session, [&](const txn::ReadView* v) {
                auto oid = catalog_.ResolveRelation(stmt.schema, stmt.table_name,
                                                    session.default_namespace(), 0, v);
                return oid.ok() ? std::optional<catalog::Oid>(oid.value()) : std::nullopt;
            });
        if (relation.has_value()) {
            if (std::optional<Status> held = BorrowRelationForDdl(scope.txn, *relation);
                held.has_value()) {
                return Refused(*held);
            }
        }
        return RunCabinDdl(stmt, session.default_namespace());
    });
}

DispatchOutcome CommandDispatcher::RunCabinDdl(const parser::CabinStmt& stmt,
                                             catalog::Oid default_namespace) {
    // One handler for both, because the two statements share a parse and a
    // reply shape and differ only in which catalog call they reach - the same
    // reason CabinStmt is one struct (ast.hpp).
    if (stmt.drop) {
        // CX-Q4 (a), CX-S3b: an enabled administrator's plan that names
        // this Cabin - `ACCESS ... CABIN (<column>)` - is a declaration on
        // it, as a named index pin is on its index. A column Cabin's drop
        // holds no relation lock, so a plan made while it runs is not seen
        // here: that plan's pin goes unmet and its variant is declined
        // (CX-Q4 (b)), which changes no result.
        if (stmt.shape == catalog::kCabinShapeColumn && admin_plans_->any()) {
            const auto relation = catalog_.ResolveRelation(stmt.schema, stmt.table_name,
                                                           default_namespace, 0, nullptr);
            if (relation.ok()) {
                if (const auto plan =
                        admin_plans_->EnabledPinningCabin(relation.value(), stmt.column_name);
                    plan.has_value()) {
                    return DispatchOutcome{"ERR plan '" + *plan +
                                               "' names this cabin; DROP PLAN or ALTER PLAN " +
                                               *plan + " DISABLE first (byte " +
                                               std::to_string(stmt.column_byte_offset) + ")",
                                           false};
                }
            }
        }
        auto cabin_id =
            exec::DropCabin(catalog_, page_store_, wal_, stmt, default_namespace);
        if (!cabin_id.ok()) {
            return Refused(cabin_id.status());
        }
        // The runtime half. The catalog cannot see the observed sets, and
        // they are unreachable the moment its row is gone - the compiler
        // stops emitting cabin probes for the column - so this frees memory
        // rather than protecting an answer.
        if (cabins_ != nullptr) cabins_->Forget(cabin_id.value());
        // Transactionless like the pattern and assertion routes: the
        // sys.cabins row is logged but no commit record follows it.
        if (Status s = AwaitDdlDurability(); !s.ok()) return Refused(s);
        std::ostringstream os;
        os << "DROPPED CABIN on=" << stmt.table_name;
        if (stmt.shape == catalog::kCabinShapeColumn) os << '.' << stmt.column_name;
        os << " cabin_id=" << cabin_id.value();
        if (logging(LogLevel::kInfo)) {
            log_->Info("ddl", "dropped cabin " + std::to_string(cabin_id.value()) + " on " +
                                  stmt.table_name);
        }
        return {os.str(), false};
    }

    // Committed now, not the session's view: the row is written with no
    // transaction and outlives a rollback, so even the session's own
    // uncommitted relation is one it must not name.
    std::optional<txn::ReadView> committed;
    if (txn_ != nullptr) committed = txn_->MintCheckView(txn::kNoTrxId);
    auto result = exec::CreateCabin(catalog_, page_store_, wal_, stmt, default_namespace,
                                    committed.has_value() ? &*committed : nullptr, access_stats_);
    if (!result.ok()) {
        return Refused(result.status());
    }
    if (Status s = AwaitDdlDurability(); !s.ok()) return Refused(s);

    std::ostringstream os;
    // `observed=0` is printed rather than left out, because it is the thing
    // most likely to be misunderstood: creating a Cabin observes nothing and
    // accelerates nothing until traffic fills it (spec §4's miss path).
    if (stmt.shape == catalog::kCabinShapeColumn) {
        os << "CREATED CABIN on=" << stmt.table_name << '.' << result.value().key
           << " cabin_id=" << result.value().cabin_id << " column=" << result.value().col_pos
           << " observed=0";
    } else {
        // The key as the engine canonicalised it, so an operator sees what
        // a statement must spell to be served (AQ-R5, R6).
        os << "CREATED CABIN on=" << stmt.table_name << " (" << result.value().key << ")"
           << " cabin_id=" << result.value().cabin_id << " observed=0";
    }
    for (const std::string& warning : result.value().warnings) {
        os << "\\n" << "WARN " << warning;
    }
    if (logging(LogLevel::kInfo)) {
        log_->Info("ddl", "created cabin on " + stmt.table_name + " (" + result.value().key + ")");
    }
    return {os.str(), false};
}

DispatchOutcome CommandDispatcher::HandleAlter(std::string_view line,
                                               Session& session) {
    auto parsed = parser::Parse(line);
    if (!parsed.ok()) {
        return Refused(parsed.status());
    }
    if (!std::holds_alternative<parser::AlterStmt>(parsed.value())) {
        return {"ERR expected an ALTER TABLE statement", false};
    }
    const auto& stmt = std::get<parser::AlterStmt>(parsed.value());
    if (stmt.action == parser::AlterAction::kDropColumn) return HandleDropColumn(stmt, session);
    if (stmt.action == parser::AlterAction::kAddColumn) return HandleAddColumn(stmt, session);
    const bool rename_column = stmt.action == parser::AlterAction::kRenameColumn;

    auto oid = ResolveAlterTarget(stmt, session);
    if (!oid.ok()) return Refused(oid.status());

    // ---- AL4a: the relation `X`, for both renames -------------------------
    //
    // **Held by a transaction of the statement's own** (`DdlBuildLock`,
    // `CREATE ASSERTION`'s shape): a rename is transactionless (AL6), so its
    // holder writes nothing and is rolled back when the statement ends. The
    // grant is a moment no writer, positioned reader or declaration build of
    // the relation is mid-statement: before it, a `CREATE ASSERTION` building
    // on this relation - which has no `sys.assertions` row for AL4 to read
    // until it publishes - could store a canon naming a column renamed under
    // it, and a chain of renames could make that canon name another column
    // at the next mount (the operator's ruling of 2026-10-21). The rename
    // acts on the oid it locked; a relation dropped while it waited refuses
    // as a missing one does. **A session whose own transaction holds the
    // relation's `X` already has the fence** - an open DDL of its own that
    // took it (`ADD`/`DROP COLUMN`, `CREATE`/`DROP INDEX`) - and takes no
    // second holder; one that holds a weaker mode cannot wait for itself and
    // is refused.
    DdlBuildLock rename_lock;
    const txn::Transaction* own = session.transaction();
    const bool own_x = own != nullptr && own->borrows().HoldsAt(txn::LockKey::Relation(oid.value()),
                                                                txn::LockMode::kExclusive);
    if (std::optional<Status> refused =
            own_x ? std::nullopt
                  : TakeDdlBuildLock(session, oid.value(), stmt.table_name,
                                     rename_column ? "RENAME COLUMN" : "RENAME TO", rename_lock);
        refused.has_value()) {
        return Refused(*refused);
    }
    // The memo made current under the `X`, as `HandleTransition` makes it
    // (the BV S2 review's B2): the boundary settled it before the grant, and
    // a declaration published on another core in between would be missing
    // from what AL4 and the column check below read.
    catalog_.Revalidate();
    // **The name asked again under the `X`**, `CREATE ASSERTION`'s re-check:
    // a rename or a drop-and-recreate that another core finished between
    // this statement's resolution and its grant leaves the name on another
    // oid, or on none, and the grant is on the old one.
    if (rename_lock.txn != nullptr) {
        auto settled = ResolveAlterTarget(stmt, session);
        if (!settled.ok()) return Refused(settled.status());
        if (settled.value() != oid.value()) {
            const Status moved = Status::TxnConflict("relation '" + stmt.table_name +
                                                     "' changed while the rename waited for it "
                                                     "- retry");
            return Refused(moved);
        }
    }

    // AL4: assertions RESTRICT both forms. The stored canon is the
    // declaration's verbatim text (AS10), and the recovery-side registry
    // rebuild will re-parse it - a rename would leave an *enforcing*
    // constraint whose canon names a vanished table or column. Unlike a
    // pattern, an assertion is not allowed to die quietly. This is
    // AssertionsOnRelation()'s first live call site.
    auto restricting = exec::AssertionsOnRelation(catalog_, page_store_, oid.value());
    if (!restricting.ok()) {
        return Refused(restricting.status());
    }
    if (!restricting.value().empty()) {
        return {"ERR assertion '" + restricting.value().front().name +
                    "' stores its declaration against this relation's current names; DROP "
                    "ASSERTION, rename, then re-declare it",
                false};
    }
    // DP-Q16, AL4's argument for a view: its text names the relation and
    // the columns it reads by their current names. A renamed column is
    // refused when a view names the old name or the new one.
    {
        std::optional<std::uint16_t> column;
        if (rename_column) {
            auto access = catalog_.InitTableAccess(oid.value());
            if (!access.ok()) return Refused(access.status());
            auto old = access.value()->schema.FindColumn(stmt.old_column,
                                                         stmt.old_column_byte_offset);
            if (!old.ok()) return Refused(old.status());
            if (old.value() != nullptr) column = static_cast<std::uint16_t>(old.value()->pos);
        }
        auto viewed = ViewDependant(oid.value(), column,
                                    rename_column ? std::string_view(stmt.new_name) : "");
        if (!viewed.ok()) return Refused(viewed.status());
        if (viewed.value().has_value()) {
            return Refused(Status::InvalidArgument(
                std::string(rename_column ? "the column" : "the relation") +
                " cannot be renamed: " + *viewed.value()));
        }
    }

    const Status renamed =
        rename_column
            ? [&] {
                  // A collision or an unstorable name is the new name's
                  // fault, so it carries that name's byte; a missing old
                  // column carries the old name's, and so does an old name
                  // matching two live columns ignoring case - resolved here
                  // first (`Schema::FindColumn`), the catalog door asking
                  // again under its hold. The door's own ambiguity refusal
                  // would take the new name's byte below; it is unreachable,
                  // since no twin can be created after this check.
                  auto access = catalog_.InitTableAccess(oid.value());
                  if (!access.ok()) return access.status();
                  if (auto old = access.value()->schema.FindColumn(
                          stmt.old_column, stmt.old_column_byte_offset);
                      !old.ok()) {
                      return old.status();
                  }
                  const Status r =
                      catalog_.RenameColumn(oid.value(), stmt.old_column, stmt.new_name);
                  const auto at = [&](std::uint32_t byte) {
                      return r.WithMessage(r.message() + " (byte " + std::to_string(byte) + ")");
                  };
                  switch (r.code()) {
                      case StatusCode::kAlreadyExists:
                      case StatusCode::kInvalidArgument:
                          return at(stmt.new_name_byte_offset);
                      case StatusCode::kNotFound:
                          return at(stmt.old_column_byte_offset);
                      default:
                          return r;
                  }
              }()
            : [&] {
                  // **The new name's faults carry its byte** (DS-S4), as
                  // the column arm's do. The fit is asked here, not mapped
                  // from the catalog's `InvalidArgument`, which is also the
                  // system relation's refusal - the old name's.
                  if (Status fits = NameFitsAt("table", stmt.new_name, stmt.new_name_byte_offset);
                      !fits.ok()) {
                      return fits;
                  }
                  const Status r = catalog_.RenameTable(
                      oid.value(), stmt.new_name,
                      session.in_explicit_txn() && session.transaction() != nullptr
                          ? session.transaction()->id()
                          : txn::kNoTrxId);
                  switch (r.code()) {
                      // `CheckNameFree`'s three, and the door's only
                      // sources of them: the name is taken, another
                      // transaction's open drop holds it, or this one's does.
                      case StatusCode::kAlreadyExists:
                      case StatusCode::kTxnConflict:
                      case StatusCode::kUnsupported:
                          return r.WithMessage(r.message() + " (byte " +
                                               std::to_string(stmt.new_name_byte_offset) + ")");
                      default:
                          return r;
                  }
              }();
    if (!renamed.ok()) {
        return Refused(renamed);
    }
    // Transactionless like the pattern and assertion routes: the renamed
    // catalog rows are logged but no commit record follows them.
    if (Status s = AwaitDdlDurability(); !s.ok()) return Refused(s);

    std::ostringstream os;
    if (rename_column) {
        os << "RENAMED COLUMN " << stmt.table_name << '.' << stmt.old_column << " TO "
           << stmt.new_name;
    } else {
        os << "RENAMED TABLE " << stmt.table_name << " TO " << stmt.new_name;
    }
    if (logging(LogLevel::kInfo)) {
        log_->Info("ddl", "renamed " + stmt.table_name +
                              (rename_column ? "." + stmt.old_column : std::string()) +
                              " to " + stmt.new_name);
    }
    return {os.str(), false};
}

StatusOr<std::optional<std::string>> CommandDispatcher::DropColumnRestriction(
    catalog::Oid oid, std::uint16_t pos) {
    // BW-R8: every object that names the column by its position. A dropped
    // column keeps its position, so any of these would go on reading bytes
    // no statement can see or write - an index entry, a reference, a state
    // check, an observed set - and each is refused rather than dropped with
    // it (AL4's argument: a constraint is not allowed to die quietly).
    auto named = PositionDependant(oid, pos);
    if (!named.ok() || named.value().has_value()) return named;
    // A view naming it (DP-Q16): its text would name a column that is gone.
    auto viewed = ViewDependant(oid, pos, "");
    if (!viewed.ok() || viewed.value().has_value()) return viewed;
    // AL4's predicate, by relation: an assertion's canon is its source
    // text, and a coarser refusal is never wrong.
    auto assertions = exec::AssertionsOnRelation(catalog_, page_store_, oid);
    if (!assertions.ok()) return assertions.status();
    if (!assertions.value().empty()) {
        return std::optional<std::string>("assertion '" + assertions.value().front().name +
                                          "' is declared on this relation; DROP ASSERTION "
                                          "first");
    }
    return std::optional<std::string>();
}

StatusOr<std::vector<std::uint64_t>> CommandDispatcher::SweepColumnCabins(
    catalog::Oid oid, std::span<const std::uint16_t> positions) {
    auto cabins = catalog_.ListCabins();
    if (!cabins.ok()) return cabins.status();
    std::vector<std::uint64_t> swept;
    for (const catalog::SysCabinRow& cabin : cabins.value()) {
        if (cabin.rel_oid != oid || cabin.shape != catalog::kCabinShapeColumn ||
            std::find(positions.begin(), positions.end(), cabin.column_no) == positions.end()) {
            continue;
        }
        if (Status s = catalog_.DropCabin(cabin.cabin_id); !s.ok()) return s;
        if (cabins_ != nullptr) cabins_->Forget(cabin.cabin_id);
        swept.push_back(cabin.cabin_id);
    }
    // Transactionless, as DROP CABIN is, so durable on its own: the caller's
    // transaction may roll back or never write a commit record.
    if (!swept.empty()) {
        if (Status s = AwaitDdlDurability(); !s.ok()) return s;
    }
    return swept;
}

StatusOr<std::optional<std::string>> CommandDispatcher::PositionDependant(catalog::Oid oid,
                                                                          std::uint16_t pos) {
    auto indexes = catalog_.ListIndexes();
    if (!indexes.ok()) return indexes.status();
    for (const catalog::SysIndexRow& ix : indexes.value()) {
        if (ix.table_oid != oid) continue;
        const auto names = [&](auto first, std::uint8_t n) {
            return std::find(first, first + n, pos) != first + n;
        };
        if (names(ix.key_cols.begin(), ix.nkeys) || names(ix.covered_cols.begin(), ix.ncovered)) {
            return std::optional<std::string>("index '" +
                                              std::string(catalog::NameView(ix.name)) +
                                              "' keys or covers it; DROP INDEX first");
        }
    }
    auto fkeys = catalog_.ListForeignKeys();
    if (!fkeys.ok()) return fkeys.status();
    for (const catalog::SysFkeyRow& fk : fkeys.value()) {
        // The parent end of a reference is always its tuple key, which no drop
        // reaches (invariant 11), so only the child end names a column.
        if (fk.child_rel_oid == oid && fk.child_column_no == pos) {
            return std::optional<std::string>("it references '" +
                                              RelationNameOf(fk.parent_rel_oid) +
                                              "' (a foreign key, declared at CREATE TABLE)");
        }
    }
    auto transitions = exec::TransitionsOnRelation(catalog_, page_store_, oid);
    if (!transitions.ok()) return transitions.status();
    for (const exec::TransitionDef& t : transitions.value()) {
        if (t.column_no == pos) {
            return std::optional<std::string>("transition '" + t.name +
                                              "' governs it; DROP TRANSITION first");
        }
    }
    auto cabins = catalog_.ListCabins();
    if (!cabins.ok()) return cabins.status();
    for (const catalog::SysCabinRow& cabin : cabins.value()) {
        if (cabin.rel_oid == oid && cabin.shape == catalog::kCabinShapeColumn &&
            cabin.column_no == pos) {
            return std::optional<std::string>("a Cabin is on it; DROP CABIN first");
        }
    }
    // An expression or predicate Cabin reads it by position too (AQ-S1).
    auto access = catalog_.InitTableAccess(oid);
    if (!access.ok()) return access.status();
    auto read = exec::AnyCabinKeyReads(catalog_, page_store_, *access.value(), pos);
    if (!read.ok()) return read.status();
    if (read.value()) {
        return std::optional<std::string>("a Cabin's key reads it; DROP CABIN first");
    }
    return std::optional<std::string>();
}

StatusOr<catalog::Oid> CommandDispatcher::ResolveAlterTarget(const parser::AlterStmt& stmt,
                                                            Session& session) {
    // You cannot alter a relation you cannot see (DT3c).
    auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
        return catalog_.ResolveRelation(stmt.schema, stmt.table_name,
                                        session.default_namespace(), stmt.byte_offset, v);
    });
    // AL7: the catalog's own names are load-bearing for bootstrap and are
    // nobody's to change - a system relation never resolves
    // (`Catalog::ResolveRelation` refuses `sys`), and `RenameTable`'s own
    // guard is defense rather than the door.
    return oid;
}

StatusOr<catalog::Oid> CommandDispatcher::AlterColumnRelation(const parser::AlterStmt& stmt,
                                                             Session& session,
                                                             WriteScope& scope) {
    auto oid = ResolveAlterTarget(stmt, session);
    if (!oid.ok()) return oid.status();
    // ---- BW-R7: the relation `X`, `CREATE INDEX`'s shape (AT-S5e) ---------
    //
    // Before the first catalog write. Every writer holds the relation's `IX`
    // and every positioned reader its `IS` until its transaction decides, so
    // the grant is a moment none is mid-statement, and one arriving later
    // parks until this decides and then re-resolves the schema the decide
    // published (the schema word moves first).
    if (std::optional<Status> held = BorrowRelationForDdl(scope.txn, oid.value());
        held.has_value()) {
        return *held;
    }
    // **The memo made current and the name asked again under the `X`**, as
    // `RENAME` does both (`HandleAlter`). The statement's head settled the
    // memo before the grant, and a grant nobody contended re-runs nothing:
    // a DDL another core finished in between - a `DROP COLUMN` that left a
    // heap one declared column, a rename that moved the name - would be
    // missing from what the caller's checks read, and the write would land
    // on the oid resolved before it.
    catalog_.Revalidate();
    auto settled = ResolveAlterTarget(stmt, session);
    if (!settled.ok()) return settled.status();
    if (settled.value() != oid.value()) {
        return Status::TxnConflict("relation '" + stmt.table_name +
                                   "' changed while the ALTER waited for it - retry");
    }
    return oid.value();
}

DispatchOutcome CommandDispatcher::HandleAddColumn(const parser::AlterStmt& stmt,
                                                   Session& session) {
    const parser::ColumnDef& col = stmt.column;
    const auto refuse = [](const std::string& what, std::uint32_t byte) {
        const Status s =
            Status::NotImplemented(what + " (byte " + std::to_string(byte) + ")");
        return Refused(s);
    };
    // BW-R5: the rows that predate the column have no value for it, so
    // it is nullable and says so - this engine's columns are NOT NULL
    // unless declared NULL (null.md §2.3), and reading an unmarked
    // declaration as nullable would enforce something other than what
    // was written.
    if (col.notnull) {
        return refuse("an added column must be declared NULL: the rows that predate it "
                      "have no value for it, and there is no DEFAULT",
                      stmt.column_byte_offset);
    }
    if (!col.references_table.empty()) {
        return refuse("a foreign key is declared at CREATE TABLE only",
                      col.references_byte_offset);
    }
    if (col.cabin_policy != catalog::kCabinPolicyUnset) {
        return refuse("a column's cabin policy is declared at CREATE TABLE only; CREATE "
                      "CABIN after the ADD",
                      col.cabin_byte_offset);
    }
    // Before the `X`: a declaration that cannot be admitted waits for
    // nobody. `pos` 1 because an added column is never the tuple key; the catalog
    // places it.
    catalog::SysColumnRow row{};
    if (auto refused = ColumnRowOf(col, /*pos=*/1, row); refused.has_value()) return *refused;

    return InDdlStatement(session, [&](WriteScope& scope) -> DispatchOutcome {
        auto oid = AlterColumnRelation(stmt, session, scope);
        if (!oid.ok()) return Refused(oid.status());


        const auto refused = [&](const Status& status) {
            const Status s = status.WithContext("byte " + std::to_string(stmt.column_byte_offset));
            return Refused(s);
        };
        // ---- CD-S4: the position first, then what still names it ---------
        //
        // Under the `X`, so the position is the one the write below takes
        // (the catalog asks again under its hold). A column Cabin there names
        // no column - the position is vacant or a dropped column's - so no
        // statement made it for the column about to land: the leftover of a
        // column CREATE CABIN that took no relation lock (CD-S0 P5), which
        // the new column would otherwise inherit and nothing could drop. It
        // is dropped, transactionless as DROP CABIN is. Anything else naming
        // the position refuses the ADD; none is reachable today.
        auto pos = catalog_.AddColumnPosition(oid.value());
        if (!pos.ok()) return refused(pos.status());
        const std::uint16_t at[] = {pos.value()};
        auto swept = SweepColumnCabins(oid.value(), at);
        if (!swept.ok()) return refused(swept.status());
        auto dependant = PositionDependant(oid.value(), pos.value());
        if (!dependant.ok()) return refused(dependant.status());
        if (dependant.value().has_value()) {
            return refused(Status::InvalidArgument("position " + std::to_string(pos.value()) +
                                                   " is still named: " + *dependant.value()));
        }
        // DP-Q16: a view whose body names the new column's name, which the
        // column could capture from a name the body resolves elsewhere today.
        auto viewed = ViewDependant(oid.value(), std::nullopt, col.name);
        if (!viewed.ok()) return refused(viewed.status());
        if (viewed.value().has_value()) {
            return refused(Status::InvalidArgument("a column named '" + col.name +
                                                   "' cannot be added: " + *viewed.value()));
        }

        DdlScope ddl = DdlScopeFor(scope);
        catalog::CatalogRowRef created;
        std::vector<catalog::CatalogRowChange> reused;
        const Status added =
            catalog_.AddColumn(oid.value(), row, pos.value(), ddl.trx_id, &created, &reused);
        // Before the status, CREATE INDEX's reason: a failed add that wrote
        // its row still left it there.
        NoteRowWritten(ddl, created);
        NoteCatalogRowChanges(ddl, reused);
        if (!added.ok()) return refused(added);
        // CD-OI-13 (a): a reused position's access shapes are the dropped
        // column's history, removed from every core's part before the reply
        // (DA-R5).
        access_stats_->Forget(oid.value(), pos.value());
        if (logging(LogLevel::kInfo)) {
            log_->Info("ddl", "added column " + stmt.table_name + "." + col.name);
        }
        std::string reply = "ADDED COLUMN " + stmt.table_name + "." + col.name;
        for (const std::uint64_t cabin_id : swept.value()) {
            reply += ", cabin " + std::to_string(cabin_id) + " dropped";
        }
        return {reply, false};
    });
}

DispatchOutcome CommandDispatcher::HandleDropColumn(const parser::AlterStmt& stmt,
                                                    Session& session) {
    return InDdlStatement(session, [&](WriteScope& scope) -> DispatchOutcome {
        auto oid = AlterColumnRelation(stmt, session, scope);
        if (!oid.ok()) return Refused(oid.status());

        // Resolved under the `X`, so no dependant can arrive between the
        // restrict and the write.
        auto access = catalog_.InitTableAccess(oid.value());
        if (!access.ok()) return Refused(access.status());
        auto found =
            access.value()->schema.FindColumn(stmt.old_column, stmt.old_column_byte_offset);
        if (!found.ok()) return Refused(found.status());
        const catalog::SysColumnRow* column = found.value();
        const auto at = " (byte " + std::to_string(stmt.old_column_byte_offset) + ")";
        if (column == nullptr) {
            const Status s = Status::NotFound("relation '" + stmt.table_name +
                                              "' has no column named '" + stmt.old_column +
                                              "'" + at);
            return Refused(s);
        }
        // A copy, not `column->pos`: `column` points into the catalog cache,
        // which any catalog write before the drop's clears (the test seam's
        // `CreateCabin` is one).
        const auto pos = static_cast<std::uint16_t>(column->pos);
        // Identity is the Keystone word at position 0 (invariant 11).
        if (pos == 0) {
            const Status s = Status::InvalidArgument("column '" + stmt.old_column +
                                                      "' is the tuple key and cannot be "
                                                      "dropped (invariant 11)" + at);
            return Refused(s);
        }
        // An embedded primary key's column (DR-S3e): the Keystone id of every
        // row is that column's code, and no index stands in the drop's way
        // to say so.
        if (access.value()->schema.embedded_key.contains(pos)) {
            const Status s = Status::InvalidArgument(
                "column '" + stmt.old_column +
                "' is part of the primary key, which is this relation's Keystone id, and "
                "cannot be dropped" + at);
            return Refused(s);
        }
        // A heap's last declared column (BZ-Q3): without it the relation has
        // no column a statement can write or read, only its hidden key.
        if (access.value()->schema.hidden_keystone() && access.value()->layout.live_columns == 2) {
            const Status s = Status::InvalidArgument(
                "column '" + stmt.old_column + "' is the heap's last declared column and cannot "
                "be dropped; a heap keeps at least one" + at);
            return Refused(s);
        }
        auto restricted = DropColumnRestriction(oid.value(), pos);
        if (!restricted.ok()) {
            return Refused(restricted.status());
        }
        if (restricted.value().has_value()) {
            return {"ERR column '" + stmt.old_column + "' cannot be dropped" + at + ": " +
                        *restricted.value(),
                    false};
        }

        if (before_drop_column_write_for_test_) before_drop_column_write_for_test_();
        DdlScope ddl = DdlScopeFor(scope);
        std::vector<catalog::CatalogRowChange> changed;
        // By the position the RESTRICT was asked of, under this statement's
        // relation `X` - which a RENAME COLUMN takes too (`alter.md` AL4a),
        // so no rename lands between the ask and the drop; the name is
        // passed only for the door's own guard (it refuses a renamed one).
        const Status dropped =
            catalog_.DropColumn(oid.value(), pos, stmt.old_column, ddl.trx_id, &changed);
        NoteCatalogRowChanges(ddl, changed);
        if (!dropped.ok()) {
            const Status s = dropped.WithContext("byte " + std::to_string(stmt.old_column_byte_offset));
            return Refused(s);
        }
        if (logging(LogLevel::kInfo)) {
            log_->Info("ddl", "dropped column " + stmt.table_name + "." + stmt.old_column);
        }
        return {"DROPPED COLUMN " + stmt.table_name + "." + stmt.old_column, false};
    });
}

DispatchOutcome CommandDispatcher::HandleDropTable(std::string_view line,
                                                   Session& session) {
    // Set by a drop that succeeded, so its Transitions go once it commits -
    // which in autocommit is the end of `InDdlStatement`, read here before
    // it, and asked of the status the commit leaves (a failed commit
    // carries its own, `FinishDdlStatement`).
    std::optional<catalog::Oid> dropped_oid;
    const bool autocommit = !session.in_explicit_txn();
    DispatchOutcome out = InDdlStatement(session, [&](WriteScope& scope) -> DispatchOutcome {
        auto parsed = parser::Parse(line);
        if (!parsed.ok()) {
            return Refused(parsed.status());
        }
        if (!std::holds_alternative<parser::DropTableStmt>(parsed.value())) {
            return {"ERR expected a DROP TABLE statement", false};
        }
        const auto& stmt = std::get<parser::DropTableStmt>(parsed.value());

        // Nor drop one (DT3c).
        auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
            return catalog_.ResolveRelation(stmt.schema, stmt.table_name,
                                            session.default_namespace(), stmt.byte_offset, v);
        });
        if (!oid.ok()) {
            return Refused(oid.status());
        }

        // DT3's RESTRICT, both blockers named. A referencing foreign key
        // blocks at the *declared* level - the constraint exists whether or
        // not rows do - which is the check known-gaps.md said was waiting for
        // exactly this caller. An enforcing constraint is not allowed to die
        // quietly - ALTER's AL4 argument, same predicate, third caller.
        //
        // **Asked twice since BF-Q11 (a)**: before the `X`, so a refused drop
        // waits for nobody, and again under it, so a foreign key or an
        // assertion created between the first ask and the grant still
        // refuses. A child's `CREATE TABLE` takes the parent's `IS` for the
        // same window from its side. Before BF a dangle there pointed at
        // allocated pages; once a drop's pages are reclaimed within the run,
        // a cached parent could be descended into reused ones.
        const auto restricted = [&]() -> std::optional<DispatchOutcome> {
            // A view reading it (DP-S1): its text would name a relation
            // that is gone.
            auto viewed = ViewDependant(oid.value(), std::nullopt, "");
            if (!viewed.ok()) return Refused(viewed.status());
            if (viewed.value().has_value()) {
                return DispatchOutcome{"ERR relation '" + stmt.table_name +
                                           "' cannot be dropped: " + *viewed.value(),
                                       false};
            }
            auto fkeys = catalog_.ListForeignKeys();
            if (!fkeys.ok()) {
                return Refused(fkeys.status());
            }
            for (const catalog::SysFkeyRow& fk : fkeys.value()) {
                if (fk.parent_rel_oid != oid.value()) continue;
                return DispatchOutcome{"ERR relation '" + stmt.table_name +
                                           "' is referenced by a foreign key on '" +
                                           RelationNameOf(fk.child_rel_oid) +
                                           "'; drop the referencing relation first",
                                       false};
            }
            auto restricting = exec::AssertionsOnRelation(catalog_, page_store_, oid.value());
            if (!restricting.ok()) {
                return Refused(restricting.status());
            }
            if (!restricting.value().empty()) {
                return DispatchOutcome{"ERR assertion '" + restricting.value().front().name +
                                           "' is declared on this relation; DROP ASSERTION first",
                                       false};
            }
            // CX-Q24 (a): an enabled administrator's plan is a declaration
            // on the relations it names, and is not allowed to die quietly
            // either. Asked of the instance's table, which holds every such
            // plan; a disabled one does not restrict, and its row reads
            // `invalid` once the relation is gone.
            //
            // **A plan that can match no statement restricts nothing** (DI-S4):
            // after a rename of a name its statement writes, its key is out
            // of every statement's reach (`exec::PlanRowCanMatch`), so it is
            // in force for none and the drop protects nothing by waiting for
            // it. Read off the rows, and only once the table says some
            // enabled plan names the relation.
            auto planned = EnabledPlanNaming(oid.value(), "relation");
            if (!planned.ok()) return Refused(planned.status());
            if (planned.value().has_value()) {
                return DispatchOutcome{"ERR " + *planned.value(), false};
            }
            // CN-4 T7 as revised in BV-S2: a Transition goes with its
            // relation - but its row commits at its own statement and a drop
            // inside an explicit transaction can still roll back, so there
            // the drop is refused rather than taking a constraint the
            // rollback could not give back.
            if (session.in_explicit_txn()) {
                auto governing = exec::TransitionsOnRelation(catalog_, page_store_, oid.value());
                if (!governing.ok()) {
                    return Refused(governing.status());
                }
                if (!governing.value().empty()) {
                    const Status s = Status::NotImplemented(
                        "transition '" + governing.value().front().name +
                        "' is declared on this relation; inside an explicit transaction DROP "
                        "TRANSITION first, or drop the relation in autocommit (byte " +
                        std::to_string(stmt.byte_offset) + ")");
                    return Refused(s);
                }
            }
            return std::nullopt;
        };
        if (auto refused = restricted(); refused.has_value()) return *refused;
        if (before_drop_exclusive_for_test_) before_drop_exclusive_for_test_();

        // ---- AO-S6e-b: the relation `X`, and what waits for what --------
        //
        // Taken **after** the RESTRICT checks, so a refusal the catalog
        // knows at once is not waited for, and asked again under the `X`
        // (BF). What it buys is `drop-table.md` DT7's: a reader already
        // positioned finishes against a live schema. It does not make the
        // drop isolated (`ddl-transactional.md` §5a): a read refused its
        // borrow reads on, safe because no page is freed while a statement
        // that could have bound the relation runs (the statement epoch).
        if (std::optional<Status> held = BorrowRelationForDdl(scope.txn, oid.value());
            held.has_value()) {
            return Refused(*held);
        }
        if (auto refused = restricted(); refused.has_value()) return *refused;

        std::vector<std::uint64_t> dropped_cabins;
        // Transactional when inside an explicit transaction (DT5): the
        // dependents are delete-marked instead of retired, and every change -
        // the marks and the `sys.objects` retype - goes on the trail so
        // `Abort` undoes it. Registered before the status is read, for the
        // same reason CREATE's rows are: a drop that failed partway still
        // changed rows.
        DdlScope ddl = DdlScopeFor(scope);
        std::vector<catalog::CatalogRowChange> changed;
        catalog::PendingRoots owed;
        Status dropped =
            catalog_.DropTable(oid.value(), dropped_cabins, ddl.trx_id,
                               ddl.txn != nullptr ? &changed : nullptr, &owed);
        NoteCatalogRowChanges(ddl, changed);
        if (Status s = dropped; !s.ok()) {
            return Refused(s);
        }
        // What the drop owes (BF-R9), queued at its transaction's commit by
        // `EndDdlScopeById`: the roots its retype wrote into the tombstone,
        // and the relation's captured plans to forget (CX-Q24). A drop under
        // no transaction - a hand-built dispatcher's - has committed here.
        if (scope.txn != nullptr) {
            owed_drops_.push_back(OwedDrop{scope.txn->id(), oid.value(), owed});
        } else {
            ForgetDropped(oid.value());
        }
        // The catalog rows are gone and the compiler stops emitting probes;
        // the in-memory sets would only leak, so they are forgotten, not
        // protected (cabin.md - un-observing is always legal).
        if (cabins_ != nullptr) {
            for (const std::uint64_t cabin_id : dropped_cabins) cabins_->Forget(cabin_id);
        }

        if (logging(LogLevel::kInfo)) {
            log_->Info("ddl", "dropped table " + stmt.table_name + " (oid " +
                                  std::to_string(oid.value()) +
                                  "); its pages are reclaimed once no reader or replay "
                                  "can reach them");
        }
        dropped_oid = oid.value();
        return {"DROPPED TABLE " + stmt.table_name + " oid=" + std::to_string(oid.value()), false};
    });
    // CN-4 T7: the relation's Transitions go with it, once the drop has
    // committed - in autocommit, at the end of `InDdlStatement`; inside an
    // explicit transaction the drop was refused while one stood. A crash
    // between the commit and this leaves an inert row naming a relation
    // that is gone - an oid is never reissued - which `DROP TRANSITION`
    // removes (`docs/inflight/known-gaps.md`).
    if (dropped_oid.has_value() && out.status.ok() && autocommit) {
        auto governing = exec::TransitionsOnRelation(catalog_, page_store_, *dropped_oid);
        Status cleared = governing.status();
        if (governing.ok()) {
            for (const exec::TransitionDef& def : governing.value()) {
                auto gone = exec::DeleteTransition(catalog_, page_store_, wal_, def.name);
                if (!gone.ok()) cleared = gone.status();
            }
        }
        if (!cleared.ok() && logging(LogLevel::kWarn)) {
            log_->Warn("ddl", "a dropped relation's transitions were not all removed: " +
                                  cleared.message());
        }
        // Its expression Cabins' texts, on the same terms (AQ-S1): inside an
        // explicit transaction the drop can still roll back its Cabins'
        // rows, so their texts stay - inert once the drop commits, since
        // nothing reads a text no sys.cabins row names.
        if (Status s = exec::ForgetCabinTexts(catalog_, page_store_, wal_, *dropped_oid);
            !s.ok() && logging(LogLevel::kWarn)) {
            log_->Warn("ddl", "a dropped relation's cabin key functions were not all removed: " +
                                  s.message());
        }
    }
    return out;
}

// `CREATE NAMESPACE <name>` / `DROP NAMESPACE <name>` (AF-T3, AF-6's
// operator-taken shape (a); `docs/spec/namespace.md` NS7).
//
// One handler for both, as the parser has one production: they differ only
// in which catalog call they reach. Under `InDdlStatement` like every other
// DDL route, so the one `sys.objects` row this writes is on a real
// transaction's trail and a crash mid-statement has a loser to roll back.
// The namespace's declared affinity is read by nothing (D18, NS10).
DispatchOutcome CommandDispatcher::HandleNamespace(std::string_view line, Session& session) {
    parser::Parser parser(line);
    auto parsed = parser.Parse();
    if (!parsed.ok()) {
        return Refused(parsed.status());
    }
    if (!std::holds_alternative<parser::NamespaceStmt>(parsed.value())) {
        return {"ERR expected a CREATE NAMESPACE or DROP NAMESPACE statement", false};
    }
    const auto stmt = std::get<parser::NamespaceStmt>(std::move(parsed.value()));

    return InDdlStatement(session, [&](WriteScope& scope) -> DispatchOutcome {
        DdlScope ddl = DdlScopeFor(scope);

        if (!stmt.drop) {
            auto oid = catalog_.CreateNamespace(stmt.name, ddl.trx_id, ddl.sink());
            NoteDdlRows(ddl);  // before the status: a partial write is still a write
            if (!oid.ok()) {
                Status s = oid.status().WithContext("byte " +
                                                    std::to_string(stmt.byte_offset));
                return Refused(s);
            }
            if (logging(LogLevel::kInfo)) {
                log_->Info("ddl", "created namespace '" + stmt.name + "' oid=" +
                                      std::to_string(oid.value()));
            }
            return {"CREATED NAMESPACE " + stmt.name + " oid=" + std::to_string(oid.value()),
                    false};
        }

        auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
            return catalog_.FindNamespaceOidByName(stmt.name, v);
        });
        if (!oid.ok()) {
            Status s = oid.status().code() == StatusCode::kNotFound
                           ? Status::NotFound("no namespace named '" + stmt.name + "' (byte " +
                                              std::to_string(stmt.byte_offset) + ")")
                           : oid.status();
            return Refused(s);
        }

        // RESTRICT, and the catalog names the relation that blocked it.
        std::vector<catalog::CatalogRowChange> changed;
        Status dropped = catalog_.DropNamespace(oid.value(), ddl.trx_id,
                                                ddl.txn != nullptr ? &changed : nullptr);
        NoteCatalogRowChanges(ddl, changed);
        if (!dropped.ok()) {
            Status s = dropped.WithContext("byte " + std::to_string(stmt.byte_offset));
            return Refused(s);
        }
        if (logging(LogLevel::kInfo)) {
            log_->Info("ddl", "dropped namespace '" + stmt.name + "' oid=" +
                                  std::to_string(oid.value()));
        }
        return {"DROPPED NAMESPACE " + stmt.name + " oid=" + std::to_string(oid.value()), false};
    });
}

void CommandDispatcher::DdlBuildLock::End() {
    if (txn != nullptr) {
        (void)manager->Abort(*txn);
        manager->Release(*txn);  // `Abort` keeps it in `live_` by design
        txn = nullptr;
    }
    // After the release: a waiter never finds the holder silent while it
    // still holds.
    progress.reset();
}

CommandDispatcher::DdlBuildLock::~DdlBuildLock() { End(); }

txn::ReadView CommandDispatcher::SettledView() const {
    return txn_ != nullptr ? txn_->MintCheckView(txn::kNoTrxId) : txn::ReadView::Everything();
}

std::optional<Status> CommandDispatcher::TakeDdlBuildLock(Session& session, catalog::Oid relation,
                                                         std::string_view relation_name,
                                                         std::string_view verb,
                                                         DdlBuildLock& out) {
    if (locks_ == nullptr || txn_ == nullptr) return std::nullopt;
    // **The session's own transaction is tested first**, by what it holds
    // rather than by who the table reports: with it and another writer both
    // holding the relation, the table may name the other, and waiting for it
    // would end in the same refusal.
    const txn::Transaction* own = session.transaction();
    if (own != nullptr && own->borrows().Holds(txn::LockKey::Relation(relation))) {
        return Status::TxnConflict("relation '" + std::string(relation_name) +
                                   "' is held by this session's own transaction, which " +
                                   std::string(verb) +
                                   " cannot wait for - retry when it has ended");
    }
    auto begun = txn_->Begin(txn::IsolationLevel::kReadCommitted, statement_head_ns_);
    if (!begun.ok()) return begun.status();
    out.manager = txn_;
    out.txn = begun.value();
    out.progress.emplace(&locks_->progress(), out.txn->id());
    return BorrowRelationForDdl(out.txn, relation, /*poisons=*/false);
}

DispatchOutcome CommandDispatcher::HandleAssertion(std::string_view line, Session& session) {
    parser::Parser parser(line);
    auto parsed = parser.Parse();
    if (!parsed.ok()) {
        return Refused(parsed.status());
    }
    if (!std::holds_alternative<parser::AssertionStmt>(parsed.value())) {
        return {"ERR expected a CREATE ASSERTION or DROP ASSERTION statement", false};
    }
    const auto& stmt = std::get<parser::AssertionStmt>(parsed.value());

    if (stmt.drop) {
        auto id = exec::DropAssertion(catalog_, page_store_, stmt, wal_);
        if (!id.ok()) {
            return Refused(id.status());
        }
        if (Status s = AwaitDdlDurability(); !s.ok()) return Refused(s);
        // The instance's registry, the one place the directory is (AT-S5d).
        enforcer_->Evict(id.value());
        std::ostringstream os;
        os << "DROPPED ASSERTION name=" << stmt.name << " assertion_id=" << id.value();
        if (logging(LogLevel::kInfo)) {
            log_->Info("ddl", "dropped assertion '" + stmt.name + "'");
        }
        return {os.str(), false};
    }

    // ---- AT-S5e, AT-0 item 13: the relation `X`, for the build ----------
    //
    // Every writer of the relation holds its `IX` from its first intention
    // until its transaction decides, so the grant is the moment no writer
    // is mid-statement, and a writer arriving during the build parks until
    // the directory is adopted. **The holder is a transaction of the
    // statement's own** (the operator's mark on item 13): it writes nothing
    // and is rolled back when the statement ends, so the relation is
    // released there and a refused `CREATE ASSERTION` poisons nothing (a
    // cancelled one fails an open transaction, `BuildRun::Execute`) - a
    // transaction rather than a minted id because a waiter names its holder.
    // **Resolved under a settled view, and a name it does not resolve is
    // refused here**, once: the oid it names is the one locked and the one
    // built. Settled and not the session's, because the statement reads
    // settled state - a relation an open transaction created, the session's
    // own included, is not there yet - and because a repeatable-read view
    // minted at `BEGIN` would keep naming a relation dropped and re-created
    // since, so the re-check below would refuse every retry. A dispatcher
    // with no manager reads everything, which is the pre-MVCC engine and what
    // every socket-free test runs on.
    const txn::ReadView view = SettledView();
    auto target = exec::AssertionTargetOid(catalog_, stmt, session.default_namespace(), &view);
    if (!target.ok()) return Refused(target.status());

    // The run owns the lock from the ask on, so a build handed on keeps the
    // `X` until its tail has published (A1 stage 2, `DeclarationBuildRun`).
    const auto run = std::make_shared<AssertionBuildRun>(*this, session);
    DdlBuildLock& build_lock = run->lock;
    if (std::optional<Status> refused =
            TakeDdlBuildLock(session, target.value(), stmt.table_name, "CREATE ASSERTION",
                             build_lock);
        refused.has_value()) {
        return Refused(*refused);
    }
    // **The memo made current under the `X`**, as `HandleTransition` and the
    // renames make it (the BV S2 review's B2): a `RENAME COLUMN` another core
    // finished between this statement's boundary and an uncontended grant -
    // no re-run between - would leave the build resolving its columns
    // against the schema before it, and publish a canon naming a column that
    // no longer exists (`alter.md` AL4a). Nothing of this statement holds a
    // `TableAccess` yet.
    catalog_.Revalidate();

    // Settled state, minted after the grant exactly as a FK check's view
    // is; the build's slices mint their own (`DeclarationBuildRun`).
    const txn::ReadView check_view = SettledView();

    // **The lock was waited for under the view the name resolved by**, and a
    // drop-and-recreate that committed meanwhile leaves that name on another
    // relation. The grant is on the old one, so what is built must be too, or
    // nothing: the settled name is read again and must still be the locked oid.
    // A name that is gone is the `NotFound` a retry would give.
    if (build_lock.txn != nullptr) {
        auto settled =
            exec::AssertionTargetOid(catalog_, stmt, session.default_namespace(), &check_view);
        if (!settled.ok()) return Refused(settled.status());
        if (settled.value() != target.value()) {
            const Status moved = Status::TxnConflict(
                "relation '" + stmt.table_name +
                "' changed while CREATE ASSERTION waited for it - retry");
            return Refused(moved);
        }
    }

    auto build = exec::AssertionBuild::ForCreate(
        catalog_, page_store_, stmt, target.value(), wal_,
        build_lock.progress.has_value() ? &*build_lock.progress : nullptr);
    if (!build.ok()) return Refused(build.status());
    run->build = std::move(build.value());
    return run->HandOn(build_lock.txn != nullptr);
}

DispatchOutcome CommandDispatcher::HandleTransition(std::string_view line, Session& session) {
    parser::Parser parser(line);
    auto parsed = parser.Parse();
    if (!parsed.ok()) return Refused(parsed.status());
    if (!std::holds_alternative<parser::TransitionStmt>(parsed.value())) {
        return {"ERR expected a CREATE TRANSITION or DROP TRANSITION statement", false};
    }
    const auto& stmt = std::get<parser::TransitionStmt>(parsed.value());
    const char* verb = stmt.drop ? "DROP TRANSITION" : "CREATE TRANSITION";

    // ---- The relation `X` (BV-R4), `HandleAssertion`'s shape -------------
    //
    // Held by a transaction of the statement's own, which writes nothing
    // and is rolled back when the statement ends: the grant is the moment
    // no writer of the relation is mid-statement, and a writer arriving
    // during the build waits for the publish. The row and the schema word
    // move before the release, so a writer that resolved the relation
    // before re-runs at its first intention (`MemoIsCurrent`) and meets the
    // change. Resolved under a settled view: a DROP names the relation its
    // row names; a CREATE resolves its table name.
    const txn::ReadView view = SettledView();
    StatusOr<catalog::Oid> target = Status::NotFound("");
    if (stmt.drop) {
        auto def = exec::FindTransitionByName(catalog_, page_store_, stmt.name);
        if (!def.ok()) return Refused(def.status());
        if (!def.value().has_value()) {
            const Status s = Status::NotFound("no transition named \"" + stmt.name +
                                              "\" (byte " + std::to_string(stmt.byte_offset) +
                                              ")");
            return Refused(s);
        }
        target = def.value()->target_oid;
    } else {
        target = exec::TransitionTargetOid(catalog_, stmt, session.default_namespace(), &view);
    }
    if (!target.ok()) return Refused(target.status());

    // A CREATE's run owns its lock from the ask on, so a build handed on
    // keeps the `X` until its tail has published (A1 stage 2,
    // `DeclarationBuildRun`); a DROP builds nothing and holds its own.
    DdlBuildLock drop_lock;
    const auto run = stmt.drop ? nullptr : std::make_shared<TransitionBuildRun>(*this, session);
    DdlBuildLock& build_lock = run != nullptr ? run->lock : drop_lock;
    if (std::optional<Status> refused =
            TakeDdlBuildLock(session, target.value(), RelationNameOf(target.value()), verb,
                             build_lock);
        refused.has_value()) {
        return Refused(*refused);
    }
    const txn::ReadView check_view = SettledView();
    // **The memo is made current under the `X`** (the S2 review's B2): the
    // statement's boundary settled it before the grant, and another core's
    // `CREATE TRANSITION` or `RENAME COLUMN` on this relation may have
    // published and released in between - the one-per-column check (CN-4
    // T6) and the column's resolution would then read an entry without it.
    // Nothing of this statement holds a `TableAccess` yet, so dropping the
    // memo here strands nothing; from the grant on, no DDL can change the
    // relation until this statement ends (a rename takes the `X` too, AL4a).
    catalog_.Revalidate();

    if (stmt.drop) {
        // The name was resolved before the grant; a drop and a re-create on
        // another relation in between would leave it naming a Transition
        // whose relation this statement does not hold. Asked again under the
        // `X`, as a CREATE re-resolves its table (the S3 review's C1).
        auto still = exec::FindTransitionByName(catalog_, page_store_, stmt.name);
        if (!still.ok()) return Refused(still.status());
        if (still.value().has_value() && still.value()->target_oid != target.value()) {
            const Status moved = Status::TxnConflict(
                "transition \"" + stmt.name +
                "\" moved to another relation while DROP TRANSITION waited for it - retry");
            return Refused(moved);
        }
        auto dropped = exec::DropTransition(catalog_, page_store_, stmt, wal_);
        if (!dropped.ok()) return Refused(dropped.status());
        if (Status s = AwaitDdlDurability(); !s.ok()) return Refused(s);
        if (logging(LogLevel::kInfo)) log_->Info("ddl", "dropped transition '" + stmt.name + "'");
        return {"DROPPED TRANSITION name=" + stmt.name +
                    " transition_id=" + std::to_string(dropped.value().id),
                false};
    }

    // A drop-and-recreate that committed while this waited leaves the name
    // on another relation; the grant is on the old one, so what is built
    // must be too, or nothing.
    if (build_lock.txn != nullptr) {
        auto settled =
            exec::TransitionTargetOid(catalog_, stmt, session.default_namespace(), &check_view);
        if (!settled.ok()) return Refused(settled.status());
        if (settled.value() != target.value()) {
            const Status moved = Status::TxnConflict(
                "relation '" + stmt.table_name +
                "' changed while CREATE TRANSITION waited for it - retry");
            return Refused(moved);
        }
    }
    auto build = exec::TransitionBuild::ForCreate(
        catalog_, page_store_, stmt, target.value(), wal_,
        build_lock.progress.has_value() ? &*build_lock.progress : nullptr);
    if (!build.ok()) return Refused(build.status());
    run->build = std::move(build.value());
    return run->HandOn(build_lock.txn != nullptr);
}

// ---- H6 step 3: the three inspection commands ---------------------------
//
// The one-line `\n`-escaped convention `SHOW PAGE` established
// (`client-manual.md`), so a text client reads them the same way.

// ---- Foreign-key checks (docs/spec/foreign-keys.md §§2-4) ----------------

txn::ReadView CommandDispatcher::CheckView(const WriteScope& scope) {
    // **Minted here, not taken from the statement.** A constraint check reads
    // latest state, so it needs a view of *now*: a parent committed-deleted
    // after this statement's snapshot must still fail the check, and an
    // in-flight writer must be seen rather than looked through (§4).
    //
    // The writer's own id goes in, so a transaction's own uncommitted rows
    // satisfy its own constraints - the table's fourth row, with no special
    // case anywhere.
    if (txn_ == nullptr) return txn::ReadView::Everything();
    return txn_->MintCheckView(WriterId(scope));
}

void CommandDispatcher::RecordFkAccess(exec::AccessKind kind, catalog::Oid rel_oid,
                                       std::uint64_t column_mask) {
    const StatisticsRecordScope recording("a foreign key check's access shape");
    // FK-M4. The checks are not steps (fk_check.hpp says why), so the shape
    // they touch is recorded by hand where a step would have been counted by
    // being one. Same relation and the same call every other access goes
    // through, so `SHOW ACCESS` compares constraint cost against query cost
    // without anyone having to know which is which.
    if (!access_stats_enabled_) return;
    access_stats_->Record(core_id_, kind, rel_oid, column_mask,
                          static_cast<std::uint64_t>(NowNs()));
}

namespace {

// A row of neither arity, refused counting `columns` - the live ones, which
// is every one on a relation with no dropped column (BW-R6). Both accepted
// counts are named, because with two of them a single number reads as an
// off-by-one against the wrong one.
Status InsertArityRefusal(const catalog::TableAccess& ta, std::size_t columns,
                          const std::vector<parser::AstValue>& row) {
    // The row's first value is where it was written; a KWP load row has no
    // text, so no byte.
    const std::string at = !row.empty() && row.front().byte_offset != 0
                               ? " (byte " + std::to_string(row.front().byte_offset) + ")"
                               : "";
    return Status::InvalidArgument(
        "expected " + std::to_string(columns) + " value(s) including tuple key column '" +
        std::string(catalog::NameView(ta.schema.columns.front().name)) + "', or " +
        std::to_string(columns - 1) + " to have it issued; got " + std::to_string(row.size()) +
        at);
}

// Whether `text` holds `word`, ASCII case ignored - RETURNING's cheap gate,
// so a write without one is never parsed twice.
bool ContainsWordIgnoringCase(std::string_view text, std::string_view word) {
    if (word.size() > text.size()) return false;
    for (std::size_t i = 0; i + word.size() <= text.size(); ++i) {
        if (IEquals(text.substr(i, word.size()), word)) return true;
    }
    return false;
}

// A statement's header - relation, namespace, byte and described shape - with
// no column list and no rows: what both normalizers fill with physical rows.
parser::InsertStmt InsertShellOf(const parser::InsertStmt& written) {
    parser::InsertStmt out;
    out.table_name = written.table_name;
    out.schema = written.schema;
    out.table_byte_offset = written.table_byte_offset;
    out.described = written.described;
    return out;
}

// The column each value of a `width`-long row is for: the listed column,
// or the live column at its position, one later when the row leaves its
// tuple key out. Empty when the length reaches no column - the arity
// refusal of the normalization below answers that row.
StatusOr<std::vector<const catalog::SysColumnRow*>> InsertTargetColumns(
    const catalog::TableAccess& ta, const parser::InsertStmt& written, std::size_t width) {
    std::vector<const catalog::SysColumnRow*> out;
    if (!written.columns.empty()) {
        if (width != written.columns.size()) return out;
        for (const parser::IndexColumnRef& named : written.columns) {
            auto found = ta.schema.FindColumn(named.name, named.byte_offset);
            if (!found.ok()) return found.status();
            if (found.value() == nullptr) return std::vector<const catalog::SysColumnRow*>();
            out.push_back(found.value());
        }
        return out;
    }
    std::vector<const catalog::SysColumnRow*> live;
    for (const catalog::SysColumnRow& c : ta.schema.columns) {
        if (c.visible()) live.push_back(&c);
    }
    if (width == live.size()) return live;
    // A heap's row is its declared columns, never one short (BZ-R3).
    if (!ta.schema.hidden_keystone() && width + 1 == live.size()) {
        return std::vector<const catalog::SysColumnRow*>(live.begin() + 1, live.end());
    }
    return out;
}

// **RETURNING with no transaction, refused before the first row.** Its rows
// are read off the writing transaction's trail, and a dispatcher with no
// manager keeps none - but the refusal used to come from `WithReturning`,
// after the write was placed (and, with no manager, committed): the client
// read ERR for a statement that had happened. Asked by every write path once
// its relation is resolved and before any row work.
std::optional<Status> ReturningWithoutTransaction(const parser::Returning& returning,
                                                  const txn::Transaction* txn) {
    if (returning.items.empty() || txn != nullptr) return std::nullopt;
    return Status::NotImplemented(
        "RETURNING needs the transaction manager, whose trail names the rows written (byte " +
        std::to_string(returning.byte_offset) + ")");
}

// **The values written as expressions, typed and evaluated** (BU-S8): each
// for the column its position reaches - the listed column, or the live
// column at its position, one later when the row leaves its tuple key out -
// by the SET value's typer (BJ-R3, no implicit conversion), then folded
// once, before any row is placed. A VALUES row has no row to read, so an
// expression naming a column is refused; a row whose length reaches no
// column is left to the arity refusal below.
StatusOr<parser::InsertStmt> EvaluateInsertExpressions(const catalog::TableAccess& ta,
                                                       const parser::InsertStmt& written,
                                                       const exec::StatementContext& context) {
    parser::InsertStmt out = written;
    out.value_exprs.clear();
    for (const parser::InsertStmt::ValueExpr& v : written.value_exprs) {
        auto targets = InsertTargetColumns(ta, written, written.rows[v.row].size());
        if (!targets.ok()) return targets.status();
        if (targets.value().empty()) continue;
        const catalog::SysColumnRow* target = targets.value()[v.col];
        auto typed = exec::TypeSetExpression(ta, *v.expr, *target);
        if (!typed.ok()) return typed.status();
        // The column test, not `IsConstantSetExpression`: that one also says
        // no to `NOW()` and `CURRENT_DATE`, which read no column and fold here
        // against the statement's one instant.
        if (exec::SetExpressionColumns(*typed.value()) != 0) {
            return Status::InvalidArgument("a VALUES expression reads no column (byte " +
                                           std::to_string(v.expr->byte_offset) +
                                           "); a VALUES row has no row to read");
        }
        auto value = exec::EvaluateSetExpression(*typed.value(), {}, context);
        if (!value.ok()) return value.status();
        value.value().byte_offset = v.expr->byte_offset;
        out.rows[v.row][v.col] = std::move(value.value());
    }
    return out;
}

// **A column-listed statement's rows in the physical shape** (BW-S6, BW-Q12
// of `instructions/v3.2.0/workorder-bw-instant-add-drop-column.md`): each
// value goes to the column its list position names, so no column change can
// shift it (BW-Q11's gap does not reach a listed row). The tuple key comes
// first when the list names it and the row's value is not `NULL`; a `NULL`
// one, or a list without the key, has an id issued. Every dropped position
// and every nullable column the list leaves out is a NULL placeholder - to
// everything downstream the same as an explicit `NULL`.
//
// Refused in BW-Q12.12's order, each `InvalidArgument` at a real byte: a
// name the relation has no live column for (a dropped column's included,
// BW-R6), matched ignoring case as every column name is (`Schema::FindColumn`;
// raft-marks-2026-10-15.md section 1 overrode BW-Q12.3); a name listed
// twice, at its second occurrence; a NOT NULL column the list leaves out,
// once, at the list's `(` - before any row, and never left to the codec,
// whose placeholder would carry byte 0; and a row whose length is not the
// list's, at its first value, with its ordinal on a multi-row statement.
StatusOr<parser::InsertStmt> NormalizeListedInsertRows(const catalog::TableAccess& ta,
                                                       const parser::InsertStmt& written) {
    const std::vector<catalog::SysColumnRow>& columns = ta.schema.columns;
    // The list position each physical column takes its value from, or none.
    std::vector<std::optional<std::size_t>> source(columns.size());
    for (std::size_t j = 0; j < written.columns.size(); ++j) {
        const parser::IndexColumnRef& named = written.columns[j];
        auto found = ta.schema.FindColumn(named.name, named.byte_offset);
        if (!found.ok()) return found.status();
        const catalog::SysColumnRow* col = found.value();
        if (col == nullptr) {
            return Status::InvalidArgument("unknown column '" + named.name + "' at byte " +
                                           std::to_string(named.byte_offset));
        }
        const auto i = static_cast<std::size_t>(col - columns.data());
        if (source[i].has_value()) {
            return Status::InvalidArgument("column '" + named.name +
                                           "' is listed twice in the column list at byte " +
                                           std::to_string(named.byte_offset));
        }
        source[i] = j;
    }
    // The tuple key (column 0) left out is issued, never refused.
    for (std::size_t i = 1; i < columns.size(); ++i) {
        if (!columns[i].dropped() && columns[i].notnull && !source[i].has_value()) {
            return Status::InvalidArgument(
                "column '" + std::string(catalog::NameView(columns[i].name)) +
                "' is NOT NULL and the column list leaves it out (byte " +
                std::to_string(written.columns_byte_offset) + "); there is no DEFAULT");
        }
    }

    parser::InsertStmt out = InsertShellOf(written);
    out.rows.reserve(written.rows.size());
    for (std::size_t k = 0; k < written.rows.size(); ++k) {
        const std::vector<parser::AstValue>& row = written.rows[k];
        if (row.size() != written.columns.size()) {
            const std::string byte = !row.empty() && row.front().byte_offset != 0
                                         ? " at byte " + std::to_string(row.front().byte_offset)
                                         : "";
            const std::string at =
                written.rows.size() > 1 ? " (row " + std::to_string(k + 1) + ")" : "";
            return Status::InvalidArgument(
                "expected " + std::to_string(written.columns.size()) +
                " value(s), one per listed column; got " + std::to_string(row.size()) + byte +
                at);
        }
        const bool names_key =
            source[0].has_value() && row[*source[0]].type != parser::ValueType::kNull;
        std::vector<parser::AstValue>& physical = out.rows.emplace_back();
        physical.reserve(columns.size());
        for (std::size_t i = names_key ? 0 : 1; i < columns.size(); ++i) {
            if (source[i].has_value()) {
                physical.push_back(row[*source[i]]);
            } else {
                physical.emplace_back().type = parser::ValueType::kNull;
            }
        }
    }
    return out;
}

// **Each row in the shape everything downstream reads**: the tuple key value first
// when the row names one, then one value per physical column, a NULL
// placeholder at every dropped position (BW-R6) - so the body is indexed by
// `column_no - 1` whatever was dropped. A row whose tuple key is `NULL` asks for an
// issued id, as a KWP load row's does (bulkinsert.md BI15), and loses it.
// A column-listed statement always takes `NormalizeListedInsertRows`, to
// which BW-Q9 below never applies (BW-Q12.9).
//
// **BW-Q9 (`[quiet-wrong]`)**: on a relation whose column set has changed
// (`RowLayout::column_set_changed`), a positional row carries every live
// column. The short form - the tuple key left out - is refused there,
// because after an `ADD` its length is that of a row written for the old
// columns with its tuple key named, and admitting it would put every value
// one column over with no error. **What a positional row's length cannot
// catch** (BW-Q11, `known-gaps.md`): after a `DROP`, an old row with its
// tuple key left out has the new full length. A column list closes it
// (BW-S6).
//
// **A heap's row is the short form, always** (BZ-R3 of
// `instructions/v3.2.0/workorder-bz-heap-hidden-key.md`): it carries exactly
// the visible columns and its key is issued - no length names the hidden key,
// so BW-Q9's ambiguity cannot arise and a changed heap takes the same rule.
// `[quiet-wrong]`: a heap row one value longer must be refused, never read
// as naming the key. A KWP load describes the hidden key as its field 0
// (BI15), so its rows take the general rule.
StatusOr<std::optional<parser::InsertStmt>> NormalizeInsertRows(
    const catalog::TableAccess& ta, const parser::InsertStmt& written) {
    if (!written.columns.empty()) {
        auto listed = NormalizeListedInsertRows(ta, written);
        if (!listed.ok()) return listed.status();
        return std::optional<parser::InsertStmt>(std::move(listed.value()));
    }
    const bool heap = ta.schema.hidden_keystone() && written.described.oid == 0;
    const std::size_t live = ta.layout.live_columns;
    const bool changed = ta.layout.column_set_changed();
    // A row the copy below must reshape or refuse: on a heap, any row but
    // the short form; elsewhere one asking for an issued key with a NULL.
    const auto needs_copy = [&](const std::vector<parser::AstValue>& row) {
        if (heap) return row.size() + 1 != live;
        return row.size() == live && row.front().type == parser::ValueType::kNull;
    };
    // The common case copies nothing: an unchanged relation's rows are
    // already the shape.
    if (!changed && std::none_of(written.rows.begin(), written.rows.end(), needs_copy)) {
        return std::optional<parser::InsertStmt>();
    }
    parser::InsertStmt out = InsertShellOf(written);
    out.rows.reserve(written.rows.size());
    for (std::size_t k = 0; k < written.rows.size(); ++k) {
        const std::vector<parser::AstValue>& row = written.rows[k];
        const bool full = !heap && row.size() == live;
        if (!full && ((changed && !heap) || row.size() + 1 != live)) {
            // The row's ordinal, as the bulk loop appends to its refusals
            // (BB-S3's review): a KWP client reads the `Status`, not the line.
            const std::string at =
                written.rows.size() > 1 ? " (row " + std::to_string(k + 1) + ")" : "";
            const std::string byte = !row.empty() && row.front().byte_offset != 0
                                         ? " (byte " + std::to_string(row.front().byte_offset) +
                                               ")"
                                         : "";
            if (heap) {
                return Status::InvalidArgument("expected " + std::to_string(live - 1) +
                                               " value(s), one per column; got " +
                                               std::to_string(row.size()) + byte + at);
            }
            if (!changed) {
                return Status::InvalidArgument(InsertArityRefusal(ta, live, row).message() + at);
            }
            return Status::InvalidArgument(
                "expected " + std::to_string(live) + " value(s), one per column, with "
                "tuple key column '" +
                std::string(catalog::NameView(ta.schema.columns.front().name)) +
                "' NULL to have it issued; got " + std::to_string(row.size()) + byte +
                ". The relation's columns were changed by ALTER TABLE, so a row that leaves "
                "the key out is refused: it cannot be told from a row written for the old "
                "columns" + at);
        }
        const bool names_key = full && row.front().type != parser::ValueType::kNull;
        std::vector<parser::AstValue>& physical = out.rows.emplace_back();
        physical.reserve(ta.schema.columns.size());
        auto next = row.begin() + (full && !names_key ? 1 : 0);
        for (std::size_t i = names_key ? 0 : 1; i < ta.schema.columns.size(); ++i) {
            if (ta.schema.columns[i].dropped()) {
                physical.emplace_back().type = parser::ValueType::kNull;
            } else {
                physical.push_back(*next++);
            }
        }
    }
    return std::optional<parser::InsertStmt>(std::move(out));
}

}  // namespace

std::vector<parser::AstValue> CommandDispatcher::InsertBodyOf(
    const catalog::TableAccess& ta, const std::vector<parser::AstValue>& values) {
    const std::size_t ncols = ta.schema.columns.size();
    if (ncols > 0 && values.size() == ncols) {
        return std::vector<parser::AstValue>(values.begin() + 1, values.end());
    }
    if (ncols > 0 && values.size() == ncols - 1) return values;
    // Neither legal arity. Empty rather than a guess: `InsertOneRow` refuses
    // this row by name, and resolving foreign keys against a shape nobody
    // can read would be resolving the wrong columns.
    return {};
}

namespace {

// The Keystone id an integer value names, or nothing when it names none: an
// id is in [kFirstRowId, kMaxKeystoneId] (invariant 11), so a negative value,
// zero (`-0` too), a value past 2^48 - 1, and a literal past int64 (a uint64
// above INT64_MAX among them, whose `int_val` has wrapped - `2^64 + 5` must
// not read as 5) are none. The one answer for a named tuple key (`OutOfRange`,
// BD-R5) and a foreign-key value (an absent parent, `FK_VIOLATION`, not
// looked up); each caller words its own refusal.
std::optional<std::uint64_t> KeystoneIdOf(const parser::AstValue& value) {
    if (parser::IntLiteralWrapped(value) ||
        value.int_val < static_cast<std::int64_t>(catalog::kFirstRowId) ||
        static_cast<std::uint64_t>(value.int_val) > kMaxKeystoneId) {
        return std::nullopt;
    }
    return static_cast<std::uint64_t>(value.int_val);
}

}  // namespace

Status CommandDispatcher::ResolveForeignKeyParents(const catalog::TableAccess& child,
                                                    const std::vector<parser::AstValue>& body,
                                                    exec::FkParentVerdicts& into,
                                                    const WriteScope& scope) {
    for (const catalog::ForeignKeyRef& fk : child.fkeys_out) {
        if (fk.column_no == 0 || fk.column_no > body.size()) continue;
        const parser::AstValue& value = body[fk.column_no - 1];
        // The same bail `CheckForeignKeyOnWrite` takes, and it must be the
        // same one: a value that is not an id cannot reference one, and
        // resolving it would put a nonsense tuple key in the held set. An integer
        // that is no id is that check's violation, with nothing to look up.
        if (value.type != parser::ValueType::kInt) continue;
        const std::optional<std::uint64_t> id = KeystoneIdOf(value);
        if (!id.has_value()) continue;

        const std::uint64_t tuple_key = *id;
        if (into.Find(fk.rel_oid, tuple_key) != nullptr) continue;  // AH-R2's dedup

        auto parent = catalog_.InitTableAccess(fk.rel_oid);
        if (!parent.ok()) return parent.status();

        // The owner question and the foreign-key probe retired (AT-S5f);
        // their history is at cf889b63. The check runs here for every
        // parent, under the same view and through the same descent, which
        // is the whole of D5's shape (AT-R15).

        // ---- D9(a): `IS`, then `S`, then the descent (AY-R4) ------------
        //
        // Held to the decide, so a parent `DELETE` waits for this child on
        // any core (`foreign-keys.md` §2a, §3a). **The `S` before the
        // descent** (AY-Q2, `[quiet-wrong]` if reversed): after it, a whole
        // `DELETE` of the parent fits between the read and the hold. A
        // refused `S` is the wait - the statement has written nothing and
        // runs again at the release - and the cap refuses it past
        // `max_locks_per_txn` (AO-R10).
        if (std::optional<Status> held =
                BorrowOrWait(scope, txn::LockKey::Tuple(fk.rel_oid, tuple_key),
                             RepeatableReadWait::kCapable, txn::LockMode::kShared)) {
            return ParentRowHeld(child, fk.rel_oid, tuple_key, *held);
        }

        // The view is minted **after** the grant, so a writer that decided
        // between the statement's start and the grant is visible to it
        // rather than read as busy.
        const txn::ReadView check_view = CheckView(scope);
        exec::BusyHead busy;
        auto verdict = exec::CheckParentPresent(page_store_, *parent.value(), tuple_key, check_view,
                                                &budget_, &busy);
        if (!verdict.ok()) return verdict.status();
        exec::FkVerdict resolved = verdict.value();

        // **Busy under a granted `S` reads present** (CP-S2b;
        // `foreign-keys.md` §2a): with a table the unseen writer holds `U`,
        // an `UPDATE` whose head is an overwrite over a live predecessor. A
        // busy head that is delete-marked or has no predecessor is a verb
        // under the wrong mode: kept busy (the retryable refusal) and
        // logged, never read as present. Without a table nothing is held
        // and the witness proves nothing: the `IsInFlight` poll is the wait
        // (AO-S3).
        if (resolved == exec::FkVerdict::kBusy && busy.trx_id != 0) {
            if (locks_ == nullptr) {
                NoteBlockingWriter(scope.txn, busy.trx_id, tuple_key, RepeatableReadWait::kCapable);
            } else if (!busy.deleted && busy.undo_ptr != txn::kNoUndoPtr) {
                resolved = exec::FkVerdict::kPass;
            } else if (logging(LogLevel::kWarn)) {
                log_->Warn("lock", "core " + std::to_string(core_id_) +
                                       " read parent row id=" + std::to_string(tuple_key) +
                                       " of oid " + std::to_string(fk.rel_oid) +
                                       " busy under a granted S by transaction " +
                                       std::to_string(busy.trx_id) +
                                       " whose head is a placement or a delete-mark: a writer "
                                       "that changes a row's existence must hold X (txn.md "
                                       "section 5)");
            }
        }

        // Recorded **per resolution, not per row**: a thousand-row insert
        // against one parent reports one lookup in `SHOW ACCESS`.
        RecordFkAccess(exec::AccessKind::kLookup, fk.rel_oid, 1);
        into.Put(fk.rel_oid, tuple_key, resolved);
    }
    return Status::OK();
}

Status CommandDispatcher::ParentRowHeld(const catalog::TableAccess& child,
                                        catalog::Oid parent_rel, std::uint64_t tuple_key,
                                        const Status& held) {
    // The hold's own refusal names a row and its holder; the client asked
    // about a foreign key, so a conflict says which one. The cap's
    // `ResourceExhausted` is about the transaction, and stands as it is.
    if (held.code() != StatusCode::kTxnConflict) return held;
    return Status::TxnConflict("the foreign key on '" + RelationNameOf(child.oid) +
                               "' cannot check row id=" + std::to_string(tuple_key) + " of '" +
                               RelationNameOf(parent_rel) + "' yet: " + std::string(held.message()));
}

Status CommandDispatcher::CheckForeignKeyOnWrite(const catalog::TableAccess& child,
                                                 const catalog::ForeignKeyRef& fk,
                                                 const parser::AstValue& value,
                                                 const exec::FkParentVerdicts& held,
                                                 const WriteScope& scope) {
    // A value that is not an id cannot reference one. Left alone rather than
    // failed here, and the same bail carries two different outcomes:
    //   - a NULL is MATCH SIMPLE's vacuous pass - the codec stores it if the
    //     column was declared NULL, and refuses it by name if not, so the
    //     NOT NULL refusal is the gate and no kFkNullable read is needed;
    //   - a wrong-typed value is refused by the codec a moment later with a
    //     message about the column's declared type, which is the better
    //     error - a type mistake reported as a constraint violation sends
    //     the reader looking at the wrong table.
    // An integer is not a type mistake, and one that is no Keystone id -
    // `-7`, `0`, past 2^48 - 1 - names no parent that can exist: the
    // violation, with no lock taken and nothing descended.
    if (value.type != parser::ValueType::kInt) return Status::OK();

    const std::optional<std::uint64_t> id = KeystoneIdOf(value);
    // 0 for no id, which is a violation and is looked up nowhere.
    const std::uint64_t parent_tuple_key = id.value_or(0);

    // The held verdict, resolved by `ResolveForeignKeyParents` before any
    // row work (§2a). No descent happens here and none may be added: this
    // call site is inside an open `WriteScope`, which is the place AH-R1
    // exists to keep free of anything that could need to wait.
    exec::FkVerdict resolved{};
    if (!id.has_value()) {
        resolved = exec::FkVerdict::kViolation;
    } else if (const exec::FkVerdict* found = held.Find(fk.rel_oid, parent_tuple_key);
               found != nullptr) {
        resolved = *found;
    } else {
        // AH-R3: a statement whose parent set could not be enumerated is
        // refused rather than run against a partial one. Refused and never
        // quietly re-checked here, because a silent re-check is exactly how
        // the descent gets back inside the write scope and the crossing
        // becomes unreachable again.
        //
        // **`NotImplemented` and not `Corruption`**: nothing on disk
        // disagrees with anything. What has happened is that a statement
        // shape reached the write path which the extraction pass does not
        // enumerate - which is the two-code rule's "nobody built this yet",
        // exactly. Unreachable today (F1 makes every fk value a literal or
        // a bound parameter, so the pass is total), and written out because
        // "can't happen" is not a thing to encode as silence.
        return Status::NotImplemented(
            "the foreign key on '" + RelationNameOf(child.oid) + "' names parent row id=" +
            std::to_string(parent_tuple_key) + " of '" + RelationNameOf(fk.rel_oid) +
            "', which this statement's shape did not resolve before writing "
            "(docs/spec/foreign-keys.md §2a)");
    }

    const std::string column =
        fk.column_no < child.schema.columns.size()
            ? std::string(catalog::NameView(child.schema.columns[fk.column_no].name))
            : std::to_string(fk.column_no);

    switch (resolved) {
        case exec::FkVerdict::kPass:
            return Status::OK();
        case exec::FkVerdict::kBusy:
            // **Reached only by a writer the lock table does not know**
            // since AY-S5: the extraction pass takes the parent row's `S`
            // before it descends, a writer holding the row's `X` refuses
            // that ask, which is a wait, and an `UPDATE` holding its `U` is
            // read as present (CP-S2b). What is left is a dispatcher with no
            // table, where the extraction pass recorded `NoteBlockingWriter`'s
            // poll - or, with one, a busy head the witness refused (a verb
            // placed under the wrong mode, logged there). Retryable: the
            // holder decides and the retry gets a real answer.
            return Status::TxnConflict("row id=" + std::to_string(value.int_val) + " of '" +
                                       RelationNameOf(fk.rel_oid) +
                                       "' is being written by another transaction that has "
                                       "not decided, so the foreign key on '" +
                                       column + "' cannot be checked yet");
        case exec::FkVerdict::kViolation:
            break;
    }
    // **Every absent parent's `S` goes with the violation, whoever took it**
    // (AZ-S5, AZ-R5 as amended 2026-10-02): this one's, and every other the
    // statement resolved as absent, whose rows it never reaches. None
    // protects a row, and kept they refused every insert of those parents
    // until the client's `ROLLBACK` (`foreign-keys.md` §2c says why it is
    // sound). A present parent's `S` stays, and a row `X` this transaction
    // holds is untouched; nothing held is a no-op.
    // **The relation's `IS` stays**: the statement's present parent rows
    // stand under it, and without it a relation `X` could be granted over
    // them.
    // One pass over the ledger, whatever the count (`LockTable::ReleaseIf`).
    if (locks_ != nullptr && scope.txn != nullptr) {
        locks_->ReleaseIf(scope.txn->id(), scope.txn->borrows(),
                          [&](const txn::LockHoldings::Held& h) {
                              if (h.mode != txn::LockMode::kShared ||
                                  h.key.unit != txn::LockUnit::kTuple) {
                                  return false;
                              }
                              const exec::FkVerdict* verdict = held.Find(h.key.rel_oid, h.key.lo);
                              return verdict != nullptr &&
                                     *verdict == exec::FkVerdict::kViolation;
                          });
    }
    // The value as written - a literal's own digits, which a wrapped
    // `int_val` is not - and its byte (a computed value carries its
    // expression's).
    return Status::FkViolation("'" + column + "' references row id=" +
                               exec::FormatValue(0, value) + " of '" +
                               RelationNameOf(fk.rel_oid) + "', which does not exist (byte " +
                               std::to_string(value.byte_offset) + ")");
}

Status CommandDispatcher::CheckNoChildrenBeforeDelete(const catalog::TableAccess& parent,
                                                      std::uint64_t parent_tuple_key,
                                                      const WriteScope& scope) {
    // **Minted here, after the caller holds the parent row's `X`** - the
    // forward hoist's rule from the other side, and load-bearing for the
    // moved-row read (AY-Q8). A child that referenced this parent was
    // written under its `S`, so its writer decided before that grant; a view
    // minted earlier - once per statement, as this was - can see that writer
    // as invisible, and `ResolveThroughUndo` then answers an inserted
    // version "no version" where it references the parent: a `DELETE`
    // reaching row 7 late in its walk, after a child of 7 was inserted and
    // committed and an undecided `UPDATE` moved it off 7, answered "no
    // children", and that `UPDATE`'s rollback restored a child of a
    // deleted parent.
    const txn::ReadView check_view = CheckView(scope);
    // The reference intent and the reverse fan-out retired (AT-S5f); their
    // history is at cf889b63. A child row is a row every core can read, so
    // the walk below sees it: an uncommitted one answers `kBusy` and a
    // committed one `kViolation` (AT-R15, D5).

    // RESTRICT (F2): the first child that still references this row refuses
    // the delete. No action of any kind is taken on the child - v1 never
    // writes to the other relation, which is what CASCADE would start.
    for (const catalog::ForeignKeyRef& fk : parent.fkeys_in) {
        auto child = catalog_.InitTableAccess(fk.rel_oid);
        if (!child.ok()) return child.status();

        exec::FkReverseOptions options;
        if (txn_ != nullptr) options.undo = &txn_->undo();
        const catalog::TableAccess::CabinRef cabin = child.value()->CabinOn(fk.column_no);
        if (cabins_ != nullptr && cabin.id != 0) {
            options.cabins = cabins_;
            options.cabin_id = cabin.id;
        }

        auto outcome = exec::CheckNoChildReferences(page_store_, *child.value(), fk.column_no,
                                                    parent_tuple_key, check_view, options, &budget_);
        if (!outcome.ok()) return outcome.status();

        // A cabin-served check probed one value's set; a walk read the
        // relation filtered on one column. Two different shapes, recorded as
        // what they were.
        RecordFkAccess(outcome.value().served_from_cabin ? exec::AccessKind::kCabinProbe
                                                         : exec::AccessKind::kFilterScan,
                       fk.rel_oid, catalog::ColumnBit(fk.column_no));

        const std::string column =
            fk.column_no < child.value()->schema.columns.size()
                ? std::string(catalog::NameView(child.value()->schema.columns[fk.column_no].name))
                : std::to_string(fk.column_no);

        switch (outcome.value().verdict) {
            case exec::FkVerdict::kPass:
                continue;
            case exec::FkVerdict::kBusy: {
                // **A child writer that holds no `S` on this parent is
                // waited for, not refused** (AY-Q8). A writer that *set*
                // the fk column to this parent - an insert, or an update of
                // the column - holds its `S` since AY-S5, and the row's `X`
                // this statement took before the walk was refused by it.
                // What reaches here is every other undecided writer of a
                // referencing row - a child `DELETE`, an `UPDATE` of other
                // columns or one moving the column off - and its decide is
                // what the answer depends on. The caller parks on it.
                if (outcome.value().busy_trx != 0) {
                    WaitForRowWriter(scope, fk.rel_oid, outcome.value().busy_tuple_key,
                                     outcome.value().busy_trx);
                }
                return Status::TxnConflict("a row of '" + RelationNameOf(fk.rel_oid) +
                                           "' referencing id=" + std::to_string(parent_tuple_key) +
                                           " is being written by another transaction");
            }
            case exec::FkVerdict::kViolation:
                return Status::FkViolation("row id=" + std::to_string(parent_tuple_key) +
                                           " is still referenced by '" +
                                           RelationNameOf(fk.rel_oid) + "." + column + "'");
        }
    }
    return Status::OK();
}

void CommandDispatcher::WaitForRowWriter(const WriteScope& scope, catalog::Oid rel,
                                         std::uint64_t tuple_key, std::uint64_t holder) {
    // **The wake is the row's own, from a probe in `U`** (`foreign-keys.md`
    // §3a, `index.md` §10.2): refused by the writer's `U` or `X`, or by a
    // bulk write's range over the row, it registers the slot that holder's
    // release flips - on the refusing unit, which is why the park names
    // `wake.key`; granted - the writer released in between - it is given
    // back at once, and the grant arm below says what is waited for then.
    // An `S` probe would be admitted by an `UPDATE`'s `U` and re-run the
    // statement until the net. Nothing here outlives the ask, which is why
    // no intention is taken above it.
    //
    // **Not over a `U` or `X` this transaction holds**: the probe would be
    // granted as already covered, adding no record, and the grant arm's
    // release would drop a record the probe never added. An `S` it holds
    // does not skip the probe - the release matches by mode.
    const txn::LockKey unit = txn::LockKey::Tuple(rel, tuple_key);
    if (locks_ != nullptr && scope.txn != nullptr && may_park_ &&
        !scope.txn->borrows().HoldsCovering(unit, txn::LockMode::kUpdate)) {
        std::uint64_t blocker = 0;
        txn::LockWake wake;
        auto took = locks_->TryAcquire(scope.txn->id(), unit, txn::LockMode::kUpdate,
                                       scope.txn->borrows(), &blocker, &wake);
        if (took.ok() && took.value()) {
            locks_->ReleaseOne(scope.txn->id(), unit, txn::LockMode::kUpdate, scope.txn->borrows());
            // **Granted, so the writer has released - and the re-run waits
            // for whatever still hides its decide from a fresh check view**
            // (the operator's ruling of 2026-11-17, `foreign-keys.md` §3a).
            // A commit puts its window entry in before it releases
            // (`FinishCommitBody`), so the lookup finds a committed holder's
            // LSN; none is an abort, whose undo put the earlier version
            // back before its release, or a commit below the floor.
            //
            // - **Committed above the snapshot ceiling**: another commit's
            //   marker caps every mint below it, for up to one `strict`
            //   sync. A re-run now would read the row busy again and be
            //   granted again, with no yield between - until the net, and on
            //   the marker's own core holding off the publish that lifts it.
            //   So the wait is for the ceiling to cover the commit.
            // - **Otherwise decided**: a slot already flipped, and the
            //   statement re-runs at once under a view that sees it.
            // - **Still in flight**, holding nothing on the row: no wake,
            //   and the wait is `IsInFlight`'s poll (`known-gaps.md`, Locks).
            const std::uint64_t committed_at = txn_->visibility().LookupCommit(holder).commit_lsn;
            if (committed_at != txn::kNoCommitLsn && !txn_->CeilingCovers(committed_at)) {
                TakeLockWait(blocking_wake_,
                             DispatchOutcome::LockWait{unit, holder, nullptr, true,
                                                       txn::LockMode::kUpdate, committed_at});
            } else if (!txn_->IsInFlight(holder)) {
                auto flipped = std::make_shared<txn::LockWaitSlot>();
                flipped->ready.store(true, std::memory_order_release);
                TakeLockWait(blocking_wake_,
                             DispatchOutcome::LockWait{unit, holder, std::move(flipped), true,
                                                       txn::LockMode::kUpdate});
            }
        } else if (took.ok() && wake.slot != nullptr) {
            TakeLockWait(blocking_wake_,
                         DispatchOutcome::LockWait{wake.key, blocker != 0 ? blocker : holder,
                                                   std::move(wake.slot), true,
                                                   txn::LockMode::kUpdate});
        }
    }
    // Both callers read latest state and the writer's decide changes it
    // either way, so the re-run is not futile at any level.
    NoteBlockingWriter(scope.txn, holder, tuple_key, RepeatableReadWait::kCapable);
}

StatusOr<catalog::Oid> CommandDispatcher::ResolveCreateNamespace(std::string_view qualifier,
                                                                std::uint32_t byte_offset,
                                                                const Session& session,
                                                                const txn::ReadView* view) {
    // The session's namespace was live at its `USE`; whether it still is,
    // `Catalog::CreateTable` asks under the hold a drop's RESTRICT takes.
    if (qualifier.empty()) return session.default_namespace();
    auto ns = catalog_.FindNamespaceOidByName(qualifier, view);
    if (ns.ok()) {
        // `sys` resolves - it has to, or `sys.tables` would stop naming the
        // views - and creating *into* it is refused here rather than at the
        // catalog, where the message would be about a system relation
        // instead of about the namespace that was written.
        if (catalog::IsSystemNamespace(ns.value())) {
            return Status::InvalidArgument("namespace '" + std::string(qualifier) +
                                            "' is the catalog's and holds no user relation "
                                            "(byte " + std::to_string(byte_offset) + ")");
        }
        return ns.value();
    }
    if (ns.status().code() != StatusCode::kNotFound) return ns.status();
    return Status::NotFound("no namespace named '" + std::string(qualifier) +
                            "' (byte " + std::to_string(byte_offset) +
                            "); CREATE NAMESPACE it first - a namespace is never created by "
                            "being named");
}

std::string CommandDispatcher::RelationNameOf(catalog::Oid oid) {
    // Unfiltered by design (DT3c): this renders a name for an oid the
    // caller already holds, so hiding it would print an empty label
    // rather than protect anything.
    if (auto tables = catalog_.ListTables(); tables.ok()) {
        for (const catalog::SysObjectRow& obj : tables.value()) {
            if (obj.oid == oid) return std::string(catalog::NameView(obj.name));
        }
    }
    return "oid=" + std::to_string(oid);
}

// One parsed column definition as the `sys.columns` row it declares:
// its type resolved and every argument checked, each refusal with its byte.
// `CREATE TABLE`'s and `ALTER TABLE ... ADD COLUMN`'s (BW-R1), so the two
// cannot accept different spellings of one type.
std::optional<DispatchOutcome> CommandDispatcher::ColumnRowOf(const parser::ColumnDef& col,
                                                            std::uint32_t pos,
                                                            catalog::SysColumnRow& row) {
    // A name the catalog's fixed-width field cannot hold is refused, never
    // truncated: `SetName` keeps at most `kCatalogNameMax - 1` bytes, and a
    // truncated name is not the one that was declared - a read of it would
    // miss, and two names sharing their first 63 bytes would be one name.
    if (Status s = NameFitsAt("column", col.name, col.name_byte_offset); !s.ok()) {
        return Refused(s);
    }
    auto type_row = catalog_.ResolveTypeByName(col.type_name);
    if (!type_row.ok()) {
        return Refused(type_row.status());
    }

    // A cabin policy on the tuple key is refused rather than ignored.
    // The tuple key's cabin is the clustered tree (spec §2), so any of the
    // three answers would be a statement about something that cannot
    // exist - and silently dropping the clause would leave an operator
    // believing they had said something.
    if (pos == 0 && col.cabin_policy != catalog::kCabinPolicyUnset) {
        return DispatchOutcome{"ERR the tuple key column '" + col.name +
                    "' takes no cabin policy - the clustered tree is its cabin (byte " +
                    std::to_string(col.cabin_byte_offset) + ")",
                false};
    }
    // Invariant 11 at the surface, with the byte the layout's own
    // defense cannot know: the first column is the tuple key, carried by
    // the Keystone word, which has no NULL encoding.
    if (pos == 0 && !col.notnull) {
        return DispatchOutcome{"ERR the tuple key column '" + col.name +
                    "' cannot be declared NULL - the tuple key is carried by the Keystone "
                    "word, which has no NULL encoding (byte " +
                    std::to_string(col.null_byte_offset) + ")",
                false};
    }

    row = catalog::SysColumnRow{};
    row.pos = pos;
    catalog::SetName(row.name, col.name);
    row.type_val = type_row.value().type_val;
    row.len = type_row.value().len;
    row.notnull = col.notnull;  // D1: NOT NULL unless declared NULL
    row.cabin_policy = col.cabin_policy;

    // ---- The arity refusals, both above the type arms ---------------
    //
    // A type that takes no arguments refuses the ones it was given,
    // rather than dropping them: silently ignoring an argument leaves
    // an operator believing they said something. Both are unreachable
    // through the parser, which decides arity by the type name - so
    // this is the catalog's own defense against a statement that
    // arrived by another door, and the two live together because a
    // third argument-taking type must find one place to extend.
    const bool takes_precision = row.type_val == catalog::kTypeValDecimal ||
                                  row.type_val == catalog::kTypeValDecimalWide;
    const bool takes_width = row.type_val == catalog::kTypeValChar ||
                              row.type_val == catalog::kTypeValVarchar;
    if ((col.has_precision && !takes_precision) || (col.has_width && !takes_width)) {
        return DispatchOutcome{"ERR type '" + col.type_name + "' takes no arguments (byte " +
                    std::to_string(col.type_arg_byte_offset) + ")",
                false};
    }

    // ---- decimal(p, s) (docs/spec/types.md TY2, TY9) ----------------
    //
    // The pair replaces the type's default `len`, which for a decimal
    // was never read as a width - `RowLayout::ColumnWidth` gives every
    // decimal its bytes from its `type_val` alone (catalog/rows.hpp
    // says why the field was free).
    //
    // **The declared precision selects the width, here and only here.**
    // `decimal(p, s)` with p <= 18 is the 8-byte type and with p >= 19
    // the 16-byte one (`kTypeValDecimalWide`) - TY2's separate type,
    // not a widening, so the promotion is a different type_val and a
    // different schema constant, chosen from the one fact the client
    // declared.
    //
    // **`decimal128(p, s)` is not a spelling this code ever sees**:
    // the parser admits a type-argument list for `DECIMAL`, `CHAR`
    // and `VARCHAR` only, so it is refused as taking no arguments.
    // The wide type is reached by `decimal(p, s)` with p >= 19, the
    // promotion above - one type per declaration, by precision.
    if (row.type_val == catalog::kTypeValDecimal ||
        row.type_val == catalog::kTypeValDecimalWide) {
        if (!col.has_precision) {
            // Unreachable through the parser, which refuses a bare
            // `decimal`. Checked anyway: a schema can be built without
            // one, and a decimal with no scale stored is a column whose
            // values have no defined meaning.
            return DispatchOutcome{"ERR column '" + col.name + "' is decimal with no precision or scale",
                    false};
        }
        if (row.type_val == catalog::kTypeValDecimal &&
            col.precision >= exec::kMinDecimalPrecisionWide) {
            row.type_val = catalog::kTypeValDecimalWide;
        }
        Status bounds = row.type_val == catalog::kTypeValDecimalWide
                            ? exec::CheckDecimalWidePrecisionScale(col.precision, col.scale)
                            : exec::CheckDecimalPrecisionScale(col.precision, col.scale);
        if (!bounds.ok()) {
            return DispatchOutcome{ErrorReply(bounds) + " (byte " +
                        std::to_string(col.type_byte_offset) + ")",
                    false};
        }
        row.len = catalog::PackDecimalLen(static_cast<std::uint8_t>(col.precision),
                                          static_cast<std::uint8_t>(col.scale));
    } else if (row.type_val == catalog::kTypeValChar) {
        // ---- char(N) / varchar(N) --------------------------------
        //
        // **The two say different things with one number**, and the
        // difference is the whole design:
        //
        //   char(N)     N is the cell. The value lives in exactly
        //               those bytes or is refused.
        //   varchar(N)  N is *this column's* kds.inline_cell_width -
        //               a width, not a cap. It is therefore
        //               validated by the instance setting's own
        //               validator and never by a second one, which
        //               is the operator's rule and the reason no
        //               `max_inline_char_size` exists.
        if (col.has_width) {
            if (col.width == 0) {
                return DispatchOutcome{"ERR column '" + col.name +
                            "' cannot be char(0) - every column must occupy bytes (byte " +
                            std::to_string(col.type_arg_byte_offset) + ")",
                        false};
            }
            row.len = col.width;
        }
        // Nothing said: `char` is `char(1)`, which is the sys.types
        // default already in `row.len` and what the standard means
        // by a bare `char`. Not refused the way a bare `decimal` is
        // - that refusal guards a silent decision about what a
        // stored value *means*, and char(1) decides nothing.
    } else if (row.type_val == catalog::kTypeValVarchar) {
        if (col.has_width) {
            if (Status s = storage::CheckInlineCellWidth(col.width); !s.ok()) {
                // Through `ErrorReply` like every other refusal in
                // this file: the width validator answers
                // InvalidArgument today, which renders bare, so the
                // line is unchanged - but a coded refusal reaching
                // this one path bare is exactly the hole the rest of
                // the file just closed.
                return DispatchOutcome{ErrorReply(s.WithContext("column '" + col.name + "'")) + " (byte " +
                            std::to_string(col.type_arg_byte_offset) + ")",
                        false};
            }
            row.len = col.width;
        }
        // Nothing said: `len` stays 0, which is what every varchar
        // column written before this version carries and what it has
        // always meant - the instance's pinned width. That is the
        // whole compatibility story; no file changes, no bump.
    }

    return std::nullopt;
}

DispatchOutcome CommandDispatcher::HandleCreateTableSql(std::string_view line,
                                                        Session& session) {
    return InDdlStatement(session, [&](WriteScope& scope) -> DispatchOutcome {
        auto parsed = parser::Parse(line);
        if (!parsed.ok()) {
            return Refused(parsed.status());
        }
        if (!std::holds_alternative<parser::CreateTableStmt>(parsed.value())) {
            return {"ERR expected a CREATE TABLE statement", false};
        }
        auto& stmt = std::get<parser::CreateTableStmt>(parsed.value());

        // A relation name the catalog's fixed-width field cannot hold is
        // refused, never stored truncated - `ColumnRowOf`'s rule for a
        // column, and for its reason: the name checks below compare the
        // written spelling against the stored bytes, so a truncated name
        // would be found by neither and admitted twice (the audit's G27).
        // `Catalog::CreateTable` refuses it too; this is the byte.
        if (Status s = NameFitsAt("table", stmt.table_name, stmt.table_byte_offset); !s.ok()) {
            return Refused(s);
        }

        // The qualifier decides the namespace; an unqualified name lands in
        // the session's (`USE`, namespace.md NS7). A named namespace must
        // already exist, because implicit creation is what makes a typo
        // indistinguishable from an intent (AF-6, shape (a) over (b)).
        //
        // **Resolved before the name-collision check below**, which asks
        // for the name in that namespace alone (NS6).
        auto create_ns = ResolveNames(session, [&](const txn::ReadView* v) {
            return ResolveCreateNamespace(stmt.schema, stmt.table_byte_offset, session, v);
        });
        if (!create_ns.ok()) {
            return Refused(create_ns.status());
        }

        // The duplicate check, answered early so a taken name costs no type
        // resolution and no foreign-key lookup; `ExistingRelationReply` says
        // why it is unfiltered and why it is not the answer that binds.
        if (auto exists = ExistingRelationReply(create_ns.value(), stmt.table_name);
            exists.has_value()) {
            return *exists;
        }

        // Resolve each column's parsed type_name against sys.types - the
        // stand-in type registry (Catalog::ResolveTypeByName(), see its
        // comment) - before touching storage, so a bad type name fails clean
        // with nothing created.
        // ---- The primary key (DN-D3, DN-D5, DN-Q13 (c); DR-S3d) ------------
        //
        // One, written as a column's suffix or as a constraint in the list,
        // on either kind of relation. A single `int64` is the relation's
        // Keystone and is declared first: on a btree that is the relation as
        // it always was, the keyword a spelling of it (DR-R9). Any other key
        // is a key over a hidden Keystone (DR-R2): on a btree whose key
        // embeds, the Keystone id itself (`exec/embedded_key.hpp`); else a
        // unique index beside it. A heap with no key has a hidden Keystone
        // too; a btree with none has its first column, as always.
        std::vector<std::size_t> primary;  // declared column indexes, in key order
        std::uint32_t primary_at = stmt.primary_key_byte_offset;
        for (std::size_t i = 0; i < stmt.columns.size(); ++i) {
            const std::uint32_t at = stmt.columns[i].primary_key_byte_offset;
            if (at == 0) continue;
            if (primary_at != 0) {
                return Refused(Status::InvalidArgument(
                    "a relation has one primary key and this is a second (byte " +
                    std::to_string(at) + ")"));
            }
            primary_at = at;
            primary.push_back(i);
        }
        for (std::size_t k = 0; k < stmt.primary_key_columns.size(); ++k) {
            const std::string& name = stmt.primary_key_columns[k];
            const std::uint32_t at = stmt.primary_key_column_offsets[k];
            std::optional<std::size_t> found;
            for (std::size_t i = 0; i < stmt.columns.size(); ++i) {
                if (catalog::ColumnNamesCollide(stmt.columns[i].name, name)) found = i;
            }
            if (!found.has_value()) {
                return Refused(Status::NotFound("PRIMARY KEY names column '" + name +
                                                "', which this relation does not declare (byte " +
                                                std::to_string(at) + ")"));
            }
            if (std::find(primary.begin(), primary.end(), *found) != primary.end()) {
                return Refused(Status::InvalidArgument("PRIMARY KEY names column '" + name +
                                                       "' twice (byte " + std::to_string(at) +
                                                       ")"));
            }
            primary.push_back(*found);
        }
        // Before the Keystone probe, which builds the column at position 0
        // and would refuse its NULL as a tuple key's - which it may not be.
        for (std::size_t i : primary) {
            if (!stmt.columns[i].notnull) {
                return Refused(Status::InvalidArgument(
                    "primary key column '" + stmt.columns[i].name + "' is declared NULL (byte " +
                    std::to_string(stmt.columns[i].null_byte_offset) +
                    "); a primary key is never NULL"));
            }
        }
        // Four columns at most, on either kind: what a unique index keys
        // (`kMaxIndexKeyColumns`) and what an embedded key's row names
        // (`kMaxEmbeddedKeyColumns`). Here, at the key's byte, not at the
        // index's or the catalog's door, which carry none.
        static_assert(catalog::kMaxEmbeddedKeyColumns == catalog::kMaxIndexKeyColumns);
        if (primary.size() > catalog::kMaxIndexKeyColumns) {
            return Refused(Status::InvalidArgument(
                "a primary key has at most " + std::to_string(catalog::kMaxIndexKeyColumns) +
                " columns and this names " + std::to_string(primary.size()) + " (byte " +
                std::to_string(primary_at) + ")"));
        }
        bool keystone_declared = false;
        if (primary.size() == 1) {
            catalog::SysColumnRow probe{};
            if (auto refused = ColumnRowOf(stmt.columns[primary.front()], 0, probe);
                refused.has_value()) {
                return *refused;
            }
            keystone_declared = probe.type_val == catalog::kTypeValInt64;
            if (keystone_declared && primary.front() != 0) {
                return Refused(Status::InvalidArgument(
                    "a single int64 primary key is the relation's Keystone, which is declared "
                    "first (byte " + std::to_string(primary_at) + ")"));
            }
        }

        catalog::Schema schema;
        schema.spare_slots = stmt.spare_slots;
        // The Keystone is the engine's hidden column 0 unless a single
        // `int64` primary key declared first is it (DN-D5) or, on a btree,
        // no key is declared and the first column is it; so the declared
        // columns of a hidden-Keystone relation start at position 1.
        const bool hidden_keystone = !keystone_declared && (stmt.heap || !primary.empty());
        if (hidden_keystone) schema.columns.push_back(catalog::HiddenTupleKeyColumn());
        const std::size_t first_declared = schema.columns.size();
        std::uint32_t pos = static_cast<std::uint32_t>(first_declared);
        for (const auto& col : stmt.columns) {
            catalog::SysColumnRow row{};
            if (auto refused = ColumnRowOf(col, pos++, row); refused.has_value()) return *refused;
            // Column names are unique ignoring case
            // (`catalog::ColumnNamesCollide`); the later name is the one
            // refused, at its byte. `Catalog::CreateTable` asks again. Stored
            // name against stored name - the comparison the catalog makes -
            // though `ColumnRowOf` refusing an unstorable length makes each
            // the name as written.
            for (const catalog::SysColumnRow& earlier : schema.columns) {
                if (catalog::ColumnNamesCollide(catalog::NameView(earlier.name),
                                                catalog::NameView(row.name))) {
                    const Status s = Status::InvalidArgument(
                        "column '" + col.name + "' repeats column '" +
                        std::string(catalog::NameView(earlier.name)) +
                        "' (names are unique ignoring case) (byte " +
                        std::to_string(col.name_byte_offset) + ")");
                    return Refused(s);
                }
            }
            schema.columns.push_back(row);
        }

        // **A btree's key that embeds is the Keystone id** (DR-S3e, DR-Q7 (a)
        // as revised; `exec::KeyEmbeds`): decided here, once, from the
        // declaration alone, and fixed for the relation's life (DR-R12). Any
        // other key that is not the Keystone is a unique index, made below.
        std::vector<std::uint16_t> key_positions;
        if (hidden_keystone) {
            std::vector<catalog::SysColumnRow> key_columns;
            for (std::size_t i : primary) {
                key_positions.push_back(static_cast<std::uint16_t>(first_declared + i));
                key_columns.push_back(schema.columns[first_declared + i]);
            }
            // `KeyEmbeds` has asked every position (a key column past 255
            // does not embed and the key is indexed), so no `push_back`
            // here is refused.
            if (!stmt.heap && catalog::KeyEmbeds(key_columns)) {
                for (const std::uint16_t pos : key_positions) {
                    (void)schema.embedded_key.push_back(pos);
                }
                schema.key_form = catalog::kKeyFormEmbedded;
            } else if (!stmt.heap) {
                // **Any other key on a btree is hashed** (DR-S3f, DR-Q11 on
                // the operator's bar): the unique index made below, and a
                // row placed at its key's home where that is free.
                schema.key_form = catalog::kKeyFormHashed;
            }
        }

        // ---- REFERENCES, checked before anything is created -----------------
        //
        // A foreign key is a **constraint**, so it does not get the Cabin's
        // treatment below, where a failure is reported as a warning and the
        // table is created anyway: a relation that says REFERENCES and enforces
        // nothing is worse than a refused CREATE TABLE, and there is no DROP
        // TABLE to undo one with. Everything decidable without the child
        // relation existing is therefore decided here, with nothing written.
        struct PendingForeignKey {
            std::uint16_t column_no;
            catalog::Oid parent_oid;
            std::string parent_name;
        };
        std::vector<PendingForeignKey> pending_fkeys;

        for (std::size_t i = 0; i < stmt.columns.size(); ++i) {
            const parser::ColumnDef& col = stmt.columns[i];
            if (col.references_table.empty()) continue;

            // A reference to the relation this statement creates is refused
            // by name (`catalog::RefuseSelfReference`), ahead of the lookup,
            // which would answer that no such relation exists.
            if (col.references_table == stmt.table_name) {
                auto references_ns =
                    col.references_schema.empty()
                        ? StatusOr<catalog::Oid>(session.default_namespace())
                        : ResolveNames(session, [&](const txn::ReadView* v) {
                              return catalog_.FindNamespaceOidByName(col.references_schema, v);
                          });
                if (references_ns.ok() && references_ns.value() == create_ns.value()) {
                    // The byte inside the status, which is what KWP sends.
                    const Status refused = catalog::RefuseSelfReference(col.name);
                    const Status s = refused.WithMessage(
                        refused.message() + " (byte " +
                        std::to_string(col.references_byte_offset) + ")");
                    return Refused(s);
                }
            }

            // Under the session's view (DT3c): a child may reference a parent
            // its own transaction created, and may not reference one another
            // transaction has not committed.
            // `REFERENCES orders.customer` names where the parent lives; an
            // unqualified parent is in the session's namespace (NS5).
            auto parent_oid = ResolveNames(session, [&](const txn::ReadView* v) {
                return catalog_.ResolveRelation(col.references_schema, col.references_table,
                                                session.default_namespace(),
                                                col.references_byte_offset, v);
            });
            if (!parent_oid.ok()) {
                return Refused(parent_oid.status());
            }
            // The parent's `IS`, held to the decide (BF-Q11 (a)), taken as
            // soon as the parent is named and before anything is written,
            // so a refusal leaves no rows and a wait can re-run: a drop of
            // the parent holding `X` refuses this create, and one arriving
            // after waits for it and then finds the foreign key on its
            // second RESTRICT ask. A drop that committed between the lookup
            // above and this grant is not closed here; the pages stay
            // allocated while this statement runs (BF-R9's epoch), and a
            // later bind of the dangling parent is refused (BF-R10).
            if (std::optional<Status> held =
                    BorrowRelationForDdl(scope.txn, parent_oid.value(), /*poisons=*/true,
                                         txn::LockMode::kIntentionShared);
                held.has_value()) {
                return Refused(*held);
            }
            auto parent = catalog_.InitTableAccess(parent_oid.value());
            if (!parent.ok()) {
                return Refused(parent.status());
            }

            // The shared declaration checks (catalog/foreign_key.hpp) - the same
            // ones Catalog::CreateForeignKey() applies at the door, so a
            // declaration cannot pass here and fail there.
            if (Status s = catalog::CheckForeignKeyDeclaration(
                    *parent.value(), schema.columns[first_declared + i],
                    static_cast<std::uint16_t>(first_declared + i));
                !s.ok()) {
                return {ErrorReply(s) + " (byte " +
                            std::to_string(col.references_byte_offset) + ")",
                        false};
            }
            pending_fkeys.push_back(PendingForeignKey{static_cast<std::uint16_t>(first_declared + i),
                                                      parent_oid.value(), col.references_table});
        }

        // ---- Storage (docs/spec/heap-and-tuple.md §4.1) --------------------------
        //
        // A btree or a heap, by the statement's word. There is no key mode
        // (removed 2026-08-25): how the Keystone id is chosen is the key
        // form above, a fact of the declaration.

        DdlScope ddl = DdlScopeFor(scope);
        catalog::Catalog::PendingReclaim made;
        auto oid = catalog_.CreateTable(create_ns.value(), stmt.table_name, schema, ddl.trx_id,
                                        ddl.sink(),
                                        stmt.heap ? catalog::ClusteredType::kHeap
                                                  : catalog::ClusteredType::kBtree,
                                        &made);
        // DV-S2: owed at the decide unless it commits a create that stood.
        if (reclaim_queue_ != nullptr && scope.txn != nullptr && made.oid != 0) {
            owed_creates_.push_back(OwedCreate{scope.txn->id(), made, !oid.ok()});
        }
        // Registered before the status is read: a create that failed partway
        // still left rows on the page, and those are exactly the rows a
        // rollback has to retire.
        const bool wrote_rows = !ddl.written.empty();
        NoteDdlRows(ddl);
        if (!oid.ok()) {
            // The name taken by another core between the early check and
            // the catalog's held one (AT-S17): the reply a second arrival
            // gets, `EXISTS`, which is not an `ERR` and poisons nothing -
            // and only while nothing was written, since a non-`ERR` reply
            // lets autocommit commit whatever was.
            if (oid.status().code() == StatusCode::kAlreadyExists && !wrote_rows) {
                if (auto exists = ExistingRelationReply(create_ns.value(), stmt.table_name);
                    exists.has_value()) {
                    return *exists;
                }
            }
            return Refused(oid.status());
        }

        // ---- The relation's own indexes, in its transaction (DN-Q2 (a), DN-D3)
        //
        // A heap's Keystone index first, then - on either kind - a primary
        // key that is neither the Keystone nor embedded in it as a unique
        // index. Both named `$...` - a parameter's spelling, which no
        // statement can write but `PURGE INDEX` (DR-Q21) - so neither is
        // dropped, rebuilt or shadowed by name.
        if (stmt.heap || (!key_positions.empty() && schema.embedded_key.empty())) {
            const auto index_of = [&](std::string name, std::vector<std::uint16_t> cols,
                                      std::uint8_t flags) -> Status {
                catalog::CatalogRowRef written;
                auto made = exec::CreateEmptyIndex(catalog_, page_store_, wal_, oid.value(),
                                                   std::move(name), std::move(cols), flags,
                                                   ddl.trx_id, &written);
                if (written.page_id != kInvalidPageId) NoteRowWritten(ddl, written);
                return made.ok() ? Status::OK() : made.status();
            };
            Status made = stmt.heap
                              ? index_of("$keystone_" + std::to_string(oid.value()), {0},
                                         catalog::kIndexFlagUnique | catalog::kIndexFlagKeystone)
                              : Status::OK();
            if (made.ok() && !key_positions.empty() && schema.embedded_key.empty()) {
                made = index_of(catalog::PrimaryKeyIndexName(oid.value()), key_positions,
                                catalog::kIndexFlagUnique);
            }
            if (!made.ok()) {
                return {"ERR CREATE TABLE '" + stmt.table_name +
                            "' failed: its index: " + made.message(),
                        false};
            }
        }

        // The constraints, now that there is a child relation to hang them on.
        // What can still fail here is catalog I/O. Since D2 the ERR
        // makes FinishDdlStatement abort the statement's transaction, so
        // the relation's own rows are taken back - the message must not
        // claim otherwise. **Each sys.fkeys row is on the trail too** (the
        // audit's G20): left off it, a ROLLBACK kept the row naming a child
        // that no longer exists, and every DELETE and DROP of the parent was
        // refused for good, while a crash's undo retired it. The cross-owner
        // foreign-key notice retired (AT-S5f, AT-S9); its history is at
        // cf889b63.
        for (const PendingForeignKey& fk : pending_fkeys) {
            catalog::CatalogRowRef written;
            auto created = catalog_.CreateForeignKey(oid.value(), fk.column_no, fk.parent_oid,
                                                     ddl.trx_id, &written);
            // Before the status: a row logged before a later failure is
            // still the rollback's to retire.
            NoteRowWritten(ddl, written);
            if (!created.ok()) {
                // No survival claim in either direction: autocommit's
                // abort takes the relation back, an explicit transaction
                // keeps it until ROLLBACK (§6's per-transaction failure
                // atomicity) - a message asserting either would be false
                // in the other arm.
                return {"ERR CREATE TABLE '" + stmt.table_name +
                            "' failed: foreign key on column " +
                            std::to_string(fk.column_no) + " referencing '" + fk.parent_name +
                            "': " + created.status().message(),
                        false};
            }
        }

        // ---- `CABIN` on a column creates one now (docs/spec/cabin.md) -------
        //
        // The policy is enforced at exactly two moments, and this is the first:
        // an *enabled* column gets its Cabin as part of the CREATE TABLE that
        // declared it. The second is `Catalog::CreateCabin`, which refuses a
        // *disabled* column whoever asks.
        //
        // `kCabinPolicyAuto` does nothing here, by design: CREATE TABLE never
        // decides for the engine. The engine's decision is the cabin
        // optimizer's, made later and only while it is on (`rows.hpp`) - so
        // auto never quietly behaves like `enabled`.
        //
        // A failure here does not fail the CREATE TABLE. The relation exists and
        // is correct; what is missing is an accelerator, so it is a warning.
        // The row is the CREATE TABLE's own, on its trail, so a ROLLBACK
        // retires it with the relation.
        std::vector<std::string> warnings;
        for (const catalog::SysColumnRow& col : schema.columns) {
            if (catalog::EffectiveCabinPolicy(col.cabin_policy) != catalog::kCabinPolicyEnabled) {
                continue;
            }
            catalog::CatalogRowRef written;
            auto cabin = catalog_.CreateCabin(oid.value(), static_cast<std::uint16_t>(col.pos),
                                               catalog::kCabinOriginUser, ddl.trx_id, &written);
            // Before the status: a row logged before a later failure is
            // still the rollback's to retire.
            NoteRowWritten(ddl, written);
            if (!cabin.ok()) {
                warnings.push_back("column '" + std::string(catalog::NameView(col.name)) +
                                   "' asked for a cabin and did not get one: " +
                                   cabin.status().message());
            }
        }
        // Info: DDL is rare and changes the shape of everything after it, so
        // it belongs in a default-level log even though ordinary writes do not.
        if (logging(LogLevel::kInfo)) {
            log_->Info("ddl", "created table '" + std::string(stmt.table_name) +
                                  "' oid=" + std::to_string(oid.value()) +
                                  " columns=" + std::to_string(schema.columns.size()));
        }
        std::ostringstream created;
        created << "CREATED oid=" << oid.value();
        for (const std::string& warning : warnings) {
            created << "\\n" << "WARN " << warning;
        }
        return {created.str(), false};
    });
}

Status CommandDispatcher::LogIndexWrites(const std::vector<exec::IndexWrite>& writes,
                                         std::uint64_t txn_id) {
    for (const exec::IndexWrite& write : writes) {
        if (Status s = LogIndexWrite(write, txn_id); !s.ok()) return s;
    }
    return Status::OK();
}

// An index split's record holds every page it wrote and the anchor, under
// the stream's bound (`storage::LogBtreeSplit`'s size rule, for the index's
// own cap).
static_assert(index::kMaxIndexChanges + 1 <= wal::kMaxBtreeSplitPages);

Status CommandDispatcher::LogIndexWrite(const exec::IndexWrite& write, std::uint64_t txn_id) {
    if (wal_ == nullptr) return Status::OK();
    // A split's pages take one BTREE_SPLIT and **no** INDEX_INSERT: the
    // images are taken after the entry is in, so emitting both would apply
    // it twice. The clustered tree's record, for the clustered tree's
    // reason - one record replays whole or not at all, where a run of
    // FULL_PAGE_IMAGEs could end between a divided leaf and the parent that
    // routes to its new half - and a root the split grew rides in it
    // (`LogTreeSplit`).
    if (!write.restructured.empty()) {
        return LogTreeSplit(write.restructured, write.held, txn_id, write.rel_oid,
                            write.index_oid, write.new_root, write.anchor_page_id,
                            write.anchor_pin);
    }

    std::vector<std::byte> buf(wal::kIndexInsertFixedSize + write.entry.size());
    const wal::IndexInsertPayload fields{write.slot,
                                         static_cast<std::uint16_t>(write.entry.size())};
    if (auto n = wal::EncodeIndexInsert(buf, fields, write.entry); !n.ok()) {
        return n.status();
    }
    auto rec = wal_->Append(
        wal::RecordSpec{wal::RecordType::kIndexInsert, txn_id, write.page_id}, buf);
    if (!rec.ok()) return rec.status();
    return page_store_.StampPageLsn(write.page_id, rec.value());
}

std::function<Status(const exec::AppendedSpill&)> CommandDispatcher::SpillLogFor(
    const WriteScope& scope, std::uint32_t rel_oid, std::uint64_t tuple_key) {
    if (scope.txn == nullptr) return nullptr;
    const std::uint64_t txn_id = scope.txn->id();
    return [this, &scope, rel_oid, tuple_key, txn_id](const exec::AppendedSpill& spill) -> Status {
        // RV3's order: the undo record that can release the value, then the
        // records that make it durable. **Logged even when the undo record
        // failed**: the append already wrote the page - a created page, the
        // link to it, the slot - and left unlogged, the next append into the
        // chain logs against a page redo never built, which refuses the mount.
        // Logged, the value is one leaked slot no row names and no undo
        // record releases.
        const Status noted = txn_->NoteVarHeapAppend(*scope.txn, rel_oid, spill.ptr.page_id,
                                                     spill.ptr.slot, tuple_key);
        const Status logged = exec::LogSpill(wal_, page_store_, spill, txn_id, rel_oid);
        return noted.ok() ? logged : noted;
    };
}

exec::IndexWriteLog CommandDispatcher::IndexWriteLogFor(const WriteScope& scope,
                                                        std::vector<exec::IndexWrite>& pending) {
    if (wal_ == nullptr) return nullptr;
    if (scope.txn != nullptr) {
        const std::uint64_t txn_id = scope.txn->id();
        return [this, txn_id](const exec::IndexWrite& write) {
            return LogIndexWrite(write, txn_id);
        };
    }
    // Collected for `LogInsert`, which logs them under the transaction it
    // opens - but not every exit reaches it (an UPDATE never does, and an
    // INSERT's take-back exits before it), so a root a split grew is
    // published here with its own ANCHOR_UPDATE, as it was before the root
    // rode in the split's record, and the copy kept carries none.
    return [this, &pending](const exec::IndexWrite& write) -> Status {
        if (write.new_root != kInvalidPageId) {
            if (Status s = catalog_.PublishRoot(write.rel_oid, write.index_oid,
                                                write.new_root, write.anchor_page_id);
                !s.ok()) {
                return s.WithContext("republishing the root of index " +
                                     std::to_string(write.index_oid));
            }
        }
        exec::IndexWrite& kept = pending.emplace_back(write);
        kept.new_root = kInvalidPageId;
        // The pin and the holds die with the insert's result.
        kept.anchor_pin = nullptr;
        kept.held = {};
        return Status::OK();
    };
}

// The durability a statement with no commit record owes its
// acknowledgement (workplan-rv3-catalog-recovery.md's remainder round):
// assertion, cabin and ALTER DDL write no commit record of their own, so
// nothing ever synced their records - an acknowledged CREATE ASSERTION
// could die with the WAL buffer, which is the durability promise broken.
//
// **D2 syncs here too, and that is not a policy choice.** `wal.md` §1 gives
// D2 the same durability point as D1 ("D1/D2 differ only in batching,
// never in the durability point"), and D2 is the default class. D2's
// batching lives in `pending_commit_lsn_`, which is keyed
// to a registered group commit (`DrainOnce` syncs only when
// `pending_group_commits_ > 0`); a statement with no commit record has
// nothing to register, so the honest way to keep D2's point is to sync.
// DDL is rare, so what that costs is one fsync per declaration.
// D3 keeps its loss window, exactly as it does for DML.
Status CommandDispatcher::AwaitDdlDurability() {
    if (wal_ == nullptr || effective_durability_ == wal::DurabilityClass::kRelaxed) {
        return Status::OK();
    }
    return wal_->SyncAll();
}

Status CommandDispatcher::LogInsert(storage::InsertPlacement& placed,
                                    std::span<const std::byte> tuple, std::uint64_t trx_id,
                                    std::uint64_t owner_oid, PageId anchor_page_id,
                                    const std::vector<exec::AppendedSpill>& spills,
                                    const std::vector<exec::IndexWrite>& index_writes,
                                    bool own_txn, bool heap_rel) {
    if (wal_ == nullptr) {
        // Nothing to log, and a root the split grew is published all the
        // same.
        return placed.restructured()
                   ? LogSplit(placed, wal::kNoTxnId, owner_oid, anchor_page_id)
                   : Status::OK();
    }

    // `own_txn` is false once a TransactionManager runs the transaction:
    // it already appended TXN_BEGIN at Begin() and will append TXN_COMMIT
    // at Commit(), so emitting a second pair here would describe two
    // transactions where one happened - and recovery would believe it.
    const std::uint64_t txn_id = own_txn ? next_txn_id_++ : trx_id;
    if (own_txn) {
        if (auto begun = wal_->Append(wal::RecordSpec{wal::RecordType::kTxnBegin, txn_id});
            !begun.ok()) {
            return begun.status();
        }
    }

    // **A B+ tree leaf logs one record for the row** (BD-R3 E2, BD-R12):
    // a BTREE_SPLIT carrying every page the split wrote, the row already in
    // whichever leaf took it, or a BTREE_INSERT naming the slot the row was
    // placed at. Either comes after the row's spills and index entries.

    // The var-heap values this tuple points at, before the tuple itself.
    // That order is the whole of the var-heap's recovery story (spec
    // section 5): a replay must never reach a cell whose pointer resolves
    // to nothing, and the reverse failure - a value with no tuple - is an
    // unreferenced value purge collects.
    if (Status s = exec::LogSpills(wal_, page_store_, spills, txn_id, owner_oid); !s.ok()) return s;

    // The index entries this row is now reachable through, before the row
    // itself (docs/spec/index.md §12.1). Same direction as the var-heap
    // above, reached from the opposite pointer: a dangling entry is dropped
    // by verification, a row with no entry is lost.
    if (Status s = LogIndexWrites(index_writes, txn_id); !s.ok()) return s;

    if (placed.restructured()) {
        // The split's one record, which carries the row: no insert record
        // follows it, as an index split logs no INDEX_INSERT.
        if (Status s = LogSplit(placed, txn_id, owner_oid, anchor_page_id);
            !s.ok()) {
            return s;
        }
    } else {
        // undo_ptr 0: an insert supersedes no version, so its undo chain
        // ends at itself (wal.md section 5.1).
        std::vector<std::byte> payload(wal::kHeapWriteFixedSize + tuple.size());
        const wal::HeapWritePayload fields{trx_id, /*undo_ptr=*/0, placed.slot,
                                           static_cast<std::uint16_t>(tuple.size())};
        if (auto n = wal::EncodeHeapWrite(payload, fields, tuple); !n.ok()) return n.status();

        // A heap's row is a HEAP_INSERT at its slot (DN): an append, or a
        // freed slot taken again, which redo replays through `ReuseSlot`.
        auto rec = wal_->Append(
            wal::RecordSpec{heap_rel ? wal::RecordType::kHeapInsert : wal::RecordType::kBtreeInsert,
                            txn_id, placed.page_id},
            payload);
        if (!rec.ok()) return rec.status();
        if (Status s = page_store_.StampPageLsn(placed.page_id, rec.value()); !s.ok()) return s;
    }

    // Every record naming a page this insert holds is appended and stamped,
    // so the holds go - here, and not at the caller's return: an own
    // transaction's commit below may wait on durability, which never runs
    // under a latch.
    placed.held.clear();

    // The commit and its wait belong to whoever owns the transaction. When
    // a manager does, EndWrite() performs both.
    if (!own_txn) return Status::OK();

    auto commit = wal_->Commit(txn_id, effective_durability_);
    if (!commit.ok()) return commit.status();

    // kStrict already synced inside Commit(). kGroup did not: it staged
    // the commit for the next drain, and the acknowledgement owed to the
    // client is "durable", so the wait happens here. With one connection
    // the batch is always this one commit and the drain is one sync - the
    // batching only pays off once concurrent committers exist to fill it
    // (manager.hpp). kRelaxed waits for nothing by definition.
    if (effective_durability_ == wal::DurabilityClass::kGroup &&
        !wal_->IsDurable(commit.value())) {
        pending_commit_lsn_ = commit.value();
    }
    return Status::OK();
}

Status CommandDispatcher::LogSplit(storage::InsertPlacement& placed, std::uint64_t txn_id,
                                   catalog::Oid oid, PageId anchor_page_id) {
    return LogTreeSplit(placed.changes(), placed.held, txn_id, oid, /*index_oid=*/0,
                        placed.new_root, anchor_page_id, &placed.anchor);
}

Status CommandDispatcher::LogTreeSplit(std::span<const PageId> pages,
                                       std::span<const storage::PageRef> held,
                                       std::uint64_t txn_id,
                                       catalog::Oid rel_oid, std::uint64_t index_oid,
                                       PageId new_root, PageId anchor_page_id,
                                       storage::UnlatchedPin* anchor_pin) {
    // The anchor is taken after every page the split wrote and dropped
    // first. The pages it then latches beside it are ones the split created,
    // which nothing reaches but through a page already held.
    std::optional<storage::PageRef> anchor;
    Status refused = Status::OK();
    if (new_root != kInvalidPageId) {
        // A hit on the split's pinned frame; the staging's hold makes the pin
        // redundant, and dropping it keeps the images below under the ceiling.
        auto staged = catalog_.StageAnchorRoot(anchor_page_id, rel_oid, index_oid, new_root);
        if (anchor_pin != nullptr) anchor_pin->Release();
        if (staged.ok()) {
            anchor.emplace(std::move(staged.value()));
        } else {
            refused = staged.status();
        }
    }
    // A refused staging still logs the split: its pages are written either
    // way, and a split no record describes refuses the next mount
    // (`wal.md` §6). Only the root goes unpublished, and the error says so.
    if (Status s = storage::LogBtreeSplit(wal_, page_store_, txn_id, pages, held,
                                          anchor.has_value() ? &*anchor : nullptr);
        !s.ok()) {
        return s;
    }
    if (!refused.ok()) {
        if (logging(LogLevel::kError)) {
            log_->Error("btree", "relation oid " + std::to_string(rel_oid) + " index oid " +
                                     std::to_string(index_oid) +
                                     " grew a level but its root could not be repointed at page " +
                                     std::to_string(new_root) + ": " + refused.message());
        }
        return refused;
    }
    if (!anchor.has_value()) return Status::OK();
    anchor.reset();
    catalog_.AdoptRoot(rel_oid, index_oid, new_root);
    return Status::OK();
}

DispatchOutcome CommandDispatcher::HandleInsert(std::string_view line, Session& session) {
    // The write scope is opened before anything is parsed, so that a
    // statement inside an explicit transaction re-mints its read view at
    // the same boundary a SELECT does.
    // ErrorReply, not a bare "ERR ": a refusal here carries the wire's
    // `retryable=1` where its code is retryable, which is what a client's
    // retry loop reads.
    auto opened = BeginWrite(session);
    if (!opened.ok()) return Refused(opened.status());
    WriteScope scope = opened.value();
    // **One context for the statement** (`functions.hpp`): the values, an
    // `INSERT ... SELECT`'s source, every `ON CONFLICT` update arm and the
    // RETURNING list read one `NOW()`.
    const exec::StatementContext context = StatementContextFor(session);

    return FinishWrite(session, scope,
                       WithReturning(line, session, scope, InsertInner(line, scope, context),
                                     context),
                       stats::RelationWrite::kInsert);
}

DispatchOutcome CommandDispatcher::FinishWrite(Session& session, WriteScope& scope,
                                               DispatchOutcome out, stats::RelationWrite kind) {
    EndWriteWith(session, scope, out);
    // `sys.relation_stats`' count (BO-S6), once the statement has answered.
    if (out.response.rfind("ERR ", 0) != 0) {
        stats::RelationStats::Record(core_id_, out.written_oid, kind, out.rows_affected);
    }
    return out;
}

void CommandDispatcher::EndWriteWith(Session& session, WriteScope& scope, DispatchOutcome& out) {
    // The reply is the verdict, which is the same rule Dispatch() itself
    // applies one level up. A statement that answered ERR did not happen as
    // far as the client is concerned, so an autocommit scope unwinds it.
    const bool failed = out.response.rfind("ERR ", 0) == 0;
    const Status verdict = failed ? Status::InvalidArgument(out.response) : Status::OK();
    if (Status s = EndWrite(session, scope, verdict); !s.ok() && !failed) out = Refused(s);
}

Status CommandDispatcher::CheckWriteAdmission(const catalog::TableAccess& access) {
    // **Nothing here asks about a core.** The write-affinity check and its
    // range resolution retired (AT-S9); their history is at cf889b63.
    //
    // **`CannotEnforce` stays**, with its *measured* failure
    // (`bench/v2.2.0/results-shipping-part-a-*` Finding 2, a second row in
    // a group under `CHECK COUNT(*) <= 1`): an
    // assertion the instance knows of and could not revive at this mount
    // refuses the relation's writes on every core, there being one registry
    // since AT-S5d. What reaches it is a revive that failed, a mount whose
    // snapshots do not cover the base (`server/mount_recovery.cpp`), or a
    // checkpoint no snapshot run could carry the cabin for (AZ-S3), which
    // can land mid-statement - so the admissions ask again per row.
    if (enforcer_->CannotEnforce(access.oid)) return exec::AssertionEnforcer::CannotEnforceRefusal();
    return Status::OK();
}

namespace {

// **One renderer per output shape** (R4-A/AG3). A second formatter here would be exactly the drift
// the local renderer's own warning names: a sorted reply rendering a DATE
// as an epoch day because one of two copies forgot
// `projection_types`. The fold's output row has the same trap in its
// `type_val` lookup, which is why both live here rather than one.

// **They are `TextResultSink`'s two methods now** (P08,
// `server/result_sink.hpp`). The warning above is why: KWP is a second
// output form, and writing it beside these would have been the second
// formatter they exist to prevent, four times over. So the four emission
// points below call a sink, the text sink is these two bodies moved whole,
// and the wire sink is the new one - one call site, two implementations,
// no third copy to forget a `type_val`.

// **A fold's output type is the function's, not the column's.**
//
// `AggregateItem::type_val` is the type of the column *read*, which is what
// the accumulator needs; it is not the type of the answer, and for three of
// the five functions the two differ. `Aggregator::Finish` is the authority
// and this mirrors it exactly:
//
//   COUNT   an int64. Never NULL, never the column's type - `COUNT(*)`
//           has no column, which is why the item carries `type_val` 0.
//   SUM     the decimal types keep theirs and re-attach the scale; every
//           integer column folds into an **int64** accumulator, so
//           reporting the column's narrower type would declare a width the
//           answer can exceed.
//   MIN/MAX the column's, because an extreme of a set is a member of it.
//   AVG     always a decimal - the one divide, rounded half to even at the
//           column's scale, which for an integer column is scale 0. It is a
//           `kDecimal` value even there, so declaring the column's integer
//           type would be a type the value is not.
//
// The text renderer was insensitive to all of this (`FormatValue` reads a
// decimal's scale off the value and renders an int from its digits either
// way), which is why the distinction only had to be drawn when a *typed*
// boundary appeared. It is drawn once, here, for both.
std::pair<std::uint32_t, std::uint32_t> AggregateOutputType(const exec::AggregateItem& item) {
    const bool wide = item.type_val == catalog::kTypeValDecimalWide;
    // SUM and AVG: the precision is the type's maximum rather than the
    // column's, because the fold widens and the column's precision would
    // understate the answer's range. The scale is the column's.
    const auto decimal_mod = [&](bool as_wide) {
        return catalog::PackDecimalLen(
            as_wide ? exec::kMaxDecimalPrecisionWide : exec::kMaxDecimalPrecision,
            catalog::DecimalScaleOf(item.decimal_len));
    };
    // **`func` is meaningless unless `is_aggregate`** (AG5): a grouping
    // column carried through to the output leaves the field at its default,
    // `kCount`, so reading it first reported a `date` group key as an int64
    // and rendered every group as an epoch day.
    if (item.is_aggregate) {
        switch (item.func) {
            case parser::AggFunc::kCount:
                return {catalog::kTypeValInt64, 0};
            case parser::AggFunc::kSum:
                if (wide) return {catalog::kTypeValDecimalWide, decimal_mod(true)};
                if (item.type_val == catalog::kTypeValDecimal) {
                    return {catalog::kTypeValDecimal, decimal_mod(false)};
                }
                return {catalog::kTypeValInt64, 0};
            case parser::AggFunc::kAvg:
                return wide ? std::pair{catalog::kTypeValDecimalWide, decimal_mod(true)}
                            : std::pair{catalog::kTypeValDecimal, decimal_mod(false)};
            case parser::AggFunc::kMin:
            case parser::AggFunc::kMax:
                break;  // an extreme of a set is a member of it
        }
    }
    // MIN/MAX, and a grouping column: the column's own type, its precision
    // included - the answer is one of its values, so it fits, and a SET
    // assigning it back to a column of that type needs the exact type
    // (types.md §3.2b).
    return {item.type_val, catalog::TypeModOf(item.type_val, item.decimal_len)};
}

std::vector<std::uint32_t> AggregateOutputTypes(const exec::AggregateSpec& spec) {
    std::vector<std::uint32_t> out;
    out.reserve(spec.items.size());
    for (const exec::AggregateItem& item : spec.items) {
        out.push_back(AggregateOutputType(item).first);
    }
    return out;
}

std::vector<std::uint32_t> AggregateOutputTypeMods(const exec::AggregateSpec& spec) {
    std::vector<std::uint32_t> out;
    out.reserve(spec.items.size());
    for (const exec::AggregateItem& item : spec.items) {
        out.push_back(AggregateOutputType(item).second);
    }
    return out;
}

// One result-set description from three positional lists. The `type_len`
// is derived rather than passed - it is a function of the type and of
// whether the field is a relation's column 0 (`wire::WireValueType`), so a
// caller that supplied one could only ever agree with it or be wrong.
std::vector<wire::FieldDescription> DescribeFields(
    std::span<const std::string> names, std::span<const std::uint32_t> type_vals,
    std::span<const std::uint32_t> type_mods,
    std::span<const exec::ColumnRef> projection = {}, std::uint16_t from_slot = 0) {
    std::vector<wire::FieldDescription> fields;
    fields.reserve(names.size());
    for (std::size_t i = 0; i < names.size(); ++i) {
        wire::FieldDescription f;
        f.name = names[i];
        f.type_oid = i < type_vals.size() ? type_vals[i] : 0;
        // Any relation's column 0 is its Keystone id and travels as u64,
        // the joined relation's included (`wire::WireValueType`).
        f.type_len = wire::WireTypeLen(
            i < projection.size() ? wire::WireValueType(f.type_oid, projection[i].col_pos)
                                  : f.type_oid);
        f.type_mod = i < type_mods.size() ? type_mods[i] : 0;
        // **`kFieldFlagKeystone` marks the relation's own column 0**, not
        // the first field of whatever was projected (`wire/row_codec.hpp`:
        // "field 0 of every user relation is the Keystone id"). So it is
        // set from the *reference*, which is the only thing that knows -
        // `SELECT v, id FROM t` flags its second field, and a fold flags
        // none, because a `COUNT(*)` is not anybody's tuple key.
        //
        // A **star** read passes a projection built from the schema, whose
        // element 0 is exactly `{0, 0, 0}`, so the two routes to one
        // `SELECT *` describe it alike. A star read that passed no
        // projection would flag nothing.
        //
        // **The FROM relation's**, at `from_slot`: the join planner may run
        // it at another slot (CB-S2), and a description that followed the
        // plan would change with the catalog.
        if (i < projection.size() && projection[i].up == 0 && projection[i].rel_slot == from_slot &&
            projection[i].col_pos == 0) {
            f.flags |= wire::kFieldFlagKeystone;
        }
        fields.push_back(std::move(f));
    }
    return fields;
}

// The three positional lists a *star* read describes from, built from the
// relation's schema. `wire::DescribeSchema` answers the same description
// directly; this exists because the two chain-rendered shapes reach
// `DescribeFields` with their own lists, and one builder taking one shape
// is what keeps the keystone rule and the type_mod rule in one place.
struct StarDescription {
    std::vector<exec::ColumnRef> projection;
    std::vector<std::uint32_t> types;
    std::vector<std::uint32_t> type_mods;
};

StarDescription DescribeStar(std::span<const catalog::SysColumnRow> columns) {
    StarDescription out;
    out.projection.reserve(columns.size());
    out.types.reserve(columns.size());
    out.type_mods.reserve(columns.size());
    for (std::size_t i = 0; i < columns.size(); ++i) {
        // A dropped column is not in `*` (BW-R6), nor a heap's hidden tuple
        // key (BZ-R3), as the compiler's `column_names` leaves them out.
        if (!columns[i].visible()) continue;
        out.projection.push_back(exec::ColumnRef{0, 0, static_cast<std::uint16_t>(i)});
        out.types.push_back(columns[i].type_val);
        out.type_mods.push_back(catalog::TypeModOf(columns[i].type_val, columns[i].len));
    }
    return out;
}

// What a row is rendered through: a star read's projection, built from the
// schema, or the written list's as it was compiled.
struct RenderedBy {
    std::span<const exec::ColumnRef> projection;
    std::span<const std::uint32_t> types;
    std::span<const std::uint32_t> type_mods;
};
RenderedBy RenderedThrough(const StarDescription* star,
                           std::span<const exec::ColumnRef> projection,
                           std::span<const std::uint32_t> types,
                           std::span<const std::uint32_t> type_mods) {
    if (star == nullptr) return {projection, types, type_mods};
    return {star->projection, star->types, star->type_mods};
}

}  // namespace

// ---- BA-S15: a `SELECT` whose walk outlives its head ------------------------
//
// **Everything a plain `SELECT`'s walk reads, owned in one place**, so the
// walk can run after `HandleSelect` returns and yield its core between
// slices (BA-R12, `sched.md` §3). The head builds one for every `SELECT`
// and fills it as it parses, compiles and describes; the analyze, the fold
// and a catalog view finish inside the head and drop it there. The plain
// path hands it on in `DispatchOutcome::select_run` when the statement may
// park - `DispatchAsync`, which awaits `Execute` - and runs it inline
// otherwise.
//
// What it holds across a suspension, and why each is safe to hold: the read
// view and its lease (statement-scoped, no page); the read borrow (the
// relation `IS` a `DROP TABLE` waits for); the parse and the chain, whose
// tokens are views into the statement text `DispatchAsync`'s caller keeps
// alive; a scratch set borrowed from the dispatcher's pool; and, once handed
// on, this core's statement epoch held at the word the head revalidated
// against and a pin on the catalog memo - so neither a later head's
// revalidation nor a drop's reclaim frees what the chain points into.
class SelectRun {
public:
    SelectRun(CommandDispatcher& d, Session& session) : d_(d), session_(session) {
        slice_.cancel = session.cancel_flag().get();
        // The walking session's level sets the slice (BL-R2, `priority.hpp`).
        slice_.pages_per_slice = PagesPerSlice(session.priority());
        if (d_.select_scratch_pool_.empty()) {
            scratch_ = std::make_unique<CommandDispatcher::SelectScratch>();
        } else {
            scratch_ = std::move(d_.select_scratch_pool_.back());
            d_.select_scratch_pool_.pop_back();
        }
    }
    ~SelectRun() {
        d_.select_scratch_pool_.push_back(std::move(scratch_));
        // **Bounded by count, not by size** (EH-Sy's review, EH's close):
        // eight aggregators at most, whatever the peak of folds parked at
        // once, so a core keeps at most eight folds' capacity where before
        // EH it kept one's. **Not by size**: letting an aggregator of many
        // groups go made the next such fold grow every buffer again - a
        // group a row over 60,480 rows read 291 ns a row against 177 ns
        // pooled at EH's close (`bench/v3.5.1/results-eh-close-...`).
        constexpr std::size_t kPooledAggregators = 8;
        if (aggregator_ != nullptr && d_.aggregator_pool_.size() < kPooledAggregators) {
            d_.aggregator_pool_.push_back(std::move(aggregator_));
        }
    }
    SelectRun(const SelectRun&) = delete;
    SelectRun& operator=(const SelectRun&) = delete;

    CommandDispatcher::SelectScratch& scratch() noexcept { return *scratch_; }

    // Taken by the head as it hands the walk on, while it still publishes
    // the word it revalidated against.
    void HoldAcrossSuspension() { hold_.emplace(d_); }

    // **DE-Q8: the walk parks at a leaf whose read would wait**, where a
    // reader's thread can read it meanwhile. Called by the one driver that
    // can park - `CompleteSelect`, on a reactor - and by no other: a run
    // that was handed on and is then driven to its end where it stands
    // (`RunToEnd`: a write's subquery, the query layer's walks) must only
    // ever yield, so it reads as it always has. With no thread the read
    // would be made here anyway.
    void ParkAtReads() {
        if (d_.page_reader_ == nullptr || !d_.page_reader_->threaded()) return;
        // What ends a park: the leaf's read, the park's deadline, or the
        // session's cancel, which the walk takes as it resumes.
        page_read_ = [this] {
            return page_ticket_.done() || d_.NowNs() >= park_deadline_ns_ ||
                   (slice_.cancel != nullptr && slice_.cancel->load(std::memory_order_relaxed));
        };
        slice_.hand_page = [this](PageId page) {
            page_ticket_ = d_.page_reader_->Submit(page, d_.core_id_);
            // DE-R7: each park is bounded by the fault net, and what ends
            // it without the read is followed by a synchronous one.
            park_deadline_ns_ = d_.NowNs() + d_.lock_wait_fault_net_ns_;
            return &page_read_;
        };
    }

    // The walk, yielding every `slice.pages_per_slice` pages, then the
    // sorted drain and the recording; the reply is written over `*out`.
    sched::Coro Execute(DispatchOutcome* out);

    // `Execute` driven to its end on this thread, for a caller that cannot
    // park: a yield is resumed at once.
    DispatchOutcome RunInline();

    // The head's state, filled by `HandleSelect` in order.
    std::optional<txn::LeasedSnapshot> snapshot;
    std::optional<parser::Parser> parser;
    // The statement's fingerprint: its parse's, or its kept parse's (EA-S1).
    std::optional<parser::Fingerprint> fingerprint;
    std::optional<parser::Statement> statement;
    std::optional<ReadBorrow> borrow;
    // What this run's own compile bound (DI, `stats/statement_binding.hpp`):
    // the run's borrow declares into it, the statement's binding absorbs it
    // once the compile has answered, and the Waystone gate asks the opted
    // map with it - a `SELECT` run inside a write is opted, or not, as the
    // `SELECT` it is.
    stats::StatementBinding binding;
    std::optional<exec::StepChain> chain;
    TextResultSink text_sink;
    ResultSink* sink = nullptr;
    std::optional<StatementIdentity> identity;
    exec::TrailCollector* trail = nullptr;
    const exec::TrailReplay* replay = nullptr;
    std::optional<exec::EmissionQuota> quota;
    StarDescription star;
    std::span<const exec::ColumnRef> projection;
    std::span<const std::uint32_t> types;
    sched::MonoTimeNs started_ns = 0;
    // DE: the body may be refused a page that would have to be waited for.
    // Set by the head for a run it drives inline and can run again; never
    // for a walk handed on, whose body spans suspensions and other
    // statements of the thread. `top_level`: this run is the statement
    // itself, not a `SELECT` inside one (DE-Q10 (i)); `HandleSelect`'s.
    bool top_level = false;
    bool arm_miss_refusal = false;

    // **An aggregated walk handed to the slices** (EH-Sy): its own
    // aggregator, taken from the dispatcher's pool and given back when the
    // run ends (EH-R7: a fold that yields must not share the dispatcher's
    // `aggregator_` with a fold another session starts on this core while it
    // is parked), and the wire types its rows are emitted in.
    exec::Aggregator& TakeAggregator() {
        if (d_.aggregator_pool_.empty()) {
            aggregator_ = std::make_unique<exec::Aggregator>();
        } else {
            aggregator_ = std::move(d_.aggregator_pool_.back());
            d_.aggregator_pool_.pop_back();
        }
        return *aggregator_;
    }
    std::vector<std::uint32_t> aggregate_wire_types;

private:
    DispatchOutcome Finish(const Status& ran);
    DispatchOutcome FinishAggregate(const Status& ran);
    std::unique_ptr<exec::Aggregator> aggregator_;

    CommandDispatcher& d_;
    // The statement's session, which outlives it: a connection is torn
    // down only once its statement has ended (`TcpServer::CloseClient`).
    Session& session_;
    // Released after the public members above, which point into the memo
    // and dereference nothing of it as they go.
    std::optional<SuspensionHold> hold_;
    std::unique_ptr<CommandDispatcher::SelectScratch> scratch_;
    std::string row_scratch_;
    Status encode_error_ = Status::OK();
    exec::SlicePolicy slice_;
    std::uint64_t rows_emitted_ = 0;  // the rows the sink took (`rows_returned`)
    // DE-Q8: the leaf the walk is parked on, its park's deadline, and what
    // the walk parks on - set by `ParkAtReads`, empty for every run that
    // never parks.
    storage::PageReader::Ticket page_ticket_;
    sched::MonoTimeNs park_deadline_ns_ = 0;
    std::function<bool()> page_read_;
};

void SetSelectRunStart(SelectRun& run, sched::MonoTimeNs started_ns) noexcept {
    run.started_ns = started_ns;
}

sched::Coro SelectRun::Execute(DispatchOutcome* out) {
    CommandDispatcher::SelectScratch& scratch = *scratch_;
    if (aggregator_ != nullptr) {
        // **The fold, sliced** (EH-Sy): the walk yields every
        // `pages_per_slice` pages as a plain `SELECT`'s does and is
        // cancelled at a slice boundary the same way; its rows go to this
        // run's own aggregator, from the frame or from their bytes, and the
        // fold's output is emitted after the walk ends. Nothing streams
        // while it walks, so the sink's resume hooks are not armed.
        exec::Aggregator& fold = *aggregator_;
        const exec::RowSink visit =
            [&fold](const exec::ChainFrame& frame) -> StatusOr<storage::VisitControl> {
            if (Status s = fold.Accumulate(frame); !s.ok()) return s;
            return storage::VisitControl::kContinue;
        };
        scratch.stats.steps.clear();
        const Status ran = co_await exec::ExecuteAsync(
            d_.catalog_, d_.page_store_, *chain, visit, &scratch.stats, d_.budget_, trail, replay,
            d_.cabins_, &snapshot->snap, d_.indexes_enabled_, slice_, &fold);
        const std::uint64_t statement = out->statement;
        const std::string_view plan_source = out->plan_source;
        std::string plan_label = std::move(out->plan_label);
        const std::optional<std::uint64_t> compile_ns = out->compile_ns;
        const stats::StatementBinding binding = out->binding;
        *out = FinishAggregate(ran);
        out->statement = statement;
        out->plan_source = plan_source;
        out->plan_label = std::move(plan_label);
        out->compile_ns = compile_ns;
        out->binding = binding;
        co_return Status::OK();
    }
    // Encoding one row of the reply. Shared by the two paths below so the
    // sorted and unsorted replies are formatted by one routine - the bug
    // this shape avoids is a sorted statement rendering a DATE as an epoch
    // day because a second formatter forgot `projection_types`.
    auto render = [this](const exec::ChainFrame& frame, std::string& into) {
        // A failure is remembered rather than thrown: the sort path calls
        // this from a place that has already decided to keep the row, and
        // the walk's own sink is the only caller that can end the
        // statement. Checked at both, so an encode failure fails the
        // statement rather than emitting a row the sink refused.
        Status s = sink->EncodeProjectedRow(projection, types, frame, into);
        if (!s.ok() && encode_error_.ok()) encode_error_ = std::move(s);
    };
    // Named, not a temporary: the walk holds it across every suspension.
    const exec::RowSink visit =
        [this, &scratch, render](const exec::ChainFrame& frame) -> StatusOr<storage::VisitControl> {
        if (scratch.sorter.active()) {
            // **Ask before rendering.** The sort cannot skip or stop -
            // the quota runs after the order exists - but under a
            // `LIMIT` most rows are beaten by the heap's worst retained
            // row and will never be seen, and rendering them is what
            // made top-N bound memory without bounding work.
            auto admitted = scratch.sorter.Admit(frame);
            if (!admitted.ok()) return admitted.status();
            if (admitted.value()) {
                render(frame, row_scratch_);
                if (!encode_error_.ok()) return encode_error_;
                scratch.sorter.Take(row_scratch_);
            }
            return storage::VisitControl::kContinue;
        }
        const exec::QuotaVerdict verdict = quota->Note();
        if (verdict == exec::QuotaVerdict::kStop) return storage::VisitControl::kStop;
        if (verdict == exec::QuotaVerdict::kSkip) return storage::VisitControl::kContinue;
        render(frame, row_scratch_);
        if (!encode_error_.ok()) return encode_error_;
        if (Status s = sink->Emit(row_scratch_); !s.ok()) return s;
        ++rows_emitted_;
        if (d_.select_row_emitted_for_test_) {
            if (Status s = d_.select_row_emitted_for_test_(rows_emitted_); !s.ok()) return s;
        }
        return verdict == exec::QuotaVerdict::kEmitThenStop ? storage::VisitControl::kStop
                                                            : storage::VisitControl::kContinue;
    };
    // **An unsorted walk streams** (CE-R1, CE-R2): its rows reach the sink
    // inside the walk, so whatever the sink has sealed can leave at each
    // slice boundary. A sorted one emits only in `Finish`'s drain, after the
    // walk, and keeps the buffered reply. A sink with nowhere to send -
    // the newline protocol's, a capped portal's - leaves the boundary bare.
    if (!scratch.sorter.active() && sink->ResumeWhen() != nullptr) {
        slice_.at_boundary = [this] { sink->AtSliceBoundary(); };
        slice_.resume_when = sink->ResumeWhen();
    }
    // **The arm is the body's and nothing else's** (DE-Q10 (ii)): set here,
    // dropped as the walk returns, before `Finish` records or writes
    // anything. An armed run is driven by `RunInline`, so no suspension
    // inside it lets another statement of this thread run.
    if (arm_miss_refusal) storage::ArmMissRefusal();
    const Status ran = co_await exec::ExecuteAsync(
        d_.catalog_, d_.page_store_, *chain, visit, &scratch.stats, d_.budget_, trail, replay,
        d_.cabins_, &snapshot->snap, d_.indexes_enabled_, slice_);
    if (arm_miss_refusal) storage::DisarmMissRefusal();
    // The reply replaces the outcome; what the head recorded of the
    // statement stays on it - its plan source among them, which
    // `sys.statement_stats` reads off this outcome (CX-R11).
    const std::uint64_t statement = out->statement;
    const std::string_view plan_source = out->plan_source;
    std::string plan_label = std::move(out->plan_label);
    const std::optional<std::uint64_t> compile_ns = out->compile_ns;
    const stats::StatementBinding binding = out->binding;
    *out = Finish(ran);
    out->statement = statement;
    out->plan_source = plan_source;
    out->plan_label = std::move(plan_label);
    out->compile_ns = compile_ns;
    out->binding = binding;
    co_return Status::OK();
}

DispatchOutcome SelectRun::RunInline() {
    DispatchOutcome out;
    sched::Coro walk = Execute(&out);
    while (!walk.done()) {
        // Nothing beneath parks - the walk only yields - so a refused
        // resume is a defect, answered rather than spun on.
        if (!walk.TryResumeDeepest()) {
            const Status parked = Status::InvalidArgument(
                "a SELECT's walk parked on a wait under a synchronous dispatch");
            return Refused(parked);
        }
    }
    return out;
}

DispatchOutcome SelectRun::FinishAggregate(const Status& ran) {
    const CurrentCoreGuard as_this_core(d_.core_id_);
    if (!ran.ok()) {
        if (ran.code() == StatusCode::kCancelled) session_.Poison();
        return Refused(ran);
    }
    std::uint64_t rows = 0;
    if (Status emitted = d_.EmitAggregate(*sink, *aggregator_, aggregate_wire_types, rows);
        !emitted.ok()) {
        return Refused(emitted);
    }
    d_.RecordExecution(identity, trail, *chain, scratch_->stats);
    DispatchOutcome out{text_sink.Take(), false};
    out.rows_returned = rows;
    out.examined = ExaminedBy(scratch_->stats);
    return out;
}

DispatchOutcome SelectRun::Finish(const Status& ran) {
    // The recording below writes catalog and Waystone pages, outside the
    // head's guard: as this dispatcher's core, as `DispatchAndStage` runs.
    const CurrentCoreGuard as_this_core(d_.core_id_);
    // **A body that was refused a page records nothing** (DE-Q10 (ii),
    // `[quiet-wrong]`): whatever `ran` says - a caller between the fetch and
    // here may have read the refusal as "absent" or taken another path - the
    // run is discarded by `StageStatement` and made again, so no trail, no
    // access statistics and no optimizer signal may describe it.
    if (arm_miss_refusal && storage::MissRefusalNoted()) {
        return Refused(Status::NotResident("discarded"));  // replaced by `StageStatement`
    }
    if (!ran.ok()) {
        // A cancelled statement leaves its transaction failed (§10's
        // "post-cancel session state = failed-txn rules"), whatever a
        // read's other refusals do.
        if (ran.code() == StatusCode::kCancelled) session_.Poison();
        // **No trail on the failure path.** A statement that errored part
        // way through touched some tuples and then stopped; a trail
        // describing that is a trail describing a state no reader should
        // ever be pointed at (workplan P10).
        return Refused(ran);
    }
    CommandDispatcher::SelectScratch& scratch = *scratch_;

    // The order exists only now, so the quota is applied here rather than
    // in the sink - and it is the same quota object, so `LIMIT n OFFSET m`
    // still means rows [m, m+n) of the reply the unlimited statement gives.
    // What changed is which reply that is: the sorted one.
    if (scratch.sorter.active()) {
        scratch.sorter.Finish();
        Status drained = Status::OK();
        exec::DrainSorted(*quota, scratch.sorter.rows(), [&](const exec::OutputSort::Row& row) {
            if (!drained.ok()) return;
            drained = sink->Emit(row.text);
            if (drained.ok()) ++rows_emitted_;
        });
        if (!drained.ok()) return Refused(drained);
    }

    d_.RecordExecution(identity, trail, *chain, scratch.stats);

    if (d_.logging(LogLevel::kTrace)) {
        d_.log_->Trace("query", "chain of " + std::to_string(chain->steps.size()) +
                                    " step(s), class " +
                                    std::to_string(static_cast<int>(chain->klass)));
    }
    DispatchOutcome out{text_sink.Take(), false};
    out.rows_returned = rows_emitted_;
    out.examined = ExaminedBy(scratch.stats);
    return out;
}

sched::Coro CommandDispatcher::CompleteSelect(std::string_view line, DispatchOutcome* out) {
    // Owned by this frame for the walk's life: `*out` is overwritten by the
    // reply, and a core torn down with the walk queued destroys this frame -
    // and the walk's beneath it - before the run they read
    // (`CoreRuntime`'s `DiscardTasks`). A connection closed mid-walk is not
    // torn down until the statement ends (`TcpServer::CloseClient`).
    const std::shared_ptr<SelectRun> run = std::move(out->select_run);
    run->ParkAtReads();  // DE-Q8: this driver can park
    co_await run->Execute(out);
    LogStatement(line, *out, run->started_ns);
    co_return Status::OK();
}

const parser::BoundStatement* CommandDispatcher::KeptFor(const Session* session,
                                                         std::string_view line) noexcept {
    if (session == nullptr) return nullptr;
    const auto& bound = session->bound_statement();
    if (bound == nullptr || Trim(line) != Trim(bound->text)) return nullptr;
    return bound.get();
}

StatusOr<parser::Statement> CommandDispatcher::ParseKeepingShape(std::string_view line,
                                                                const Session* session) {
    if (const parser::BoundStatement* kept = KeptFor(session, line); kept != nullptr) {
        if (statement_fetch_id_ == 0) {
            statement_fetch_id_ = kept->fingerprint.fetch_id;
            statement_pattern_id_ = kept->fingerprint.pattern_id;
        }
        return kept->Materialize();
    }
    // `parser::Parse`, keeping the fingerprint the lexer took on the way:
    // `sys.statement_stats`' key costs the statement no second lex (BO-S5).
    parser::Parser parser(line);
    auto parsed = parser.Parse();
    // The statement's own parse comes first; a SET value's subquery, run
    // through `HandleSelect` inside the UPDATE, must not re-key it.
    if (const auto fingerprint = parser.fingerprint();
        fingerprint.has_value() && statement_fetch_id_ == 0) {
        statement_fetch_id_ = fingerprint->fetch_id;
        statement_pattern_id_ = fingerprint->pattern_id;
    }
    return parsed;
}

DispatchOutcome CommandDispatcher::InsertInner(std::string_view line, WriteScope& scope,
                                               const exec::StatementContext& context) {
    auto parsed = ParseKeepingShape(line, scope.session);
    if (!parsed.ok()) {
        return Refused(parsed.status());
    }
    if (!std::holds_alternative<parser::InsertStmt>(parsed.value())) {
        return {"ERR expected an INSERT statement", false};
    }
    return InsertParsed(std::get<parser::InsertStmt>(parsed.value()), scope, context);
}

std::optional<DispatchOutcome> CommandDispatcher::ArchiveRefusal() const {
    // Archiving is failing and the WAL filesystem is near full: a write is
    // refused by name rather than let the log fill the volume or recycle
    // past the archive.
    if (archiver_ == nullptr || !archiver_->blocking()) return std::nullopt;
    const Status s = Status::ResourceExhausted(
        "the WAL archive is failing (" + archiver_->last_error() +
        ") and the WAL filesystem is near full; statements that write the log are refused "
        "until archiving recovers (byte 0)");
    return Refused(s);
}

StatusOr<catalog::Oid> CommandDispatcher::ResolveRelationName(Session& session,
                                                              std::string_view qualifier,
                                                              std::string_view name) {
    return ResolveNames(session, [&](const txn::ReadView* v) {
        return catalog_.ResolveRelation(qualifier, name, session.default_namespace(), 0, v);
    });
}

DispatchOutcome CommandDispatcher::ExecuteInsert(const parser::InsertStmt& stmt,
                                                 Session& session) {
    // The KWP load stream comes in here, past `DispatchInner`'s gate - and
    // past `StageStatement`, so a chunk takes its own head instant: the view
    // it may re-mint is stamped with it (DF-S2), not with whichever statement
    // this core staged last.
    statement_head_ns_ = NowNs();
    if (auto refused = ArchiveRefusal(); refused.has_value()) return *refused;
    // HandleInsert's body around the parsed half: same scope, same verdict
    // rule, so a load chunk and a textual statement are indistinguishable
    // from the write pipeline's side (KW5, BI2).
    auto opened = BeginWrite(session);
    if (!opened.ok()) return Refused(opened.status());
    WriteScope scope = opened.value();

    // A load chunk's rows are a relation's inserts (BO-S6), though the
    // chunk is no statement of `sys.statement_stats`'.
    return FinishWrite(session, scope, InsertParsed(stmt, scope, StatementContextFor(session)),
                       stats::RelationWrite::kInsert);
}

// **`INSERT ... SELECT`'s rows** (BU-S8): the source run by the query
// layer at the statement's snapshot - taken after `BeginWrite`, as an
// UPDATE takes its own - and read whole before any row is placed, so the
// statement never reads a row it wrote. Each column is assignable to its
// target as a SET value is (BJ-R3): one type, two text types meeting, a
// decimal at the target's scale.
StatusOr<parser::InsertStmt> CommandDispatcher::InsertSelectRows(const catalog::TableAccess& ta,
                                                                 const parser::InsertStmt& written,
                                                                 WriteScope& scope,
                                                                 const exec::StatementContext& context) {
    if (scope.session == nullptr) {
        return Status::NotImplemented("INSERT ... SELECT needs a session (byte " +
                                      std::to_string(written.select_byte_offset) + ")");
    }
    auto snapshot = SnapshotFor(*scope.session);
    if (!snapshot.ok()) return snapshot.status();
    auto rs = RunLayerQuery(*written.select, written.select_text, *scope.session,
                            snapshot.value().snap, context);
    if (!rs.ok()) return rs.status();
    const std::vector<exec::LayerColumn>& from = rs.value().columns;
    auto targets = InsertTargetColumns(ta, written, from.size());
    if (!targets.ok()) return targets.status();
    if (targets.value().empty()) {
        return Status::InvalidArgument(
            "the SELECT returns " + std::to_string(from.size()) + " column(s), which name no " +
            (written.columns.empty() ? "row of the relation" : "row of the column list") +
            " (byte " + std::to_string(written.select_byte_offset) + ")");
    }
    for (std::size_t i = 0; i < from.size(); ++i) {
        const exec::SetType& got = from[i].type;
        const catalog::SysColumnRow& want = *targets.value()[i];
        const bool text = exec::TypeFamilyOf(got.type_val) == exec::TypeFamily::kText &&
                          exec::TypeFamilyOf(want.type_val) == exec::TypeFamily::kText;
        // `len` is a type only for a decimal (its scale, here) - for every
        // other type it is a stored width, and a settled `int64` literal
        // carries 0 where an `int64` column carries its width.
        const bool decimal = want.type_val == catalog::kTypeValDecimal ||
                             want.type_val == catalog::kTypeValDecimalWide;
        const bool same = got.type_val == want.type_val &&
                          (!decimal || catalog::DecimalScaleOf(got.len) ==
                                           catalog::DecimalScaleOf(want.len));
        if (!text && !same) {
            return Status::InvalidArgument(
                "the SELECT's column " + std::to_string(i + 1) + " is " + exec::SetTypeName(got) +
                " but column '" + std::string(catalog::NameView(want.name)) + "' is " +
                exec::SetTypeName(exec::SetType{exec::SetType::Kind::kConcrete, want.type_val,
                                                want.len}) +
                " (byte " + std::to_string(written.select_byte_offset) +
                "); there is no implicit conversion (BJ-R3), CAST it");
        }
        // A decimal is matched by scale alone, so its precision is the row's
        // check: the encoder stores any unscaled value of the right scale,
        // and a decimal(12,2) value must not land in a decimal(10,2) column.
        if (!decimal) continue;
        const exec::SetType column{exec::SetType::Kind::kConcrete, want.type_val, want.len};
        for (std::size_t r = 0; r < rs.value().rows.size(); ++r) {
            if (!exec::ValueInRange(rs.value().rows[r][i], column)) {
                return Status::OutOfRange(
                    "row " + std::to_string(r + 1) + "'s value for column '" +
                    std::string(catalog::NameView(want.name)) + "' does not fit " +
                    exec::SetTypeName(column) + " (byte " +
                    std::to_string(written.select_byte_offset) + ")");
            }
        }
    }
    parser::InsertStmt out = InsertShellOf(written);
    out.columns = written.columns;
    out.columns_byte_offset = written.columns_byte_offset;
    out.rows = std::move(rs.value().rows);
    // **A selected value is at no byte of this statement** (DS-S3). A
    // literal evaluates to its own `AstValue`, offset and all, and a view's
    // body is parsed from the view's stored text - so a row could carry a
    // position in another text, which every refusal that names a value's
    // byte would then report as this statement's. Cleared for a literal the
    // statement itself wrote too: one rule, and the row is a result either way.
    for (std::vector<parser::AstValue>& row : out.rows) {
        for (parser::AstValue& value : row) value.byte_offset = 0;
    }
    return out;
}

namespace {

// **A row read back by its tuple key**, through a shared descent whose leaf
// is released before this returns: the bytes of the version on the page
// into `payload`, and that version's writer and delete mark. For a caller
// that knows the page's version is the one it wants - a write's `RETURNING`
// of the rows it wrote, a locking read's emit of the rows it claimed.
struct RowOnPage {
    std::uint64_t trx_id = 0;
    bool deleted = false;
};
StatusOr<RowOnPage> ReadRowByKey(storage::PageStore& store, const catalog::TableAccess& access,
                                 std::uint64_t key,
                                 std::vector<std::byte>& payload) {
    auto at = exec::LocateRow(store, access, key);
    if (!at.ok()) return at.status();
    auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
    if (!tuple.ok()) return tuple.status();
    payload.assign(tuple.value().payload.begin(), tuple.value().payload.end());
    return RowOnPage{tuple.value().trx_id, tuple.value().deleted};
}

// A write's reply with the rows it reports and the relation they are of
// (`DispatchOutcome::written_oid`, BO-S6).
DispatchOutcome WroteRows(std::string reply, std::uint64_t rows, catalog::Oid oid) {
    DispatchOutcome out{std::move(reply), false, rows};
    out.written_oid = oid;
    return out;
}

}  // namespace

DispatchOutcome CommandDispatcher::InsertParsed(const parser::InsertStmt& written,
                                                WriteScope& scope,
                                                const exec::StatementContext& context) {
    // The two gates on a statement's row count, asked of the rows written
    // and again of the rows an `INSERT ... SELECT` produced.
    const auto too_many = [&](std::size_t rows) -> std::optional<DispatchOutcome> {
        // BI3: the row cap, at the first config-aware layer (the parser is
        // a pure syntax layer and deliberately config-blind). A refusal
        // naming the cap and the count, never a truncation.
        if (rows > max_insert_rows_) {
            return DispatchOutcome{"ERR INSERT of " + std::to_string(rows) +
                                       " rows exceeds max_insert_rows (" +
                                       std::to_string(max_insert_rows_) + ")",
                                   false};
        }
        // BI4's atomicity is the transaction scope's: rows placed before a
        // failure are unwound by rollback, and rollback replays the
        // manager's in-memory trail. A configuration without one (tests;
        // production always builds it) could place rows it cannot take
        // back, which is a wrong answer with a right answer's shape -
        // refused upfront instead.
        if (rows > 1 && txn_ == nullptr) {
            return DispatchOutcome{
                "ERR a multi-row INSERT requires the transaction manager; this configuration "
                "cannot unwind a partially placed statement and is single-row only",
                false};
        }
        return std::nullopt;
    };
    if (auto refused = too_many(written.rows.size())) return std::move(*refused);

    // Resolved under the writing session's view (DT3c): a write to a
    // relation another transaction created and has not committed must not
    // find it.
    auto oid = ResolveNames(scope.session, [&](const txn::ReadView* v) {
        // An INSERT is never parked, so the session's namespace is the
        // statement's; `public` with no session (NS5).
        return catalog_.ResolveRelation(
            written.schema, written.table_name,
            scope.session != nullptr ? scope.session->default_namespace()
                                     : catalog::kNamespacePublic,
            written.table_byte_offset, v);
    });
    if (!oid.ok()) {
        return Refused(oid.status());
    }
    ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, &statement_binding_, oid.value(),
                      written.schema.empty() ? context.default_namespace : 0);  // AT-R1

    // **A conflict arm's subqueries are bound here, once** (DI,
    // `stats/statement_binding.hpp`). The arm runs a `SET` value's subquery
    // at each row that conflicts, so left to it the statement's binding
    // would hold the subquery's relations only where some row conflicted -
    // what a statement bound would follow its data. A compile, never a run;
    // a subquery that does not compile is the arm's to refuse.
    if (written.on_conflict_do_update) {
        std::vector<const parser::Expr*> subqueries;
        for (const parser::Assignment& a : written.conflict_assignments) {
            CollectSubqueries(a.expr.get(), &subqueries);
        }
        for (const parser::Expr* node : subqueries) {
            (void)ResolveNames(scope.session, [&](const txn::ReadView* v) {
                return exec::Compile(catalog_, *node->subquery, v, &borrow, &context).status();
            });
        }
    }

    auto access = catalog_.InitTableAccess(oid.value());
    if (!access.ok()) {
        return Refused(access.status());
    }
    // Borrowed from the catalog's cache, not owned: valid for this
    // statement, including across AllocateRowId() (catalog.hpp) and a root
    // a split republishes - `Catalog::AdoptRoot` updates the cached entry in
    // place.
    const catalog::TableAccess& ta = *access.value();

    // Insert routing and spreading retired (AT-S9); their history is at
    // cf889b63. A row lands in its relation's one structure on the core the
    // session is on.

    // Before anything is written, once per statement - every row goes to
    // the one relation.
    if (Status admitted = CheckWriteAdmission(ta); !admitted.ok()) {
        // ErrorReply, not a bare "ERR ": what the gate refuses
        // (`CannotEnforce`) must reach the wire with its code.
        return Refused(admitted);
    }
    // ---- The relation's intention, before anything is admitted (AT-S5e,
    // AT-0 item 13) ---------------------------------------------------------
    //
    // **Here and not at the first id borrow.** A DDL that claims the relation - a `CREATE INDEX` about to
    // backfill, a `CREATE ASSERTION` about to build a cabin - takes its `X`
    // against this `IX`, and it is a fence only if it stands over everything
    // the statement decides from the relation's secondary structures:
    // assertion admission, not just the placement. Taken after them, a writer could be admitted
    // against no assertion, let a build finish and publish, and then place
    // a row the cabin never counts. Held for the transaction, so every row
    // of the statement is covered by this one ask.
    if (std::optional<Status> held = BorrowOrWait(scope, txn::LockKey::Relation(ta.oid),
                                                  RepeatableReadWait::kCapable)) {
        return Refused(*held);
    }

    // **Positional `VALUES` name the live columns** (BW-R6, BW-Q9 of
    // `instructions/v3.2.0/workorder-bw-instant-add-drop-column.md`), and a
    // column list names its own (BW-S6): a column-listed statement, a
    // relation whose column set changed, or a row whose tuple key is `NULL`,
    // takes its rows normalized here, once (`NormalizeInsertRows`), so
    // everything downstream keeps indexing the body by `column_no - 1`.
    // **After the `IX`, never before it**: a `DROP COLUMN`'s overwrite is in
    // place and visible before its decide, so a row counted against an open
    // drop's schema would be refused on a column set that may yet roll back;
    // behind the `IX` the statement parks on that drop and re-resolves.
    //
    // **A KWP load's rows are positional against the shape it described**
    // (BW-Q10): a chunk re-resolves the relation by name, so it is refused
    // unless that is still the same relation with the same column set - a
    // drop and an add of equal net width would otherwise land its values in
    // other columns. Asked behind the `IX`, where no column DDL can move it.
    if (written.described.oid != 0 &&
        (written.described.oid != ta.oid ||
         written.described.column_set != catalog::ColumnSetDigest(ta.schema))) {
        const Status s = Status::InvalidArgument(
            "relation '" + written.table_name +
            "' is not the relation this load described at its BEGIN: it was dropped or its "
            "columns were changed by ALTER TABLE since; begin a new load");
        return Refused(s);
    }
    std::optional<parser::InsertStmt> evaluated;
    if (!written.value_exprs.empty()) {
        auto e = EvaluateInsertExpressions(ta, written, context);
        if (!e.ok()) return Refused(e.status());
        evaluated.emplace(std::move(e.value()));
    }
    if (written.select != nullptr) {
        auto e = InsertSelectRows(ta, written, scope, context);
        if (!e.ok()) return Refused(e.status());
        evaluated.emplace(std::move(e.value()));
        if (auto refused = too_many(evaluated->rows.size())) return std::move(*refused);
        if (evaluated->rows.empty()) {
            return {"INSERTED oid=" + std::to_string(oid.value()) + " rows=0", false, 0};
        }
    }
    const parser::InsertStmt& valued = evaluated.has_value() ? *evaluated : written;
    auto normalized = NormalizeInsertRows(ta, valued);
    if (!normalized.ok()) return Refused(normalized.status());
    const parser::InsertStmt& shaped =
        normalized.value().has_value() ? *normalized.value() : valued;
    if (auto refused = ReturningWithoutTransaction(written.returning, scope.txn)) {
        return Refused(*refused);
    }

    // ---- ON CONFLICT DO NOTHING (BU-Q18) --------------------------------
    //
    // Decided for every row before any is admitted, so a skipped row takes
    // no foreign-key hold, no assertion reservation and no id: a row naming
    // a placed tuple key - live or delete-marked (BD-R5), or named by an
    // earlier row of this statement - is dropped, and the key's row unit,
    // taken as the placement would take it (BD-Q9's wait included), is kept
    // for a row that stays, so no other writer can place it in between.
    // **`DO UPDATE`, and `DO NOTHING` on a unique index** (CG) take a row's
    // verdict and its write together, row by row (`InsertOnConflict`); the
    // tuple key's `DO NOTHING` decides every row up front, below.
    if (written.on_conflict_do_nothing || written.on_conflict_do_update) {
        auto arbiter = ResolveConflictArbiter(ta, written);
        if (!arbiter.ok()) return Refused(arbiter.status());
        if (written.on_conflict_do_update || arbiter.value() != nullptr) {
            return InsertOnConflict(oid.value(), ta, written, shaped, arbiter.value(), scope,
                                    context);
        }
    }
    std::optional<parser::InsertStmt> kept;
    if (written.on_conflict_do_nothing) {
        kept.emplace(InsertShellOf(shaped));
        std::set<std::uint64_t> named;
        for (const std::vector<parser::AstValue>& r : shaped.rows) {
            const auto key = ConflictTupleKeyOf(ta, r);
            const std::optional<std::uint64_t> id =
                key.has_value() ? std::optional<std::uint64_t>(key->id) : std::nullopt;
            if (id.has_value()) {
                if (named.count(*id) != 0) continue;
                auto placed = TupleKeyPlaced(ta, *id, key->byte, scope);
                if (!placed.ok()) {
                    return Refused(placed.status());
                }
                if (placed.value()) continue;
                named.insert(*id);
            }
            kept->rows.push_back(r);
        }
    }
    const parser::InsertStmt& stmt = kept.has_value() ? *kept : shaped;
    // **No row to place**: every row a `DO NOTHING` skipped, or a KWP load
    // chunk that carried none. The loop below would run zero times and the
    // single-row reply be built from a row that was never placed, counted
    // as one insert.
    if (stmt.rows.empty()) {
        return {"INSERTED oid=" + std::to_string(oid.value()) + " rows=0", false, 0};
    }

    // ---- The bulk loop (docs/spec/bulkinsert.md §2.3, §4) ---------------
    //
    // One write scope, one resolution, one affinity check - and then the
    // full single-row pipeline per row, in the same order (BI2). Admission
    // at row k sees rows 1..k-1's reservations, which is why validate-all-
    // then-place-all is forbidden: a statement must fail on its own third
    // row when the third row is the one that breaks a group bound. Any
    // failure fails the whole statement (BI4) - the ordinal is appended
    // rather than prefixed so the wire's leading compatibility tokens
    // (TXN_CONFLICT, FK_VIOLATION, ASSERTION_VIOLATION) never move.
    const bool bulk = stmt.rows.size() > 1;

    // ---- The extraction pass (foreign-keys.md §2a, AH-R1) ---------------
    //
    // Over **every** row, before the loop enters `InsertOneRow` for any of
    // them. That is the whole hoist on this path: a thousand-row insert
    // against one parent descends once rather than a thousand times.
    exec::FkParentVerdicts fk_held;
    if (!ta.fkeys_out.empty()) {
        for (const auto& values : stmt.rows) {
            const std::vector<parser::AstValue> body = InsertBodyOf(ta, values);
            if (Status s = ResolveForeignKeyParents(ta, body, fk_held, scope); !s.ok()) {
                return Refused(s);
            }
        }
    }

    InsertRowResult first{};
    InsertRowResult last{};
    for (std::size_t k = 0; k < stmt.rows.size(); ++k) {
        InsertRowResult row{};
        // The refusal travels as its `Status`, so the code it carries - an
        // `AlreadyExists` or an `OutOfRange` for a named key (BD-R5) - reaches
        // the wire rather than being re-read off the rendered line.
        if (std::optional<Status> err =
                InsertOneRow(oid.value(), ta, stmt.rows[k], scope, fk_held, row)) {
            // The row's ordinal rides in the carried message too, so a KWP
            // client - which reads the `Status`, not the line - is told which
            // row (BB-S3's review).
            const Status carried =
                bulk ? Status::FromWire(static_cast<std::uint32_t>(err->code()),
                                        err->message() + " (row " + std::to_string(k + 1) + ")")
                     : *err;
            return Refused(carried);
        }
        if (k == 0) first = row;
        last = row;
    }

    if (bulk || written.on_conflict_do_nothing) {
        // rows= is BI13's rows_affected; the id range is what a loader
        // wants back, and with per-row allocation it is contiguous exactly
        // when nothing else allocated concurrently - so both ends are
        // reported and no contiguity is promised.
        return WroteRows("INSERTED oid=" + std::to_string(oid.value()) +
                             " rows=" + std::to_string(stmt.rows.size()) +
                             " first_id=" + std::to_string(first.id) +
                             " last_id=" + std::to_string(last.id),
                         stmt.rows.size(), oid.value());
    }
    // The single-row reply, byte-identical to what it always was.
    return WroteRows("INSERTED oid=" + std::to_string(oid.value()) + " id=" +
                         std::to_string(last.id) + " page=" + std::to_string(last.page_id) +
                         " slot=" + std::to_string(last.slot),
                     1, oid.value());
}

namespace {

// **Whether a version an in-flight writer holds is that writer's undecided
// insert** (BD-R5, BD-Q9 (a), `instructions/v3.0.0/workorder-bd-sorted-leaf-
// named-keys.md`): its version chain, walked while each earlier version's
// writer is still in flight, ends at no version at all - the key did not
// exist before that transaction. A chain that reaches a decided writer is a
// committed row under an undecided update or delete; an unreadable step is
// answered the same.
bool UndecidedInsert(txn::TransactionManager& txn, std::uint64_t undo_ptr) {
    std::uint64_t ptr = undo_ptr;
    for (std::uint32_t steps = 0; steps < txn::kMaxUndoChainLength; ++steps) {
        if (ptr == txn::kNoUndoPtr) return true;  // no version before: an insert
        auto version = txn.undo().Read(ptr);
        if (!version.ok() || !txn.IsInFlight(version.value().prior_trx_id)) return false;
        ptr = version.value().prior_undo_ptr;
    }
    return false;
}

// How many times an omitted tuple key is issued again when the id it drew was
// placed meanwhile by a named key (BD-R6's one collision: a named key at
// the mark borrows before an issue draws the same id, then places it).
// Each round burns one id; two rounds at once is already a race against a
// client naming the mark itself, so a small bound is a guard, not a budget.
constexpr int kMaxIssueRounds = 8;

// How many times a unique check asks again when the writer it found busy
// had decided by the time the wait would be recorded (BX). Each round needs
// a decide in its gap, so a small bound is a guard, not a budget; the last
// round's busy verdict is answered retryably.
constexpr int kUniqueCheckRounds = 3;

}  // namespace

Status CommandDispatcher::NamedKeyVerdict(const catalog::TableAccess& ta, std::uint64_t id,
                                          std::uint32_t byte, const txn::Transaction* own) {
    auto present = exec::LocateRow(page_store_, ta, id);
    if (!present.ok()) {
        // Answered by the placement's own descent, so a structural refusal
        // here is not the statement's (BA-S14).
        storage::ClearStructuralRefusal();
        return Status::OK();
    }
    auto version = heap::PageView(present.value().leaf.bytes()).ReadTuple(present.value().slot);
    if (!version.ok()) return Status::OK();
    const Status found = btree::DuplicateKey(id, present.value().page_id, present.value().slot,
                                             version.value().deleted);
    const Status duplicate =
        Status::AlreadyExists(found.message() + " (byte " + std::to_string(byte) + ")");
    if (own != nullptr && version.value().trx_id == own->id()) return duplicate;
    const bool undecided = txn_ != nullptr && txn_->IsInFlight(version.value().trx_id);
    const std::uint64_t undo_ptr = version.value().undo_ptr;
    present.value().leaf.Release();  // before the undo pages are read
    if (!undecided) return duplicate;
    return UndecidedInsert(*txn_, undo_ptr) ? Status::OK() : duplicate;
}

StatusOr<bool> CommandDispatcher::TupleKeyPlaced(const catalog::TableAccess& ta, std::uint64_t id,
                                                 std::uint32_t byte, WriteScope& scope) {
    const txn::LockKey unit = txn::LockKey::Tuple(ta.oid, id);
    // Whether this door's `X` is already held - by mode, since CP-S2b: a
    // transaction that updated `id` holds `U` on it, which does not cover
    // `X`, so the door adds an `X` record and must give back exactly that.
    const bool held_before = scope.txn != nullptr &&
                             scope.txn->borrows().HoldsCovering(unit, txn::LockMode::kExclusive);
    if (std::optional<Status> held =
            BorrowOrWait(scope, unit, RepeatableReadWait::kCapable, txn::LockMode::kExclusive,
                         [&]() { return NamedKeyVerdict(ta, id, byte, scope.txn); })) {
        if (held->code() == StatusCode::kAlreadyExists) return true;
        return *held;
    }
    // Granted: with a lock table no other writer holds the key, so a slot
    // keyed `id` is decided or this transaction's own - placed either way.
    // The same verdict as the refusal's, not "any slot is placed": without a
    // table every borrow is granted, and another's undecided insert must
    // reach the placement (which answers it as a plain INSERT is answered),
    // never be skipped as though its rollback could not free the key.
    if (NamedKeyVerdict(ta, id, byte, scope.txn).ok()) return false;
    if (!held_before && locks_ != nullptr && scope.txn != nullptr) {
        // The door's `X` and nothing else: a `U` (this transaction's own
        // `UPDATE` of the key) or an `S` (a child's reference to it) on the
        // same key is held to the decide.
        locks_->ReleaseIf(scope.txn->id(), scope.txn->borrows(),
                          [&](const txn::LockHoldings::Held& h) {
                              return h.key == unit && h.mode == txn::LockMode::kExclusive;
                          });
    }
    return true;
}

namespace {
constexpr const catalog::TableAccess::IndexRef* kTupleKeyArbiter = nullptr;
}  // namespace

StatusOr<const catalog::TableAccess::IndexRef*> CommandDispatcher::ResolveConflictArbiter(
    const catalog::TableAccess& ta, const parser::InsertStmt& written) {
    // **An embedded primary key is the tuple key** (EB-S4): its conflict is
    // found at the id the row's key encodes to (`ConflictTupleKeyOf`), so no
    // target, or a target of the key's columns, is the tuple key arm.
    const bool embedded = !ta.schema.embedded_key.empty();
    if (written.conflict_target.empty()) {
        if (written.on_conflict_do_update && ta.schema.hidden_keystone() && !embedded) {
            return Status::NotImplemented(
                "ON CONFLICT DO UPDATE at byte " + std::to_string(written.conflict_byte_offset) +
                " names its arbiter here: the relation's tuple key is hidden (BZ-R4), so write "
                "ON CONFLICT (<the column of a unique index>)");
        }
        return kTupleKeyArbiter;
    }
    // The written columns, by position; a name the relation does not have
    // (`FindColumn` answers OK with no column) or one written twice is no key.
    const std::uint32_t at_byte = written.conflict_target.front().byte_offset;
    const auto names = [&] {
        std::string out;
        for (const parser::IndexColumnRef& target : written.conflict_target) {
            out += (out.empty() ? "" : ", ") + target.name;
        }
        return out;
    };
    const auto refuse = [&] {
        return Status::NotImplemented(
            "ON CONFLICT (" + names() + ") at byte " + std::to_string(at_byte) +
            (ta.schema.hidden_keystone()
                 ? ": the arbiter is the columns of a unique index" +
                       std::string(embedded ? " or of the primary key" : "") +
                       ", and this relation's tuple key is hidden (BZ-R4)"
                 : ": the arbiter is the tuple key or the columns of a unique index"));
    };
    std::vector<std::uint16_t> cols;
    for (const parser::IndexColumnRef& target : written.conflict_target) {
        auto col = ta.schema.FindColumn(target.name, target.byte_offset);
        if (!col.ok()) return col.status();
        if (col.value() == nullptr) return refuse();
        const auto at = static_cast<std::uint16_t>(col.value() - ta.schema.columns.data());
        if (std::ranges::find(cols, at) != cols.end()) {
            return Status::InvalidArgument("ON CONFLICT names column '" + target.name +
                                           "' twice (byte " + std::to_string(target.byte_offset) +
                                           ")");
        }
        cols.push_back(at);
    }
    const auto same_set = [&](const auto& key) {
        return key.size() == cols.size() &&
               std::is_permutation(cols.begin(), cols.end(), key.begin());
    };
    if (cols.size() == 1 && cols.front() == 0) {
        // **A hidden Keystone is named by no conflict target on a heap**
        // (`heap-and-tuple.md` §3.1b, BZ-R4; EB-Q4 (a)).
        if (ta.heap() && ta.schema.hidden_keystone()) {
            return Status::NotImplemented(
                "ON CONFLICT (" + names() + ") at byte " + std::to_string(at_byte) +
                " names a heap's hidden Keystone, which no conflict target names (BZ-R4); the "
                "arbiter is the columns of a unique index");
        }
        return kTupleKeyArbiter;
    }
    if (embedded && same_set(ta.schema.embedded_key)) return kTupleKeyArbiter;
    for (const catalog::TableAccess::IndexRef& ix : ta.indexes) {
        if (ix.unique && !ix.building && same_set(ix.keys())) return &ix;
    }
    return refuse();
}

std::optional<CommandDispatcher::ConflictKey> CommandDispatcher::ConflictTupleKeyOf(
    const catalog::TableAccess& ta, const std::vector<parser::AstValue>& row) {
    // A full-width row names its tuple key, as `InsertOneRow` reads it.
    const bool named = row.size() == ta.schema.columns.size();
    std::optional<std::uint64_t> written;
    if (named) {
        written = KeystoneIdOf(row.front());
        if (!written.has_value()) return std::nullopt;  // the insert's refusal
    }
    if (ta.schema.embedded_key.empty()) {
        if (!written.has_value()) return std::nullopt;
        return ConflictKey{*written, row.front().byte_offset};
    }
    const std::vector<parser::AstValue> body = InsertBodyOf(ta, row);
    if (body.empty()) return std::nullopt;
    ConflictKey key{written.value_or(0), named ? row.front().byte_offset : 0};
    // A key that does not encode, a NULL in it, or a `keyidentity` that is
    // not the key's id names no id: the insert refuses the row by name.
    if (!EmbeddedRowId(ta.oid, ta, body, named, key.id, key.byte).ok()) return std::nullopt;
    return key;
}

namespace {

// `e` with every `EXCLUDED.<col>` replaced by the proposed row's value of
// `<col>` (CG-Q5 (a)), and every column qualified by the target written bare,
// which is what the target's own columns are to an UPDATE's SET. `proposed`
// is indexed by schema position. Unchanged subtrees are shared.
StatusOr<std::shared_ptr<const parser::Expr>> BindExcluded(
    const std::shared_ptr<const parser::Expr>& e, const catalog::TableAccess& ta,
    const std::vector<parser::AstValue>& proposed, std::string_view table) {
    if (e == nullptr) return e;
    if (e->kind == parser::Expr::Kind::kColumn && !e->qualifier.empty()) {
        if (IEquals(e->qualifier, "EXCLUDED")) {
            auto col = ta.schema.FindColumn(e->column, e->byte_offset);
            if (!col.ok()) return col.status();
            const auto at = col.value() == nullptr
                                ? ta.schema.columns.size()
                                : static_cast<std::size_t>(col.value() - ta.schema.columns.data());
            if (at >= proposed.size() || !ta.schema.columns[at].visible()) {
                return Status::InvalidArgument("EXCLUDED has no column '" + e->column +
                                               "' (byte " + std::to_string(e->byte_offset) + ")");
            }
            auto lit = std::make_shared<parser::Expr>();
            lit->kind = parser::Expr::Kind::kLiteral;
            lit->byte_offset = e->byte_offset;
            lit->literal = proposed[at];
            return std::shared_ptr<const parser::Expr>(std::move(lit));
        }
        if (!IEquals(e->qualifier, table)) {
            return Status::InvalidArgument("'" + e->qualifier +
                                           "' names neither EXCLUDED nor the target (byte " +
                                           std::to_string(e->byte_offset) + ")");
        }
        auto bare = std::make_shared<parser::Expr>(*e);
        bare->qualifier.clear();
        return std::shared_ptr<const parser::Expr>(std::move(bare));
    }
    auto lhs = BindExcluded(e->lhs, ta, proposed, table);
    if (!lhs.ok()) return lhs.status();
    auto rhs = BindExcluded(e->rhs, ta, proposed, table);
    if (!rhs.ok()) return rhs.status();
    bool changed = lhs.value() != e->lhs || rhs.value() != e->rhs;
    std::vector<std::shared_ptr<const parser::Expr>> args;
    args.reserve(e->args.size());
    for (const auto& a : e->args) {
        auto bound = BindExcluded(a, ta, proposed, table);
        if (!bound.ok()) return bound.status();
        changed = changed || bound.value() != a;
        args.push_back(std::move(bound.value()));
    }
    if (!changed) return e;
    auto copy = std::make_shared<parser::Expr>(*e);
    copy->lhs = std::move(lhs.value());
    copy->rhs = std::move(rhs.value());
    copy->args = std::move(args);
    return std::shared_ptr<const parser::Expr>(std::move(copy));
}

}  // namespace

DispatchOutcome CommandDispatcher::InsertOnConflict(catalog::Oid oid,
                                                    const catalog::TableAccess& ta,
                                                    const parser::InsertStmt& written,
                                                    const parser::InsertStmt& shaped,
                                                    const catalog::TableAccess::IndexRef* arbiter,
                                                    WriteScope& scope,
                                                    const exec::StatementContext& context) {
    const bool update = written.on_conflict_do_update;
    const bool bulk = shaped.rows.size() > 1;
    // A row's refusal carries its ordinal in a bulk statement, as the
    // insert loop's does.
    const auto refuse = [&](const Status& s, std::size_t k) {
        const Status carried =
            bulk ? Status::FromWire(static_cast<std::uint32_t>(s.code()),
                                    s.message() + " (row " + std::to_string(k + 1) + ")")
                 : s;
        return Refused(carried);
    };
    if (txn_ == nullptr || scope.txn == nullptr || scope.session == nullptr) {
        return refuse(Status::NotImplemented(
                          "ON CONFLICT at byte " + std::to_string(written.conflict_byte_offset) +
                          " needs the transaction manager: its verdict holds the arbiter's unit"),
                      0);
    }

    // ---- Each row's arbiter, and CG-Q4's refusal, before any row ---------
    //
    // A row met twice would be updated twice, which order alone would
    // decide (CG-Q4 (a)); `DO NOTHING` keeps the first and skips the rest,
    // as its tuple key arm does.
    struct RowPlan {
        std::vector<parser::AstValue> body;
        std::optional<std::uint64_t> key;
        std::optional<exec::UniqueKey> unique;
        std::uint32_t byte = 0;
    };
    std::vector<RowPlan> plans(shaped.rows.size());
    std::set<std::uint64_t> keys_seen;
    // Keyed by the encoded key and compared by value: on a string column
    // the encoding is a prefix (IX6), and two rows that share one are two
    // keys unless `SameUniqueKey` says otherwise.
    std::map<std::vector<std::byte>, std::vector<std::size_t>> uniques_seen;
    for (std::size_t k = 0; k < shaped.rows.size(); ++k) {
        const std::vector<parser::AstValue>& r = shaped.rows[k];
        RowPlan& p = plans[k];
        p.body = InsertBodyOf(ta, r);
        bool repeated = false;
        if (arbiter == nullptr) {
            if (const auto key = ConflictTupleKeyOf(ta, r); key.has_value()) {
                p.key = key->id;
                p.byte = key->byte;
                repeated = !keys_seen.insert(key->id).second;
            }
        } else {
            // A key that does not encode is the insert arm's refusal.
            auto key = exec::EncodeUniqueKey(ta, *arbiter, p.body, 1, {});
            if (key.ok() && key.value().has_value()) {
                p.unique = std::move(*key.value());
                p.byte = p.unique->values.empty() ? 0 : p.unique->values.front().byte_offset;
                std::vector<std::size_t>& alike = uniques_seen[p.unique->encoded];
                repeated = std::ranges::any_of(alike, [&](std::size_t earlier) {
                    return exec::SameUniqueKey(ta, *arbiter, *plans[earlier].unique, *p.unique);
                });
                alike.push_back(k);
            }
        }
        if (repeated && update) {
            return refuse(Status::CardinalityViolation(
                              "ON CONFLICT DO UPDATE would update one row twice: an earlier row "
                              "of this statement names the same " +
                              std::string(arbiter == nullptr ? "tuple key" : "unique key") +
                              " (byte " + std::to_string(p.byte) + ")"),
                          k);
        }
    }

    // ---- The forward check over every row (foreign-keys.md §2a) ----------
    //
    // Hoisted as the insert loop hoists it, so its waits come before any
    // row is written. A row that ends in the update arm holds a parent's
    // `S` it may not use; the update arm checks the fk columns it assigns.
    exec::FkParentVerdicts fk_held;
    if (!ta.fkeys_out.empty()) {
        for (std::size_t k = 0; k < plans.size(); ++k) {
            if (Status s = ResolveForeignKeyParents(ta, plans[k].body, fk_held, scope); !s.ok()) {
                return refuse(s, k);
            }
        }
    }

    std::uint64_t inserted = 0;
    std::uint64_t updated = 0;
    InsertRowResult first{};
    InsertRowResult last{};
    // Every row this statement wrote, by tuple key: a holder among them is
    // one row met twice (CG-Q4 (a)) - an issued key a later row names, or a
    // row an earlier arm moved onto a later row's unique value - which the
    // up-front check, reading only what the rows name, cannot see.
    std::set<std::uint64_t> written_keys;
    for (std::size_t k = 0; k < plans.size(); ++k) {
        const RowPlan& p = plans[k];
        // The arbiter's unit for this row, given back when its write ends.
        UniqueKeyHolds holds(locks_, scope.txn);
        std::optional<std::uint64_t> holder;
        if (arbiter == nullptr && p.key.has_value()) {
            // `DO UPDATE` on the tuple key (`DO NOTHING` on it takes
            // `TupleKeyPlaced`'s path): the key's row unit, waited for -
            // a row under another writer's undecided write is updated
            // after its decide, not skipped - then the slot, which under the
            // unit is decided or this transaction's own.
            if (std::optional<Status> held =
                    BorrowOrWait(scope, txn::LockKey::Tuple(ta.oid, *p.key),
                                 RepeatableReadWait::kCapable)) {
                return refuse(*held, k);
            }
            auto present = exec::LocateRow(page_store_, ta, *p.key);
            if (present.ok()) {
                auto version =
                    heap::PageView(present.value().leaf.bytes()).ReadTuple(present.value().slot);
                if (!version.ok()) return refuse(version.status(), k);
                const bool deleted = version.value().deleted;
                const bool own = version.value().trx_id == scope.txn->id();
                present.value().leaf.Release();
                // CG-Q2 (a), CG-Q3 (a): a delete-mark is neither revived nor
                // stacked on (K1); the key stays bound until `PURGE`.
                if (deleted) {
                    return refuse(
                        Status::AlreadyExists(
                            "tuple key " + std::to_string(*p.key) +
                            (own ? " was deleted by this transaction, and ON CONFLICT DO UPDATE "
                                   "does not revive a deleted row"
                                 : " is held by a deleted row not yet purged; PURGE frees it") +
                            " (byte " + std::to_string(p.byte) + ")"),
                        k);
                }
                holder = *p.key;
            } else if (present.status().code() != StatusCode::kNotFound) {
                // Not an answer about the key: a failed fetch or a stale
                // descent, which BA-S14's re-run takes up where nothing is
                // written yet - never a reason to insert over a held key.
                return refuse(present.status(), k);
            }
        } else if (p.unique.has_value()) {
            auto verdict = CheckUniqueKeyLatest(scope, ta, *arbiter, *p.unique, 0, holds);
            if (!verdict.ok()) return refuse(verdict.status(), k);
            if (verdict.value().kind == exec::UniqueVerdict::Kind::kHeld) {
                if (!update) continue;  // DO NOTHING: the key is held
                const std::uint64_t h = verdict.value().tuple_key;
                // `U` (CP-S2b): the arm is `UPDATE`'s per-row path on `h`,
                // a version claim a child's share on `h` admits.
                if (std::optional<Status> held =
                        BorrowOrWait(scope, txn::LockKey::Tuple(ta.oid, h),
                                     RepeatableReadWait::kCapable, txn::LockMode::kUpdate)) {
                    return refuse(*held, k);
                }
                // **Read `h` again under its `U`** (CG-S0 reading 1b): the key's
                // unit keeps every writer from moving a row onto it, but not
                // `h`'s writer from moving it off between the check and the
                // `U`. Off, the key is free under the unit this row holds.
                // What could move `h` off its value is an `UPDATE` or a
                // `DELETE` of `h`, and `U` refuses both.
                auto still = RowHoldsUniqueKey(ta, *arbiter, h, *p.unique);
                if (!still.ok()) return refuse(still.status(), k);
                if (still.value()) holder = h;
            }
        }

        if (holder.has_value()) {
            // ---- The update arm: UPDATE's per-row path on the holder ----
            if (written_keys.count(*holder) != 0) {
                return refuse(Status::CardinalityViolation(
                                  "ON CONFLICT DO UPDATE would update one row twice: tuple key " +
                                  std::to_string(*holder) +
                                  " was written by an earlier row of this statement (byte " +
                                  std::to_string(p.byte) + ")"),
                              k);
            }
            // `EXCLUDED` of the tuple key is the key the row named, on either
            // arbiter, and NULL where the row omits it.
            std::vector<parser::AstValue> proposed;
            proposed.reserve(ta.schema.columns.size());
            if (shaped.rows[k].size() == ta.schema.columns.size()) {
                proposed.push_back(shaped.rows[k].front());
            } else {
                proposed.emplace_back().type = parser::ValueType::kNull;
            }
            proposed.insert(proposed.end(), p.body.begin(), p.body.end());
            parser::UpdateStmt arm;
            arm.schema = written.schema;
            arm.table_name = written.table_name;
            arm.table_byte_offset = written.table_byte_offset;
            arm.assignments = written.conflict_assignments;
            for (parser::Assignment& a : arm.assignments) {
                auto bound = BindExcluded(a.expr, ta, proposed, written.table_name);
                if (!bound.ok()) return refuse(bound.status(), k);
                a.expr = std::move(bound.value());
            }
            auto snapshot = SnapshotFor(*scope.session);
            if (!snapshot.ok()) return refuse(snapshot.status(), k);
            std::vector<exec::SubqueryResult> subqueries;
            // The statement's context, not one taken per row: two arms of
            // one statement stamp one `NOW()`.
            DispatchOutcome out = UpdateParsed(arm, scope, snapshot.value().snap, WalkCursor{},
                                               context, subqueries, *holder);
            if (!out.status.ok()) return refuse(out.status, k);
            // **A live row this statement's view does not see** - inserted by a
            // transaction that committed after the view was taken - is passed
            // over by `apply`, writing nothing. Neither arm may then claim the
            // row (CG-S0 reading 1, `[quiet-wrong]`): it is refused, retryably,
            // as an UPDATE refuses a row written after its view.
            if (out.rows_affected == 0) {
                return refuse(Status::TxnConflict(
                                  "tuple key " + std::to_string(*holder) +
                                  " was written by a transaction this statement's view does not "
                                  "see; ON CONFLICT DO UPDATE neither inserts nor updates it - "
                                  "retry the statement (byte " +
                                  std::to_string(p.byte) + ")"),
                              k);
            }
            written_keys.insert(*holder);
            ++updated;
            continue;
        }

        // ---- The insert arm -------------------------------------------------
        InsertRowResult row{};
        if (std::optional<Status> err =
                InsertOneRow(oid, ta, shaped.rows[k], scope, fk_held, row)) {
            return refuse(*err, k);
        }
        written_keys.insert(row.id);
        if (inserted == 0) first = row;
        last = row;
        ++inserted;
    }

    if (update) {
        // CG-Q7 (a): one count, inserted rows and updated rows together.
        return WroteRows("INSERTED oid=" + std::to_string(oid) +
                             " rows=" + std::to_string(inserted + updated),
                         inserted + updated, oid);
    }
    if (inserted == 0) return {"INSERTED oid=" + std::to_string(oid) + " rows=0", false, 0};
    return WroteRows("INSERTED oid=" + std::to_string(oid) + " rows=" + std::to_string(inserted) +
                         " first_id=" + std::to_string(first.id) +
                         " last_id=" + std::to_string(last.id),
                     inserted, oid);
}

StatusOr<bool> CommandDispatcher::RowHoldsUniqueKey(const catalog::TableAccess& ta,
                                                    const catalog::TableAccess::IndexRef& ix,
                                                    std::uint64_t tuple_key,
                                                    const exec::UniqueKey& key) {
    auto at = exec::LocateRow(page_store_, ta, tuple_key);
    if (!at.ok()) {
        if (at.status().code() != StatusCode::kNotFound) return at.status();
        return false;
    }
    auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
    if (!tuple.ok() || tuple.value().deleted) return false;
    const std::vector<std::byte> payload(tuple.value().payload.begin(),
                                         tuple.value().payload.end());
    at.value().leaf.Release();  // before the spills are read
    std::vector<parser::AstValue> image(ta.schema.columns.size());
    std::vector<exec::PendingSpill> spills;
    if (Status s = exec::DecodeAndResolve(page_store_, ta.schema, ta.layout, payload, image,
                                          exec::kAllColumnsMask, spills);
        !s.ok()) {
        return s;
    }
    auto now = exec::EncodeUniqueKey(ta, ix, image, /*first_col_pos=*/0, {});
    if (!now.ok() || !now.value().has_value()) return false;
    // By value: equal encodings are a shared prefix on a string key (IX6).
    return exec::SameUniqueKey(ta, ix, *now.value(), key);
}

std::optional<Status> CommandDispatcher::InsertOneRow(
    catalog::Oid oid, const catalog::TableAccess& ta,
    const std::vector<parser::AstValue>& values, WriteScope& scope,
    const exec::FkParentVerdicts& fk_held, InsertRowResult& out) {

    // ---- How a refusal below reaches the wire -----------------------------
    //
    // Every failure below is returned as its `Status` and rendered once, by
    // the caller, through `ErrorReply` - the one spelling that puts
    // `retryable=1` on the wire for a TxnConflict (status.hpp's
    // IsRetryable) - with the `Status` itself on the outcome, so a client
    // reads the code a refusal carries rather than the line (BD-R5's
    // `AlreadyExists` and `OutOfRange` among them). A lock wait's fault net
    // is what refuses that way.

    // ---- Arity, and where the tuple key comes from -----------------------------
    //
    // **Two arities, and the row picks** (docs/spec/heap-and-tuple.md section
    // 4.1); there is no key mode:
    //
    //   ncols     - the caller names the key. values[0] is the tuple key, and the
    //               rest are the columns after it.
    //   ncols - 1 - the caller omits it. The engine issues one from the
    //               relation's cursor, and every value is a body column.
    //
    // The two cannot be confused: no body column may be omitted, so a row's
    // length names one reading. A column-listed row arrives here already in
    // this shape - `NormalizeListedInsertRows` reshaped it, a left-out
    // nullable column as a NULL placeholder (BW-S6).
    const std::size_t ncols = ta.schema.columns.size();
    const bool named_by_row = ncols > 0 && values.size() == ncols;

    if (ncols > 0 && values.size() != ncols && values.size() != ncols - 1) {
        // Before the id: the codec would refuse this row at encode, which
        // sits after the id is settled - and BI9's rule is that a refused row
        // burns nothing.
        return InsertArityRefusal(ta, ncols, values);
    }

    // When the row names its key, the tuple key is values[0] and the body is the
    // rest. Split here, once, so everything downstream - the FK check,
    // assertion admission, EncodeRow, the Cabin witness, index maintenance -
    // keeps receiving exactly the shape it already expects: the columns after
    // the key. The copy is paid only by a row that names its key.
    std::vector<parser::AstValue> body_storage;
    std::uint64_t supplied_id = 0;
    if (named_by_row) {
        const parser::AstValue& key = values.front();
        if (key.type != parser::ValueType::kInt) {
            return Status::InvalidArgument(
                "tuple key column '" + std::string(catalog::NameView(ta.schema.columns.front().name)) +
                "' needs an integer literal (byte " + std::to_string(key.byte_offset) + ")");
        }
        // **Exhausted** (BD-R5 2., `instructions/v3.0.0/workorder-bd-sorted-
        // leaf-named-keys.md`): a key that is no Keystone id is one of the two
        // reasons a named key is refused, `OutOfRange` with its byte - zero, a
        // negative number, one above `kMaxKeystoneId`, or a literal the lexer
        // wrapped past 64 bits (`KeystoneIdOf`, the foreign key's test too).
        // Before the foreign-key and assertion steps, either of which can
        // wait.
        const std::optional<std::uint64_t> id = KeystoneIdOf(key);
        if (!id.has_value()) {
            return Status::OutOfRange(
                "tuple key " + exec::FormatValue(0, key) + " is outside the Keystone id space [" +
                std::to_string(catalog::kFirstRowId) + ", " + std::to_string(kMaxKeystoneId) +
                "] (byte " + std::to_string(key.byte_offset) + ")");
        }
        supplied_id = *id;
        body_storage.assign(values.begin() + 1, values.end());
    }
    const std::vector<parser::AstValue>& body = named_by_row ? body_storage : values;

    // ---- An embedded key names the id (DR-S3e) ----------------------------
    //
    // On a relation whose primary key is embedded every row names its key,
    // whether or not it wrote `keyidentity` (`EmbeddedRowId`): the id is
    // settled here, before anything can wait, and the row then takes the
    // named key's path below - its borrow, its duplicate check, its
    // placement where the id sorts. **A test and a branch for every other
    // relation** (DR-R9): the derivation and its refusals are out of this
    // function's body, and the byte a key's refusal points at is read only
    // where one is said.
    //
    // **A hashed key names a home** (DR-S3f, `exec/hashed_key.hpp`): where
    // the row wrote no `keyidentity`, the id its key hashes to, tried below
    // before an id is issued. Computed here, from the values as written;
    // 0 where the key has none, which no home is.
    const std::uint8_t key_form = ta.schema.key_form;
    const bool embedded = key_form == catalog::kKeyFormEmbedded;
    std::uint32_t embedded_key_byte = 0;
    std::uint64_t home = 0;
    if (key_form != catalog::kKeyFormIssued) {
        if (embedded) {
            if (named_by_row) embedded_key_byte = values.front().byte_offset;
            if (Status s =
                    EmbeddedRowId(oid, ta, body, named_by_row, supplied_id, embedded_key_byte);
                !s.ok()) {
                return s;
            }
        } else if (!named_by_row) {
            home = exec::HashedKeyHomeOf(ta, [&](std::uint16_t pos) -> const parser::AstValue* {
                return pos == 0 || pos > body.size() ? nullptr : &body[pos - 1];
            });
        }
    }
    // Where a refusal for the key points: the tuple key's token, or on an
    // embedded relation that wrote none, the first key column's.
    const auto key_byte = [&]() -> std::uint32_t {
        if (embedded) return embedded_key_byte;
        return named_by_row ? values.front().byte_offset : 0;
    };
    const bool explicit_key = named_by_row || embedded;

    // ---- The forward check (docs/spec/foreign-keys.md §2) ---------------
    //
    // **Before the id is allocated**, which is a stronger form of §2's
    // "before the heap write": a refused row costs no undo work *and* no
    // Keystone id (BI9). VALUES supplies the columns after the tuple key, so a
    // column at schema position c is at index c-1.
    //
    // **The resolution is the caller's** (§2a, AH-R1): `HandleInsert` runs
    // the extraction pass over every row before this function is entered
    // for any of them, so a bulk statement naming one parent descends once.
    // What is left here is the per-row *answer*, which is what keeps the
    // refusal on the row that caused it.
    if (!ta.fkeys_out.empty()) {
        for (const catalog::ForeignKeyRef& fk : ta.fkeys_out) {
            if (fk.column_no == 0 || fk.column_no > body.size()) continue;
            if (Status s = CheckForeignKeyOnWrite(ta, fk, body[fk.column_no - 1], fk_held, scope);
                !s.ok()) {
                return s;
            }
        }
    }

    // ---- The Transition check (BV-R3) ----------------------------------
    //
    // Before the id, for the forward check's reason: a refused row costs
    // no undo work and no Keystone id. Every governed column's value must
    // be an initial state.
    if (!ta.transitions.empty()) {
        if (Status s = exec::CheckTransitionInsert(ta, body, supplied_id); !s.ok()) return s;
    }

    // ---- The unique check (BX-R4) --------------------------------------
    //
    // Before the id, for the forward check's reason, and before anything is
    // placed, so a refused row is a row nothing touched - and holding no
    // page, since the check descends the clustered tree. The key units stay
    // held until this function returns: the row's entries are appended by
    // then, or nothing of it is written (BX-Q2 (a)).
    UniqueKeyHolds unique_holds(locks_, scope.txn);
    if (!ta.indexes.empty()) {
        const UniqueKeysOfRow unique_keys =
            UniqueKeysOf(ta, body, /*first_col_pos=*/1, /*previous=*/{});
        if (std::optional<Status> refused =
                CheckUniqueKeys(scope, ta, unique_keys, /*self=*/0, unique_holds)) {
            return *refused;
        }
    }

    // ---- The admission check (docs/spec/assertion.md §6.2 step 2) -------
    //
    // Before the id for FK's reason: a refused row burns nothing. The
    // reservation (step 3) happens after placement, when the entry has a
    // tuple key and a location to carry - and in a bulk statement this row's
    // admission sees every earlier row's reservation, which is the
    // intra-statement accumulation BI2 exists to keep.
    //
    // **The admitted contribution is held until then** (AT-S5d). The
    // registry is the instance's, and the page work between here and the
    // reservation gives another core's writer time to be admitted against
    // the same group; a pure check here is what let two cores both admit at
    // count 0. `admitted` gives its hold back on every exit that does not
    // reach the reservation - a refusal below, a failed placement, a borrow
    // that parks and re-runs this row.
    //
    // **A rejection a reservation caused is a wait** (AO-S6e-c, census row
    // 11): the registry names the delta's owner (`ReserverOnLocked`), so the
    // statement waits for its decide and asks again - an abort admits the
    // re-run, a commit makes the refusal true. Two transactions each holding
    // a reservation the other needs is a real cycle, refused by the
    // wait-for graph (AO-S4a).
    //
    // `kCapable`: an admission reads the **live** aggregate, never the
    // waiter's view. The tuple key is 0 because no id is issued yet, and 0 is no
    // row's key (`kFirstRowId`).
    std::uint64_t reserver = 0;
    exec::AssertionEnforcer::Hold admitted;
    if (Status s = enforcer_->AdmitInsert(oid, body, WriterId(scope), admitted, &reserver);
        !s.ok()) {
        if (reserver != 0) {
            NoteBlockingWriter(scope.txn, reserver, /*tuple_key=*/0, RepeatableReadWait::kCapable);
        }
        return s;
    }

    // ---- The id, and where the row lands ---------------------------------
    //
    // **A btree places a row where its key sorts** (BD-R2, BD-R6,
    // `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`), so its
    // id is fixed before the descent and no page hold covers the issue or
    // the admission: BB-R1, which fixed the id under the hold of the page it
    // lands on so that placement order was issue order, is withdrawn there
    // (W10) - its one reason was a leaf's key order, which placement keeps.
    // An omitted tuple key: issue, borrow, encode, descend, place. A named key:
    // borrow, encode, admit (advance-or-nothing), descend, the duplicate
    // check, place. A heap is a btree (BZ-R1), so this is every relation's.
    //
    // Both sources sit after admission and the foreign-key check, so a row
    // they refuse burns nothing. **The borrow always precedes the encode**
    // (BB §1.4): a recorded wait survives only while the statement's trail is
    // unchanged, and a spill is a trail entry.
    std::uint64_t row_id = 0;
    std::vector<std::byte> encoded;
    // With a manager, each spill is noted and logged at its append, under
    // its page's hold (`SpillLogFor`); `spills` then stays empty.
    std::vector<exec::AppendedSpill> spills;
    const auto encode = [&]() -> Status {
        const auto log_spill = SpillLogFor(scope, oid, row_id);
        auto row = exec::EncodeRow(
            ta.schema, ta.layout, row_id, body,
            exec::VarHeapSink{&page_store_, ta.varheap_page_id, &spills, ta.oid,
                              log_spill ? &log_spill : nullptr});
        if (!row.ok()) return row.status();
        encoded = std::move(row.value());
        return Status::OK();
    };
    // **A duplicate carries the tuple key token's byte** (BD-R5), as the exhausted
    // refusal above does.
    const auto duplicate_at_tuple_key = [&](const Status& duplicate) {
        if (embedded) return EmbeddedKeyHeld(ta, body, supplied_id, key_byte());
        return Status::AlreadyExists(duplicate.message() + " (byte " +
                                     std::to_string(key_byte()) + ")");
    };
    // The key's borrow, given back by a statement it protected nothing for
    // (BB-S3's review; AZ-S5's shape for a failed check's `S`): nothing was
    // written under it, and kept to the decide it would stall another insert
    // of the same id, waiting on a holder that can no longer place it.
    // By mode (CP-S2b): the `X` the door added and nothing else, so a `U`
    // or `S` this transaction holds on the key stays to the decide.
    const auto give_back = [&](const txn::LockKey& unit, bool held_before) {
        if (held_before || locks_ == nullptr || scope.txn == nullptr) return;
        locks_->ReleaseIf(scope.txn->id(), scope.txn->borrows(),
                          [&](const txn::LockHoldings::Held& h) {
                              return h.key == unit && h.mode == txn::LockMode::kExclusive;
                          });
    };

    // ---- The no-refuse window (BE-Q11) -----------------------------------
    //
    // From here the row writes pages - its spills, its leaf, the indexes,
    // the reservation, the undo record, a root's re-publish - and fetches
    // or creates more after each write. A full pool may refuse only here,
    // before the first of them: past this line a refusal would leave a
    // placed row with no undo record (`a-fetch-refused-after-a-page-write-
    // leaves-the-mutation-half-done.md`, closed; at eeb88f47 under
    // docs/inflight/bugs/). Closed when
    // this function returns, with the row's trail entry written.
    auto window = storage::NoRefuseWindow::Open(page_store_);
    if (!window.ok()) return window.status();

    std::optional<StatusOr<storage::InsertPlacement>> attempt;
    // **A heap places by space, not by key** (DN-Q7 (a)): its key is bound
    // by the Keystone index, so the duplicate the btree's descent answers
    // is asked there first, under the row's unit the borrow below holds.
    const bool heap_rel = ta.heap();
    bool heap_reused = false;
    const auto place = [&]() -> StatusOr<storage::InsertPlacement> {
        if (!heap_rel) {
            return btree::BtreeInsert(page_store_, ta.desc_page_id, row_id, encoded,
                                      /*trx_id=*/WriterId(scope), ta.oid, ta.anchor_page_id);
        }
        // The btree's wording, one refusal for one fact (BD-R5).
        auto present = exec::LocateRow(page_store_, ta, row_id);
        if (present.ok()) {
            auto tuple =
                heap::PageView(present.value().leaf.bytes()).ReadTuple(present.value().slot);
            return btree::DuplicateKey(row_id, present.value().page_id, present.value().slot,
                                       tuple.ok() && tuple.value().deleted);
        }
        if (present.status().code() != StatusCode::kNotFound) return present.status();
        auto at = exec::HeapInsert(page_store_, ta, heap_space(), core_id_, row_id, encoded,
                                   /*trx_id=*/WriterId(scope));
        if (!at.ok()) return at.status();
        heap_reused = at.value().reused;
        return std::move(at.value().placed);
    };
    if (explicit_key) {
        const txn::LockKey key_unit = txn::LockKey::Tuple(ta.oid, supplied_id);
        // **A refused borrow is judged once, and only then** (AO-S6c-c's
        // rule: a key that can never be admitted never waits), so a granted
        // borrow pays nothing for it.
        //
        // A btree (BD-R5): a slot keyed `k` whose latest writer has decided
        // is a duplicate at once. Where that writer is in flight, an
        // undecided **insert** is not yet a duplicate - its rollback frees
        // `k` (W12) - so the statement waits for its decide and the re-run
        // answers by the outcome (BD-Q9 (a)); a committed row under an
        // undecided update or delete is a duplicate at once. Absent, or a
        // lookup that failed, is a wait like any other (a fence over `k`).
        // No mark is consulted (W2 of BZ).
        const auto refuse_if_never_admissible = [&]() -> Status {
            Status verdict = NamedKeyVerdict(ta, supplied_id, key_byte(), scope.txn);
            if (embedded && verdict.code() == StatusCode::kAlreadyExists) {
                return EmbeddedKeyHeld(ta, body, supplied_id, key_byte());
            }
            return verdict;
        };
        const bool held_before =
            scope.txn != nullptr &&
            scope.txn->borrows().HoldsCovering(key_unit, txn::LockMode::kExclusive);
        if (std::optional<Status> held =
                BorrowOrWait(scope, key_unit, RepeatableReadWait::kCapable,
                             txn::LockMode::kExclusive, refuse_if_never_admissible)) {
            return *held;
        }
        row_id = supplied_id;
        if (Status s = encode(); !s.ok()) {
            give_back(key_unit, held_before);
            return s;
        }
        if (after_row_id_fixed_for_test_) after_row_id_fixed_for_test_(row_id);
        // **Admitting before the descent is safe** (BD-R6): every placed id
        // is below the mark, so a key at or above it cannot be a duplicate,
        // and two statements naming one key serialise on its row unit. The
        // admission never refuses; it moves the mark past `k` or leaves it
        // where it is.
        if (Status s = catalog_.AdmitExplicitRowId(
                oid, supplied_id,
                /*above_mark=*/heap_rel && ta.schema.hidden_keystone());
            !s.ok()) {
            give_back(key_unit, held_before);
            if (s.code() == StatusCode::kOutOfRange && heap_rel) {
                return Status::OutOfRange(s.message() + " (byte " + std::to_string(key_byte()) +
                                          ")");
            }
            return s;
        }
        attempt.emplace(place());
        if (!attempt->ok()) give_back(key_unit, held_before);
    } else {
        // ---- A hashed key's home, before an id is issued (DR-S3f) --------
        //
        // The row is placed at its key's home where that is free **now**:
        // its unit asked and never waited for, the id found unbound by a
        // descent before anything is encoded, so a home another writer
        // holds, a live or deleted row keeps, or another key hashed to
        // costs this row nothing but its place - it is issued an id below,
        // as every row of the indexed form was before homes. The home
        // decides nothing else: the key's uniqueness was the index's check,
        // made above before any id was chosen, as for any row (DR-R11).
        bool at_home = false;
        if (home != 0) {
            const txn::LockKey unit = txn::LockKey::Tuple(ta.oid, home);
            const bool held_before =
                scope.txn != nullptr &&
                scope.txn->borrows().HoldsCovering(unit, txn::LockMode::kExclusive);
            const std::optional<Status> busy =
                BorrowOrWait(scope, unit, RepeatableReadWait::kCapable,
                             txn::LockMode::kExclusive, [] {
                                 return Status::AlreadyExists("the home is another writer's");
                             });
            if (busy.has_value() && busy->code() != StatusCode::kAlreadyExists) return *busy;
            if (busy.has_value()) {
                // **The refusal's wake goes with it.** `BorrowChain` leaves
                // one for a statement that ends on its refusal, and this is
                // the one refusal a statement goes on from: left registered,
                // a later wait of this statement that records none of its
                // own would park on the home's holder.
                if (blocking_wake_.has_value()) {
                    locks_->DropWake(blocking_wake_->key, blocking_wake_->slot);
                    blocking_wake_.reset();
                }
            } else {
                // The descent's hold ends with this statement, before
                // anything is encoded or placed.
                const Status bound = exec::LocateRow(page_store_, ta, home).status();
                if (bound.ok()) {
                    give_back(unit, held_before);  // bound: a live row, or a deleted one
                } else if (bound.code() != StatusCode::kNotFound) {
                    give_back(unit, held_before);
                    return bound;
                } else {
                    row_id = home;
                    if (Status s = encode(); !s.ok()) {
                        give_back(unit, held_before);
                        return s;
                    }
                    if (after_row_id_fixed_for_test_) after_row_id_fixed_for_test_(row_id);
                    attempt.emplace(place());
                    at_home = attempt->ok() ||
                              attempt->status().code() != StatusCode::kAlreadyExists;
                    if (!attempt->ok()) give_back(unit, held_before);
                }
            }
        }
        // A refused borrow burns the id (K3), which is then free (BD-R4):
        // nothing is on the trail, so the wait survives and `DispatchAsync`
        // re-runs the statement for a fresh id.
        //
        // **An issued id can meet a named key** (BD-S3's review): a named
        // key at the mark borrows it, an issue draws the same id before the
        // named key's admission moves the mark, and the named key places it
        // first. Its row unit serialises the two, and this placement then
        // finds the key present - which is not a reason an omitted tuple key is
        // refused for. The id is burned, its borrow given back, and another
        // drawn; a spill the abandoned round wrote is left as any failed
        // placement leaves one.
        for (int round = 0; !at_home; ++round) {
            auto issued = catalog_.AllocateRowId(oid);
            if (!issued.ok()) return issued.status();
            row_id = issued.value();
            if (after_row_id_issued_for_test_) after_row_id_issued_for_test_(row_id);
            const txn::LockKey unit = txn::LockKey::Tuple(ta.oid, row_id);
            if (std::optional<Status> held =
                    BorrowOrWait(scope, unit, RepeatableReadWait::kCapable)) {
                return *held;
            }
            spills.clear();
            if (Status s = encode(); !s.ok()) return s;
            if (after_row_id_fixed_for_test_) after_row_id_fixed_for_test_(row_id);
            attempt.emplace(place());
            if (attempt->ok()) break;
            // Nothing was placed, so the burned id's borrow is given back
            // whatever refused it: a structural refusal inside `BEGIN` is
            // re-run (BA-S14) rather than rolled back, and would otherwise
            // hold one burned id per re-run until the decide.
            give_back(unit, /*held_before=*/false);
            if (attempt->status().code() != StatusCode::kAlreadyExists ||
                round + 1 == kMaxIssueRounds) {
                break;
            }
        }
    }
    StatusOr<storage::InsertPlacement> placed = std::move(*attempt);
    if (!placed.ok()) {
        const StatusCode code = placed.status().code();
        // A duplicate, BD-R5's first reason, carries the tuple key token's byte.
        if (explicit_key && code == StatusCode::kAlreadyExists) {
            return duplicate_at_tuple_key(placed.status());
        }
        // Anything else - `OutOfRange` included, which is invariant 3
        // failing - is a placement failure, and is logged.
        if (logging(LogLevel::kWarn)) {
            log_->Warn("btree",
                       "insert into the relation rooted at page " +
                           std::to_string(ta.desc_page_id) +
                           " failed: " + placed.status().message());
        }
        return placed.status();
    }

    // A level the tree grew is published inside the split's own record
    // (`LogSplit`), on the success path below and on E5's take-back alike.

    // ---- E5: a placement no record will describe is taken back ----------
    //
    // BD-R3 E5 (`instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`).
    // From here to the row's trail entry, a failure leaves a row on its leaf
    // with no trail entry and no record, and the leaf is still held
    // (AT-S21). Left there it would shift neighbours redo never sees shift,
    // and its slot would make the next logged insert's slot name a row redo
    // never placed - the mount refuses it (BD-S1's cell). So a btree leaf
    // gives it back under the hold: the slot and its bytes go, the last the
    // leaf allocated. A split cannot give back a rebuilt page, so there the
    // row's slot is retired, keyless, the split is logged without a live row
    // (`kNoTxnId`: no transaction owns a structural change), and a root it
    // grew is published as the success path would.
    const auto take_back = [&](Status failed) -> Status {
        Status undone = [&]() -> Status {
            auto page = page_store_.Get(placed.value().page_id);
            if (!page.ok()) return page.status();
            heap::PageView leaf(page.value().bytes());
            const bool restructured = placed.value().restructured();
            const std::uint16_t slot = placed.value().slot;
            // A heap row on a slot it reused cannot be un-appended: it is
            // retired, and freed by a later release (DN-R2).
            if (Status s = restructured || heap_reused ? leaf.RetireSlot(slot)
                                                       : leaf.UnInsertTuple(slot);
                !s.ok()) {
                return s;
            }
            if (!restructured) return Status::OK();
            page.value().Release();
            if (Status s = LogSplit(placed.value(), wal::kNoTxnId, oid, ta.anchor_page_id);
                !s.ok()) {
                return s;
            }
            placed.value().held.clear();
            return Status::OK();
        }();
        if (!undone.ok() && logging(LogLevel::kError)) {
            log_->Error("btree",
                        "taking back the unlogged placement of id " +
                            std::to_string(row_id) + " failed: " + undone.message());
        }
        // A heap row taken back by retiring leaves a slot to release (DN-R2).
        if (heap_rel) heap_space().NoteDead(ta.oid);
        return failed;
    };

    // ---- The Cabin witness (docs/spec/cabin.md §5) ----------------------
    //
    // **Before the log, deliberately.** A WAL failure below reports an error
    // and leaves the tuple in the page - that is a stated, accepted gap
    // (LogInsert's comment) - and a row sitting in a page that no Cabin
    // witnessed is exactly the completeness break C1 forbids. Witnessing
    // first makes the failure cost a log record and never an authority.
    NoteCabinWrite(ta, body, /*first_col_pos=*/1, row_id, placed.value().page_id,
                   placed.value().slot);

    // ---- Index maintenance (docs/spec/index.md §2) ----------------------
    //
    // Beside the Cabin witness and before the log, for the same reason and a
    // stronger one: a Cabin that missed an append can be un-observed, and an
    // index that missed one has lost a row to every later probe. So this
    // **fails the statement** where the hook above absorbs.
    //
    // `ta` survives this call even when a split republishes an index root:
    // Catalog::AdoptRoot updates the cached entry in place rather than
    // invalidating it (catalog_cache.hpp).
    // Collected only when there is a log to write to, so the unlogged path
    // stays the code it always was.
    std::vector<exec::IndexWrite> index_writes;
    const exec::IndexWriteLog log_index = IndexWriteLogFor(scope, index_writes);
    // The seam fails this exit, not one of its own (BD-S1, E5).
    Status maintained =
        after_placement_for_test_ ? after_placement_for_test_() : Status::OK();
    if (maintained.ok()) {
        maintained = exec::MaintainIndexes(
            catalog_, page_store_, ta, body,
            /*first_col_pos=*/1, encoded, row_id,
            /*previous=*/{}, log_index ? &log_index : nullptr,
            heap_rel ? heap::EncodeRowid(heap::Rowid{placed.value().page_id, placed.value().slot})
                 : 0);
    }
    if (Status s = maintained; !s.ok()) {
        if (logging(LogLevel::kError)) {
            log_->Error("index", "maintaining the indexes of table oid " +
                                     std::to_string(oid) + " for id " +
                                     std::to_string(row_id) + " failed: " + s.message());
        }
        return take_back(s);
    }

    // ---- The reservation (docs/spec/assertion.md §6.2 step 3) -----------
    //
    // The arrival entry, the group delta, the ASSERT_RESERVE record - after
    // placement so the entry carries the row's real location, before the
    // heap records are logged so a crash that kept the reservation and lost
    // the row over-reserves (compensated by the loser's rollback) rather
    // than under-reserving, which no compensation could see. A failure here
    // fails the statement; the abort path unwinds whatever was applied.
    if (Status s = enforcer_->ReserveInsert(page_store_, wal_, WriterId(scope), admitted, oid,
                                            body, row_id, placed.value().page_id,
                                            placed.value().slot);
        !s.ok()) {
        return take_back(s);
    }

    // ---- The rollback trail, and the durable record beside it -----------
    //
    // The trail entry is what a *live* rollback reads; the undo record is
    // what survives a crash. An insert writes a record (RV10) not for
    // visibility but because each record links to the transaction's
    // previous one, and recovery walks that chain
    // (`docs/workplan-wal-recovery.md` §4b).
    //
    // **The tuple is not stamped with this pointer.** `undo_ptr == 0` still
    // means "inserted" to every reader; the record is reachable only
    // through the transaction chain, which is what keeps §3.6's visibility
    // rule intact.
    //
    // **The spills are already noted**, each at its append (`SpillLogFor`),
    // so the take-back's last exit is the undo append. An insert undo record
    // with no row behind it is work recovery counts done.
    if (scope.txn != nullptr) {
        txn::UndoRecordFields rec{};
        rec.prior_trx_id = txn::kNoTrxId;
        rec.prior_undo_ptr = txn::kNoUndoPtr;
        rec.target_page_id = placed.value().page_id;
        rec.target_slot = placed.value().slot;
        rec.type = static_cast<std::uint8_t>(txn::UndoRecordType::kInsert);
        auto ptr = txn_->AppendUndo(*scope.txn, rec, row_id, {});
        if (!ptr.ok()) return take_back(ptr.status());
    }
    if (scope.txn != nullptr) {
        txn_->NoteInsert(*scope.txn, oid, placed.value().page_id, placed.value().slot,
                         row_id);
    }

    if (before_insert_log_for_test_) before_insert_log_for_test_();

    // Logged under the holds the placement handed out, and before the client
    // is answered - this class's header's ordering note (AT-S21).
    if (Status s = LogInsert(placed.value(), encoded,
                             WriterId(scope), oid, ta.anchor_page_id, spills, index_writes,
                             /*own_txn=*/scope.txn == nullptr, heap_rel);
        !s.ok()) {
        if (logging(LogLevel::kError)) {
            log_->Error("wal", "logging the insert of id " + std::to_string(row_id) +
                                   " failed: " + s.message());
        }
        return s;
    }

    // A relation growing a page is rare and structural - the closest thing
    // this engine has to a file extending - so it is Debug, above the
    // per-tuple Trace line below.
    if (placed.value().restructured() && logging(LogLevel::kDebug)) {
        log_->Debug("btree",
                    "relation of table oid " + std::to_string(oid) +
                        " restructured: the row's page " +
                        std::to_string(placed.value().page_id) +
                        " min_key=" + std::to_string(row_id) + " pages_logged=" +
                        std::to_string(placed.value().changes().size()));
    }

    // Trace: one line per inserted tuple. Logged from here rather than from
    // PageView, which is a bare view over page bytes with no business
    // owning a logger - and which the catalog also writes through, where a
    // "heap insert" line would describe a catalog row, not a user tuple.
    if (logging(LogLevel::kTrace)) {
        log_->Trace("btree", "insert page=" + std::to_string(placed.value().page_id) +
                                " slot=" + std::to_string(placed.value().slot) +
                                " id=" + std::to_string(row_id) +
                                " bytes=" + std::to_string(encoded.size()));
    }

    // The page id rides the (single-row) reply because it is no longer
    // implied by the table: a client that wants to `SHOW PAGE` the row it
    // just wrote would otherwise have to walk the chain to guess.
    out.id = row_id;
    out.page_id = placed.value().page_id;
    out.slot = placed.value().slot;
    return std::nullopt;
}

namespace {

// The Keystone id of the row at `at`, or nothing for a dead or retired slot.
std::optional<std::uint64_t> KeyAtSlot(heap::PageView& page, std::uint16_t at) {
    auto payload = page.PayloadAt(at, page.slot_count());
    if (!payload.ok()) return std::nullopt;
    auto key = KeystoneIdOfPayload(payload.value());
    if (!key.ok()) return std::nullopt;
    return key.value();
}

// A btree leaf's highest key: its keyed slots ascend (invariant 4), so the
// last readable one holds it. Nothing for a leaf with no keyed slot.
std::optional<std::uint64_t> HighestKeyOf(heap::PageView& page) {
    for (std::uint16_t at = page.slot_count(); at-- > 0;) {
        if (const std::optional<std::uint64_t> key = KeyAtSlot(page, at); key.has_value()) {
            return key;
        }
    }
    return std::nullopt;
}

// One leaf looked at under a shared hold, before a write walk takes it
// exclusive (`CommandDispatcher::LeafProbe`): whether `wanted` says yes of
// any of its slots, its right sibling, and - where asked and no slot is
// wanted - its highest key, all read under that one hold, which ends here.
struct LeafLook {
    bool wanted = false;
    PageId next = kInvalidPageId;
    std::optional<std::uint64_t> high_key;
};
StatusOr<LeafLook> LookAtLeaf(
    storage::PageStore& store, PageId leaf,
    FunctionRef<StatusOr<bool>(heap::PageView&, std::uint16_t)> wanted, bool want_high_key) {
    auto held = btree::BtreeFetchLeaf(store, leaf, storage::PageAccess::kRead);
    if (!held.ok()) return held.status();
    heap::PageView page(held.value().bytes());
    LeafLook look;
    look.next = page.next_page_id();
    const std::uint16_t slots = page.slot_count();
    for (std::uint16_t slot = 0; slot < slots && !look.wanted; ++slot) {
        auto answer = wanted(page, slot);
        if (!answer.ok()) return answer.status();
        look.wanted = answer.value();
    }
    if (!look.wanted && want_high_key) look.high_key = HighestKeyOf(page);
    return look;
}

}  // namespace

Status CommandDispatcher::WalkBtreeLeaves(
    PageId root, storage::PageAccess page_access,
    const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&, std::uint16_t)>&
        fn,
    WalkCursor* cursor, const WalkBound* bound, WalkSlice* slice, const LeafProbe* probe) {
    const bool resuming = cursor != nullptr && cursor->active;
    const std::uint64_t resume_tuple_key = resuming ? cursor->tuple_key : 0;
    assert((slice == nullptr || cursor != nullptr) && "a pause leaves its place in the cursor");

    // **A fresh descent, not a remembered leaf**, and that is the whole of
    // the btree arm's safety argument. While the statement was parked
    // another session may have split the leaf it stopped in, moving the
    // upper half of that leaf - possibly including rows this walk had
    // already written - into a new right sibling. Returning to the
    // remembered page would visit those rows a second time. Descending by
    // key cannot: the tree is ordered by Keystone id, so a row this walk
    // finished sorts below `resume_tuple_key` wherever a split has since put it,
    // and the skip below is exact rather than positional.
    //
    // **A bounded walk starts at its low key by the same descent** (DU-S1):
    // every key at or above it is in the leaf that would hold it or to its
    // right. A seek that fails for a first walk is a reason to walk from
    // the head, not to fail - the keys below the bound are skipped where
    // they are met, so it is the same walk, and a refusal here would refuse
    // a statement the unbounded walk answers (DU-R4).
    const bool seeking = bound != nullptr && bound->lo > 0;
    auto start = resuming
                     ? btree::BtreeSeekLeaf(page_store_, root,
                                            seeking ? std::max(resume_tuple_key, bound->lo)
                                                    : resume_tuple_key)
                     : seeking ? btree::BtreeSeekLeaf(page_store_, root, bound->lo)
                               : btree::BtreeLeftmostLeaf(page_store_, root);
    if (!start.ok() && seeking && !resuming) {
        storage::ClearStructuralRefusal();
        start = btree::BtreeLeftmostLeaf(page_store_, root);
    }
    if (!start.ok()) return start.status();

    bool cut = false;
    // The walk met a key at or past the bound's high one: every key after
    // it, in this leaf and in every leaf to its right, is past it too
    // (invariant 4: a leaf's keyed slots ascend, and so do the leaves).
    bool past = false;
    std::uint64_t cut_tuple_key = 0;
    // DT: the leaves the statement's run has finished - the slice's count,
    // which outlives this call, since a walk is called again for every row
    // it stopped at (a moved unique key's check) - and the highest key of
    // the last leaf this call finished that held one, what a pause resumes
    // above (`WalkSlice`).
    std::uint32_t uncounted = 0;
    std::uint32_t& leaves_done = slice != nullptr ? slice->walked : uncounted;
    std::optional<std::uint64_t> high_key;
    // **The rows a resumed walk is past**, in one rule for the look and the
    // visit: a slot whose key sorts below the key it resumed at. A slot with
    // no readable key is no such row - it is left to `fn`, the one place
    // that decides what a dead slot means; passing it over here would hide a
    // corrupt page behind a resume.
    const auto finished = [&](heap::PageView& page, std::uint16_t slot) {
        if (!resuming) return false;
        const std::optional<std::uint64_t> key = KeyAtSlot(page, slot);
        return key.has_value() && *key < resume_tuple_key;
    };
    PageId leaf = start.value();
    storage::PageChainGuard guard("relation walk");
    while (leaf != kInvalidPageId) {
        if (Status s = guard.Visit(leaf); !s.ok()) return s;
        // ---- DT: the boundary between two leaves ---------------------------
        //
        // Nothing is held here: the last leaf's hold ended as its visit
        // returned. **Only where the cursor can name the place** - a key
        // above every row visited, and above the key this walk resumed at,
        // so each pause moves the walk on and a resume skips exactly what
        // was done (DT-R3).
        if (slice != nullptr && leaves_done >= slice->leaves && high_key.has_value() &&
            (!resuming || *high_key >= resume_tuple_key)) {
            slice->paused = true;
            cut = true;
            cut_tuple_key = *high_key + 1;
            break;
        }
        // Whether a pause can follow this leaf: the slice's last, and any
        // after it. Only those leaves' highest keys are read (DT-R4).
        const bool may_end_slice = slice != nullptr && leaves_done + 1 >= slice->leaves;
        if (probe != nullptr) {
            // The leaf is looked at before it is taken for writing
            // (`LookAtLeaf`): one no row of which the visitor would write is
            // passed over under the shared hold, never dirtied. A finished
            // row is not asked about: it is the statement's own write, and a
            // `WHERE` asked of it would be asked of a row the visit skips.
            // Nor is a row outside the bound, which the visit never offers
            // (`WalkBound`); a key at or past its high one ends the walk
            // here, where no row before it in the leaf is wanted.
            bool leaf_past = false;
            auto look = LookAtLeaf(
                page_store_, leaf,
                [&](heap::PageView& page, std::uint16_t slot) -> StatusOr<bool> {
                    if (leaf_past || finished(page, slot)) return false;
                    if (bound != nullptr) {
                        const std::optional<std::uint64_t> key = KeyAtSlot(page, slot);
                        if (key.has_value() && *key < bound->lo) return false;
                        if (key.has_value() && *key >= bound->hi) {
                            leaf_past = true;
                            return false;
                        }
                    }
                    return (*probe)(page, slot);
                },
                may_end_slice);
            if (!look.ok()) return look.status();
            if (!look.value().wanted && leaf_past) {
                past = true;
                break;
            }
            if (!look.value().wanted) {
                if (look.value().high_key.has_value()) high_key = look.value().high_key;
                ++leaves_done;
                leaf = look.value().next;
                continue;
            }
        }
        const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&,
                                                            std::uint16_t)>
            guarded = [&](PageId page_id, heap::PageView& page,
                          std::uint16_t slot) -> StatusOr<storage::VisitControl> {
            // The key is read for four reasons and only where each is
            // needed: to skip what a resume has already written, to keep a
            // bounded walk inside its bound, to record where a stop
            // happened, and - once a leaf, at its last slot, for a walk
            // that may pause - to know what the leaf held. A first
            // unbounded walk that never stops and may not pause reads none.
            const auto key_at = [&](std::uint16_t at) { return KeyAtSlot(page, at); };
            // The leaf's highest key, before `fn` sees its last slot
            // (`HighestKeyOf`). **Read only where a pause can follow this
            // leaf**, so the leaves before pay nothing (DT-R4); every leaf
            // from there to the pause is read, and one with no key holds no
            // row to skip and leaves the mark alone.
            if (may_end_slice && slot + 1 == page.slot_count()) {
                if (const std::optional<std::uint64_t> key = HighestKeyOf(page); key.has_value()) {
                    high_key = key;
                }
            }
            if (finished(page, slot)) return storage::VisitControl::kContinue;
            // Outside the bound: a row `fn` would decline (`WalkBound`). Not
            // a cut - the walk is over, with nothing to resume. A slot with
            // no readable key is left to `fn`, as `finished` leaves it.
            if (bound != nullptr) {
                if (const std::optional<std::uint64_t> key = key_at(slot); key.has_value()) {
                    if (*key < bound->lo) return storage::VisitControl::kContinue;
                    if (*key >= bound->hi) {
                        past = true;
                        return storage::VisitControl::kStop;
                    }
                }
            }
            auto outcome = fn(page_id, page, slot);
            if (!outcome.ok() || !outcome.has_value()) return outcome;
            if (outcome.value() == storage::VisitControl::kStop) {
                const std::optional<std::uint64_t> key = key_at(slot);
                // **A stop with no readable key is `Corruption`, not a
                // resume from zero.** `fn` has just read this slot live, so
                // failing to read it back is a corrupt page rather than an
                // ordinary dead slot - and the tempting fallback is the
                // worst outcome the stage can produce. Leaving `cut_tuple_key` at
                // 0 while the cursor goes active makes the resume descend
                // to the *leftmost* leaf and skip nothing, so every row
                // already written is written a second time: the trail
                // doubles, the count doubles, and a ten-row statement
                // answers `UPDATED 16`. That is the silent double-write
                // this arm's key ordering exists to prevent, so it is
                // refused here rather than carried into the resume.
                if (!key.has_value()) {
                    return Status::Corruption(
                        "btree walk stopped at page " + std::to_string(page_id) + " slot " +
                        std::to_string(slot) +
                        " whose Keystone id cannot be read back, so there is no key to resume "
                        "from; refusing rather than resuming from the start of the relation");
                }
                cut = true;
                cut_tuple_key = *key;
            }
            return outcome;
        };
        auto next = btree::BtreeVisitLeafPage(page_store_, leaf, page_access, guarded);
        if (!next.ok()) return next.status();
        if (cut || past) break;
        ++leaves_done;
        leaf = next.value();
    }

    if (cursor != nullptr) {
        if (cut) {
            cursor->tuple_key = cut_tuple_key;
            cursor->active = true;
            cursor->walked = true;
        } else {
            const std::uint32_t done = cursor->rows_done;
            *cursor = WalkCursor{};
            cursor->rows_done = done;
        }
    }
    return Status::OK();
}

Status CommandDispatcher::VisitRelation(
    const catalog::TableAccess& access, storage::PageAccess page_access,
    const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&, std::uint16_t)>&
        fn,
    WalkCursor* cursor, const WalkBound* bound, WalkSlice* slice, const LeafProbe* probe) {
    // A user relation is a btree or a heap (DN); a catalog chain is walked
    // by the catalog, never here.
    if (access.heap()) {
        return WalkHeapPages(access, page_access, fn, cursor, slice, probe);
    }
    if (access.clustered_type != catalog::ClusteredType::kBtree) {
        return Status::Corruption("relation oid " + std::to_string(access.oid) +
                                  " is not a btree or a heap");
    }
    return WalkBtreeLeaves(access.desc_page_id, page_access, fn, cursor, bound, slice, probe);
}

StatusOr<bool> CommandDispatcher::StepHeapRelease(std::uint32_t budget) {
    if (locks_ == nullptr) return false;  // no fence to judge under (DD-R8)
    if (!heap_release_.has_value()) {
        const std::optional<std::uint64_t> next = heap_space().TakeDead();
        if (!next.has_value()) return false;
        heap_release_.emplace(static_cast<catalog::Oid>(*next));
    }
    const std::uint64_t holder = NextReadHolder();
    txn::LockHoldings holdings;
    const ReleaseAtScopeEnd give_back{*locks_, holder, holdings};
    auto took = locks_->TryAcquire(holder, txn::LockKey::Relation(heap_release_->rel_oid()),
                                   txn::LockMode::kIntentionExclusive, holdings);
    if (!took.ok()) return took.status();
    if (!took.value()) return true;  // a DDL holds the relation: asked again next tick
    exec::HeapReleaseContext cx{page_store_, catalog_, txn_, wal_, *locks_, holder,
                                holdings, heap_space()};
    const storage::DrainOnPressure drain(page_store_);
    const Status stepped = heap_release_->Step(cx, budget);
    if (!stepped.ok() || heap_release_->done()) {
        last_heap_release_ = heap_release_->counts();
        // A failed job is queued again whole: its slots stay retired, which
        // is the state before it ran, and the tick logs the refusal.
        if (!stepped.ok()) heap_space().NoteDead(heap_release_->rel_oid());
        heap_release_.reset();
        if (!stepped.ok()) return stepped;
    }
    return true;
}

void CommandDispatcher::QueueIndexPurges() {
    if (!index_purge_.has_value()) return;
    for (const auto& [oid, activity] : stats::RelationStats::Snapshot()) {
        index_purge_->Offer(oid, activity.deletes, activity.key_updates);
    }
}

StatusOr<bool> CommandDispatcher::StepIndexPurge(std::uint32_t budget) {
    // No fence or no horizon to judge under (DD-R8): `PURGE INDEX` refuses
    // there, and the driver does nothing.
    if (!index_purge_.has_value() || locks_ == nullptr || txn_ == nullptr) return false;
    const std::optional<catalog::Oid> rel = index_purge_->Current();
    if (!rel.has_value()) return false;
    const std::uint64_t holder = NextReadHolder();
    txn::LockHoldings holdings;
    const ReleaseAtScopeEnd give_back{*locks_, holder, holdings};
    auto took = locks_->TryAcquire(holder, txn::LockKey::Relation(*rel),
                                   txn::LockMode::kIntentionExclusive, holdings);
    if (!took.ok()) return took.status();
    if (!took.value()) return true;  // a DDL holds the relation: asked again next tick
    const storage::DrainOnPressure drain(page_store_);
    if (Status s = index_purge_->Step(page_store_, catalog_, txn_, wal_, *locks_, holder,
                                      holdings, budget);
        !s.ok()) {
        return s;
    }
    return index_purge_->owed();
}

Status CommandDispatcher::WalkHeapPages(
    const catalog::TableAccess& access, storage::PageAccess page_access,
    const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&, std::uint16_t)>&
        fn,
    WalkCursor* cursor, WalkSlice* slice, const LeafProbe* probe) {
    // **A heap's rows never move** (DN, invariant 13; no page divides or is
    // compacted), so a resume returns to the page and slot the walk stopped
    // at: a row it finished is behind that place and one it did not is at
    // or after it. A row placed while the walk was parked - on a page the
    // walk passed, or on a slot a release freed behind it - is invisible to
    // a snapshot minted before the park, as on a btree.
    const bool resuming = cursor != nullptr && cursor->active;
    assert((slice == nullptr || cursor != nullptr) && "a pause leaves its place in the cursor");
    PageId page = resuming ? cursor->page : access.desc_page_id;
    const std::uint16_t first_slot = resuming ? cursor->slot : 0;
    bool cut = false;
    PageId cut_page = kInvalidPageId;
    std::uint16_t cut_slot = 0;
    // DT: the pages the statement's run has finished, as the btree walk's,
    // and whether this call finished one - a call that resumed inside a page
    // has no boundary behind it yet, and its place is that page's slot.
    std::uint32_t uncounted = 0;
    std::uint32_t& pages_done = slice != nullptr ? slice->walked : uncounted;
    bool crossed = false;
    storage::PageChainGuard guard("heap walk");
    while (page != kInvalidPageId) {
        if (Status s = guard.Visit(page); !s.ok()) return s;
        // DT: the boundary between two pages, `WalkBtreeLeaves`' with a
        // place in hand already - this page's first slot, since a heap's
        // rows never move.
        if (slice != nullptr && crossed && pages_done >= slice->leaves) {
            slice->paused = true;
            cut = true;
            cut_page = page;
            cut_slot = 0;
            break;
        }
        // The slots a resumed walk is past, for the look and the visit: those
        // below the slot it resumed at, on the page it resumed in.
        const bool first = resuming && page == cursor->page;
        if (probe != nullptr) {
            // As the btree walk: a page no row of which would be written is
            // passed over under a shared hold.
            auto look = LookAtLeaf(
                page_store_, page,
                [&](heap::PageView& view, std::uint16_t slot) -> StatusOr<bool> {
                    if (first && slot < first_slot) return false;
                    return (*probe)(view, slot);
                },
                /*want_high_key=*/false);
            if (!look.ok()) return look.status();
            if (!look.value().wanted) {
                ++pages_done;
                crossed = true;
                page = look.value().next;
                continue;
            }
        }
        const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&,
                                                            std::uint16_t)>
            guarded = [&](PageId page_id, heap::PageView& view,
                          std::uint16_t slot) -> StatusOr<storage::VisitControl> {
            if (first && slot < first_slot) return storage::VisitControl::kContinue;
            auto outcome = fn(page_id, view, slot);
            if (outcome.ok() && outcome.value() == storage::VisitControl::kStop) {
                cut = true;
                cut_page = page_id;
                cut_slot = slot;
            }
            return outcome;
        };
        auto next = btree::BtreeVisitLeafPage(page_store_, page, page_access, guarded);
        if (!next.ok()) return next.status();
        if (cut) break;
        ++pages_done;
        crossed = true;
        page = next.value();
    }
    if (cursor != nullptr) {
        if (cut) {
            cursor->page = cut_page;
            cursor->slot = cut_slot;
            cursor->active = true;
            cursor->walked = true;
        } else {
            const std::uint32_t done = cursor->rows_done;
            *cursor = WalkCursor{};
            cursor->rows_done = done;
        }
    }
    return Status::OK();
}

namespace {

// Is `cond` a non-negative integer literal compared against `access`'s
// tuple key, and if so which id? What `FoldTupleKeyWindow` reads a bound
// off, from the raw condition. Answers `nullopt` for every kind that is not
// a `kCompareValue` against a literal, leaving `kBetween` to the fold,
// which knows it carries two bounds.
std::optional<std::uint64_t> TupleKeyLiteral(const catalog::TableAccess& access,
                                             const parser::Condition& cond) {
    if (access.schema.columns.empty()) return std::nullopt;
    // **`kind` before `op` and before `val`.** `op` only means anything
    // for a `kCompareValue` (`ast.hpp` says so), and every other kind
    // leaves it at its `kEq` default. For most of them that is harmless
    // because `val` is unset and the type test below rejects it - but
    // **`kBetween` carries a real integer literal in `val`: its *low
    // bound*.** Without this line `WHERE id BETWEEN 2 AND 5` reads as
    // `WHERE id = 2` and the window folds to that one key. The compiled
    // WHERE is unaffected: `exec::CompileWhere` lowers a `kBetween` into
    // two conjuncts.
    if (cond.kind != parser::PredicateKind::kCompareValue) return std::nullopt;
    if (cond.rhs_kind != parser::RhsKind::kLiteral) return std::nullopt;
    if (cond.val.type != parser::ValueType::kInt) return std::nullopt;
    // A literal past int64 wrapped in the lexer, so `int_val` is not its
    // value: no window, rather than the one its wrap names (BH-S5's review).
    if (parser::IntLiteralWrapped(cond.val)) return std::nullopt;
    // Negative ids do not exist (invariant 7 zero-extends the id),
    // so a negative literal is a guaranteed miss - and casting it to
    // uint64 would probe an enormous tuple key instead.
    if (cond.val.int_val < 0) return std::nullopt;
    if (!NamesTupleKey(access.schema, cond.col.name)) return std::nullopt;
    return static_cast<std::uint64_t>(cond.val.int_val);
}

}  // namespace

CommandDispatcher::DdlScope CommandDispatcher::DdlScopeFor(WriteScope& write) {
    DdlScope scope;
    if (write.txn == nullptr) return scope;  // no manager: kBootstrapXid, as ever
    scope.txn = write.txn;
    scope.trx_id = write.txn->id();
    // **Open before the first catalog write**, not at `MarkHoldsDdl` after
    // it: a row on the page while no core counts it open is one another
    // core's unfiltered read binds (`ViewFor`).
    OpenDdl(scope.trx_id);
    InstallDdlUndoHook(write.txn);
    return scope;
}

void CommandDispatcher::InstallDdlUndoHook(txn::Transaction* txn) {
    // RV3-3: the undo record for each catalog write, appended **inside**
    // the catalog's write points so it precedes the row's own record in
    // the log - redo alone must never be able to resurrect a loser's row
    // that the undo phase has no record to retire. Captures the raw
    // transaction pointer; FinishDdlStatement uninstalls before the scope
    // resolves, so the capture cannot outlive its transaction - and the
    // dispatcher is core-local, so no other session's statement can run
    // between install and uninstall.
    catalog_.SetDdlUndoHook([this, t = txn](
                                const catalog::Catalog::DdlUndoEvent& e) -> Status {
        txn::UndoRecordFields rec{};
        rec.target_page_id = e.page_id;
        rec.target_slot = e.slot;
        rec.prior_trx_id = e.prior_trx;
        rec.prior_undo_ptr = e.prior_undo;
        std::span<const std::byte> image{};
        switch (e.kind) {
            case catalog::Catalog::DdlUndoEvent::Kind::kInsert:
                rec.type = static_cast<std::uint8_t>(txn::UndoRecordType::kInsert);
                rec.prior_trx_id = txn::kNoTrxId;
                rec.prior_undo_ptr = txn::kNoUndoPtr;
                break;
            case catalog::Catalog::DdlUndoEvent::Kind::kOverwrite:
                rec.type = static_cast<std::uint8_t>(txn::UndoRecordType::kOverwrite);
                image = e.bytes;  // the prior image - the only copy a crash leaves
                break;
            case catalog::Catalog::DdlUndoEvent::Kind::kDeleteMark:
                rec.type = static_cast<std::uint8_t>(txn::UndoRecordType::kDeleteMark);
                break;
        }
        auto ptr = txn_->AppendUndo(*t, rec, e.tuple_key, image);
        return ptr.ok() ? Status::OK() : ptr.status();
    });
}

// Every DDL route runs inside this and only this, which is what makes "no
// handler may skip FinishDdlStatement" structural rather than a convention
// a fifth route forgets: the undo hook the body installs
// through DdlScopeFor(scope) dies here, on every exit, and the implicit
// transaction D2 opens resolves here too.
template <typename Fn>
DispatchOutcome CommandDispatcher::InDdlStatement(Session& session, Fn&& body,
                                                  std::optional<txn::IsolationLevel> isolation) {
    auto opened = BeginWrite(session, isolation);
    if (!opened.ok()) return Refused(opened.status());
    WriteScope scope = opened.value();
    DispatchOutcome out = body(scope);
    // **A build handed on is finished by its run** (A1 stage 2), which took
    // the scope: its tail installs the hook again and runs this function.
    // The hook goes now, before the first yield lets another statement of
    // this core write the catalog under it.
    if (out.build_run != nullptr) {
        catalog_.SetDdlUndoHook(nullptr);
        return out;
    }
    FinishDdlStatement(session, scope, out);
    return out;
}

void CommandDispatcher::FinishDdlStatement(Session& session, WriteScope& scope,
                                           DispatchOutcome& out) {
    // Unconditionally, every exit: the hook captures this statement's
    // transaction, and the next statement on this shared dispatcher may
    // belong to another session.
    catalog_.SetDdlUndoHook(nullptr);

    const bool owned = scope.owned && scope.txn != nullptr;
    const std::uint64_t id = owned ? scope.txn->id() : 0;
    const bool failed = out.response.rfind("ERR ", 0) == 0;
    const Status verdict =
        failed ? Status::InvalidArgument(out.response) : Status::OK();
    const Status ended = EndWrite(session, scope, verdict);
    if (!ended.ok() && !failed) {
        // The DDL succeeded and its commit did not - the commit failure is
        // the client's answer, exactly as the DML handlers report it.
        out = Refused(ended);
    }
    // The implicit transaction resolved inside EndWrite, so the seam that
    // explicit COMMIT/ROLLBACK reaches through EndDdlScope runs here: the
    // cache the open DDL filtered is stale either way, and settled marks
    // are worth one sweep (§5d). Committed, it also queues a drop's
    // reclaim (BF-R9), at the commit EndWrite acknowledged.
    const bool committed = !failed && ended.ok();
    if (owned) {
        EndDdlScopeById(id, committed ? session.acknowledged_commit_lsn() : wal::kNoLsn);
    }
}

Status CommandDispatcher::EnsureStatementBoundary(Session& session) {
    if (txn_ == nullptr || !session.in_explicit_txn()) return Status::OK();
    if (statement_boundary_taken_) return Status::OK();
    if (Session::ReadOnlyTxn* ro = session.read_only_txn(); ro != nullptr) {
        // `StartStatement`'s branch for the kind with no transaction: under
        // READ COMMITTED a fresh view, the held lease re-pointed at it -
        // never dropped and taken again (CS-R3).
        if (ro->isolation == txn::IsolationLevel::kReadCommitted) {
            ro->view = txn_->MintReadView(txn::kNoTrxId);
            txn_->RefreshReader(ro->lease, ro->view, statement_head_ns_);
            session.NoteViewMinted(statement_head_ns_);
        }
        statement_boundary_taken_ = true;
        return Status::OK();
    }
    txn::Transaction* txn = session.transaction();
    if (txn == nullptr) return Status::OK();
    if (Status s = txn_->StartStatement(*txn, statement_head_ns_); !s.ok()) return s;
    // Re-minted under READ COMMITTED alone; REPEATABLE READ keeps `BEGIN`'s.
    if (txn->isolation() == txn::IsolationLevel::kReadCommitted) {
        session.NoteViewMinted(statement_head_ns_);
    }
    statement_boundary_taken_ = true;
    return Status::OK();
}

std::optional<txn::ReadView> CommandDispatcher::ViewFor(Session& session) {
    // The fast path, and the one nearly every statement takes. **The
    // instance's count, not this core's `ddl_txns_`**: a DDL open on
    // another core writes rows this core's unfiltered read would bind. And the
    // count the statement head read before it revalidated: a DDL open then
    // may have closed since, leaving a cache this head did not drop.
    if (txn_ == nullptr || (!ddl_open_at_head_ && !txn_->visibility().AnyDdlOpen())) {
        return std::nullopt;
    }
    return MintResolveView(session);
}

txn::ReadView CommandDispatcher::MintResolveView(Session& session) {
    // Take the statement boundary if nothing has yet, so a route that
    // never reaches `SnapshotFor`/`BeginWrite` still resolves under a
    // current view. A failure here means the transaction is no longer
    // active, which the statement itself is about to report - resolving
    // under the view it already holds is the harmless answer.
    (void)EnsureStatementBoundary(session);

    // Inside a transaction, that transaction's own view: it must see the
    // relations it created and no one else's uncommitted ones.
    if (session.in_explicit_txn() && session.transaction() != nullptr) {
        return session.transaction()->view();
    }
    if (const Session::ReadOnlyTxn* ro = session.read_only_txn(); ro != nullptr) return ro->view;
    // Autocommit: everything committed right now. Minted per resolution
    // rather than reused, because "right now" is the whole meaning of an
    // autocommit read - and this only runs while DDL is genuinely open.
    return txn_->MintCheckView(txn::kNoTrxId);
}

std::optional<DispatchOutcome> CommandDispatcher::ExistingRelationReply(
    catalog::Oid namespace_oid, std::string_view name) {
    // **Deliberately unfiltered, and this is a decision rather than an
    // omission** (ddl-transactional.md §6's second open item: what two
    // transactions creating the same name should do).
    //
    // Resolving this under the session's view would hide another
    // transaction's uncommitted relation of the same name, both creates
    // would succeed, and the catalog would end up with two rows claiming
    // one name - the last-writer-wins outcome the spec declines. Seeing
    // everything means the second create is **refused** while the first is
    // still open, which is the conservative half of that decision and the
    // one that cannot corrupt anything.
    //
    // The cost, stated because a user will hit it: the refusal can be
    // spurious - if the first transaction rolls back, the name was never
    // taken - and it names a relation the asker cannot see. Improving that
    // message, or holding the second create instead of refusing it, is
    // what the spec still has open.
    //
    // A name is taken within its namespace (namespace.md NS6), so the same
    // name in another namespace is no collision.
    auto existing = catalog_.FindTableOidByName(namespace_oid, name);
    if (existing.status().code() == StatusCode::kNotFound) return std::nullopt;
    if (!existing.ok()) {
        return Refused(existing.status());
    }
    return DispatchOutcome{"EXISTS oid=" + std::to_string(existing.value()), false};
}

void CommandDispatcher::SweepSettledDeleteMarks() {
    // **System core only, as a placement, not an authority.** The sweep
    // judges every mark by the instance's floor and horizon
    // (`ResolvedForEveryReader`, AN-S2), and every core writes the catalog
    // and takes DDL (AT-S5): one core sweeps so two do not walk the same
    // chains at once, and core 0 is the one because it is always present.
    // Sound on any core at any moment: every view that can read a
    // superseded version is registered, a check view needs no lease by
    // proof (`txn.md` §4.1), and the predicate is instance-wide.
    if (core_id_ != catalog::kSystemCore || txn_ == nullptr) return;
    const std::uint64_t marks = catalog_.MarkCount();
    if (marks == 0) return;
    const txn::TransactionManager::Settlement settlement = txn_->SettlementNow();
    if (purge_seen_ == PurgeSeen{settlement, marks}) return;
    auto purged = catalog_.PurgeSettledDeleteMarks();
    ++catalog_purge_sweeps_;
    // The count after the sweep, so its own retirements do not read as a
    // change; the settlement from before it, so a move during it does.
    purge_seen_ = PurgeSeen{settlement, catalog_.MarkCount()};
    if (purged.ok()) {
        catalog_marks_purged_ += purged.value();
    } else if (log_ != nullptr) {
        log_->Warn("catalog", "delete-mark purge failed: " + purged.status().message());
    }
}

void CommandDispatcher::EndDdlScope(const Session& session, wal::Lsn committed_lsn) {
    const txn::Transaction* txn = session.transaction();
    if (txn == nullptr) return;
    EndDdlScopeById(txn->id(), committed_lsn);
}

void CommandDispatcher::NoteOwedIndex(const WriteScope& scope, catalog::Oid rel_oid,
                                      catalog::Oid index_oid, bool created) {
    // Only a decide can settle it, and only a real transaction decides; a
    // bootstrap-id DDL (tests) is left to the next mount's scan (BY-R1).
    if (reclaim_queue_ == nullptr || scope.txn == nullptr) return;
    auto table = catalog_.GetSysTableRow(rel_oid);
    if (!table.ok() || table.value().anchor_page_id == kInvalidPageId) return;
    owed_indexes_.push_back(
        OwedIndex{scope.txn->id(), rel_oid, table.value().anchor_page_id, index_oid, created});
}

void CommandDispatcher::NoteIndexRowDropped(DdlScope& ddl,
                                            const catalog::CatalogRowChange& change) {
    if (ddl.txn == nullptr || change.page_id == kInvalidPageId) return;
    txn_->NoteDeleteMark(*ddl.txn, static_cast<std::uint32_t>(change.rel_oid), change.page_id,
                         change.slot, change.oid, change.prior_trx_id, change.prior_undo_ptr);
    MarkHoldsDdl(*ddl.txn);
}

void CommandDispatcher::NoteRowWritten(DdlScope& ddl, const catalog::CatalogRowRef& row) {
    if (ddl.txn == nullptr || row.page_id == kInvalidPageId) return;
    ddl.written.push_back(row);
    NoteDdlRows(ddl);
}

void CommandDispatcher::EndDdlScopeById(std::uint64_t txn_id, wal::Lsn committed_lsn) {
    const bool held_ddl = std::erase(ddl_txns_, txn_id) > 0;
    // **Both endings invalidate.** A rollback compensates through the page,
    // behind the catalog's back. A commit is the moment a delete-mark
    // starts counting (DT9, `ddl-transactional.md` §5b): a cache filled
    // during an open `DROP INDEX` holds the index deliberately, and holding
    // it past the commit would keep maintaining an index that is gone.
    // Unconditional, since a DDL ending is rare and the clear is cheap.
    if (held_ddl) catalog_.InvalidateAfterCompensation();
    // Uncounted after the decide - committed, its rows are visible to every
    // view; rolled back, compensated - and after the word moved above, so a
    // core that next takes the unfiltered path drops a cache filled while
    // the DDL was open at its next statement head.
    if (held_ddl) txn_->visibility().NoteDdlClosed();
    // **A committed drop is queued with the word the commit moved to**
    // (BF-R9): read after the move above, so every statement whose memo
    // could hold the relation revalidated below it. Any other ending
    // forgets the drop: a rolled-back retype owes nothing.
    for (auto owed = owed_drops_.begin(); owed != owed_drops_.end();) {
        if (owed->txn_id != txn_id) {
            ++owed;
            continue;
        }
        if (committed_lsn != wal::kNoLsn) {
            if (reclaim_queue_ != nullptr && !owed->view) {
                reclaim_queue_->EnqueueCommittedDrop(owed->oid, owed->roots, committed_lsn,
                                                     catalog_.schema_word_now());
            }
            ForgetDropped(owed->oid);
        }
        owed = owed_drops_.erase(owed);
    }
    // BY-R2: a committed drop's tree, and a create's tree at every other
    // ending. The gate: past a commit; at a rollback, which names no commit,
    // the log's end now - every record the build itself wrote lies below it.
    // A rolled-back create is re-gated once the epochs pass (CI A5): an
    // online build's peers may still be logging into its tree until their
    // statements end. An `X` build's has none, and waits one redo-start
    // advance longer for it - one rule rather than a flag per build.
    const bool committed = committed_lsn != wal::kNoLsn;
    const wal::Lsn gate =
        committed ? committed_lsn + 1 : (wal_ != nullptr ? wal_->appended_lsn() : 0);
    // DV-S2: a create that did not stand - rolled back, or failed and
    // committed anyway - is walked from its anchor as a dropped relation is,
    // past the same gate. Before the index jobs below, which its relation
    // job then supersedes (BY-R3).
    for (auto owed = owed_creates_.begin(); owed != owed_creates_.end();) {
        if (owed->txn_id != txn_id) {
            ++owed;
            continue;
        }
        if (!committed || owed->failed) {
            // Queued whether or not the abort itself succeeded: a failed
            // abort is a failed log write, which fail-stops the log, so the
            // redo start never reaches this gate and the job never runs.
            reclaim_queue_->EnqueueUndoneCreate(owed->made.oid, owed->made.roots, gate,
                                                catalog_.schema_word_now());
        }
        owed = owed_creates_.erase(owed);
    }
    for (auto owed = owed_indexes_.begin(); owed != owed_indexes_.end();) {
        if (owed->txn_id != txn_id) {
            ++owed;
            continue;
        }
        if (owed->created != committed) {
            reclaim_queue_->EnqueueOrphanedIndex(owed->rel_oid, owed->anchor, owed->index_oid,
                                                 gate, catalog_.schema_word_now(),
                                                 /*regate=*/owed->created);
        }
        owed = owed_indexes_.erase(owed);
    }
}

void CommandDispatcher::MarkHoldsDdl(txn::Transaction& txn) { txn.NoteWroteCatalog(); }

void CommandDispatcher::OpenDdl(std::uint64_t txn_id) {
    if (std::find(ddl_txns_.begin(), ddl_txns_.end(), txn_id) != ddl_txns_.end()) return;
    ddl_txns_.push_back(txn_id);
    txn_->visibility().NoteDdlOpened();
}

void CommandDispatcher::NoteCatalogRowChanges(
    DdlScope& scope, const std::vector<catalog::CatalogRowChange>& changed) {
    // The rollback trail for a DDL route that *changes* rows rather than
    // inserting them - `DROP TABLE`, `DROP NAMESPACE`, `DROP COLUMN` and
    // `PURGE DROPPED COLUMNS`' flag. An autocommit DDL runs under the
    // transaction `BeginWrite` opened (D2), so it has one to serve; only a
    // write under no transaction - `kBootstrapXid` - has none.
    if (scope.txn == nullptr) return;
    for (const catalog::CatalogRowChange& c : changed) {
        if (c.deleted) {
            txn_->NoteDeleteMark(*scope.txn, static_cast<std::uint32_t>(c.rel_oid), c.page_id,
                                 c.slot, c.oid, c.prior_trx_id, c.prior_undo_ptr);
        } else {
            txn_->NoteOverwrite(*scope.txn, static_cast<std::uint32_t>(c.rel_oid), c.page_id,
                                c.slot, c.oid, c.prior_trx_id, c.prior_undo_ptr, c.prior_image);
        }
    }
    // Mark the transaction as holding DDL so `ViewFor` starts filtering -
    // **not** by pushing a fake row into `written`, which would put an
    // insert with an invalid page on the trail and have the abort try to
    // retire it.
    if (!changed.empty()) MarkHoldsDdl(*scope.txn);
}

void CommandDispatcher::NoteDdlRows(DdlScope& scope) {
    if (scope.txn == nullptr) return;
    if (!scope.written.empty()) MarkHoldsDdl(*scope.txn);
    for (const catalog::CatalogRowRef& row : scope.written) {
        txn_->NoteInsert(*scope.txn, static_cast<std::uint32_t>(row.rel_oid), row.page_id,
                         row.slot, row.oid);
    }
    scope.written.clear();
}

txn::TransactionManager::RowLocator CommandDispatcher::RowLocatorForRollback() {
    // How a rollback finds a row whose address moved under it
    // (txn/manager.hpp's RowLocator). A btree leaf division relocates half a
    // leaf and renumbers the rest, so an entry recorded earlier in the same
    // transaction can name a slot that now holds a different row - and
    // compensating that blindly writes over a row this transaction never
    // touched.
    //
    // Built per abort rather than installed on the manager: the manager
    // outlives a dispatcher, and a stored callback capturing `this` would
    // outlive its captures. An abort runs entirely inside one dispatch, so a
    // borrowed one cannot dangle.
    return [this](std::uint32_t rel_oid,
                  std::uint64_t tuple_key) -> StatusOr<txn::TransactionManager::RowLocation> {
        auto access = catalog_.InitTableAccess(static_cast<catalog::Oid>(rel_oid));
        if (!access.ok()) return access.status();
        TupleKeyLookup found = LocateByTupleKey(*access.value(), tuple_key);
        if (found.kind != TupleKeyLookup::Kind::kAt) {
            // kAbsent means the row is gone, kScan means the relation has no
            // descent to ask. Neither is a location, and rollback may not
            // guess one - the caller reports rather than compensating a slot
            // it cannot vouch for.
            return Status::NotFound("row id " + std::to_string(tuple_key) + " of relation oid " +
                                    std::to_string(rel_oid) +
                                    " could not be relocated for rollback");
        }
        return txn::TransactionManager::RowLocation{found.at.page_id, found.at.slot,
                                                    std::move(found.at.leaf)};
    };
}

CommandDispatcher::TupleKeyLookup CommandDispatcher::LocateByTupleKey(
    const catalog::TableAccess& access, std::uint64_t tuple_key, storage::PageAccess leaf) {
    // The tree *is* the relation's storage, so its answer is
    // authoritative in both directions: a hit is where the row lives,
    // and a NotFound means no such row - the scan it replaces would
    // visit the same leaf and find the same nothing. This is the one
    // place a point lookup may skip the scan on a miss, and it is
    // allowed precisely because it is not a hint.
    // `leaf` is exclusive for every caller that writes the slot it is
    // handed, and shared for a locking read, which writes none (DC-Q9).
    auto found = exec::LocateRow(page_store_, access, tuple_key, leaf);
    if (found.ok()) {
        return TupleKeyLookup{TupleKeyLookup::Kind::kAt, std::move(found.value())};
    }
    if (found.status().code() == StatusCode::kNotFound) {
        return TupleKeyLookup{TupleKeyLookup::Kind::kAbsent, {}};
    }
    // A corrupt descent or an unreadable page: fall back to the scan
    // rather than fail the query. The scan reaches the leaves through
    // the sibling links, so it can still answer when the index above
    // them cannot.
    if (logging(LogLevel::kWarn)) {
        log_->Warn("btree", "descent for tuple key " + std::to_string(tuple_key) + " in table oid " +
                                std::to_string(access.oid) +
                                " failed, falling back to a scan: " +
                                found.status().message());
    }
    storage::ClearStructuralRefusal();  // the scan answers it (BA-S14)
    return TupleKeyLookup{TupleKeyLookup::Kind::kScan, {}};
}


namespace {

// Where a written column sits in a view's column list.
//
// A view resolves a column by *name* because it has no Schema to resolve
// an index against - the one place a view is not the real path. One
// function rather than one per consumer, and it answers the whole
// question rather than half of it: **the qualifier is part of what was
// written.** A resolver that checked only the name is how
// `SELECT zzz.oid FROM sys.tables` came to be refused while
// `WHERE zzz.oid = 100` was answered - the same spelling, enforced two
// ways, twelve lines apart.
StatusOr<std::size_t> ResolveViewColumn(const exec::CatalogView& view,
                                        const parser::SelectStmt& stmt,
                                        const parser::ColumnName& col) {
    if (col.qualified() && !IEquals(col.qualifier, stmt.from.binding())) {
        return Status::InvalidArgument("'" + col.qualifier + "." + col.name +
                                       "' names no relation in this statement (byte " +
                                       std::to_string(col.byte_offset) + ")");
    }
    for (std::size_t i = 0; i < view.column_names.size(); ++i) {
        if (IEquals(view.column_names[i], col.name)) return i;
    }
    return Status::InvalidArgument("view sys." + stmt.from.table_name + " has no column '" +
                                   col.name + "' (byte " + std::to_string(col.byte_offset) +
                                   ")");
}

// Where a statement's rows go: the session's sink when one is installed
// (KWP), and the newline protocol's text otherwise.
ResultSink& SinkFor(Session& session, TextResultSink& text) {
    return session.result_sink() != nullptr ? *session.result_sink()
                                            : static_cast<ResultSink&>(text);
}

}  // namespace

// **Every `SHOW` is one `SELECT` over one view** (SV1, SV4): the spelling
// is turned into the `SELECT`'s AST - not its text, so an argument keeps the
// byte the client wrote it at (SV2) - and answered by the function the
// `SELECT` path calls. `DESCRIBE <t>` is one more spelling of the same kind.
DispatchOutcome CommandDispatcher::HandleShow(std::string_view line, std::string_view target,
                                              std::string_view arg, Session& session) {
    // A token is a view into `line`; an absent one (`SplitFirstToken`'s
    // empty rest has no address) is the statement's end.
    const auto byte_of = [&](std::string_view token) {
        const std::string_view whole = Trim(line);
        return static_cast<std::uint32_t>(
            (token.data() == nullptr ? whole.data() + whole.size() : token.data()) - line.data());
    };
    const auto refuse = [&](std::string what) {
        const Status s = Status::InvalidArgument(std::move(what));
        return Refused(s);
    };
    static constexpr std::string_view kBudget[] = {
        "oid", "namespace", "name", "next_id", "ids_issued", "ids_remaining", "budget_used_ppm",
        "budget_warning", "budget_exhausted"};
    static constexpr std::string_view kPage[] = {
        "page_id", "page_type", "page_lsn", "level", "min_key", "nr_slots", "lower", "upper",
        "free_space", "next_page_id", "slot", "offset", "length", "dead", "sep_key", "child"};
    static constexpr std::pair<std::string_view, std::string_view> kPlain[] = {
        {"META", "meta"},           {"TABLES", "tables"},
        {"NAMESPACES", "namespaces"}, {"PATTERNS", "patterns"},
        {"ACCESS", "access_stats"}, {"BUDGET", "relation_stats"},
        {"CABINS", "cabins"},       {"INDEXES", "indexes"},
        {"FKEYS", "fkeys"},         {"ASSERTIONS", "assertions"},
        {"CABIN_OPTIMIZER", "cabin_optimizer"},
        {"PAGE", "page_slots"},     {"TRANSITIONS", "transitions"},
        {"PLANS", "plans"},         {"VIEWS", "views"}};

    std::string_view view;
    // `DESCRIBE <t>` / `DESC <t>`: the target is the statement's own verb,
    // so `SHOW DESCRIBE` is no spelling of it.
    if (target.data() == Trim(line).data()) {
        view = "columns";
    } else {
        for (const auto& [name, v] : kPlain) {
            if (IEquals(target, name)) view = v;
        }
    }
    if (view.empty()) {
        return refuse("unknown SHOW target '" + std::string(target) + "' (byte " +
                      std::to_string(byte_of(target)) + ")");
    }

    parser::SelectStmt stmt;
    stmt.from.schema = std::string(exec::kCatalogSchema);
    stmt.from.table_name = std::string(view);
    stmt.from.byte_offset = byte_of(target);
    const auto project = [&](std::span<const std::string_view> columns) {
        for (std::string_view c : columns) {
            parser::ColumnName col;
            col.name = std::string(c);
            col.byte_offset = byte_of(target);
            stmt.projection.push_back(std::move(col));
        }
    };
    // `key = <arg>`, the literal at the byte the client wrote it.
    const auto where_key = [&](std::string_view column, std::string_view token, bool integer) {
        parser::Condition cond;
        cond.kind = parser::PredicateKind::kCompareValue;
        cond.op = parser::CompareOp::kEq;
        cond.rhs_kind = parser::RhsKind::kLiteral;
        cond.col.name = std::string(column);
        cond.col.byte_offset = byte_of(token);
        cond.val.byte_offset = byte_of(token);
        if (integer) {
            std::uint64_t v = 0;
            const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), v);
            if (ec != std::errc() || ptr != token.data() + token.size()) {
                return false;
            }
            cond.val.type = parser::ValueType::kInt;
            cond.val.int_val = static_cast<std::int64_t>(v);
            if (v > static_cast<std::uint64_t>(INT64_MAX)) cond.val.raw_int_text = std::string(token);
        } else {
            cond.val.type = parser::ValueType::kStr;
            cond.val.str_val = std::string(token);
        }
        stmt.where.push_back(std::move(cond));
        return true;
    };

    auto [first, extra] = SplitFirstToken(Trim(arg));
    if (view == "columns") {
        if (!Trim(extra).empty()) {
            return refuse(std::string(target) + " takes at most one relation name (byte " +
                          std::to_string(byte_of(Trim(extra))) + ")");
        }
        if (first.empty()) {
            return refuse("DESCRIBE requires a table name (byte " +
                          std::to_string(byte_of(target) + target.size()) + ")");
        }
        where_key("rel_name", first, false);
    } else if (view == "page_slots") {
        if (first.empty()) {
            return refuse("SHOW PAGE requires a page id (byte " +
                          std::to_string(byte_of(target) + target.size()) + ")");
        }
        if (!where_key("page_id", first, true)) {
            return refuse("invalid page id '" + std::string(first) + "' (byte " +
                          std::to_string(byte_of(first)) + ")");
        }
        const std::string_view option = Trim(extra);
        if (option.empty()) {
            project(kPage);  // `VALUES` adds the payload column
        } else if (!IEquals(option, "VALUES")) {
            return refuse("unknown SHOW PAGE option '" + std::string(option) + "' (byte " +
                          std::to_string(byte_of(option)) + ")");
        }
    } else {
        if (!first.empty()) {
            return refuse("SHOW " + std::string(target) + " takes no argument (byte " +
                          std::to_string(byte_of(first)) + ")");
        }
        if (view == "relation_stats") project(kBudget);
    }
    return HandleCatalogView(stmt, session);
}

DispatchOutcome CommandDispatcher::HandleCatalogView(const parser::SelectStmt& stmt,
                                                     Session& session) {
    // **AG12.** A catalog view's rows come from the catalog's typed readers,
    // not from a step chain - so there is no `RowSink` for AG1's fold to
    // wrap and nothing for it to consume. Refused here rather than
    // half-supported by a second fold over a different row source, which
    // would be exactly the "second place that reasons about statement
    // shape" the placement decision exists to prevent.
    if (stmt.aggregated()) {
        return {"ERR aggregation over a catalog view (sys." + stmt.from.table_name +
                    ") is not supported; a view's rows do not come from a step chain",
                false};
    }

    const SysViewSpec* spec = FindSysView(stmt.from.table_name);
    if (spec == nullptr) {
        const Status s = Status::NotFound("no catalog view named 'sys." + stmt.from.table_name +
                                          "'");
        return Refused(s);
    }
    // **A view's key** (BO-Q12, `sys_views.hpp`): the conjunct
    // `key = <literal>`, coerced to the key's type, is handed to the builder
    // as a bound on what it reads; a required key not written is refused.
    std::optional<parser::AstValue> key;
    // The conjunct the builder took as its key: it bounded what the builder
    // read, and the builder resolved it - `ns.t` names the rows whose
    // `rel_name` is `t` - so it is not compared against those rows again.
    std::optional<std::size_t> key_at;
    if (spec->key_mode != ViewKeyMode::kNone) {
        for (std::size_t i = 0; i < stmt.where.size(); ++i) {
            const parser::Condition& cond = stmt.where[i];
            if (cond.kind != parser::PredicateKind::kCompareValue ||
                cond.op != parser::CompareOp::kEq || cond.rhs_kind != parser::RhsKind::kLiteral ||
                !IEquals(cond.col.name, spec->key_column)) {
                continue;
            }
            catalog::SysColumnRow column{};
            column.type_val = spec->key_type;
            parser::AstValue literal = cond.val;
            if (Status s = exec::CoerceLiteralToColumn(column, literal)
                               .WithContext("column '" + cond.col.name + "' literal at byte " +
                                            std::to_string(cond.val.byte_offset));
                !s.ok()) {
                return Refused(s);
            }
            key = std::move(literal);
            key_at = i;
            break;
        }
        // A relation-name key written bare takes its namespace from a
        // `namespace = '<literal>'` conjunct when there is one, rather than
        // from the session (NS5): `WHERE namespace = 'ledger' AND rel_name =
        // 't'` names `ledger.t`. That conjunct still filters the rows, which
        // all carry the namespace the key resolved in.
        if (key.has_value() && spec->key_type == catalog::kTypeValVarchar &&
            key->str_val.find('.') == std::string::npos) {
            for (const parser::Condition& cond : stmt.where) {
                if (cond.kind == parser::PredicateKind::kCompareValue &&
                    cond.op == parser::CompareOp::kEq && cond.rhs_kind == parser::RhsKind::kLiteral &&
                    IEquals(cond.col.name, "namespace") &&
                    cond.val.type == parser::ValueType::kStr) {
                    key->str_val = cond.val.str_val + "." + key->str_val;
                    break;
                }
            }
        }
        if (!key.has_value() && spec->key_mode == ViewKeyMode::kRequired) {
            const Status s = Status::InvalidArgument(
                "sys." + std::string(spec->name) + " is read one key at a time: write WHERE " +
                std::string(spec->key_column) + " = <literal> (byte " +
                std::to_string(stmt.from.byte_offset) + ")");
            return Refused(s);
        }
    }
    auto view =
        ReadSysView(*spec, session, key.has_value() ? &*key : nullptr, stmt.from.byte_offset);
    if (!view.ok()) {
        return Refused(view.status());
    }
    const exec::CatalogView& rows = view.value();

    // The projection is resolved against the view's own column list rather
    // than a Schema, because a view has none - the names here are the
    // header the reply prints, not a stored definition.
    std::vector<std::size_t> project;
    if (stmt.star()) {
        for (std::size_t i = 0; i < rows.column_names.size(); ++i) project.push_back(i);
    } else {
        for (const parser::ColumnName& col : stmt.projection) {
            auto found = ResolveViewColumn(rows, stmt, col);
            if (!found.ok()) return Refused(found.status());
            project.push_back(found.value());
        }
    }

    // **`ORDER BY` over a view (BO-Q3, W4)**: each key resolved against the
    // view's columns before any row is read, as the WHERE below is, and
    // ordered by the engine's one ordering (`exec::OrderKeyOf`) under
    // the type the view declares - not by a second comparator. No
    // `sort_max_rows` cap: the cap bounds what a walk would buffer, and a
    // view's rows are already whole in memory before the sort sees them.
    std::vector<std::pair<std::size_t, bool>> sort_by;
    sort_by.reserve(stmt.order_by.size());
    for (const parser::SortKey& key : stmt.order_by) {
        auto at = ResolveViewColumn(rows, stmt, key.key.column);
        if (!at.ok()) return Refused(at.status());
        sort_by.emplace_back(at.value(), key.descending);
    }

    // A WHERE clause still applies. The values are ordinary AstValues by
    // now, so this compares them exactly as the row evaluator does - but
    // by *name*, because a view has no schema to resolve an index against.
    // That is the one place a view is not the real path; it is confined
    // here, and a subquery predicate is refused rather than half-applied.
    //
    // **Resolved once, before any row is read.** Every question below is a
    // property of the statement, not of a row - is this a predicate shape
    // a view can answer, does this column exist - and asking them inside
    // the row loop made the *refusal* depend on how many rows the catalog
    // happened to hold. `SELECT * FROM sys.patterns WHERE oid =
    // fetch_id` answered a header on a fresh instance, because the loop
    // never ran, and refused over `sys.tables`, because it did. A refusal
    // that data can silence is not a refusal.
    std::vector<std::size_t> where_at;
    where_at.reserve(stmt.where.size());
    // Each conjunct's literal and BETWEEN high bound, as coerced to the
    // view's declared type: the rows compare what the check admitted.
    std::vector<std::pair<parser::AstValue, parser::AstValue>> bounds;
    bounds.reserve(stmt.where.size());
    for (const parser::Condition& cond : stmt.where) {
        if (cond.has_subquery()) {
            return {"ERR a subquery predicate over a catalog view is not supported: the "
                    "view is materialized, so there is no relation for a sub-chain to "
                    "correlate against", false};
        }
        // Before anything reads `col`: a boolean conjunct has none (BU-Q4).
        if (cond.kind == parser::PredicateKind::kBoolTree) {
            const Status refused = Status::NotImplemented(
                "a boolean conjunct (OR, NOT, an IN list, LIKE) over a catalog view (byte " +
                std::to_string(cond.tree->byte_offset) + ")");
            return Refused(refused);
        }
        // Before anything reads `col`: a function conjunct has none on a
        // call's side, and the view's evaluator compares `col op val` only.
        if (cond.kind == parser::PredicateKind::kCompareFunction) {
            const std::uint32_t at = cond.lhs_fn.has_value() ? cond.lhs_fn->byte_offset
                                                             : cond.rhs_fn->byte_offset;
            const Status refused = Status::NotImplemented(
                "a function call over a catalog view (byte " + std::to_string(at) + ")");
            return Refused(refused);
        }
        if (cond.rhs_kind == parser::RhsKind::kColumn) {
            return {"ERR a column-to-column comparison over a catalog view is not "
                    "supported", false};
        }
        auto at = ResolveViewColumn(rows, stmt, cond.col);
        if (!at.ok()) return Refused(at.status());
        where_at.push_back(at.value());

        // The relation's literal rule (types.md §3.1a), against the type the
        // view declares for the column: `name = 5` and `oid = 'x'` are
        // refused rather than answered with no rows, and so is a negative
        // or past-2^64 literal against a view's uint64.
        catalog::SysColumnRow column{};
        column.type_val = rows.column_types[at.value()];
        const auto coerce = [&](parser::AstValue& literal) {
            const std::uint32_t byte = literal.byte_offset;
            return exec::CoerceLiteralToColumn(column, literal)
                .WithContext("column '" + cond.col.name + "' literal at byte " +
                             std::to_string(byte));
        };
        auto& [low, high] = bounds.emplace_back(cond.val, cond.val_high);
        Status checked = coerce(low);
        if (checked.ok() && cond.kind == parser::PredicateKind::kBetween) {
            checked = coerce(high);
        }
        if (!checked.ok()) return Refused(checked);
    }

    // **SV5 (BO-R3): a view answers as a relation does** - described and
    // emitted through the statement's `ResultSink`, typed on KWP and the
    // header-and-rows text on the newline protocol, never a reply of its
    // own rendering. A view has no Keystone column, so no field is flagged.
    TextResultSink text_sink;
    ResultSink& sink = SinkFor(session, text_sink);
    std::vector<std::string> names;
    std::vector<std::uint32_t> types;
    names.reserve(project.size());
    types.reserve(project.size());
    for (std::size_t index : project) {
        names.push_back(rows.column_names[index]);
        types.push_back(rows.column_types[index]);
    }
    if (Status s = sink.Describe(DescribeFields(names, types, {})); !s.ok()) {
        return Refused(s);
    }

    std::vector<const std::vector<parser::AstValue>*> qualifying;
    for (const std::vector<parser::AstValue>& row : rows.rows) {
        bool matched = true;
        for (std::size_t i = 0; i < stmt.where.size(); ++i) {
            if (i == key_at) continue;
            const parser::Condition& cond = stmt.where[i];
            const parser::AstValue& value = row[where_at[i]];
            // The declared type, as the check above used; integers compare
            // by their digits whatever the type, so a `fetch_id` above
            // INT64_MAX is the uint64 it is.
            const std::uint32_t type_val = rows.column_types[where_at[i]];
            const auto Compare = [&](const parser::AstValue& bound, parser::CompareOp op) {
                return exec::CompareValues(type_val, value, bound, op);
            };
            // `BETWEEN` is two comparisons, inclusive at both ends, and it
            // has to be spelled out here because it is spelled out nowhere
            // else: `exec::CompileWhere` lowers a `kBetween` into two
            // ordinary conjuncts before anything executes, so no evaluator
            // downstream ever reads `kind`. This path is the one consumer
            // that never got that lowering, and it read `op` - still the
            // `kEq` its default leaves it at - so `oid BETWEEN 100 AND 130`
            // silently meant `oid = 100`, dropping the high bound and most
            // of the answer.
            matched = cond.kind == parser::PredicateKind::kBetween
                          ? Compare(bounds[i].first, parser::CompareOp::kGte) &&
                                Compare(bounds[i].second, parser::CompareOp::kLte)
                          : Compare(bounds[i].first, cond.op);
            if (!matched) break;
        }
        if (!matched) continue;
        qualifying.push_back(&row);
    }

    if (!sort_by.empty()) {
        // Normalized once per row, as `exec::OutputSort` does; the
        // qualifying order breaks ties, so the sort is stable.
        struct Keyed {
            std::vector<exec::OrderKey> keys;
            const std::vector<parser::AstValue>* row;
        };
        std::vector<Keyed> keyed;
        keyed.reserve(qualifying.size());
        for (const std::vector<parser::AstValue>* row : qualifying) {
            Keyed& k = keyed.emplace_back(Keyed{{}, row});
            for (const auto& [at, descending] : sort_by) {
                auto key = exec::OrderKeyOf(rows.column_types[at], (*row)[at]);
                if (!key.ok()) return Refused(key.status());
                k.keys.push_back(std::move(key.value()));
            }
        }
        std::stable_sort(keyed.begin(), keyed.end(), [&](const Keyed& a, const Keyed& b) {
            for (std::size_t k = 0; k < sort_by.size(); ++k) {
                const int c = a.keys[k].Compare(b.keys[k]);
                if (c != 0) return sort_by[k].second ? c > 0 : c < 0;
            }
            return false;
        });
        for (std::size_t r = 0; r < keyed.size(); ++r) qualifying[r] = keyed[r].row;
    }

    // I11's contract, over the one row source that is not a chain: a
    // prefix of the rows in the order above is a prefix of an order the
    // statement has, so `LIMIT` needs no `ORDER BY` to be well defined.
    exec::EmissionQuota quota(stmt.offset, stmt.limit);
    std::vector<parser::AstValue> values(project.size());
    std::string encoded;
    std::uint64_t emitted = 0;
    for (const std::vector<parser::AstValue>* row : qualifying) {
        const exec::QuotaVerdict verdict = quota.Note();
        if (verdict == exec::QuotaVerdict::kStop) break;
        if (verdict == exec::QuotaVerdict::kSkip) continue;
        for (std::size_t i = 0; i < project.size(); ++i) values[i] = (*row)[project[i]];
        Status s = sink.EncodeValueRow(types, values, encoded);
        if (s.ok()) s = sink.Emit(encoded);
        if (!s.ok()) return Refused(s);
        ++emitted;
        if (verdict == exec::QuotaVerdict::kEmitThenStop) break;
    }
    DispatchOutcome out{text_sink.Take(), false};
    out.rows_returned = emitted;
    return out;
}

namespace {

// Re-emits multi-line text under the dispatcher's one-line wire contract:
// sections are joined with the literal two-character "\n" escape, never a
// raw newline byte (docs/spec/client-manual.md section 2). The plan printer
// produces ordinary newlines because the same text goes to a test's
// assertion unescaped; the escaping belongs here, at the wire.
void AppendEscaped(std::ostringstream& os, const std::string& text) {
    for (char c : text) {
        if (c == '\n') {
            os << "\\n";
        } else {
            os << c;
        }
    }
}

}  // namespace

Status CommandDispatcher::DescribeAggregate(ResultSink& sink, const exec::StepChain& chain,
                                            std::vector<std::uint32_t>& wire_types) {
    // A MIN/MAX or a group key over a relation's column 0 is a Keystone id,
    // written as one whatever the column declares (`wire::WireValueType`).
    // Widened for the wire only: `AggregateOutputType` stays the column's
    // type, which `UPDATE ... SET` typing reads. Not through
    // `DescribeFields`' projection, which would flag a `COUNT(*)` - whose
    // ref is `{0, 0, 0}` too - as a Keystone; its int64 is unchanged here.
    const std::vector<std::uint32_t> out_types = AggregateOutputTypes(*chain.aggregate);
    wire_types.assign(out_types.size(), 0);
    for (std::size_t i = 0; i < out_types.size(); ++i) {
        wire_types[i] = wire::WireValueType(out_types[i], chain.aggregate->items[i].ref.col_pos);
    }
    std::vector<wire::FieldDescription> fields = DescribeFields(
        chain.column_names, out_types, AggregateOutputTypeMods(*chain.aggregate));
    for (std::size_t i = 0; i < fields.size() && i < wire_types.size(); ++i) {
        fields[i].type_len = wire::WireTypeLen(wire_types[i]);
    }
    return sink.Describe(std::move(fields));
}

Status CommandDispatcher::EmitAggregate(ResultSink& sink, exec::Aggregator& aggregator,
                                        std::span<const std::uint32_t> wire_types,
                                        std::uint64_t& rows) {
    std::string row_scratch;
    return aggregator.Finish([&](std::span<const parser::AstValue> row) -> Status {
        if (Status s = sink.EncodeValueRow(wire_types, row, row_scratch); !s.ok()) return s;
        if (Status s = sink.Emit(row_scratch); !s.ok()) return s;
        ++rows;
        return Status::OK();
    });
}

// Executes `chain` with an `Aggregator` in place of the row formatter, and
// emits the fold's output rows (docs/spec/aggregate.md AG1, workplan AG06).
//
// `header` is the column-heading line the caller already built from
// `chain.column_names` - which for an aggregated chain labels the *fold's*
// output (`b`, `count(*)`, `sum(distinct x)`), so the reply's shape is one
// heading per emitted value exactly as it is for a projection.
//
// Note what this function does not touch. The trail collector and the
// replay index are passed straight through to `Execute` and behave as they
// would without a fold; nothing here consults them, and nothing here can
// change what the chain read. That is AG1 - the fold consumes rows and has
// no opinion about where they came from.
DispatchOutcome CommandDispatcher::RunAggregated(
    ResultSink& sink, TextResultSink& text_sink, const exec::StepChain& chain,
    exec::TrailCollector* trail, const exec::TrailReplay* replay,
    const std::optional<StatementIdentity>& identity, const txn::Snapshot& snapshot,
    exec::ExecStats& stats) {
    if (Status s = aggregator_.Reset(*chain.aggregate, chain.column_names, aggregate_limits_);
        !s.ok()) {
        return Refused(s);
    }

    std::vector<std::uint32_t> wire_types;
    if (Status s = DescribeAggregate(sink, chain, wire_types); !s.ok()) return Refused(s);

    // The fold's own failures - a SUM overflow, a cap - have to reach the
    // client, and a `RowSink` answers `StatusOr<VisitControl>`, so a
    // non-ok status ends the walk and propagates out of Execute. That is
    // the same path a decode error already takes.
    stats.steps.clear();
    Status ran = exec::Execute(
        catalog_, page_store_, chain,
        [&](const exec::ChainFrame& frame) -> StatusOr<storage::VisitControl> {
            if (Status s = aggregator_.Accumulate(frame); !s.ok()) return s;
            return storage::VisitControl::kContinue;
        },
        &stats, budget_, trail, replay, cabins_, &snapshot, indexes_enabled_,
        // The fold itself, for a statement whose rows it can take from their
        // bytes (EH-S1); it answers per statement whether it is one.
        &aggregator_);
    if (!ran.ok()) {
        // **No trail on the failure path**, exactly as the unaggregated
        // path has it: a statement that stopped part way through touched
        // some tuples, and a trail describing that points a later reader at
        // a state no reader should be pointed at.
        return Refused(ran);
    }

    // Through the one sink every row path emits by: two formatters for a
    // folded row is how one of them comes to forget an item's `type_val`.
    std::uint64_t rows = 0;
    if (Status emitted = EmitAggregate(sink, aggregator_, wire_types, rows); !emitted.ok()) {
        return Refused(emitted);
    }

    // Recorded after a *complete* execution, and unconditionally - the fold
    // is downstream of all three, so an aggregated statement records the
    // trail, the access shape and the signals its unaggregated twin would.
    RecordExecution(identity, trail, chain, stats);
    DispatchOutcome out{text_sink.Take(), false};
    out.rows_returned = rows;
    out.examined = ExaminedBy(stats);
    return out;
}

// Executes `chain` for its counters rather than its rows, and reports the
// plan beside them.
//
// The sink accepts every row and formats none: the *executor* does exactly
// what a real run does - same steps, same descents, same decodes - and only
// the dispatcher's own row formatting is skipped, because the reply is the
// plan. Anything more clever here (stopping early, skipping the sink) would
// make ANALYZE describe a run that never happened.
DispatchOutcome CommandDispatcher::RunAnalyze(const exec::StepChain& chain,
                                              exec::TrailCollector* trail,
                                              const exec::TrailReplay* replay,
                                              const std::optional<StatementIdentity>& identity,
                                              const txn::Snapshot& snapshot,
                                              exec::OutputSort& sorter) {
    exec::ExecStats stats;
    std::uint64_t rows = 0;

    // **The fold runs under ANALYZE too** (AG15). Its whole contract is
    // that the run it describes is the run that actually happened, and a
    // fold is not free - it hashes a key and folds a state per row, and a
    // SUM that overflows fails the statement. Skipping it would make
    // ANALYZE describe an execution the client cannot reproduce, which is
    // the same reason replay is not skipped here.
    // The same hoisted aggregator the row-returning path uses. Safe to
    // share because the two are mutually exclusive per statement: ANALYZE
    // returns before the sink path is reached.
    const bool folding = chain.aggregated();
    if (folding) {
        if (Status s = aggregator_.Reset(*chain.aggregate, chain.column_names,
                                         aggregate_limits_);
            !s.ok()) {
            return Refused(s);
        }
    }

    // **The quota runs under ANALYZE too**, for AG15's reason one seam
    // over: a limited statement's real run stops when the quota fills, so
    // skipping the quota here would make ANALYZE describe a run - every
    // page of a walk `LIMIT 1` never touches - that the client cannot
    // reproduce. `rows=` therefore counts emitted rows, and `examined=`
    // beside it is what an OFFSET's skipped rows still cost. A chain never
    // carries both a fold and a quota - the parser refuses the tail over
    // aggregated output - so the two wrappers cannot compose.
    // **The sort runs under ANALYZE too**, for the same contract's sake and
    // with a consequence the fold does not have: a sorted statement cannot
    // stop early, so its `pages=` and `examined=` are the *unlimited*
    // statement's however small its `LIMIT`. Skipping the sort here would
    // report the stopping run that a sorted statement never performs.
    //
    // The rows are not rendered - the reply is the plan - so the sort holds
    // keys and empty text. That is the one respect in which ANALYZE's run
    // is cheaper than the real one, and it is the same respect in which it
    // was already cheaper before a sort existed.
    exec::EmissionQuota quota(chain);
    sorter.Reset(chain, sort_max_rows_);
    std::string analyze_scratch;
    Status ran = exec::Execute(
        catalog_, page_store_, chain,
        [&](const exec::ChainFrame& frame) -> StatusOr<storage::VisitControl> {
            if (sorter.active()) {
                auto admitted = sorter.Admit(frame);
                if (!admitted.ok()) return admitted.status();
                // Admitted rows are taken with empty text, which is the one
                // respect in which this run is cheaper than the real one -
                // and the same respect in which it already was. What matters
                // is that the same rows are *admitted*, so `sorted=` and
                // `rows=` describe the run that would have happened.
                if (admitted.value()) sorter.Take(analyze_scratch);
                return storage::VisitControl::kContinue;
            }
            const exec::QuotaVerdict verdict = quota.Note();
            if (verdict == exec::QuotaVerdict::kStop) return storage::VisitControl::kStop;
            if (verdict == exec::QuotaVerdict::kSkip) return storage::VisitControl::kContinue;
            ++rows;
            if (folding) {
                if (Status s = aggregator_.Accumulate(frame); !s.ok()) return s;
            }
            return verdict == exec::QuotaVerdict::kEmitThenStop
                       ? storage::VisitControl::kStop
                       : storage::VisitControl::kContinue;
        },
        &stats, budget_, trail, replay, cabins_, &snapshot, indexes_enabled_);
    if (!ran.ok()) {
        return Refused(ran);
    }
    // `rows=` counts what the client would have been sent, so on the sorted
    // path the quota runs where the real path runs it: after the order
    // exists.
    if (sorter.active()) {
        sorter.Finish();
        exec::DrainSorted(quota, sorter.rows(), [&](const exec::OutputSort::Row&) { ++rows; });
    }
    RecordExecution(identity, trail, chain, stats);

    const exec::StepStats total = stats.Total();
    std::ostringstream os;
    os << "analyze rows=" << rows << " class=" << exec::StatementClassName(chain.klass)
       << " steps=" << chain.steps.size() << " examined=" << total.rows_examined
       << " pages=" << total.pages_fetched << " opens=" << total.relation_opens;

    // The number an aggregated statement is actually about. `rows=` stays
    // what it has always been - the rows the *chain* produced - so the two
    // together say what the fold cost and what it collapsed to, which one
    // number could not.
    if (folding) {
        os << " groups=" << aggregator_.group_count();
    }

    // What the sort held, which under a `LIMIT` is what it retained rather
    // than what arrived (OB5) - the number that says what the sort cost in
    // memory. `examined=` beside it says what the walk cost, and the two
    // differing by orders of magnitude is the top-N heap doing its job.
    if (sorter.active()) {
        os << " sorted=" << sorter.rows().size();
    }

    // The statement's own pattern_id, and the fetch_id its trail is keyed
    // by (AP-S2) - in hex here, while `SHOW PATTERNS` lists a row's
    // `fetch_id` in decimal, and `WAYSTONE OFF` takes either. The second is
    // what makes "which recorded trail does this statement use" answerable
    // by comparing two numbers, with no trail recorder needed for the
    // comparison to mean something; the first is the shape the cabin
    // optimizer counts.
    //
    // Taken from the identity the caller already holds - which came from
    // the parse, not from a second lex of `sql`.
    if (identity.has_value()) {
        os << " pattern_id=0x" << std::hex << identity->pattern_id
           << " fetch_id=0x" << identity->trail.fetch_id << std::dec;
    }

    os << "\\n";
    AppendEscaped(os, exec::FormatPlan(chain));

    const std::string per_step = exec::FormatStepStats(chain, stats);
    if (!per_step.empty()) {
        os << "\\n";
        AppendEscaped(os, per_step);
    }
    // The reply is the plan, so no row is returned; the run was real.
    DispatchOutcome out{os.str(), false};
    out.examined = ExaminedBy(stats);
    return out;
}

DispatchOutcome CommandDispatcher::HandleSelect(std::string_view line, Session& session,
                                                bool analyze, const txn::Snapshot* pinned,
                                                const exec::StatementContext* context,
                                                bool top_level) {
    // The statement boundary. Under READ COMMITTED this is where a new read
    // view is taken - so two SELECTs in one transaction can see different
    // data, which is the level's entire definition.
    //
    // **Everything the statement reads lives on its run** (BA-S15), which
    // the plain path hands on so its walk can outlive this function.
    const auto run = std::make_shared<SelectRun>(*this, session);
    // **DE-Q10 (i): only a statement that is itself a `SELECT`** may have
    // its body refused a page - `DispatchInner` alone says so; a `SELECT`
    // run inside another statement does not. Not a traced statement: its
    // reply is the run's own account.
    run->top_level = top_level && !analyze && pinned == nullptr;
    // The statement's constants, the session's namespace among them, taken
    // here when no caller carries its own; read only by the compile below.
    exec::StatementContext own_context;
    if (context == nullptr) {
        own_context = StatementContextFor(session);
        context = &own_context;
    }
    auto snapshot = pinned != nullptr
                        ? StatusOr<txn::LeasedSnapshot>(txn::LeasedSnapshot{*pinned, {}})
                        : SnapshotFor(session);
    // `ErrorReply`, not a bare "ERR ": `SnapshotFor` can refuse, and the
    // wire's `retryable=1` is what a client's retry loop reads.
    if (!snapshot.ok()) return Refused(snapshot.status());
    run->snapshot.emplace(std::move(snapshot.value()));
    const txn::Snapshot& snap = run->snapshot->snap;

    // An explicit Parser rather than the free `Parse()`, so the statement's
    // fingerprint can be taken **from the parse itself** (parser.hpp): a
    // second lex was ~13% of a point join's latency
    // (bench/results-waystone-v2.md, at 1769487).
    //
    // **A kept parse stands in for the parse** (EA-S1) where the session's
    // statement was bound for this text: its AST, holes filled, and the
    // substituted text's fingerprint.
    const parser::BoundStatement* kept = KeptFor(&session, line);
    // **A multi-variant plan reads its arguments off this parse** (EM's C3):
    // collected only while an administrator's plan is enabled, the one
    // reader, so a statement under none collects nothing.
    if (kept == nullptr) {
        run->parser.emplace(line);
        if (admin_plans_->any()) run->parser->CollectArguments();
    }
    StatusOr<parser::Statement> parsed =
        kept != nullptr ? StatusOr<parser::Statement>(kept->Materialize()) : run->parser->Parse();
    run->fingerprint = kept != nullptr ? std::optional<parser::Fingerprint>(kept->fingerprint)
                                       : run->parser->fingerprint();
    // `sys.statement_stats` (BO-S5): the first parse of the statement keys
    // it - an UPDATE's SET subquery runs here after the UPDATE's own parse.
    if (const auto& fingerprint = run->fingerprint;
        fingerprint.has_value() && statement_fetch_id_ == 0) {
        statement_fetch_id_ = fingerprint->fetch_id;
        statement_pattern_id_ = fingerprint->pattern_id;
    }
    if (!parsed.ok()) {
        // BU-Q9: what the native grammar refuses, the query layer may read.
        // Not a statement this grammar read as far as a locking clause:
        // everything before the clause was native, and the query grammar
        // refuses every clause it meets, so its refusal - of a form the
        // query layer answers - would be false of this statement.
        if (!analyze && !run->parser->met_lock_clause()) {
            if (auto layered = TryQueryLayer(line, session, snap, context); layered.has_value()) {
                return std::move(*layered);
            }
        }
        return Refused(parsed.status());
    }
    if (!std::holds_alternative<parser::SelectStmt>(parsed.value())) {
        return {"ERR expected a SELECT statement", false};
    }
    run->statement.emplace(std::move(parsed.value()));
    // **A locking read leaves here** (DC-R2), before a catalog view, a
    // chain, a trail, a Cabin or the query layer can answer it unclaimed.
    if (const auto& stmt = std::get<parser::SelectStmt>(*run->statement); stmt.lock.has_value()) {
        return HandleLockingRead(stmt, session, analyze, pinned != nullptr, *context, snap);
    }
    return SelectBody(run, session, analyze, context, line);
}

DispatchOutcome CommandDispatcher::HandleLockingRead(const parser::SelectStmt& stmt,
                                                     Session& session, bool analyze,
                                                     bool pinned,
                                                     const exec::StatementContext& context,
                                                     const txn::Snapshot& snap) {
    const std::string at = " (byte " + std::to_string(stmt.lock->byte_offset) + ")";

    // ---- The route (DC-R2) ----------------------------------------------
    //
    // `ANALYZE` describes a step chain's run and a locking read has none; a
    // pinned caller is a statement running this one as its subquery, whose
    // rows it would neither hold nor return. The parser refuses the second
    // by name, so that arm is this function's own line behind it.
    if (analyze) {
        return Refused(Status::NotImplemented(
            "ANALYZE of a SELECT ... FOR UPDATE is not supported" + at +
            ": a locking read runs on the write's row walk and has no step chain to report"));
    }
    if (pinned) {
        return Refused(Status::NotImplemented("FOR UPDATE is not supported inside a subquery" +
                                              at));
    }

    // ---- The gates (DC-R7), before anything is asked or held -------------
    //
    // **It is a write for authorization and for access mode**, and both
    // gates above this function read the routing token, which is `SELECT`
    // (`RequiredRole`, `ReadOnlyAdmits`). A `readonly` connection's
    // transactions are `READ ONLY`, so the role is the first line and the
    // access mode the second; neither refusal fails a transaction (CS-Q7).
    if (!RoleCovers(session.role(), Role::kReadWrite)) {
        return {"ERR permission: SELECT ... FOR UPDATE needs " +
                    std::string(RoleName(Role::kReadWrite)) + at + "; this connection is " +
                    std::string(RoleName(session.role())),
                false};
    }
    if (session.in_read_only_txn()) {
        ++read_only_write_refusals_;
        return Refused(Status::ReadOnlyTransaction(
            "SELECT ... FOR UPDATE is not admitted in a READ ONLY transaction" + at +
            "; the transaction is unchanged - COMMIT or ROLLBACK it, then lock under BEGIN "
            "READ WRITE"));
    }
    // DC-Q7 (a): a claim is held to its transaction's decide, and an
    // autocommit statement's transaction ends with it.
    if (!session.in_explicit_txn()) {
        return Refused(Status::NotImplemented(
            "SELECT ... FOR UPDATE outside a transaction is not supported" + at +
            ": the claim is held until the transaction decides, and an autocommit "
            "statement's ends with the statement; BEGIN first"));
    }

    // ---- Through a view (DP-Q10) -----------------------------------------
    //
    // The views it names absorbed first, and the shape asked of what they
    // absorb to: one relation is a locking read of that relation's rows,
    // its body's conjuncts among the WHERE.
    auto absorbed = AbsorbFor(session, stmt, context.default_namespace);
    if (!absorbed.ok()) {
        return Refused(absorbed.status().code() == StatusCode::kNotImplemented
                           ? Status::NotImplemented("FOR UPDATE through a view the query layer "
                                                    "answers is not supported" + at)
                           : absorbed.status());
    }
    const parser::SelectStmt& shape = absorbed.value().has_value() ? *absorbed.value() : stmt;

    // ---- The shape (DC-Q5 (a)) -------------------------------------------
    //
    // One relation, the WHERE an UPDATE admits, `*` or plain columns.
    if (IEquals(stmt.from.schema, exec::kCatalogSchema) &&
        FindSysView(stmt.from.table_name) != nullptr) {
        // No relation and no row to claim (DC-R8): the architecture's, not
        // an unbuilt form.
        return Refused(Status::Unsupported(
            "FOR UPDATE over a catalog view is not supported" + at +
            ": sys.* rows are produced by the catalog's readers, so there is no row to claim"));
    }
    // `aggregated()` covers a GROUP BY and a HAVING: either makes a fold.
    const char* unbuilt = nullptr;
    if (!shape.joins.empty()) {
        unbuilt = absorbed.value().has_value() ? "through a view over a join" : "over a join";
    } else if (shape.aggregated()) {
        unbuilt = "over an aggregate or GROUP BY";
    } else if (!shape.order_by.empty()) {
        unbuilt = "with ORDER BY";
    } else if (shape.limit.has_value()) {
        unbuilt = "with LIMIT";
    } else if (shape.offset != 0) {
        unbuilt = "with OFFSET";
    }
    if (unbuilt != nullptr) {
        return Refused(Status::NotImplemented(
            std::string("FOR UPDATE ") + unbuilt + " is not supported" + at +
            ": a locking read is one SELECT of * or plain columns over one relation, its rows "
            "returned in tuple key order"));
    }

    return RunLockingRead(shape, session, context, snap);
}

DispatchOutcome CommandDispatcher::SelectBody(const std::shared_ptr<SelectRun>& run,
                                              Session& session, bool analyze,
                                              const exec::StatementContext* context,
                                              std::string_view line) {
    const txn::Snapshot& snap = run->snapshot->snap;
    auto& stmt = std::get<parser::SelectStmt>(*run->statement);

    // A catalog view (`SELECT * FROM sys.tables`) is answered before the
    // compiler is asked for a chain, because it is not a relation: its
    // rows are produced by the catalog's typed readers, not walked out of
    // pages, so there is nothing for a step to read (exec/catalog_view.hpp
    // says why the on-disk formats cannot be unified).
    if (!stmt.from.schema.empty() || !stmt.joins.empty()) {
        const bool from_is_view =
            IEquals(stmt.from.schema, exec::kCatalogSchema) &&
            FindSysView(stmt.from.table_name) != nullptr;
        // The same test the FROM relation gets: under a user namespace a
        // non-empty qualifier is not a view.
        bool any_join_is_view = false;
        for (const parser::JoinClause& join : stmt.joins) {
            if (IEquals(join.relation.schema, exec::kCatalogSchema) &&
                FindSysView(join.relation.table_name) != nullptr) {
                any_join_is_view = true;
            }
        }
        if (from_is_view || any_join_is_view) {
            if (analyze) {
                return {"ERR a catalog view has no plan to analyze: sys.* rows are produced by "
                        "the catalog's readers rather than read from pages, so nothing compiles "
                        "to a step chain",
                        false};
            }
            if (!stmt.joins.empty()) {
                return {"ERR a catalog view cannot be joined: sys.* rows are produced by the "
                        "catalog's readers rather than read from pages, so there is no "
                        "relation for a join step to walk",
                        false};
            }
            return HandleCatalogView(stmt, session);
        }
    }
    if (!stmt.from.schema.empty()) {
        // Two different mistakes, two different messages. A known schema
        // with an unknown view is a typo in the view name; an unknown
        // schema is a wrong idea about what schemas exist. Reporting the
        // second for the first sends the reader looking in the wrong
        // place, which is the whole failure mode a positioned error
        // exists to avoid.
        if (IEquals(stmt.from.schema, exec::kCatalogSchema)) {
            std::string known;
            for (const std::string& name : SysViewNames()) {
                if (!known.empty()) known += ", ";
                known += "sys." + name;
            }
            return {"ERR no catalog view named 'sys." + stmt.from.table_name + "' (known: " +
                        known + ")",
                    false};
        }
        // A user namespace falls through to the compiler, whose resolution
        // (NS5) refuses an unknown one at its byte - one site for FROM, JOIN
        // and every subquery.
    }

    // V17: parse -> compile -> execute. Which relation, which access path
    // and where each predicate is evaluated are the compiler's, in the chain.
    // Opened before the compile, which declares into it at every bind
    // (`step_compiler.hpp`'s `declare`; AT-R1). Lives on the run to the end
    // of the statement, which a sliced walk carries past this function
    // (BA-S15). A second compile declares into it again, which asks each
    // relation once (`ReadBorrow::Position`).
    ReadBorrow& borrow =
        run->borrow.emplace(locks_, NextReadHolder(), &read_borrows_, &run->binding);
    // `join_order`, read once a statement (CX-R10): a `SET JOIN_ORDER` on
    // any core lands at the next compile.
    const exec::JoinOrder join_order = this->join_order();
    // The written block, kept while a view exists: a second resolve absorbs
    // again from it, under its own view (DP-S2).
    std::optional<parser::SelectStmt> written;
    auto chain = ResolveNames(session, [&](const txn::ReadView* v) -> StatusOr<exec::StepChain> {
        // This resolve's binds alone: one made again because a DDL moved
        // under it forgets the first (`statement_binding.hpp`).
        run->binding = {};
        // **The views the statement names, absorbed here** (DP-S2): the
        // block the run keeps is the expansion, so everything after the
        // compile - the select list's rendering, the fold, `ANALYZE` - reads
        // the relations the chain walks. The compile's own absorption then
        // finds no view left at this level.
        if (catalog_.AnyView()) {
            const parser::SelectStmt& source = written.has_value() ? *written : stmt;
            std::uint32_t lens = source.lens_high;
            auto absorbed =
                exec::AbsorbViews(catalog_, source, v, context->default_namespace, lens);
            if (!absorbed.ok()) return absorbed.status();
            if (absorbed.value().has_value()) {
                if (!written.has_value()) written = std::move(stmt);
                stmt = std::move(*absorbed.value());
            } else if (written.has_value()) {
                stmt = *written;  // a second resolve found what the first absorbed gone
            }
            stmt.views_settled = true;
        }
        exec::PlanOptions plan;
        plan.join_build_max_rows = budget_.join_build_max_rows();
        plan.sort_max_rows = sort_max_rows_;
        plan.statistics = plan_stats_ != nullptr ? &plan_source_ : nullptr;
        // The memo is `planned`'s and the captured plans `fixed`'s (CX-Q3):
        // a memo's key holds the statistics generation, so reading it under
        // `fixed` would let a plan move with the statistics.
        if (join_order == exec::JoinOrder::kPlanned) plan.memo = &plan_memo_;
        if (join_order == exec::JoinOrder::kFixed) plan.captured = captured_plans_;
        // An administrator's plan is asked under every value (CX-R9).
        plan.admin = admin_plans_;
        plan.search = join_order != exec::JoinOrder::kWritten;
        plan.statement = line;
        // A kept parse's arguments, its holes' values in place (EA-S2); else
        // the run's own parse's (EM's C3), or nullptr, and the plan lexes.
        const parser::BoundStatement* kept = KeptFor(&session, line);
        plan.arguments = kept != nullptr              ? &kept->arguments
                         : run->parser.has_value() ? run->parser->arguments()
                                                   : nullptr;
#ifndef NDEBUG
        if (kept == nullptr && plan.arguments != nullptr) {
            const auto lexed = parser::ArgumentsOf(line);
            if (*plan.arguments != lexed) {
                std::fprintf(stderr,
                             "EM C3: the parse's arguments disagree with ArgumentsOf of the "
                             "statement's text (%zu against %zu); a plan's ARG(k) would read "
                             "another argument than its text holds\n",
                             plan.arguments->size(), lexed.size());
                std::abort();
            }
        }
#endif
        // A query layer walk (`WalkForLayer`) carries a statement and no
        // parser, so it has no fingerprint to key the memo by.
        if (const auto& fingerprint = run->fingerprint; fingerprint.has_value()) {
            plan.fetch_id = fingerprint->fetch_id;
            plan.arg_hash = fingerprint->arg_hash;
            plan.literals_known = fingerprint->param_count == 0;
        }
        // Under `written` the options are handed only while a plan is
        // enabled, so an instance with none compiles as it always did.
        return exec::Compile(catalog_, stmt, v, &borrow, context,
                             plan.search || admin_plans_->any() ? &plan : nullptr);
    });
    if (!chain.ok()) {
        // BU-Q9: a form the native compile declines goes to the query layer,
        // whose refusal stands only if its grammar reads the text.
        if (!analyze && !line.empty() && chain.status().code() == StatusCode::kNotImplemented) {
            if (auto layered = TryQueryLayer(line, session, snap, context); layered.has_value()) {
                return std::move(*layered);
            }
        }
        // Refused, and no layer answered in its place: the statement is
        // recorded under what it had bound by then, as a write refused past
        // its target is (`statement_binding.hpp`).
        statement_binding_.Absorb(run->binding);
        return Refused(chain.status());
    }

    // The compile answered: what it bound is the statement's. Not before -
    // a compile declined for the query layer leaves nothing of its own
    // under what answers in its place.
    statement_binding_.Absorb(run->binding);

    // **Every read runs where the session is, walking the whole relation** (AT-S9,
    // AT-0 item 4 answered "struck"): one frame table serves every core
    // (AM-S2 step 3), so every page is this core's to fault, and a walk
    // here reaches the whole relation.
    // The fan-in and the two-step join pipeline retired (AT-S9); their
    // history is at cf889b63.

    // Same one-line-per-response contract as SHOW PAGE: a header line of
    // column names, then one "\n"-escaped section per matching row
    // (comma-joined values), never a raw newline byte - which is what
    // `TextResultSink` writes, and what a caller that installed its own
    // sink gets instead.
    //
    // **The description is not emitted here**: a fold's output columns are
    // typed by its items and a projection's by its columns, and the fork
    // between them is below.
    // Where this statement's rows go (`server/result_sink.hpp`): the
    // session's sink when one is installed, and the newline protocol's
    // rendering otherwise. Built here, above every fork below, because the
    // fold, the sorted drain and the plain walk all emit through it - and
    // it *is* the reply buffer, so there is no second one.
    TextResultSink& text_sink = run->text_sink;
    ResultSink& sink = SinkFor(session, text_sink);
    run->sink = &sink;

    // Resolved once, outside the row loop: the projection reads the frame
    // by index, and `SELECT *` means every column of the one step - which
    // the grammar admits only for a single relation (V06).
    const exec::StepChain& compiled = run->chain.emplace(std::move(chain.value()));

    // Where the join order came from, for `sys.statement_stats` (CX-R11) -
    // of the statement's own SELECT, not of a subquery an UPDATE's SET runs
    // through here, which `fetch_id` is guarded against the same way.
    const auto& own = run->fingerprint;
    const bool statements_own = own.has_value() && own->fetch_id == statement_fetch_id_;
    if (statements_own) NoteStatementCompiled();
    if (!statements_own) {
        // Another statement's row: nothing of this compile is its plan.
    } else if (compiled.plan_note.has_value()) {
        statement_plan_source_ = exec::PlanSourceName(compiled.plan_note->source);
        if (!compiled.plan_note->plan_name.empty()) {
            statement_plan_label_ =
                compiled.plan_note->plan_name + "/" + compiled.plan_note->variant;
        }
    } else if (join_order == exec::JoinOrder::kWritten && compiled.steps.size() > 1) {
        statement_plan_source_ = "written";
    }

    // ---- Waystone: the instance, taken from the parse -------------------
    //
    // Free now: the lexer accumulated it while the parser walked the tokens
    // (lexer.hpp), so identifying the statement costs nothing beyond the
    // parse that had to happen anyway.
    const std::optional<parser::Fingerprint> fingerprint =
        run->fingerprint;

    // **A D2 statement neither records a trail nor reads one** (AR1 §3,
    // D2): a row-volatile function makes its instance key name no stable
    // set of rows. It keeps its identity, so the cabin optimizer still
    // counts it; only the trail is withheld. D1 is D0 here until AQ folds
    // its values into the key (AP-Q5).
    const bool trailable = compiled.determinism != exec::DeterminismClass::kD2;

    // **The gate: only an opted pattern pays for Waystone** (CF-S1c,
    // `instructions/v3.2.0/workorder-cf-waystone-premise.md` §8.3). With
    // nothing opted on the instance a `SELECT` pays one atomic load; with
    // something opted and not this shape, one hash miss in this core's
    // opted map, which is complete per generation and never scanned on a
    // miss (`catalog_cache.hpp`) - the generation's first lookup on this
    // core pays the one fill, a `sys.patterns` scan, and every later one
    // reads no page. Neither clears the replay index nor arms the
    // collector. A lookup that fails to read is a pattern that is not
    // opted, which costs a replay and never an answer (invariant 8), and is
    // counted in the recorder's `write_failures` where one records.
    //
    // **The chain's own shape first.** A chain with no lookup/probe step
    // can neither record nor replay - invariant 9 forbids a trail replacing
    // a search - and an opted shape can compile to one (a negative tuple
    // key literal, a plan that turned a probe into a scan), so a scan-only
    // run asks no map and never triggers the fill.
    const catalog::PatternAccess* opted = nullptr;
    if ((recorder_ != nullptr || replay_enabled_) && trailable && fingerprint.has_value() &&
        !catalog_.NoOptedPatterns() && exec::HasReplayableStep(compiled)) {
        // **Opted under what this compile bound** (DI-S3): the shape's
        // text opted over another namespace's relations, or over a
        // relation since dropped and created again, is not this statement.
        if (auto found = catalog_.FindOptedPattern(fingerprint->fetch_id, run->binding);
            found.ok()) {
            opted = found.value();
        } else if (found.status().code() != StatusCode::kNotFound && recorder_ != nullptr) {
            recorder_->CountUnreadablePattern();
        }
    }
    const bool waystone_usable = opted != nullptr;

    std::optional<StatementIdentity>& identity = run->identity;
    // The optimizer's S1 widens this beyond Waystone's gate, and the
    // difference is the point: a *scan-only* statement is exactly the shape
    // whose decayed frequency the cabin optimizer's CREATE decision prices
    // (cabin-controller.md §II.4's f_i), and it is the one shape
    // invariant 9 keeps Waystone away from. ANALYZE prints the ids whatever
    // was opted - a dispatcher built with no optimizer surface included -
    // so the operator can name a shape before opting it in. **With the
    // controller switched off nothing is built for it** (`rules.md` §3a).
    if (fingerprint.has_value() && (waystone_usable || CollectorOn() || analyze)) {
        identity = StatementIdentity{stats::InstanceKey{fingerprint->fetch_id, fingerprint->arg_hash},
                                     fingerprint->pattern_id, opted != nullptr ? opted->oid : 0};
    }

    // The trail a previous execution of this instance recorded. Read once,
    // indexed once, consulted per keyed step - from the entry the gate
    // found, so there is no second lookup.
    //
    // The index is pooled scratch, reused rather than rebuilt: it is the
    // only allocation on the replay path, and one malloc per SELECT for
    // what is usually one or two entries is the same cost the collector
    // already had to be hoisted to avoid. Cleared only where it is rebuilt:
    // `replay_ptr` is what the walk reads, and it stays null otherwise.
    const exec::TrailReplay* replay_ptr = nullptr;
    if (replay_enabled_ && waystone_usable && opted->has_waystone_directory()) {
        // `has_waystone_directory()` is the authority on whether there is
        // anything to walk (rows.hpp): an opted row under
        // `waystone_recording = off`, or one whose mount create failed, has
        // none, and that is a plain miss.
        auto entries =
            stats::ReadTrail(page_store_, opted->waystone_root, opted->dir_depth, identity->trail);
        // A trail that cannot be read is a trail that does not exist: the
        // statement descends, exactly as it did before there were trails at
        // all (invariant 8).
        if (entries.ok() && !entries.value().empty()) {
            exec::TrailReplay& replay_scratch = run->scratch().replay;
            replay_scratch.Clear();
            replay_scratch.Build(compiled, entries.value());
            if (!replay_scratch.empty()) replay_ptr = &replay_scratch;
        }
    }

    // The trail this execution leaves, if this pattern records.
    //
    // **Reused, not constructed per statement**: a collector reserves room
    // for a whole trail (253 x 32 bytes), an 8 KB malloc per SELECT
    // otherwise. Pooled scratch since BA-S15; Clear() keeps the reservation.
    // Armed only for an opted shape, so a `SELECT` nobody opted collects
    // nothing and is never sighted (`TrailRecorder::Observe`).
    exec::TrailCollector* trail = nullptr;
    if (recorder_ != nullptr && waystone_usable) {
        run->scratch().trail.Clear();
        trail = &run->scratch().trail;
    }
    run->trail = trail;
    run->replay = replay_ptr;

    // ANALYZE runs everything above, deliberately. Its whole contract is
    // that the run it describes is the run that actually happened - same
    // parse, same compile, same executor - and a diagnostic that skipped
    // replay would report descents a real execution does not perform, which
    // is the one thing it must not do.
    if (analyze) {
        return RunAnalyze(compiled, trail, replay_ptr, identity, snap, run->scratch().sorter);
    }

    // ---- AG1: the fold wraps the sink, and nothing else moves -----------
    //
    // Everything above this point ran unchanged and unconditionally for an
    // aggregated statement: the compile, the affinity check, the Waystone
    // lookup, the trail collector. The fold is strictly downstream of all
    // of them, which is what makes AG10's "recording, replay, Cabin probes
    // and access statistics hold unchanged" a structural fact rather than a
    // list of things that were remembered.
    if (compiled.aggregated()) {
        // **Handed to the slices where the statement may park** (EH-Sy), as
        // a plain `SELECT`'s walk is below and for the same reason: a fold
        // over a large relation would otherwise hold every other session on
        // its core until it ends. A dispatcher that cannot park, and a fold
        // over a tuple key descent - one leaf, no slice to fill - run here,
        // on the dispatcher's own aggregator, in one turn.
        const exec::AccessKind first = compiled.steps.front().kind;
        if (!may_park_ || first == exec::AccessKind::kLookup ||
            first == exec::AccessKind::kProbe) {
            return RunAggregated(sink, text_sink, compiled, trail, replay_ptr, identity, snap,
                                 run->scratch().stats);
        }
        exec::Aggregator& fold = run->TakeAggregator();
        if (Status s = fold.Reset(*compiled.aggregate, compiled.column_names, aggregate_limits_);
            !s.ok()) {
            return Refused(s);
        }
        if (Status s = DescribeAggregate(sink, compiled, run->aggregate_wire_types); !s.ok()) {
            return Refused(s);
        }
        run->HoldAcrossSuspension();
        DispatchOutcome handed;
        handed.select_run = run;
        return handed;
    }

    // ---- V09: the emission quota wraps the sink, and nothing else moves --
    //
    // The same seam as the fold above and with the same consequence: the
    // compile, the affinity check, the Waystone lookup and the trail
    // collector all ran unchanged, and the quota is strictly downstream of
    // them. `kEmitThenStop` rides `RowSink`'s kStop (V03), so the walk
    // stops on the very tuple that filled the quota and fetches no further
    // page - early termination is the existing stop propagation.
    // ---- OB4: the sort wraps the sink above the quota -------------------
    //
    // The same seam again, with one difference the fold and the quota did
    // not have: **the quota runs downstream of the sort**, after the walk,
    // because rows [m, m+n) of the sorted reply are not rows [m, m+n) of
    // the emitted one. A chain never carries both a fold and a sort - the
    // parser refuses the tail over aggregated output.
    run->quota.emplace(compiled);
    run->scratch().sorter.Reset(compiled, sort_max_rows_);
    run->scratch().stats.steps.clear();

    // `SELECT *` renders from the relation's schema, which the chain
    // deliberately does not carry types for. Resolved **once**, not per row:
    // this is the commonest statement shape in the engine, and a catalog
    // lookup per row was 50-63 ns of it (`bench/results-order-by.md`).
    const catalog::TableAccess* star_access = nullptr;
    if (compiled.star()) {
        auto access = catalog_.InitTableAccess(compiled.steps[0].rel_oid);
        if (!access.ok()) return Refused(access.status());
        star_access = access.value();
    }

    // **A star read is a projection, resolved once**, so exactly one row
    // path below formats both shapes.
    StarDescription& star = run->star;
    if (star_access != nullptr) star = DescribeStar(star_access->schema.columns);
    const auto [projection, types, type_mods] =
        RenderedThrough(star_access != nullptr ? &star : nullptr, compiled.projection,
                        compiled.projection_types, compiled.projection_type_mods);

    // The FROM relation's slot: its step id is the lowest, its written
    // position, wherever the join planner runs it (CB-Q3).
    const auto from_step = std::min_element(
        compiled.steps.begin(), compiled.steps.end(),
        [](const exec::Step& a, const exec::Step& b) { return a.step_id < b.step_id; });
    const auto from_slot = static_cast<std::uint16_t>(from_step - compiled.steps.begin());
    if (Status described = sink.Describe(
            DescribeFields(compiled.column_names, types, type_mods, projection, from_slot));
        !described.ok()) {
        return {"ERR " + described.message(), false, 0, described};
    }

    run->projection = projection;
    run->types = types;

    // ---- BA-S15: the walk, handed on or run here -------------------------
    //
    // Handed on where the statement may park (`DispatchAsync`), which runs
    // it sliced after this head returns; a traced statement keeps its walk
    // inside the request span it is timing, and every synchronous caller has
    // nowhere to park. The hold and the pin are taken here, while this head
    // still publishes the word it revalidated against.
    //
    // **A tuple key descent is never handed on**: it reads one leaf and cannot fill
    // a slice, so it would pay the hand-off - a frame, a hold, a pin - for
    // a yield it never reaches. A key set (CU) is such a descent once per
    // value and is run here too, unyielded (CU-Q8): the cap on a conjunct's
    // conditions bounds it, and `known-gaps.md` states the bound.
    const exec::AccessKind outer = compiled.steps.front().kind;
    const bool descends = outer == exec::AccessKind::kLookup || outer == exec::AccessKind::kProbe;
    if (!may_park_ || descends) {
        // **DE: a descent run here may be refused a page it would have to
        // wait for** (`storage/miss_refusal.hpp`), and is then discarded and
        // run again after the page is read off this reactor. A descent
        // only: a walk run here would start over at every cold leaf, and
        // the walk that is handed on parks at its own (DE-Q8).
        run->arm_miss_refusal = run->top_level && descends && MissRefusalAdmitted(session);
        return run->RunInline();
    }
    run->HoldAcrossSuspension();
    DispatchOutcome handed;
    handed.select_run = run;
    return handed;
}

void CommandDispatcher::RecordExecution(const std::optional<StatementIdentity>& identity,
                                        exec::TrailCollector* trail,
                                        const exec::StepChain& chain,
                                        const exec::ExecStats& stats) {
    RecordTrail(identity, trail);
    RecordAccessShapes(chain);
    RecordOptimizerSignals(identity, chain, stats);
    RecordPlanStats(chain, stats);
    RecordIndexUse(chain, stats);
}

void CommandDispatcher::RecordIndexUse(const exec::StepChain& chain,
                                       const exec::ExecStats& stats) {
    const StatisticsRecordScope recording("sys.indexes' usage");
    // Every step an index served, sub-chains and hoisted ones included - a
    // step's id is global to the statement, and so is `stats`. A chain with
    // no index step, which is most, pays the walk and nothing else; one that
    // reads an index this core read before adds through the pointer it kept
    // - no latch, no lookup, no clock.
    exec::ForEachStep(chain, [&](const exec::Step& step) {
        if (!step.index.has_value() || step.step_id >= stats.steps.size()) return true;
        const exec::StepStats& counts = stats.steps[step.step_id];
        // A step the run never reached - an outer step kept no row - and one
        // that walked its relation instead (`StepStats::index_walks`) used
        // nothing.
        if (counts.index_walks == 0) return true;
        if (stats::IndexUse* const use = IndexUseOf(step.index->index_oid); use != nullptr) {
            use->Add(step.kind == exec::AccessKind::kIndexRange, counts.index_walks,
                     counts.index_entries_scanned, counts.index_rows_resolved,
                     static_cast<std::uint64_t>(statement_head_ns_));
        }
        return true;
    });
}

StatusOr<std::optional<exec::EmbeddedKeyWindow>> CommandDispatcher::EmbeddedPurgeWindow(
    const catalog::TableAccess& ta, const std::vector<parser::Condition>& where,
    std::uint32_t where_byte) {
    const catalog::EmbeddedKeyColumns& key = ta.schema.embedded_key;
    // Read exactly, as PU1 reads a tuple key's window: a conjunct this does
    // not fold is refused, never skipped - a skipped one would widen what
    // is freed.
    const auto refuse = [&](std::uint32_t byte) {
        return Status::NotImplemented(
            "PURGE on a relation whose primary key is its Keystone id admits the key's leading "
            "columns each by one `=` and then one inclusive range (`>=` and `<=`, or BETWEEN) "
            "on the next, or `keyidentity` comparisons alone (byte " +
            std::to_string(byte != 0 ? byte : where_byte) + ")");
    };
    struct Bound {
        std::optional<parser::AstValue> eq, low, high;
        std::uint32_t byte = 0;
    };
    std::vector<Bound> bounds(key.size());
    for (const parser::Condition& cond : where) {
        const bool compare = cond.kind == parser::PredicateKind::kCompareValue;
        if ((!compare && cond.kind != parser::PredicateKind::kBetween) ||
            cond.rhs_kind != parser::RhsKind::kLiteral) {
            return refuse(cond.col.byte_offset);
        }
        auto column = ta.schema.FindColumn(cond.col.name, cond.col.byte_offset);
        if (!column.ok()) return column.status();
        if (column.value() == nullptr) return refuse(cond.col.byte_offset);
        const auto pos = static_cast<std::uint16_t>(column.value() - ta.schema.columns.data());
        const auto in_key = std::find(key.begin(), key.end(), pos);
        if (in_key == key.end()) return refuse(cond.col.byte_offset);
        Bound& b = bounds[static_cast<std::size_t>(in_key - key.begin())];
        b.byte = cond.col.byte_offset;
        // Each end at most once, and no end beside an equality.
        const auto take = [&](std::optional<parser::AstValue>& end, parser::AstValue value) {
            if (end.has_value()) return false;
            if (!exec::CoerceLiteralToColumn(*column.value(), value).ok()) return false;
            end = std::move(value);
            return true;
        };
        bool taken = false;
        if (!compare) {
            taken = take(b.low, cond.val) && take(b.high, cond.val_high);
        } else if (cond.op == parser::CompareOp::kEq) {
            taken = take(b.eq, cond.val);
        } else if (cond.op == parser::CompareOp::kGte) {
            taken = take(b.low, cond.val);
        } else if (cond.op == parser::CompareOp::kLte) {
            taken = take(b.high, cond.val);
        }
        if (!taken || (b.eq.has_value() && (b.low.has_value() || b.high.has_value()))) {
            return refuse(cond.col.byte_offset);
        }
    }
    std::vector<parser::AstValue> prefix;
    std::size_t at = 0;
    for (; at < key.size() && bounds[at].eq.has_value(); ++at) prefix.push_back(*bounds[at].eq);
    const parser::AstValue* low = nullptr;
    const parser::AstValue* high = nullptr;
    if (at < key.size() && (bounds[at].low.has_value() || bounds[at].high.has_value())) {
        if (!bounds[at].low.has_value() || !bounds[at].high.has_value()) {
            return refuse(bounds[at].byte);
        }
        low = &*bounds[at].low;
        high = &*bounds[at].high;
        ++at;
    }
    // Nothing after the range, and something before the end.
    for (; at < key.size(); ++at) {
        if (bounds[at].eq.has_value() || bounds[at].low.has_value() ||
            bounds[at].high.has_value()) {
            return refuse(bounds[at].byte);
        }
    }
    if (prefix.empty() && low == nullptr) return refuse(where_byte);
    auto window = exec::EmbeddedKeyWindowOf(ta.schema, prefix, low, high);
    if (!window.ok()) return window.status().WithContext("PURGE's primary key window");
    return window;
}

Status CommandDispatcher::EmbeddedRowId(catalog::Oid oid, const catalog::TableAccess& ta,
                                        const std::vector<parser::AstValue>& body,
                                        bool named_by_row, std::uint64_t& id,
                                        std::uint32_t& key_byte) {
    std::vector<parser::AstValue> key_values;
    for (const std::uint16_t pos : ta.schema.embedded_key) {
        parser::AstValue value = body[pos - 1];
        const catalog::SysColumnRow& column = ta.schema.columns[pos];
        const std::string at = " (byte " + std::to_string(value.byte_offset) + ")";
        if (value.type == parser::ValueType::kNull) {
            return Status::InvalidArgument("primary key column '" +
                                           std::string(catalog::NameView(column.name)) +
                                           "' is NULL; a primary key is never NULL" + at);
        }
        if (Status coerced = exec::CoerceLiteralToColumn(column, value); !coerced.ok()) {
            return coerced.WithContext("primary key column '" +
                                       std::string(catalog::NameView(column.name)) + "'" + at);
        }
        key_values.push_back(std::move(value));
    }
    const std::uint32_t first_key_byte = body[ta.schema.embedded_key.front() - 1].byte_offset;
    auto encoded = exec::EmbeddedKeyId(ta.schema, key_values);
    if (!encoded.ok()) {
        return encoded.status().WithContext("primary key (byte " +
                                            std::to_string(first_key_byte) + ")");
    }
    // A row that writes `keyidentity` must write the id its key encodes to:
    // any other would place the row where no read by its key looks
    // (`[quiet-wrong]`), so it is refused.
    if (named_by_row && id != encoded.value()) {
        return Status::InvalidArgument(
            "keyidentity " + std::to_string(id) + " is not this row's: on '" +
            RelationNameOf(oid) + "' the Keystone id is its primary key's code, " +
            std::to_string(encoded.value()) + " for this row (byte " +
            std::to_string(key_byte) + ")");
    }
    id = encoded.value();
    if (!named_by_row) key_byte = first_key_byte;
    return Status::OK();
}

Status CommandDispatcher::EmbeddedKeyHeld(const catalog::TableAccess& ta,
                                          const std::vector<parser::AstValue>& body,
                                          std::uint64_t id, std::uint32_t key_byte) {
    return Status::AlreadyExists(
        "primary key " + EmbeddedKeyText(ta, body) +
        " is already held: by a live row, or by a deleted one until a PURGE frees its key "
        "(tuple key " + std::to_string(id) + ") (byte " + std::to_string(key_byte) + ")");
}

std::string CommandDispatcher::EmbeddedKeyText(const catalog::TableAccess& ta,
                                               const std::vector<parser::AstValue>& body) {
    std::string columns;
    std::string values;
    for (const std::uint16_t pos : ta.schema.embedded_key) {
        if (!columns.empty()) {
            columns += ", ";
            values += ", ";
        }
        columns += std::string(catalog::NameView(ta.schema.columns[pos].name));
        values += exec::FormatValue(ta.schema.columns[pos].type_val, body[pos - 1]);
    }
    return "(" + columns + "): (" + values + ")";
}

stats::IndexUse* CommandDispatcher::IndexUseOf(catalog::Oid index_oid) {
    IndexUseSlot& slot = index_use_cache_[index_oid % index_use_cache_.size()];
    if (slot.oid != index_oid) {
        stats::IndexUse* const found = index_stats_->CountsOf(core_id_, index_oid);
        if (found == nullptr) return nullptr;  // the part is full: dropped, counted
        slot = {index_oid, found};
    }
    return slot.counts;
}

StatusOr<std::optional<std::vector<std::uint64_t>>> CommandDispatcher::CollectWriteKeys(
    const catalog::TableAccess::IndexRef& ix, std::span<const IndexRange> ranges, bool ranged,
    const WalkBound* bound, bool first) {
    // **Past the cap the statement's first collection is not written from**
    // (DU-Q2 (a)), so its read stops one entry past it. A resume reads
    // whole: it has rows written behind its cursor.
    const std::size_t cap =
        !first ? static_cast<std::size_t>(-1)
               : locks_ != nullptr ? locks_->max_locks_per_txn() : txn::kMaxLocksPerTxnDefault;
    std::vector<std::uint64_t> keys;
    for (const IndexRange& range : ranges) {
        if (Status s = exec::AppendIndexRangeTupleKeys(page_store_, ix, range.first, range.second,
                                                       keys, cap);
            !s.ok()) {
            return s;
        }
        if (keys.size() > cap) return std::optional<std::vector<std::uint64_t>>{};
    }
    const std::uint64_t entries = keys.size();
    // A key outside the statement's tuple key window is a row its WHERE
    // declines (`WalkBound`), so its descent is not made.
    if (bound != nullptr) {
        std::erase_if(keys, [bound](std::uint64_t key) {
            return key < bound->lo || key >= bound->hi;
        });
    }
    // One row may be named by several entries - a key that left and came
    // back, two values of a list - and is written once (DU-R1).
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    if (first) {
        // A use of the index like a read's of it (DR-Q23,
        // `stats/index_stats.hpp`): the walks, the entries they read and
        // the tuple keys the write then descends for. A statement's first
        // collection that it writes from, not a resume's and not one the
        // walk answered for.
        const StatisticsRecordScope recording("sys.indexes' usage");
        if (stats::IndexUse* const use = IndexUseOf(ix.index_oid); use != nullptr) {
            use->Add(ranged, /*walks=*/ranges.size(), entries, keys.size(),
                     static_cast<std::uint64_t>(statement_head_ns_));
        }
    }
    return std::optional{std::move(keys)};
}

StatusOr<std::optional<std::vector<std::uint64_t>>> CommandDispatcher::UniqueKeyRun(
    const exec::WriteIndexKey& by_key, bool first) {
    // The run is the entries between `(key, 0x00...)` and `(key, 0xFF...)`:
    // the tuple key and everything after it are the sort key's tail (IX4b).
    std::vector<std::byte> low(by_key.index->entry_width, std::byte{0x00});
    std::vector<std::byte> high(by_key.index->entry_width, std::byte{0xFF});
    std::copy(by_key.key.begin(), by_key.key.end(), low.begin());
    std::copy(by_key.key.begin(), by_key.key.end(), high.begin());
    const IndexRange range{low, high};
    return CollectWriteKeys(*by_key.index, std::span<const IndexRange>(&range, 1),
                            /*ranged=*/false, /*bound=*/nullptr, first);
}

StatusOr<std::optional<std::vector<std::uint64_t>>> CommandDispatcher::KeystoneWindowKeys(
    const catalog::TableAccess& ta, const catalog::TableAccess::IndexRef& keystone,
    const WalkBound& bound, bool first) {
    auto bounds = exec::KeystoneIndexBounds(ta, keystone, bound.lo, bound.hi);
    if (!bounds.ok()) return bounds.status();
    const IndexRange range{bounds.value().first, bounds.value().second};
    return CollectWriteKeys(keystone, std::span<const IndexRange>(&range, 1), /*ranged=*/true,
                            /*bound=*/nullptr, first);
}

StatusOr<std::optional<std::vector<std::uint64_t>>> CommandDispatcher::IndexArmKeys(
    const exec::WriteIndexArm& arm, const WalkBound* bound, bool first) {
    const std::size_t width = arm.index->entry_width;
    std::vector<IndexRange> ranges;
    if (arm.set.has_value()) {
        // Whole entries of this index, a low and a high a value (`KeySet`).
        const std::span<const std::byte> bounds(arm.set->bounds);
        for (std::size_t i = 0; i < arm.set->items.size(); ++i) {
            ranges.emplace_back(bounds.subspan(2 * i * width, width),
                                bounds.subspan((2 * i + 1) * width, width));
        }
    } else {
        ranges.emplace_back(arm.probe.low, arm.probe.high);
    }
    return CollectWriteKeys(*arm.index, ranges, arm.probe.ranged, bound, first);
}

void CommandDispatcher::RecordPlanStats(const exec::StepChain& chain,
                                        const exec::ExecStats& stats) {
    const StatisticsRecordScope recording("a planned run's statistics");
    if (plan_stats_ == nullptr || chain.planned_relations.empty()) return;

    // A relation the snapshot has no prior for is wanted by the steward -
    // from every searched block, a stopped run's and a large block's too.
    const std::shared_ptr<const stats::PlanStatsSnapshot> snapshot = plan_source_.Pin();
    std::array<catalog::Oid, exec::kMaxPlannedRelations> wanted{};
    std::size_t nwanted = 0;
    for (const catalog::Oid oid : chain.planned_relations) {
        if ((snapshot == nullptr || !snapshot->RelationRows(oid).has_value()) &&
            nwanted < wanted.size()) {
            wanted[nwanted++] = oid;
        }
    }
    plan_stats_->WantPriors(core_id_, std::span<const catalog::Oid>(wanted.data(), nwanted));

    // A keyed block's complete run only: a stopped run counted a prefix.
    if (!chain.planned.has_value() || stats.stopped) return;
    const stats::PlanKey& key = *chain.planned;
    std::uint32_t base = chain.steps.front().step_id;
    for (const exec::Step& step : chain.steps) base = std::min(base, step.step_id);

    // card(T) after each executed slot, T the written positions so far, and
    // an annotated build that ran and did not publish as a decline (PS2,
    // PS3, PS11). A build's own `build_rows` is not folded: it leaves out
    // NULL-keyed rows, so it is not the same fact as card({w}).
    stats::PlanObservation observation;
    observation.key = key;
    std::uint16_t mask = 0;
    for (const exec::Step& step : chain.steps) {
        const std::uint32_t written = step.step_id - base;
        if (written >= key.n || step.step_id >= stats.steps.size()) return;
        const exec::StepStats& counts = stats.steps[step.step_id];
        mask = static_cast<std::uint16_t>(mask | (1u << written));
        observation.rows[mask] = counts.rows_matched;
        observation.present = static_cast<std::uint16_t>(observation.present | (1u << mask));
        // A Cabin step's annotation is its miss's fallback (DQ-Q10): an
        // opening its set served built nothing and declined nothing, so its
        // decline is a map that bucketed rows and was not published.
        const bool build_tried = step.kind == exec::AccessKind::kCabinProbe
                                     ? counts.build_rows > 0
                                     : counts.relation_opens > 0;
        if (step.build.has_value() && build_tried && counts.inner_builds == 0 &&
            budget_.join_build_max_rows() > 0) {
            observation.declines = static_cast<std::uint8_t>(observation.declines | (1u << written));
        }
    }
    plan_stats_->Fold(core_id_, observation);
}

void CommandDispatcher::RecordAccessShapes(const exec::StepChain& chain) {
    const StatisticsRecordScope recording("a statement's access shapes");
    // Unconditional on a successful SELECT, and independent of Waystone:
    // this is access statistics (docs/spec/heap-and-tuple.md §7),
    // not a trail, and it is collected whether or not anything is recording
    // or replaying one.
    // **The instance's one switch decides it on every core**: every core
    // adds to its own part of the instance's store (DA-R4), so
    // `access_statistics` means the same thing wherever the statement ran.
    if (!access_stats_enabled_) return;
    stats::RecordChainAccess(*access_stats_, core_id_, chain, static_cast<std::uint64_t>(NowNs()));
}

void CommandDispatcher::NoteCabinWrite(const catalog::TableAccess& access,
                                        std::span<const parser::AstValue> values,
                                        std::uint16_t first_col_pos, std::uint64_t tuple_key,
                                        PageId page_id, std::uint16_t slot,
                                        std::span<const parser::AstValue> previous) {
    // The test a relation with no Cabin pays, and nothing else.
    if (!CabinsWitness(access)) return;

    // Filled on the first entry actually appended (see below).
    std::optional<std::uint32_t> write_epoch;
    const auto append = [&](const stats::CabinKey& key) {
        stats::CabinEntry entry;
        entry.tuple_key = tuple_key;
        entry.page_id = page_id;
        // The page's current epoch, fetched lazily - once per statement
        // that actually appends, and only then - so a relation whose write
        // touches no cabined column pays nothing new. A buffer hit: the
        // page was written by this very statement moments ago. Through the
        // one producer both heal sites use, so a hint minted here and a
        // hint repaired there carry the same stamp by construction.
        if (!write_epoch.has_value()) {
            write_epoch = exec::CurrentPageEpoch(page_store_, page_id);
        }
        entry.page_epoch = *write_epoch;
        entry.slot = slot;
        entry.flags = stats::kCabinHintValid;
        cabins_->NoteWrite(key, entry);
    };

    for (const std::uint16_t col : access.cabin_columns) {
        if (col < first_col_pos) continue;
        const std::size_t at = static_cast<std::size_t>(col - first_col_pos);
        if (at >= values.size()) continue;

        // **Coerced first, and this is load-bearing.** `values` holds the
        // literals as written, so a DATE column's value here is still the
        // string `'2026-08-07'` while everything that *reads* this Cabin
        // keys on the epoch integer the compiler produced. Keying on the
        // raw literal put the append under a key no read ever looks up:
        // the value stayed observed, its set stopped growing, and queries
        // returned rows that existed before the observation and silently
        // dropped every row inserted after it.
        //
        // Through the codec's shared coercion, so the write key and the
        // read key are produced by one routine rather than by two that
        // agree today.
        const catalog::SysColumnRow& column = access.schema.columns[col];
        parser::AstValue value = values[at];
        if (Status s = exec::CoerceLiteralToColumn(column, value); !s.ok()) {
            // Unreachable: encode is the only gate (spec §7) and it already
            // accepted this row, so a literal that reaches here parses. If
            // that ever stops being true, un-observing is the right answer
            // and always legal (cabin.md §1) - a set that might have
            // missed an append is not a superset, and serving it would lose
            // a row.
            // `Discard`, not `Unobserve` of the uncoerced key, which no
            // reader looks up, nor `Forget`, which drops an in-flight
            // recording's mark and lets its walk bank a set missing this row.
            cabins_->Discard(access.CabinOn(col).id);
            continue;
        }

        // **§5's third row: an UPDATE that did not touch the key column does
        // nothing.** Appending anyway would still be *correct* - the entry
        // set stays a superset, and the read dedupes - but it is unbounded:
        // a workload that updates a row's other columns repeatedly would
        // grow that value's set by one entry per write forever, until the
        // per-value cap un-observed it and the Cabin stopped serving the
        // very relation it was declared for. Correct and useless is still a
        // defect, so the comparison is made here rather than left to the
        // cap.
        //
        // The comparison uses the column's own `type_val` and the coerced
        // value: against the raw literal a decoded date never compared
        // equal to the string it was written as, so this check silently
        // never fired for a typed column and every write appended.
        if (at < previous.size() &&
            exec::CompareValues(column.type_val, previous[at], value, parser::CompareOp::kEq)) {
            continue;
        }

        auto key = stats::MakeCabinKey(access.CabinOn(col).id, value);
        // A value that can never be observed - NULL, an unbound param -
        // cannot have a set to append to either, so there is nothing to
        // witness. Silent, exactly as it is on the read path.
        if (!key.has_value()) continue;
        append(*key);
    }

    // ---- Expression and predicate Cabins (AQ-R4, `[quiet-wrong]`) -------
    //
    // AR1 §10's witness for a key function `F`: evaluate `F` on the new row
    // and append under its key. **A write that skips this leaves a set
    // missing a row**, so every write site that reaches the column loop
    // above reaches this too - the two callers, INSERT and UPDATE, are the
    // whole surface.
    if (access.expr_cabins.empty()) return;

    // `F` reads its inputs by schema position, coerced to their columns'
    // types - the same coercion the column arm above makes, so a key on the
    // write side is the value the read side compares. Only inputs are
    // filled; the tuple key is in hand where the row body leaves it out.
    std::vector<parser::AstValue> row(access.schema.columns.size());
    const auto input = [&](std::uint16_t pos) -> bool {
        if (pos < first_col_pos) {
            row[pos].type = parser::ValueType::kInt;
            row[pos].int_val = static_cast<std::int64_t>(tuple_key);
        } else {
            const std::size_t at = static_cast<std::size_t>(pos - first_col_pos);
            if (at >= values.size()) return false;
            row[pos] = values[at];
            if (!exec::CoerceLiteralToColumn(access.schema.columns[pos], row[pos]).ok()) {
                return false;
            }
        }
        return true;
    };
    for (const catalog::TableAccess::ExprCabinRef& ref : access.expr_cabins) {
        // An `F` the loader did not fill is one no statement compiled a
        // probe for, so nothing observed under it (`Catalog::SetDeclarationLoader`).
        if (ref.f == nullptr) continue;
        bool readable = true;
        bool changed = previous.empty();
        for (const std::uint16_t pos : ref.f->inputs) {
            if (!input(pos)) {
                readable = false;
                break;
            }
            // §5's third row, on `F`'s inputs (AR1 §10): an UPDATE that moved
            // none of them leaves every key where it was.
            if (!changed && (pos >= previous.size() ||
                             !exec::CompareValues(access.schema.columns[pos].type_val,
                                                  previous[pos], row[pos],
                                                  parser::CompareOp::kEq))) {
                changed = true;
            }
        }
        if (!readable) {
            // Unreachable for the column arm's reason: encode accepted this
            // row. A key that cannot be computed cannot be witnessed, so
            // every value of the Cabin is un-observed - always legal (§1) -
            // through `Discard`, which also refuses an in-flight recording's
            // commit, where `Forget` would let it bank a set missing this row.
            cabins_->Discard(ref.id);
            continue;
        }
        if (!changed) continue;
        const std::optional<parser::AstValue> value = exec::CabinKeyOf(*ref.f, row);
        if (!value.has_value()) continue;
        if (auto key = stats::MakeCabinKey(ref.id, *value); key.has_value()) append(*key);
    }
}

void CommandDispatcher::RecordTrail(const std::optional<StatementIdentity>& identity,
                                     exec::TrailCollector* trail) {
    // Never on the failure path - both callers reach here only after the
    // execution succeeded - and only when something was actually located: a
    // collector that gathered nothing describes no trail, and writing an
    // empty one would replace a populated trail with nothing.
    if (recorder_ == nullptr || trail == nullptr || trail->empty()) return;
    if (!identity.has_value()) return;
    recorder_->OnPatternResult(identity->trail, identity->opted_row, *trail);
}

void CommandDispatcher::RecordOptimizerSignals(const std::optional<StatementIdentity>& identity,
                                               const exec::StepChain& chain,
                                               const exec::ExecStats& stats) {
    const StatisticsRecordScope recording("a statement's note to the Cabin controller");
    // Success path only, like its two siblings, and only for a statement
    // with an identity - the fingerprint is the key the cost-benefit model
    // aggregates by, so a statement without one has nowhere to be counted.
    // **Not while the controller is switched off** (`rules.md` §3a): an
    // `ANALYZE` or an opted shape has an identity then, and no candidate is
    // walked for and no note made.
    if (!CollectorOn() || !identity.has_value()) return;

    // The shape's cabin candidacy (§II.4's Σ_i linkage): a kCabinProbe step
    // on a column Cabin names it outright; otherwise the first kFilterScan's
    // equality column is the column a Cabin *would* serve - the shape whose
    // decayed frequency prices a CREATE. A chain with neither has no
    // candidacy and is recorded as pure heat. An expression Cabin is not a
    // column's and the controller prices columns only (AQ-Q5), so its probe
    // names no candidate.
    stats::CandidateRef candidate;
    // In written-position order (CC-Q15): the step with the lowest id of
    // each arm, which for a planned block is the written order's first, not
    // the executed one's. The planner's order still decides each step's
    // kind, so a reorder can change which arm a relation takes.
    const exec::Step* cabin_step = nullptr;
    const exec::Step* filter_step = nullptr;
    for (const exec::Step& step : chain.steps) {
        if (step.kind == exec::AccessKind::kCabinProbe && step.cabin.has_value() &&
            step.cabin->f == nullptr) {
            if (cabin_step == nullptr || step.step_id < cabin_step->step_id) cabin_step = &step;
        }
        // **The lowest non-tuple-key column of an equality in the residual**
        // (AQ-R7) - `access_columns`, sorted - a deterministic pick rather
        // than a claim of primacy. Not `filter_columns`, which holds a
        // function's arguments since AP-S4: `DATE(ts) = d` priced as a column
        // Cabin on `ts` would build one no such statement probes.
        if (step.kind == exec::AccessKind::kFilterScan && !step.access_columns.empty()) {
            if (filter_step == nullptr || step.step_id < filter_step->step_id) filter_step = &step;
        }
    }
    if (cabin_step != nullptr) {
        candidate.rel_oid = cabin_step->rel_oid;
        candidate.col_pos = cabin_step->cabin->col_pos;
        candidate.cabin_id = cabin_step->cabin->cabin_id;
    } else if (filter_step != nullptr) {
        candidate.rel_oid = filter_step->rel_oid;
        candidate.col_pos = filter_step->access_columns.front();
    }
    optimizer_signals_->NoteExecution(core_id_, identity->pattern_id,
                                      stats.Total().pages_fetched, candidate);
}

DispatchOutcome CommandDispatcher::HandleUpdate(std::string_view line, Session& session) {
    return RunWalkWrite(line, session, /*is_delete=*/false);
}

DispatchOutcome CommandDispatcher::AnalyzedWrite(DispatchOutcome out, bool is_delete) {
    // A refusal is the write's own, and a parked write is not finished: its
    // resume comes back through `DispatchInner` and is answered then.
    if (!write_analysis_.has_value() || !out.status.ok() || out.parked_mid_walk ||
        out.response.rfind(is_delete ? "DELETED " : "UPDATED ", 0) != 0) {
        return out;
    }
    // The run was real: the rows are written, and the count is the write's.
    const WriteAnalysis& how = *write_analysis_;
    std::string reply = "analyze rows=" + std::to_string(out.rows_affected) +
                        " class=" + (is_delete ? "Delete" : "Update") + "\\nwrite " + how.arm +
                        how.declined;
    if (!how.plan.empty()) reply += "\\n" + how.plan;
    out.response = std::move(reply);
    return out;
}

std::optional<Status> CommandDispatcher::AnalyzeWithReturning(
    const parser::Returning& returning) const {
    if (!write_analysis_.has_value() || returning.items.empty()) return std::nullopt;
    return Status::NotImplemented(
        "ANALYZE of a write with RETURNING is not implemented: the reply is how the write "
        "found its rows, and the rows it returns would have no result set to leave in (byte " +
        std::to_string(returning.byte_offset) + ")");
}

CommandDispatcher::WritePlan CommandDispatcher::WritePlanFor(catalog::Oid oid,
                                                             std::string_view statement,
                                                             const Session* session) {
    if (statement.empty() || statement_fetch_id_ == 0 || !admin_plans_->any_single()) return {};
    exec::CapturedKey key;
    key.fetch_id = statement_fetch_id_;
    key.n = 1;
    key.oids[0] = oid;
    WritePlan found;
    found.plan = admin_plans_->Find(key);
    if (found.plan == nullptr) return {};
    // A kept parse's arguments, its holes' values in place (EA-S2).
    const parser::BoundStatement* kept = KeptFor(session, statement);
    found.variant = &found.plan->Choose(statement, kept != nullptr ? &kept->arguments : nullptr);
    return found;
}

void CommandDispatcher::NoteWritePlan(const WritePlan& plan, bool declined) {
    if (plan.variant == nullptr) return;
    admin_plans_->CountServed();
    if (declined) admin_plans_->CountDeclined();
    statement_plan_source_ = exec::PlanSourceName(declined ? exec::PlanSource::kAdminDeclined
                                                          : exec::PlanSource::kAdmin);
    statement_plan_label_ = plan.plan->name + "/" + plan.variant->name;
    if (write_analysis_.has_value()) {
        write_analysis_->plan =
            "planned plan=" + statement_plan_label_ + (declined ? " plan_declined=1" : "");
    }
}

DispatchOutcome CommandDispatcher::RunWalkWrite(std::string_view line, Session& session,
                                                bool is_delete) {
    const stats::RelationWrite kind =
        is_delete ? stats::RelationWrite::kDelete : stats::RelationWrite::kUpdate;
    WriteScope scope;
    txn::Snapshot snap;
    WalkCursor resume_from;
    exec::StatementContext context;  // NOW()'s instant, carried across a park (AP-S4)
    // BJ-S7, carried the same way. A DELETE has none.
    std::vector<exec::SubqueryResult> subquery_answers;

    // **A resume re-enters the scope and the view it already had** (AO-S3b):
    // the rows already written live in that transaction, and a second
    // snapshot would show one statement two states of the database.
    if (session.parked_write().has_value() && session.parked_write()->is_delete == is_delete) {
        const Session::ParkedWrite& parked = *session.parked_write();
        scope = WriteScope{parked.txn, parked.owned, &session};
        snap = parked.snapshot;
        resume_from = parked.cursor;
        // R6-5's mark belongs to the *statement*, and the resume is the
        // same statement - so it is restored rather than re-taken, which
        // would say this statement had written nothing.
        statement_trail_mark_ = parked.trail_mark;
        context = parked.context;
        subquery_answers = parked.subqueries;
        // What it had bound, which the re-dispatch cleared (`ParkedWrite`).
        // The binds this run makes again are relations it already holds.
        statement_binding_ = parked.binding;
        // **And so is its statement boundary** (BH-S1, Census A row 5). The
        // re-dispatch cleared it, and a READ COMMITTED transaction would
        // otherwise re-mint its registered view at the next `ViewFor`
        // while this walk goes on reading at `snap` - a view the horizon no
        // longer sees, so a `PURGE` on another core could retire a row
        // this statement's snapshot is still entitled to.
        statement_boundary_taken_ = true;
        session.clear_parked_write();
    } else {
        auto opened = BeginWrite(session);
        if (!opened.ok()) return Refused(opened.status());
        scope = opened.value();
        context = StatementContextFor(session);

        // The read view this write filters through. It reads before it
        // writes, and it must not see a row a SELECT in the same
        // transaction would not - so it takes the snapshot the same way.
        //
        // **After `BeginWrite`, and the order is a correctness fact** (BH-S1,
        // Census A row 4): an autocommit `snap` is a copy whose lease
        // `SnapshotFor` drops before the walk, so what keeps the horizon at
        // or below it - and a `PURGE` on another core off a row it can see
        // - is the owned transaction `BeginWrite` registered first, which
        // stays live until `EndWrite`. Taken the other way round, the walk
        // would read at a snapshot no reader registration covers.
        auto snapshot = SnapshotFor(session);
        // `ErrorReply`, not a bare "ERR ": `SnapshotFor` can refuse, and the
        // wire's `retryable=1` is what a client's retry loop reads.
        //
        // **Through `FinishWrite`, so the scope `BeginWrite` opened ends**:
        // an owned transaction left behind here is never decided - it stays
        // in flight, holds the horizon and one of the core's in-flight
        // slots - and the refusal is the lease table's, which is full for
        // as long as 256 walks stay parked (`known-gaps.md`).
        if (!snapshot.ok()) return FinishWrite(session, scope, Refused(snapshot.status()), kind);
        snap = snapshot.value().snap;
    }

    DispatchOutcome out =
        is_delete ? DeleteInner(line, scope, snap, resume_from, context)
                  : UpdateInner(line, scope, snap, resume_from, context, subquery_answers);

    // **Parked mid-walk, the scope stays open** (AO-S3b): the statement has
    // written rows and there is no savepoint - a DELETE that has marked
    // rows has nothing to roll them back to - so its transaction, view and
    // position go to the session for the branch at the top to resume.
    // Ahead of `FinishWrite`, which *ends* the scope.
    if (out.parked_mid_walk) {
        session.set_parked_write(Session::ParkedWrite{scope.txn, scope.owned, snap,
                                                      out.walk_cursor, statement_trail_mark_,
                                                      is_delete, context,
                                                      std::move(subquery_answers),
                                                      statement_binding_});
        return out;
    }
    return FinishWrite(session, scope, WithReturning(line, session, scope, std::move(out), context),
                       kind);
}

namespace {

// Rows a capturing sink holds between their encode and their emit. **The
// text a row is encoded to is its index here**, so what `Emit` is handed
// is the row that was encoded for it: a sorted statement encodes rows as
// the top-N heap admits them and emits the survivors afterwards, in order,
// and "the last row encoded" is not the row emitted.
template <typename Row>
class ParkedRows {
public:
    void Park(Row row, std::string& text) {
        rows_.push_back(std::move(row));
        text = std::to_string(rows_.size() - 1);
    }
    Row Take(std::string_view text) {
        return std::move(rows_[static_cast<std::size_t>(std::stoull(std::string(text)))]);
    }

private:
    std::vector<Row> rows_;
};

// A session's rows sent to `sink` for one nested SELECT, and back to
// whatever took them before when this goes.
class ScopedResultSink {
public:
    ScopedResultSink(Session& session, ResultSink* sink)
        : session_(session), previous_(session.result_sink()) {
        session_.set_result_sink(sink);
    }
    ~ScopedResultSink() { session_.set_result_sink(previous_); }
    ScopedResultSink(const ScopedResultSink&) = delete;
    ScopedResultSink& operator=(const ScopedResultSink&) = delete;

private:
    Session& session_;
    ResultSink* const previous_;
};

// A nested SELECT run to its end where it stands: its walk is handed on
// for a yield, and a statement that needs the rows now takes none.
DispatchOutcome RunToEnd(DispatchOutcome out) {
    if (out.select_run == nullptr) return out;
    const std::shared_ptr<SelectRun> run = std::move(out.select_run);
    return run->RunInline();
}

// What a scalar subquery's rows land in: the first column of at most one row.
class ScalarSubquerySink final : public ResultSink {
public:
    Status Describe(std::vector<wire::FieldDescription> fields) override {
        if (fields.size() != 1) {
            return Status::InvalidArgument("a subquery used as an expression must return one "
                                           "column, and this one returns " +
                                           std::to_string(fields.size()));
        }
        field_ = std::move(fields[0]);
        return Status::OK();
    }
    Status EncodeProjectedRow(std::span<const exec::ColumnRef> projection,
                              std::span<const std::uint32_t>, const exec::ChainFrame& frame,
                              std::string& out) override {
        rendered_.Park(projection.empty() ? parser::AstValue{} : frame.Get(projection[0]), out);
        return Status::OK();
    }
    Status EncodeValueRow(std::span<const std::uint32_t>, std::span<const parser::AstValue> values,
                          std::string& out) override {
        rendered_.Park(values.empty() ? parser::AstValue{} : values[0], out);
        return Status::OK();
    }
    Status Emit(std::string_view row) override {
        if (++rows_ > 1) {
            return Status::InvalidArgument(
                "more than one row returned by a subquery used as an expression");
        }
        value_ = rendered_.Take(row);
        return Status::OK();
    }

    const wire::FieldDescription& field() const noexcept { return field_; }
    parser::AstValue TakeValue() { return std::move(value_); }

private:
    wire::FieldDescription field_;
    std::uint64_t rows_ = 0;
    ParkedRows<parser::AstValue> rendered_;
    parser::AstValue value_;  // NULL until a row arrives
};

}  // namespace

StatusOr<exec::SubqueryResult> CommandDispatcher::RunScalarSubquery(const parser::Expr& node,
                                                                    const parser::UpdateStmt& stmt,
                                                                    WriteScope& scope,
                                                                    const txn::Snapshot& snapshot,
                                                                    const exec::StatementContext& context) {
    const std::string at = " (byte " + std::to_string(node.byte_offset) + ")";
    Session& session = *scope.session;

    // **Correlated or not**: a subquery that compiles on its own names nothing
    // outside it. One that does not may name the relation being updated, and
    // the SELECT compiler says so by compiling it as an `EXISTS` over that
    // relation, where a reference that resolves outward makes its sub-chain
    // correlated. Both are compiles of the parsed statement; neither runs.
    // A subquery that fails both is left for the real run to refuse in its own
    // words.
    if (Status correlated = ResolveNames(session, [&](const txn::ReadView* resolve_view) {
            if (exec::Compile(catalog_, *node.subquery, resolve_view, nullptr, &context).ok()) {
                return Status::OK();
            }
            parser::SelectStmt probe;
            probe.from.schema = stmt.schema;
            probe.from.table_name = stmt.table_name;
            parser::Condition exists;
            exists.kind = parser::PredicateKind::kExists;
            exists.subquery = node.subquery;
            probe.where.push_back(std::move(exists));
            auto chain = exec::Compile(catalog_, probe, resolve_view, nullptr, &context);
            if (!chain.ok()) return Status::OK();
            for (const exec::Step& step : chain.value().steps) {
                for (const exec::SubChain& sub : step.sub_chains) {
                    if (sub.correlated) {
                        return Status::NotImplemented(
                            "a subquery that reads the row being updated is not supported "
                            "in a SET value yet (BJ-Q6)" + at);
                    }
                }
            }
            return Status::OK();
        });
        !correlated.ok()) {
        return correlated;
    }

    ScalarSubquerySink sink;
    const ScopedResultSink capture(session, &sink);

    // The text is padded to where it stood in the statement, so every byte the
    // SELECT reports is a byte of the UPDATE. A SET value's subquery is run
    // to its end here, before the statement's own walk begins.
    const std::string text = std::string(node.byte_offset + 1, ' ') + node.subquery_sql;
    const DispatchOutcome out =
        RunToEnd(HandleSelect(text, session, /*analyze=*/false, &snapshot, &context));
    // The subquery's own refusals carry their byte already; the rest are given
    // the subquery's.
    if (Status refused = OutcomeStatus(out); !refused.ok()) {
        return refused.message().find("byte ") != std::string::npos
                   ? refused
                   : refused.WithMessage(refused.message() + at);
    }

    const wire::FieldDescription& field = sink.field();
    if (field.type_oid == 0) {
        return Status::InvalidArgument("the subquery's column has no type to assign" + at);
    }
    exec::SubqueryResult result;
    result.type.kind = exec::SetType::Kind::kConcrete;
    result.type.type_val = field.type_oid == catalog::kTypeValChar ? catalog::kTypeValVarchar
                                                                    : field.type_oid;
    result.type.len = field.type_mod;
    result.value = sink.TakeValue();
    result.value.byte_offset = node.byte_offset;
    return result;
}

// ---- The query layer's door (BU-S4, BU-Q8, BU-Q9) ---------------------------

namespace {

// A layer walk's rows, captured as values. Bounded as the layer's own row
// sets are (BU-Q10): the walk is refused at the row past `max_rows`, not
// held whole first.
class LayerWalkSink final : public ResultSink {
public:
    explicit LayerWalkSink(std::size_t max_rows) : max_rows_(max_rows) {}
    Status Describe(std::vector<wire::FieldDescription>) override { return Status::OK(); }
    Status EncodeProjectedRow(std::span<const exec::ColumnRef> projection,
                              std::span<const std::uint32_t>, const exec::ChainFrame& frame,
                              std::string& out) override {
        std::vector<parser::AstValue> row;
        row.reserve(projection.size());
        for (const exec::ColumnRef& ref : projection) row.push_back(frame.Get(ref));
        rendered_.Park(std::move(row), out);
        return Status::OK();
    }
    Status EncodeValueRow(std::span<const std::uint32_t>, std::span<const parser::AstValue> values,
                          std::string& out) override {
        rendered_.Park(std::vector<parser::AstValue>(values.begin(), values.end()), out);
        return Status::OK();
    }
    Status Emit(std::string_view row) override {
        if (rows_.size() >= max_rows_) {
            return Status::ResourceExhausted(
                "this statement's relation walk would hold more than sort_max_rows (" +
                std::to_string(max_rows_) +
                ") rows; the query layer answers from rows it holds (BU-Q10) - raise "
                "sort_max_rows, or narrow the statement");
        }
        rows_.push_back(rendered_.Take(row));
        return Status::OK();
    }
    std::vector<std::vector<parser::AstValue>> TakeRows() { return std::move(rows_); }

private:
    std::size_t max_rows_;
    ParkedRows<std::vector<parser::AstValue>> rendered_;
    std::vector<std::vector<parser::AstValue>> rows_;
};

}  // namespace

// What the layer asks of the dispatcher: a relation's description and its
// walks, every one at the statement's snapshot.
class CommandDispatcher::LayerHostImpl final : public exec::LayerHost {
public:
    LayerHostImpl(CommandDispatcher& d, Session& session, const txn::Snapshot& snap,
                  const exec::StatementContext& context)
        : d_(d),
          session_(session),
          snap_(snap),
          context_(context),
          borrow_(d.locks_, d.NextReadHolder(), &d.read_borrows_, &d.statement_binding_) {}

    // Every relation `DescribeRelation` resolves, appended in order: what a
    // `CREATE VIEW` over a query-layer body reads (DP-Q20). Null records
    // nothing.
    void RecordDescribed(std::vector<catalog::Oid>* into) noexcept { described_ = into; }

    StatusOr<std::optional<exec::LayerView>> ViewOf(const parser::RelationRef& rel) override {
        // DP-R10: no read view is minted while no view has existed.
        if (!d_.catalog_.AnyView() || IEquals(rel.schema, exec::kCatalogSchema)) {
            return std::optional<exec::LayerView>();
        }
        const catalog::Oid ns =
            rel.namespace_oid != 0 ? rel.namespace_oid : context_.default_namespace;
        auto def = d_.ResolveNames(session_, [&](const txn::ReadView* v)
                                                 -> StatusOr<std::optional<catalog::ViewDef>> {
            auto oid = d_.catalog_.ResolveView(rel.schema, rel.table_name, ns, v);
            if (!oid.ok()) return oid.status();
            if (!oid.value().has_value()) return std::optional<catalog::ViewDef>();
            auto got = d_.catalog_.GetView(*oid.value(), v);
            if (!got.ok()) return got.status();
            return std::optional<catalog::ViewDef>(std::move(got.value()));
        });
        if (!def.ok()) return def.status();
        if (!def.value().has_value()) return std::optional<exec::LayerView>();
        const catalog::ViewDef& view = *def.value();
        // A body's view must be one it was created over (DP-Q22 (b)).
        if (Status s = exec::CheckViewReads(rel, view.oid); !s.ok()) return s;
        // The view is part of what the statement binds (DP-R5), and of what
        // a `CREATE VIEW` over it reads.
        if (described_ != nullptr) described_->push_back(view.oid);
        borrow_.Position(view.oid, rel.schema.empty() && rel.namespace_oid == 0
                                       ? context_.default_namespace
                                       : 0);
        exec::LayerView out;
        out.text = std::make_shared<const std::string>(view.text);
        parser::Parser parser(*out.text);
        auto query = parser.ParseQuery();
        if (!query.ok()) {
            return Status::Corruption("view '" + view.name + "''s text no longer parses: " +
                                      query.status().message());
        }
        out.query = std::make_shared<const parser::Query>(std::move(query.value()));
        out.namespace_oid = view.namespace_oid;
        out.reads = exec::ReadsOf(view);
        out.columns = view.columns;
        return std::optional<exec::LayerView>(std::move(out));
    }

    StatusOr<std::vector<exec::LayerColumn>> DescribeRelation(
        const parser::RelationRef& rel) override {
        if (IEquals(rel.schema, exec::kCatalogSchema)) {
            return Status::NotImplemented("a catalog view in this query form is not supported (byte " +
                                          std::to_string(rel.byte_offset) +
                                          "); sys.* rows are produced by the catalog's readers");
        }
        parser::SelectStmt probe;
        probe.from = rel;
        // Resolved as the native path resolves a name, and declared into the
        // statement's one borrow, held until the statement ends (AT-S1): a
        // `DROP TABLE` waits for the layer's walks, as for a native read's.
        auto chain = d_.ResolveNames(session_, [&](const txn::ReadView* v) {
            return exec::Compile(d_.catalog_, probe, v, &borrow_, &context_);
        });
        if (!chain.ok()) return chain.status();
        if (described_ != nullptr) described_->push_back(chain.value().steps[0].rel_oid);
        auto access = d_.catalog_.InitTableAccess(chain.value().steps[0].rel_oid);
        if (!access.ok()) return access.status();
        std::vector<exec::LayerColumn> out;
        const auto& columns = access.value()->schema.columns;
        for (std::size_t i = 0; i < columns.size(); ++i) {
            // A dropped column (BW) and a heap's hidden tuple key (BZ-R3)
            // are in no row a walk emits, so they are no column of the
            // layer's either.
            if (!columns[i].visible()) continue;
            exec::LayerColumn c;
            c.name = std::string(catalog::NameView(columns[i].name));
            c.type.kind = exec::SetType::Kind::kConcrete;
            c.type.type_val = columns[i].type_val;
            c.type.len = columns[i].len;
            c.keystone = i == 0;
            out.push_back(std::move(c));
        }
        return out;
    }

    StatusOr<exec::RowSet> WalkRelation(const parser::RelationRef& rel,
                                        const std::vector<parser::Condition>& where) override {
        parser::SelectStmt stmt;
        stmt.from = rel;
        stmt.where = where;
        auto rows = d_.WalkForLayer(std::move(stmt), session_, snap_, context_);
        if (!rows.ok()) return rows.status();
        exec::RowSet out;
        out.rows = std::move(rows.value());
        return out;
    }

private:
    CommandDispatcher& d_;
    std::vector<catalog::Oid>* described_ = nullptr;
    Session& session_;
    const txn::Snapshot& snap_;
    const exec::StatementContext& context_;
    ReadBorrow borrow_;
};

StatusOr<std::vector<std::vector<parser::AstValue>>> CommandDispatcher::WalkForLayer(
    parser::SelectStmt stmt, Session& session, const txn::Snapshot& snap,
    const exec::StatementContext& context) {
    LayerWalkSink sink(sort_max_rows_);
    const ScopedResultSink capture(session, &sink);

    const auto run = std::make_shared<SelectRun>(*this, session);
    run->snapshot.emplace(txn::LeasedSnapshot{snap, {}});
    run->statement.emplace(std::move(stmt));
    // **A walk declares nothing into the statement's binding** (DI,
    // `stats/statement_binding.hpp`): the layer walks a relation when its
    // rows are first asked for and never twice, so which walks run, and in
    // what order, follows the data. The binding is the layer's describes',
    // made once per relation source at its compile, and every relation a
    // walk reads was described first.
    const stats::StatementBinding::Mark bound = statement_binding_.mark();
    const DispatchOutcome out =
        RunToEnd(SelectBody(run, session, /*analyze=*/false, &context, {}));
    statement_binding_.Rewind(bound);
    if (Status refused = OutcomeStatus(out); !refused.ok()) return refused;
    return sink.TakeRows();
}

DispatchOutcome CommandDispatcher::WithReturning(std::string_view line, Session& session,
                                                 WriteScope& scope, DispatchOutcome out,
                                                 const exec::StatementContext& context) {
    if (out.response.rfind("ERR", 0) == 0 || !ContainsWordIgnoringCase(line, "RETURNING")) {
        return out;
    }
    // The statement's own parse again, or its kept parse (EA-S1).
    auto parsed = ParseKeepingShape(line, &session);
    if (!parsed.ok()) return out;
    const parser::Returning* returning = nullptr;
    std::string schema;
    std::string table;
    txn::TrailAction wrote = txn::TrailAction::kInsert;
    // `ON CONFLICT DO UPDATE` writes rows of both kinds (CG-Q7 (a)).
    bool also_overwrites = false;
    if (const auto* ins = std::get_if<parser::InsertStmt>(&parsed.value())) {
        returning = &ins->returning;
        also_overwrites = ins->on_conflict_do_update;
        schema = ins->schema;
        table = ins->table_name;
    } else if (const auto* upd = std::get_if<parser::UpdateStmt>(&parsed.value())) {
        returning = &upd->returning;
        schema = upd->schema;
        table = upd->table_name;
        wrote = txn::TrailAction::kOverwrite;
    } else if (const auto* del = std::get_if<parser::DeleteStmt>(&parsed.value())) {
        returning = &del->returning;
        schema = del->schema;
        table = del->table_name;
        wrote = txn::TrailAction::kDeleteMark;
    }
    if (returning == nullptr || returning->items.empty()) return out;
    // Asked before the write by every path that reaches here; kept because
    // the trail read below dereferences the transaction.
    if (auto refused = ReturningWithoutTransaction(*returning, scope.txn)) return Refused(*refused);
    auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
        return catalog_.ResolveRelation(schema, table, session.default_namespace(), 0, v);
    });
    if (!oid.ok()) return Refused(oid.status());
    auto access = catalog_.InitTableAccess(oid.value());
    if (!access.ok()) return Refused(access.status());
    const catalog::TableAccess& ta = *access.value();

    // ---- The items, typed over the relation's live columns ---------------
    // Under the statement's own context: `RETURNING ts, NOW()` after
    // `SET ts = NOW()` answers one instant.
    std::vector<std::unique_ptr<exec::TypedSetExpr>> items;
    std::vector<wire::FieldDescription> fields;
    std::vector<std::uint32_t> wire_types;
    const auto add_field = [&](std::string name, const exec::SetType& type, bool key) {
        wire::FieldDescription f;
        f.name = std::move(name);
        f.type_oid = type.type_val;
        const std::uint32_t wire_type = key ? wire::WireValueType(type.type_val, 0) : type.type_val;
        f.type_len = wire::WireTypeLen(wire_type);
        f.type_mod = catalog::TypeModOf(type.type_val, type.len);
        if (key) f.flags |= wire::kFieldFlagKeystone;
        fields.push_back(std::move(f));
        wire_types.push_back(wire_type);
    };
    const auto column_node = [&](std::size_t i) {
        auto n = std::make_unique<exec::TypedSetExpr>();
        n->kind = parser::Expr::Kind::kColumn;
        n->column_no = i;
        n->type = exec::SetType{exec::SetType::Kind::kConcrete, ta.schema.columns[i].type_val,
                                ta.schema.columns[i].len};
        return n;
    };
    exec::ExprScope scope_of;
    scope_of.clause = "in RETURNING";
    scope_of.resolve = [&](const parser::Expr& e) -> StatusOr<std::optional<exec::ResolvedColumn>> {
        if (!e.qualifier.empty() && !IEquals(e.qualifier, table)) {
            return Status::NotImplemented(
                "RETURNING reads the written relation's columns only; '" + e.qualifier +
                "' is not it (byte " + std::to_string(e.byte_offset) + ")");
        }
        auto col = ta.schema.FindColumn(e.column, e.byte_offset);
        if (!col.ok()) return col.status();
        if (col.value() == nullptr) return std::optional<exec::ResolvedColumn>();
        const auto i = static_cast<std::size_t>(col.value() - ta.schema.columns.data());
        return std::optional<exec::ResolvedColumn>(
            exec::ResolvedColumn{i, column_node(i)->type});
    };
    for (const parser::OutputItem& item : returning->items) {
        if (item.star) {
            if (!item.star_qualifier.empty() && !IEquals(item.star_qualifier, table)) {
                return Refused(Status::InvalidArgument(
                    "'" + item.star_qualifier + "' names no relation of this statement (byte " +
                    std::to_string(item.byte_offset) + ")"));
            }
            for (std::size_t i = 0; i < ta.schema.columns.size(); ++i) {
                if (!ta.schema.columns[i].visible()) continue;  // BW-R6, BZ-R3
                auto n = column_node(i);
                add_field(std::string(catalog::NameView(ta.schema.columns[i].name)), n->type, i == 0);
                items.push_back(std::move(n));
            }
            continue;
        }
        auto typed = exec::TypeQueryExpression(*item.expr, scope_of);
        if (!typed.ok()) return Refused(typed.status());
        const bool key = item.expr->kind == parser::Expr::Kind::kColumn &&
                         typed.value()->column_no == 0;
        // Headed as the query layer heads an item (parser-v2.md I19): the
        // alias, else the item as written.
        add_field(item.alias.empty() ? item.text : item.alias, typed.value()->type, key);
        items.push_back(std::move(typed.value()));
    }

    // ---- The rows this statement wrote, in the order it wrote them -------
    std::vector<std::uint64_t> keys;
    std::set<std::uint64_t> seen;
    const std::vector<txn::TrailEntry>& trail = scope.txn->trail();
    for (std::size_t t = statement_trail_mark_; t < trail.size(); ++t) {
        const txn::TrailEntry& e = trail[t];
        const bool kind = e.action == wrote ||
                          (also_overwrites && e.action == txn::TrailAction::kOverwrite);
        if (e.rel_oid != ta.oid || !kind) continue;
        if (seen.insert(e.tuple_key).second) keys.push_back(e.tuple_key);
    }

    TextResultSink text_sink;
    ResultSink& sink = SinkFor(session, text_sink);
    if (Status s = sink.Describe(std::move(fields)); !s.ok()) return Refused(s);
    std::vector<parser::AstValue> image(ta.schema.columns.size());
    std::vector<exec::PendingSpill> spills;
    std::vector<std::byte> payload;
    std::string row_scratch;
    for (std::uint64_t key : keys) {
        // The slot holds this statement's version: an INSERT's and an
        // UPDATE's after-image, and a DELETE's before-image under its mark.
        if (auto read = ReadRowByKey(page_store_, ta, key, payload); !read.ok()) {
            return Refused(read.status());
        }
        spills.clear();
        if (Status s = exec::DecodeAndResolve(page_store_, ta.schema, ta.layout, payload, image,
                                              exec::kAllColumnsMask, spills);
            !s.ok()) {
            return Refused(s);
        }
        std::vector<parser::AstValue> row;
        row.reserve(items.size());
        for (const auto& item : items) {
            auto v = exec::EvaluateQueryExpression(*item, image, context, nullptr);
            if (!v.ok()) return Refused(v.status());
            row.push_back(std::move(v.value()));
        }
        if (Status s = sink.EncodeValueRow(wire_types, row, row_scratch); !s.ok()) return Refused(s);
        if (Status s = sink.Emit(row_scratch); !s.ok()) return Refused(s);
    }
    out.returning = true;
    if (session.result_sink() == nullptr) out.response = text_sink.Take() + "\\n" + out.response;
    return out;
}

// ---- CREATE VIEW / DROP VIEW (instructions/v3.2.0/workorder-dp-view.md) ---
//
// One handler for both, `HandleNamespace`'s shape, under `InDdlStatement`:
// the view's rows are placed or delete-marked under the DDL's transaction
// (DP-Q4) and a rollback takes them back.

namespace {

// Every relation and view a body binds, in first-declaration order - the
// view's dependency list (DP-Q3). A `PositionSink` because the compiler
// already declares every bind, nested blocks included; it holds nothing.
class DependencyRecorder final : public exec::PositionSink {
public:
    void Position(catalog::Oid rel, catalog::Oid) override {
        if (std::find(oids.begin(), oids.end(), rel) == oids.end()) oids.push_back(rel);
    }
    std::vector<catalog::Oid> oids;
};

// A name as every view check compares it: identifiers are case-insensitive.
std::string Folded(std::string_view name) {
    std::string out(name);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

// Every identifier a text writes, folded to lower case: the names a view's
// body could resolve a column by (DP-Q16). A superset - a relation's name,
// an alias and a keyword are among them - and so a dependency a column of
// that name is given is never fewer than the body reads.
std::set<std::string> IdentifiersIn(std::string_view text) {
    std::set<std::string> out;
    parser::Lexer lexer(text);
    for (parser::Token tok = lexer.Next(); tok.type != parser::TokenType::kEof;
         tok = lexer.Next()) {
        if (tok.type == parser::TokenType::kIdent) out.insert(Folded(tok.text));
    }
    return out;
}

// Whether a query-layer body's output carries a `*` or `rel.*` - in a block's
// select list, either arm of a set operation, or a derived table it reads -
// so its width is the columns its relations have (DP-Q11, DP-Q16). A `*` in
// a predicate's subquery sets no output column and is not counted.
bool WritesStar(const parser::Query& query);
bool WritesStar(const parser::FromItem& item) {
    return item.derived != nullptr && WritesStar(*item.derived);
}
bool WritesStar(const parser::Query& query) {
    if (query.op != parser::Query::Op::kBlock) {
        return (query.lhs != nullptr && WritesStar(*query.lhs)) ||
               (query.rhs != nullptr && WritesStar(*query.rhs));
    }
    const parser::QueryBlock& block = *query.block;
    if (std::any_of(block.items.begin(), block.items.end(),
                    [](const parser::OutputItem& item) { return item.star; })) {
        return true;
    }
    if (block.has_from && WritesStar(block.from)) return true;
    return std::any_of(block.joins.begin(), block.joins.end(),
                       [](const parser::FromJoin& join) { return WritesStar(join.item); });
}

// Whether a native SELECT is §2's absorbable form (DP-Q1): one block of
// inner equi-joins and conjuncts with a plain select list - nothing an outer
// conjunct appended to it could change the answer of.
const char* NotAbsorbable(const parser::SelectStmt& body) {
    if (body.aggregated()) return "an aggregate, GROUP BY or HAVING";
    if (!body.order_by.empty()) return "ORDER BY";
    if (body.limit.has_value() || body.offset != 0) return "LIMIT or OFFSET";
    if (body.lock.has_value()) return "FOR UPDATE";
    return nullptr;
}

}  // namespace

exec::LayerLimits CommandDispatcher::LayerLimitsNow() const {
    exec::LayerLimits limits;
    limits.max_rows = sort_max_rows_;
    limits.max_groups = aggregate_limits_.max_groups;
    limits.max_distinct = aggregate_limits_.max_distinct;
    return limits;
}

StatusOr<std::vector<exec::LayerColumn>> CommandDispatcher::DescribeBody(
    std::string_view text, catalog::Oid namespace_oid, Session& session,
    std::vector<catalog::Oid>* described, const parser::Query* parsed) {
    std::optional<parser::Query> own;
    if (parsed == nullptr) {
        parser::Parser parser(text);
        auto query = parser.ParseQuery();
        if (!query.ok()) return query.status();
        own.emplace(std::move(query.value()));
        parsed = &*own;
    }
    exec::StatementContext context = StatementContextFor(session);
    context.default_namespace = namespace_oid;  // DP-Q21
    auto snapshot = SnapshotFor(session);
    if (!snapshot.ok()) return snapshot.status();
    LayerHostImpl host(*this, session, snapshot.value().snap, context);
    host.RecordDescribed(described);
    return exec::DescribeQuery(*parsed, text, host, context, LayerLimitsNow());
}

StatusOr<std::vector<exec::LayerColumn>> CommandDispatcher::DescribeView(
    const catalog::ViewDef& def, Session& session) {
    auto described = DescribeBody(def.text, def.namespace_oid, session);
    if (!described.ok()) return described.status();
    std::vector<exec::LayerColumn> body = std::move(described.value());
    // A native `*` body is stored expanded (DP-Q11), and an `ADD COLUMN` under
    // a query-layer `*` body is refused (DP-Q16), so the body returns the
    // view's columns, by position.
    if (body.size() != def.columns.size()) {
        return Status::Corruption("view '" + def.name + "' has " +
                                  std::to_string(def.columns.size()) +
                                  " columns and its body now returns " +
                                  std::to_string(body.size()));
    }
    for (std::size_t i = 0; i < body.size(); ++i) {
        body[i].name = def.columns[i];  // the view's own names (DP-Q15)
        body[i].heading.clear();
    }
    return body;
}

StatusOr<std::uint32_t> CommandDispatcher::ViewDepthOver(
    const std::vector<catalog::ViewDef::Dependency>& reads,
    std::map<catalog::Oid, std::uint32_t>& depths) {
    std::uint32_t deepest = 0;
    for (const catalog::ViewDef::Dependency& dep : reads) {
        // A relation's or a view's own entry; a column's names nothing new.
        if (dep.column != catalog::kViewNoColumn) continue;
        if (const auto known = depths.find(dep.oid); known != depths.end()) {
            deepest = std::max(deepest, known->second);
            continue;
        }
        auto view = catalog_.GetView(dep.oid);
        if (!view.ok()) {
            if (view.status().code() != StatusCode::kNotFound) return view.status();
            depths.emplace(dep.oid, 0);  // a relation
            continue;
        }
        // Bounded: every view below was refused past the bound at its own
        // create, and each is walked once (`depths`).
        auto below = ViewDepthOver(view.value().dependencies, depths);
        if (!below.ok()) return below.status();
        depths.emplace(dep.oid, below.value() + 1);
        deepest = std::max(deepest, below.value() + 1);
    }
    return deepest;
}

StatusOr<std::optional<std::string>> CommandDispatcher::ViewDependant(
    catalog::Oid oid, std::optional<std::uint16_t> column, std::string_view new_name) {
    auto readers = catalog_.ViewsReading(oid);
    if (!readers.ok()) return readers.status();
    const std::string folded = Folded(new_name);
    for (const catalog::ViewDef& view : readers.value()) {
        bool blocks = !column.has_value() && new_name.empty();
        if (column.has_value()) {
            blocks = std::any_of(view.dependencies.begin(), view.dependencies.end(),
                                 [&](const catalog::ViewDef::Dependency& d) {
                                     return d.oid == oid && d.column == *column;
                                 });
        }
        if (!blocks && !new_name.empty()) {
            // A query-layer `*` body's width is its relations' (DP-Q11): any
            // column added under it would widen the view.
            blocks = view.star_width || IdentifiersIn(view.text).count(folded) != 0;
        }
        if (blocks) {
            return std::optional<std::string>("view '" + view.name +
                                              "' reads it; DROP VIEW first");
        }
    }
    return std::optional<std::string>();
}

DispatchOutcome CommandDispatcher::HandleView(std::string_view line, Session& session) {
    parser::Parser parser(line);
    auto parsed = parser.ParseView();
    if (!parsed.ok()) return Refused(parsed.status());
    const parser::ViewStmt stmt = std::move(parsed.value());
    const std::string at = " (byte " + std::to_string(stmt.byte_offset) + ")";
    if (Status s = NameFitsAt("view", stmt.name, stmt.byte_offset); !s.ok()) return Refused(s);

    return InDdlStatement(session, [&](WriteScope& scope) -> DispatchOutcome {
        DdlScope ddl = DdlScopeFor(scope);

        if (stmt.drop) {
            auto oid = ResolveNames(session, [&](const txn::ReadView* v)
                                                 -> StatusOr<std::optional<catalog::Oid>> {
                return catalog_.ResolveView(stmt.schema, stmt.name, session.default_namespace(),
                                            v);
            });
            if (!oid.ok()) return Refused(oid.status());
            if (!oid.value().has_value()) {
                return Refused(Status::NotFound("no view named '" + stmt.name + "'" + at));
            }
            const catalog::Oid view_oid = *oid.value();
            // DP-Q22 (b): the view oid's `X`, which a reader's bind and a
            // `CREATE VIEW` over this one hold `IS` on, so neither runs under
            // the drop.
            if (std::optional<Status> held = BorrowRelationForDdl(scope.txn, view_oid);
                held.has_value()) {
                return Refused(*held);
            }
            // RESTRICT: an enabled administrator's plan made through it
            // (DP-Q6), and a view over this one.
            auto planned = EnabledPlanNaming(view_oid, "view");
            if (!planned.ok()) return Refused(planned.status());
            if (planned.value().has_value()) {
                return Refused(Status::InvalidArgument("cannot drop view '" + stmt.name + "'" +
                                                       at + ": " + *planned.value()));
            }
            auto readers = catalog_.ViewsReading(view_oid);
            if (!readers.ok()) return Refused(readers.status());
            for (const catalog::ViewDef& reader : readers.value()) {
                return Refused(Status::InvalidArgument(
                    "cannot drop view '" + stmt.name + "'" + at + ": view '" + reader.name +
                    "' reads it; drop that view first"));
            }
            std::vector<catalog::CatalogRowChange> changed;
            Status dropped = catalog_.DropView(view_oid, ddl.trx_id,
                                               ddl.txn != nullptr ? &changed : nullptr);
            NoteCatalogRowChanges(ddl, changed);
            if (!dropped.ok()) return Refused(dropped.WithContext("byte " +
                                                                  std::to_string(stmt.byte_offset)));
            // What was made through it is forgotten once the drop commits:
            // the view's oid is never reissued, so none of it matches again.
            if (scope.txn != nullptr) {
                OwedDrop owed;
                owed.txn_id = scope.txn->id();
                owed.oid = view_oid;
                owed.view = true;
                owed_drops_.push_back(owed);
            } else {
                ForgetDropped(view_oid);
            }
            if (logging(LogLevel::kInfo)) {
                log_->Info("ddl", "dropped view '" + stmt.name + "' oid=" +
                                      std::to_string(view_oid));
            }
            return {"DROPPED VIEW " + stmt.name + " oid=" + std::to_string(view_oid), false};
        }

        auto create_ns = ResolveNames(session, [&](const txn::ReadView* v) {
            return ResolveCreateNamespace(stmt.schema, stmt.byte_offset, session, v);
        });
        if (!create_ns.ok()) return Refused(create_ns.status());
        if (stmt.body.size() > catalog::kMaxViewTextBytes) {
            return Refused(Status::InvalidArgument(
                "a view's body is at most " + std::to_string(catalog::kMaxViewTextBytes) +
                " bytes; this one is " + std::to_string(stmt.body.size()) + " (byte " +
                std::to_string(stmt.body_offset) + ")"));
        }
        // A body's refusal names its byte in the statement, not the body.
        const auto in_body = [&](const Status& s) {
            return s.WithContext("in the view's body, which starts at byte " +
                                 std::to_string(stmt.body_offset) +
                                 " (its bytes counted from there)");
        };

        // The body's own context: its unqualified names mean the view's
        // namespace, whoever reads it (DP-Q21).
        exec::StatementContext context = StatementContextFor(session);
        context.default_namespace = create_ns.value();

        // **What the body is, read twice** (C6 of DP-S1's review): once to
        // learn what it reads, and again under the `IS` on all of it, so a
        // rename or a drop that landed in between is met - refused
        // `TxnConflict` when the second reading binds other relations, and
        // the columns the dependencies record read from the second.
        struct Reading {
            catalog::ViewDef def;
            std::vector<catalog::Oid> reads;  // first-declaration order
            bool star = false;                // a native `*`, expanded into `def.text`
            const char* why_not = nullptr;    // a native block's reason not to absorb
        };
        const auto read_body = [&]() -> StatusOr<Reading> {
            Reading out;
            out.def.text = stmt.body;
            DependencyRecorder deps;
            std::vector<std::string>& names = out.def.columns;

            // ---- Absorbable: one native block (DP-Q1) --------------------
            parser::Parser body_parser(stmt.body);
            auto native = body_parser.Parse();
            const parser::SelectStmt* body = nullptr;
            if (native.ok() && std::holds_alternative<parser::SelectStmt>(native.value())) {
                body = &std::get<parser::SelectStmt>(native.value());
                out.why_not = NotAbsorbable(*body);
                if (out.why_not != nullptr) body = nullptr;
            }
            if (body != nullptr) {
                auto chain = ResolveNames(session, [&](const txn::ReadView* v) {
                    deps.oids.clear();
                    return exec::Compile(catalog_, *body, v, &deps, &context);
                });
                if (chain.ok()) {
                    out.def.absorbable = true;
                    out.star = body->star();
                    if (out.star) {
                        // DP-Q11: a `*` is the columns live now, **stored so** -
                        // the text written with them in its place - so the view
                        // keeps its width whatever is added later.
                        auto access = catalog_.InitTableAccess(chain.value().steps[0].rel_oid);
                        if (!access.ok()) return access.status();
                        for (const catalog::SysColumnRow& col : access.value()->schema.columns) {
                            if (col.visible()) names.emplace_back(catalog::NameView(col.name));
                        }
                        parser::Lexer lexer(stmt.body);
                        lexer.Next();  // SELECT
                        const parser::Token star = lexer.Next();
                        std::string list;
                        for (const std::string& n : names) list += (list.empty() ? "" : ", ") + n;
                        out.def.text = stmt.body.substr(0, star.byte_offset) + list +
                                       stmt.body.substr(star.byte_offset + 1);
                    } else {
                        for (const parser::ColumnName& item : body->projection) {
                            names.push_back(item.name);
                        }
                    }
                } else if (chain.status().code() != StatusCode::kNotImplemented) {
                    return in_body(chain.status());
                }
            }

            // ---- Otherwise the query layer's, a derived table (DP-Q2) ----
            if (!out.def.absorbable) {
                parser::Parser query_parser(stmt.body);
                auto query = query_parser.ParseQuery();
                if (!query.ok()) return in_body(query.status());
                std::vector<catalog::Oid> described;
                auto columns = DescribeBody(stmt.body, create_ns.value(), session, &described,
                                            &query.value());
                if (!columns.ok()) return in_body(columns.status());
                for (const exec::LayerColumn& c : columns.value()) names.push_back(c.name);
                out.def.star_width = WritesStar(query.value());
                for (const catalog::Oid oid : described) deps.Position(oid, 0);
            }
            out.reads = std::move(deps.oids);
            return out;
        };

        auto first = read_body();
        if (!first.ok()) return Refused(first.status());
        // ---- What it reads, each held `IS` to the decide (DP-Q22 (b)) -----
        //
        // A relation's `DROP TABLE` or a view's `DROP VIEW` takes its `X`,
        // so neither commits under this create - the child's `CREATE
        // TABLE`'s rule.
        for (const catalog::Oid oid : first.value().reads) {
            if (std::optional<Status> held = BorrowRelationForDdl(
                    scope.txn, oid, /*poisons=*/true, txn::LockMode::kIntentionShared);
                held.has_value()) {
                return Refused(*held);
            }
        }
        catalog_.Revalidate();
        auto settled = read_body();
        if (!settled.ok()) return Refused(settled.status());
        if (settled.value().reads != first.value().reads) {
            return Refused(Status::TxnConflict(
                "a relation view '" + stmt.name + "' reads changed while the create waited for "
                "it" + at + " - retry"));
        }
        catalog::ViewDef def = std::move(settled.value().def);
        const bool star_body = settled.value().star || def.star_width;

        // ---- The view's columns (DP-Q15) ----------------------------------
        std::vector<std::string>& names = def.columns;
        if (!stmt.columns.empty()) {
            if (stmt.columns.size() != names.size()) {
                return Refused(Status::InvalidArgument(
                    "the view's column list names " + std::to_string(stmt.columns.size()) +
                    " columns and its body returns " + std::to_string(names.size()) +
                    " (byte " + std::to_string(stmt.columns_offset) + ")"));
            }
            names = stmt.columns;
        }
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (!parser::IsIdentifier(names[i])) {
                return Refused(Status::InvalidArgument(
                    "the view's column " + std::to_string(i + 1) + " ('" + names[i] +
                    "') has no name a reader could write" + at +
                    "; name it in a column list - CREATE VIEW v (a, b) AS ..."));
            }
            for (std::size_t j = 0; j < i; ++j) {
                if (!IEquals(names[i], names[j])) continue;
                return Refused(Status::InvalidArgument(
                    "the view would have two columns named '" + names[i] + "'" + at +
                    "; name them apart in a column list - CREATE VIEW v (a, b) AS ..."));
            }
        }

        // ---- The dependencies (DP-Q16), read under the `IS` ---------------
        const std::set<std::string> written = IdentifiersIn(def.text);
        for (const catalog::Oid oid : settled.value().reads) {
            def.dependencies.push_back(catalog::ViewDef::Dependency{oid, catalog::kViewNoColumn});
            // A view it reads (DP-Q8) is a dependency on the view alone: its
            // own rows RESTRICT what its body reads, and its columns change
            // under no DDL (DP-R3). Asked under the `IS`, as a relation is.
            if (catalog_.GetView(oid).ok()) continue;
            // A relation dropped before its grant is refused here, `CREATE
            // TABLE`'s parent rule, not recorded as an oid that names nothing.
            auto access = catalog_.InitTableAccess(oid);
            if (!access.ok()) return Refused(in_body(access.status()));
            const auto& columns = access.value()->schema.columns;
            for (std::size_t i = 0; i < columns.size(); ++i) {
                if (!columns[i].visible()) continue;
                if (star_body || written.count(Folded(catalog::NameView(columns[i].name))) != 0) {
                    def.dependencies.push_back(catalog::ViewDef::Dependency{
                        oid, static_cast<std::uint16_t>(columns[i].pos)});
                }
            }
        }
        const char* why_not = settled.value().why_not;

        // DP-Q8: the view's depth is one more than the deepest view it reads,
        // and a reader absorbs or derives that many levels - so it is refused
        // here, at its create, rather than at every read.
        std::map<catalog::Oid, std::uint32_t> depths;
        auto depth = ViewDepthOver(def.dependencies, depths);
        if (!depth.ok()) return Refused(depth.status());
        if (depth.value() + 1 > exec::kMaxViewDepth) {
            return Refused(Status::Unsupported(
                "views nest deeper than " + std::to_string(exec::kMaxViewDepth) + at +
                ": this one would be level " + std::to_string(depth.value() + 1)));
        }

        auto oid = catalog_.CreateView(create_ns.value(), stmt.name, def, ddl.trx_id,
                                       ddl.sink());
        NoteDdlRows(ddl);  // before the status: a partial write is still a write
        if (!oid.ok()) return Refused(oid.status().WithContext("byte " +
                                                               std::to_string(stmt.byte_offset)));
        if (logging(LogLevel::kInfo)) {
            log_->Info("ddl", "created view '" + stmt.name + "' oid=" +
                                  std::to_string(oid.value()) +
                                  (def.absorbable ? " (absorbable)" : " (a derived table)"));
        }
        // DP-Q2: a body no reader absorbs is said so, here and in sys.views.
        return {"CREATED VIEW " + stmt.name + " oid=" + std::to_string(oid.value()) +
                    (def.absorbable
                         ? ""
                         : std::string(" WARNING: its body is not absorbable") +
                               (why_not != nullptr ? std::string(" (") + why_not + ")" : "") +
                               " - every read runs the whole body as a derived table"),
                false};
    });
}

StatusOr<exec::RowSet> CommandDispatcher::RunLayerQuery(const parser::Query& query,
                                                        std::string_view text, Session& session,
                                                        const txn::Snapshot& snap,
                                                        const exec::StatementContext& context) {
    LayerHostImpl host(*this, session, snap, context);
    return exec::RunQuery(query, text, host, context, LayerLimitsNow());
}

std::optional<DispatchOutcome> CommandDispatcher::TryQueryLayer(
    std::string_view line, Session& session, const txn::Snapshot& snap,
    const exec::StatementContext* context) {
    parser::Parser parser(line);
    auto query = parser.ParseQuery();
    if (!query.ok()) {
        // **A locking clause is this grammar's own refusal** (DC-R2): it read
        // the statement up to the clause, so the native refusal - of a form
        // the query layer answers - would be false of it.
        if (parser.met_lock_clause()) return Refused(query.status());
        return std::nullopt;
    }

    const exec::StatementContext now =
        context != nullptr ? *context : StatementContextFor(session);
    auto result = RunLayerQuery(query.value(), line, session, snap, now);
    if (!result.ok()) return Refused(result.status());

    TextResultSink text_sink;
    ResultSink& sink = SinkFor(session, text_sink);
    const exec::RowSet& rs = result.value();
    std::vector<wire::FieldDescription> fields;
    std::vector<std::uint32_t> wire_types;
    for (const exec::LayerColumn& c : rs.columns) {
        wire::FieldDescription f;
        f.name = c.heading.empty() ? c.name : c.heading;
        f.type_oid = c.type.type_val;
        const std::uint32_t wire_type =
            c.keystone ? wire::WireValueType(c.type.type_val, 0) : c.type.type_val;
        f.type_len = wire::WireTypeLen(wire_type);
        f.type_mod = catalog::TypeModOf(c.type.type_val, c.type.len);
        if (c.driving_keystone) f.flags |= wire::kFieldFlagKeystone;
        fields.push_back(std::move(f));
        wire_types.push_back(wire_type);
    }
    if (Status s = sink.Describe(std::move(fields)); !s.ok()) {
        return Refused(s);
    }
    std::string row_scratch;
    for (const auto& row : rs.rows) {
        if (Status s = sink.EncodeValueRow(wire_types, row, row_scratch); !s.ok()) {
            return Refused(s);
        }
        if (Status s = sink.Emit(row_scratch); !s.ok()) {
            return Refused(s);
        }
    }
    DispatchOutcome out{text_sink.Take(), false};
    out.rows_returned = rs.rows.size();
    return out;
}

DispatchOutcome CommandDispatcher::UpdateInner(std::string_view line, WriteScope& scope,
                                               const txn::Snapshot& snapshot,
                                               WalkCursor resume_from,
                                               const exec::StatementContext& context,
                                               std::vector<exec::SubqueryResult>& subqueries) {
    auto parsed = ParseKeepingShape(line, scope.session);
    if (!parsed.ok()) {
        return Refused(parsed.status());
    }
    if (!std::holds_alternative<parser::UpdateStmt>(parsed.value())) {
        return {"ERR expected an UPDATE statement", false};
    }
    return UpdateParsed(std::get<parser::UpdateStmt>(parsed.value()), scope, snapshot, resume_from,
                        context, subqueries, /*arm_target=*/std::nullopt, line);
}

// ---- The row walk UPDATE and DELETE share -----------------------------------
//
// What the two writing walks do to a row before they differ, in one copy so
// that both judge and claim a row the same way: read it and test it against
// the statement's view and its WHERE (`Qualify`), claim it and take the
// first-updater-wins verdict (`Claim`), and - where the WHERE holds a
// subquery - collect the matching keys in a read pass first
// (`CollectTargets`). It carries the park a held row ends the walk with,
// and the loop over a list of tuple keys (`WriteKeySet`).
// UPDATE's SET list and DELETE's mark stay with their statement.
class CommandDispatcher::WriteWalk {
public:
    // What one descent to a tuple key came to (`LocateByTupleKey`), as the
    // statement's point arm reports it.
    enum class PointWrite : std::uint8_t {
        kOffered,  // the slot was handed to the statement's row function
        kAbsent,   // no such key, on the tree's authority
        kParked,   // the row is held by a writer that has not decided
        kScan,     // the descent declined, and the walk answers
    };

    // A row that qualified: its tuple key, and the writer and undo pointer
    // of the version on the page. `through_undo` says it qualified on the
    // snapshot's version, not the page's (F4, `Qualify`): `payload_copy`
    // then holds bytes that are not the page's, and `Claim` never admits it.
    struct Row {
        std::uint64_t id = 0;
        std::uint64_t trx_id = 0;
        std::uint64_t undo_ptr = 0;
        bool through_undo = false;
    };

    WriteWalk(CommandDispatcher& d, const WriteScope& scope, const catalog::TableAccess& ta,
              const txn::Snapshot& snapshot, const exec::Step& predicates,
              std::shared_ptr<const std::unordered_set<std::uint64_t>> resumed_targets)
        : targets(std::move(resumed_targets)),
          d_(d),
          scope_(scope),
          ta_(ta),
          snapshot_(snapshot),
          predicates_(predicates),
          schemas_{&ta.schema} {
        frame.Open(schemas_, /*parent=*/nullptr);
    }

    // ---- Stage 1: only what the WHERE reads (OPT-001) --------------------
    //
    // The row at `slot` if a version of it is visible under the snapshot
    // and it qualifies, else nothing. For a row that qualified,
    // `payload_copy` holds its bytes and `frame` the columns the WHERE
    // reads until the next call; the statement decodes the rest (its
    // stage 2) from `payload_copy`.
    StatusOr<std::optional<Row>> Qualify(heap::PageView& page, std::uint16_t slot) {
        auto tuple = page.ReadTuple(slot);
        if (!tuple.ok()) return std::optional<Row>{};  // dead or out-of-range slot - skip

        // ---- MVCC, the same predicate the step VM applies --------------
        //
        // A write does not compile to a chain, so it is the one read path
        // outside `AcceptTupleAt` (workplan A1). It filters here rather
        // than reimplementing anything: Classify is the same function, and
        // a row this reader cannot see - or one already delete-marked - is
        // a row it must not write.
        //
        // **A version reached through the undo chain is not writable.**
        // Its bytes are not the bytes on the page, so an edit of it written
        // back would lose whatever superseded it. A kNeedsUndoWalk row whose
        // head matches therefore falls through to the conflict check in
        // `Claim` - which rejects it, because a writer this view cannot see
        // is either in flight or committed after it. One whose head does not
        // match is the snapshot's to decide (`SnapshotVersionDecides`).
        const txn::Visibility seen = txn::Classify(snapshot_.view, tuple.value());
        if (seen == txn::Visibility::kNoVersion) return std::optional<Row>{};

        // **The row is copied out of the page once, and decoded from the
        // copy**, which is what makes the two-stage decode legal under R1:
        // stage 1 resolves spills and may evaluate a subquery, both of
        // which fetch pages, and R1's rule is that no span into a tuple's
        // page may be live across a nested fetch. The pin this walk holds
        // would in fact keep the bytes valid - `PageRef::bytes()` is valid
        // as long as the handle is - so this is the *discipline* rather
        // than a dangling-pointer fix, and it is the discipline because
        // this path has no PageSpanGuard to catch a violation of it.
        // `payload_copy` is the statement's, so this is one memcpy of a
        // schema-constant row size per scanned row and no allocation after
        // the first.
        payload_copy.assign(tuple.value().payload.begin(), tuple.value().payload.end());
        auto id = KeystoneIdOfPayload(payload_copy);
        if (!id.ok()) return id.status();
        Row row{id.value(), tuple.value().trx_id, tuple.value().undo_ptr};
        // Not a collected target: nothing to decode.
        if (targets != nullptr && !targets->contains(row.id)) return std::optional<Row>{};

        if (Status s = DecodeWhereColumns(); !s.ok()) return s;
        // Checked at the first row, as a SELECT's step is (BT-R5): an
        // empty relation refuses nothing.
        if (!conjuncts_checked_) {
            if (Status s = exec::CheckConjuncts(schemas_, predicates_, frame); !s.ok()) return s;
            conjuncts_checked_ = true;
        }
        // A collected target matched in the collection pass, and its WHERE
        // is not evaluated again.
        if (targets != nullptr) return std::optional<Row>{row};
        auto matched = MatchesWhere();
        if (!matched.ok()) return matched.status();
        if (matched.value()) return std::optional<Row>{row};

        // ---- The head failed the WHERE: the snapshot's version (F4) ------
        //
        // Where `SnapshotVersionDecides` says so, the snapshot's version is
        // resolved and tested, and a match goes on to `Claim` (`txn.md` §5,
        // "Which version selects a row").
        //
        // **Read through the undo chain with the leaf held**, which
        // `ResolveThroughUndo`'s "span released" note does not forbid here:
        // the bytes are already copied out (R1), and the undo page is taken
        // shared after the leaf - the order this walk's own `AppendUndo`
        // takes it in, under the same hold.
        if (seen != txn::Visibility::kNeedsUndoWalk || !SnapshotVersionDecides(row.trx_id)) {
            return std::optional<Row>{};
        }
        if (snapshot_.undo == nullptr) {
            // The step VM's refusal, for the step VM's reason: guessing
            // either way invents a row or hides one.
            return Status::InvalidArgument(
                "a read view that cannot see a tuple's writer was given no undo log");
        }
        auto resolved = txn::ResolveThroughUndo(snapshot_.view, *snapshot_.undo, row.trx_id,
                                                tuple.value().deleted, row.undo_ptr, payload_copy);
        if (!resolved.ok()) return resolved.status();
        if (resolved.value() != txn::Visibility::kVisible) return std::optional<Row>{};
        if (Status s = DecodeWhereColumns(); !s.ok()) return s;
        matched = MatchesWhere();
        if (!matched.ok()) return matched.status();
        if (!matched.value()) return std::optional<Row>{};
        row.through_undo = true;
        return std::optional<Row>{row};
    }

    // ---- First-updater-wins (docs/spec/txn.md section 5) -----------------
    //
    // True once `row` is this statement's to write. False for a row a
    // writer that has not decided holds, where the wait is one this
    // statement may make: the park is recorded, and the caller answers OK
    // and stops the walk. Any other conflict is the status.
    //
    // Asked only once the row has qualified: a conflict is reported about a
    // row this statement actually wanted, never about one it scanned past.
    // `declared` says the statement's declared unit already covers the row,
    // so no row unit is asked; `mode` is the row unit's otherwise.
    StatusOr<bool> Claim(const Row& row, bool declared, txn::LockMode mode) {
        if (scope_.txn == nullptr) return true;
        // **The borrow, before the conflict is decided** (AO-S6a, the
        // operator's choice of order). No re-read after the grant is owed
        // (AO-S6b): the walk holds a live write `PageRef` for the page and
        // carries no `co_await`, so the captured `trx_id` cannot go stale
        // between the read and the grant.
        //
        // Per row, so no refusal of an earlier row is ever read as this
        // one's - `CheckWriteConflictBlocking` falls it back to `cur` where
        // the table has nothing to say.
        std::uint64_t blocker = 0;
        std::optional<txn::LockKey> unit;
        if (!declared) {
            unit = txn::LockKey::Tuple(ta_.oid, row.id);
            auto took = d_.BorrowChain(scope_, *unit, &blocker, mode);
            if (!took.ok()) return took.status();
        }
        Status s = d_.CheckWriteConflictBlocking(scope_, row.trx_id, row.id, blocker, unit, mode);
        if (s.ok() && row.through_undo) {
            // Unreachable: the head's writer is invisible to the walk's
            // view, so it is invisible to the transaction's - the same view,
            // or (autocommit) one minted before it - and is not this
            // transaction (`SnapshotVersionDecides`). Refused rather than
            // written, since the bytes in hand are not the page's.
            return Status::Corruption("row id=" + std::to_string(row.id) +
                                      " qualified on a version its writer superseded, and the "
                                      "conflict check admitted the write");
        }
        if (s.ok()) return true;
        // **A conflict a wait can get past stops the walk rather than
        // failing the statement** (AO-S3b). `blocking_writer_` is set only
        // under `may_park_` with a live clock.
        //
        // **Compared against this row's `blocker`, not tested non-zero**:
        // the member is the statement's, and the forward foreign-key check
        // may have left a parent's holder in it. `CheckWriteConflictBlocking`
        // writes back the holder it recorded - the table's (a range holder,
        // AO-S6c-b), or `trx_id` where the table named nobody.
        if (blocker != 0 && d_.blocking_writer_ == blocker) {
            parked_on_row = true;
            blocked_verdict = s;
            return false;
        }
        return s;
    }

    // **The collection pass**, when the WHERE holds a subquery: a read walk
    // that evaluates the WHERE over every row and writes nothing, so the
    // write walk writes exactly the rows that matched and runs no subquery.
    // Two reasons, either sufficient. Over the relation this writes, a
    // subquery re-run per row would read the rows the statement has already
    // written (parser-v2.md R2). Over any relation, it would read pages
    // under the write walk's exclusive leaf: a held `X` asking an `S`, which
    // two statements on two cores close into a cycle no latch wait breaks
    // (`rules.md` §3's page latch row). A resume carries its targets and
    // does not collect again. False when the pass collected nothing, and
    // the statement then writes nothing.
    StatusOr<bool> CollectTargets() {
        if (targets != nullptr || predicates_.sub_chains.empty()) return true;
        auto collected = std::make_shared<std::unordered_set<std::uint64_t>>();
        Status pass = d_.VisitRelation(
            ta_, storage::PageAccess::kRead,
            [&](PageId, heap::PageView& page,
                std::uint16_t slot) -> StatusOr<storage::VisitControl> {
                auto qualified = Qualify(page, slot);
                if (!qualified.ok()) return qualified.status();
                if (qualified.value().has_value()) collected->insert(qualified.value()->id);
                return storage::VisitControl::kContinue;
            },
            /*cursor=*/nullptr);
        if (!pass.ok()) return pass;
        if (collected->empty()) return false;
        targets = std::move(collected);
        return true;
    }

    // **A list on the tuple key** (CU-S3; `exec::WriteKeySetOf`):
    // `write_at`, the statement's point arm, once per value of `set` in
    // ascending order - the order the walk meets the same rows in, so the
    // row units are asked in the order they always were.
    //
    // **The loop's position is the walk's** (`WalkCursor`): a walk resumes
    // by key and skips every key below its cursor's, and the values ascend,
    // so "stopped at value k" and "stopped at key k" are one statement. A
    // held row parks the statement at its key and the resume starts at the
    // first value at or above it; a descent that declines hands the rest to
    // the walk - from that key on a btree, which is where the walk would
    // have been, and by `DescentDeclined`'s rule on a heap. No row is
    // offered twice either way.
    //
    // True when every value was offered or is absent. False with `cursor`
    // at the value it stopped on where `parked_on_row` says a held row, and
    // otherwise a descent declined and the walk answers (`DescentDeclined`).
    //
    // **CU-R1 holds by construction**: the row a descent finds goes through
    // `Qualify` like a walked one, the list its WHERE. The leaf whose value
    // made the descent is asked first (CU-Q9, `first_leaf_`).
    template <typename WriteAt>
    StatusOr<bool> WriteKeySet(const exec::KeySet& set, WalkCursor& cursor, WriteAt&& write_at) {
        const bool resumed = cursor.active;
        auto item = set.items.begin();
        if (resumed) {
            item = std::lower_bound(set.items.begin(), set.items.end(), cursor.tuple_key,
                                    [](const exec::KeySet::Item& i, std::uint64_t key) {
                                        return i.key < key;
                                    });
        }
        std::uint32_t descents = 0;
        for (; item != set.items.end(); ++item) {
            if (PauseBeforeKey(descents++, item->key, cursor)) return false;
            const exec::BoolLeafFirst first{set.conjunct, item->leaf};
            first_leaf_ = &first;
            StatusOr<PointWrite> wrote = write_at(item->key);
            first_leaf_ = nullptr;
            if (!wrote.ok()) return wrote.status();
            if (wrote.value() == PointWrite::kOffered || wrote.value() == PointWrite::kAbsent) {
                continue;
            }
            if (wrote.value() == PointWrite::kScan) {
                return DescentDeclined(item->key, resumed || item != set.items.begin(), cursor);
            }
            cursor.tuple_key = item->key;
            cursor.active = true;
            return false;
        }
        return true;
    }

    // **A unique key named whole** (DR-S3a; `exec::WriteIndexKeyOf`):
    // `write_at` once per tuple key the key's run names, ascending - the
    // order `WriteKeySet` offers a list in, and its contract: true when
    // every key was offered or is absent, false with `parked_on_row` and
    // `cursor` at the key a held row stopped it on, and the resume collects
    // the run again and starts at the first key at or above it. A run
    // collected again may name more rows than the first did: a row placed
    // since is invisible to the statement's view, minted before the park,
    // and `Qualify` passes it over; a row moved onto the key since is
    // judged as the walk judges a row changed under it.
    //
    // **DR-R4 and CU-R1 hold by construction**: the run is a superset on
    // the encoded key, a prefix for a string (IX6), and every row it names
    // goes through `Qualify` on the whole WHERE, full values and all.
    template <typename WriteAt>
    StatusOr<bool> WriteKeys(std::span<const std::uint64_t> keys, WalkCursor& cursor,
                             WriteAt&& write_at) {
        const bool resumed = cursor.active;
        auto key = keys.begin();
        if (resumed) key = std::lower_bound(keys.begin(), keys.end(), cursor.tuple_key);
        std::uint32_t descents = 0;
        for (; key != keys.end(); ++key) {
            if (PauseBeforeKey(descents++, *key, cursor)) return false;
            StatusOr<PointWrite> wrote = write_at(*key);
            if (!wrote.ok()) return wrote.status();
            if (wrote.value() == PointWrite::kOffered || wrote.value() == PointWrite::kAbsent) {
                continue;
            }
            if (wrote.value() == PointWrite::kScan) {
                return DescentDeclined(*key, resumed || key != keys.begin(), cursor);
            }
            cursor.tuple_key = *key;
            cursor.active = true;
            return false;
        }
        return true;
    }

    // **The key arms, in their order, in one copy** for UPDATE, DELETE and
    // the locking read (CU-S3, DR-S3a, DU): a list on the tuple key; a
    // unique key named whole; a heap's tuple key window, through its
    // Keystone index; an index the WHERE enters. nullopt where no arm
    // answered - none fits, or a collection was past its bound - and the
    // walk does, inside the statement's bound. Else what the loop answered:
    // true when every key was offered or is absent, false for the walk to
    // answer - `parked_on_row` says a held row, with `cursor` at its key.
    //
    // **A resume of a walk is the walk's** (`WalkCursor::walked`;
    // `[quiet-wrong]` otherwise on a heap, DR-S3a's review). A statement
    // reaches its walk where no arm fits, where a descent declined and
    // where a collection was past its bound; parked there with rows
    // written, it is resumed there. A heap's walk parks at a page and slot
    // and leaves `tuple_key` 0: resumed through a key loop it would offer
    // every key again from the lowest, and a row the walk had written would
    // be written twice. A btree's walk parks at a key, which a key loop
    // could take up - by reading whole the collection its first run was
    // refused for its size (DU-Q2).
    template <typename WriteAt>
    StatusOr<std::optional<bool>> WriteByKeys(WalkCursor& cursor, WriteAt&& write_at) {
        if (cursor.active && cursor.walked) return std::optional<bool>{false};
        // **A collected loop that paused is taken up where it stopped, from
        // the collection it paused with** (DT; `WalkCursor::collected`): no
        // arm is chosen again and no index is read again. A pause every
        // slice of a loop that collected again at each resume would read
        // its index once a slice. The collection is the one the loop was
        // writing from - the statement's first, made before it wrote a row,
        // or a held row's resume's - so it names every row the WHERE can pass
        // under the statement's view, which the pause keeps, and every key
        // below the cursor is done.
        if (cursor.active && cursor.collected != nullptr) {
            const std::shared_ptr<const WalkCursor::CollectedKeys> run =
                std::move(cursor.collected);
            if (d_.write_analysis_.has_value()) {
                d_.write_analysis_->arm = run->arm;
                d_.write_analysis_->declined = run->declined;
            }
            auto done = WriteKeys(run->keys, cursor, write_at);
            if (!done.ok()) return done.status();
            if (slice.paused) cursor.collected = run;
            return std::optional<bool>{done.value()};
        }
        using Kind = exec::AccessKind;
        if (Admits(Kind::kLookup)) {
            if (const std::optional<exec::KeySet> set = exec::WriteKeySetOf(predicates_);
                set.has_value()) {
                Note(Kind::kLookup,
                     [&] { return " key_set=" + std::to_string(set->items.size()); });
                auto done = WriteKeySet(*set, cursor, write_at);
                if (!done.ok()) return done.status();
                return std::optional<bool>{done.value()};
            }
        }
        // A resume collects again, and the statement's use of an index is
        // counted once, at its first collection (DR-Q23).
        const bool first = !cursor.active;
        if (const std::optional<exec::WriteIndexKey> by_key =
                Admits(Kind::kIndexProbe) ? exec::WriteIndexKeyOf(ta_, predicates_)
                                          : std::nullopt;
            by_key.has_value() && AdmitsIndex(*by_key->index)) {
            auto done = WriteCollected(Kind::kIndexProbe, *by_key->index,
                                       d_.UniqueKeyRun(*by_key, first), cursor, write_at);
            if (!done.ok() || done.value().has_value()) return done;
        }
        // An empty window names no row: no arm, and the walk visits nothing.
        if (bound_.has_value() && bound_->lo >= bound_->hi) return std::optional<bool>{};
        const WalkBound* const bound = bound_.has_value() ? &*bound_ : nullptr;
        // **A heap's bound is a range of its Keystone index** (DU-S1): a
        // heap's pages are in no key order, so its walk cannot be bounded
        // (`VisitRelation`), and the rows of a tuple key window are found
        // as its Keystone index names them, under the window the statement
        // declared. An index's arm, as a read's range of a heap's Keystone
        // is (`IndexRange`), so a pin on the index class is what admits it
        // and `indexes = off` takes it away.
        const auto by_keystone = [&]() -> StatusOr<std::optional<bool>> {
            const catalog::TableAccess::IndexRef* const keystone =
                bound != nullptr && d_.indexes_enabled_ ? exec::KeystoneIndexOf(ta_) : nullptr;
            if (keystone == nullptr || !AdmitsIndex(*keystone)) return std::optional<bool>{};
            return WriteCollected(Kind::kIndexRange, *keystone,
                                  d_.KeystoneWindowKeys(ta_, *keystone, *bound, first), cursor,
                                  write_at);
        };
        // **The read ladder's rank** (DU-S2; `exec::WriteRangeOutranksIndex`):
        // a btree's two-sided tuple key range and an embedded key's window
        // are taken before an index - and a btree's window is its walk's
        // (`Visit`).
        if (Admits(Kind::kRange) &&
            (embedded_window_ || exec::WriteRangeOutranksIndex(ta_, predicates_))) {
            return std::optional<bool>{};
        }
        // **An index the WHERE enters** (DU-S2, DU-S3; `exec::WriteIndexArmOf`):
        // the tuple keys its entries name are collected before a row is
        // written - so a statement that moves the indexed column never
        // meets an entry it appended - and each is written by the point
        // arm, ascending, the whole WHERE asked of the row found (DU-R1).
        // `indexes = off` takes the arm away, as it takes a read's
        // (`index.md` section 12.3).
        if (d_.indexes_enabled_ && Admits(Kind::kIndexProbe)) {
            if (const std::optional<exec::WriteIndexArm> arm = exec::WriteIndexArmOf(
                    ta_, predicates_, pin_ != nullptr ? std::string_view(pin_->name) : "");
                arm.has_value()) {
                auto done = WriteCollected(arm->probe.ranged ? Kind::kIndexRange
                                                              : Kind::kIndexProbe,
                                           *arm->index, d_.IndexArmKeys(*arm, bound, first),
                                           cursor, write_at,
                                           arm->set.has_value() ? arm->set->items.size() : 0);
                if (!done.ok() || done.value().has_value()) return done;
            }
        }
        return by_keystone();
    }

    // One collection through the point arm (`WriteKeys`' contract, a
    // resume's included); nullopt where the collection declined, for the
    // next arm or the walk - past DU-Q2's bound, the one reason a collection
    // has. `kind` and `ix` are what `ANALYZE` names it by.
    template <typename WriteAt>
    StatusOr<std::optional<bool>> WriteCollected(
        exec::AccessKind kind, const catalog::TableAccess::IndexRef& ix,
        StatusOr<std::optional<std::vector<std::uint64_t>>> keys, WalkCursor& cursor,
        WriteAt&& write_at, std::size_t key_set = 0) {
        if (!keys.ok()) return keys.status();
        if (!keys.value().has_value()) {
            if (d_.write_analysis_.has_value()) {
                d_.write_analysis_->declined += " past_cap=" + ix.name;
            }
            return std::optional<bool>{};
        }
        Note(kind, [&] {
            return " index=" + ix.name +
                   (key_set != 0 ? " key_set=" + std::to_string(key_set) : std::string()) +
                   " keys=" + std::to_string(keys.value()->size());
        });
        auto done = WriteKeys(*keys.value(), cursor, write_at);
        if (!done.ok()) return done.status();
        // DT: a loop stopped at a slice boundary hands its collection to
        // the resume (`WriteByKeys`). A held row's park hands none, and its
        // resume collects again (DU-S2).
        if (slice.paused) {
            WalkCursor::CollectedKeys run;
            run.keys = std::move(*keys.value());
            if (d_.write_analysis_.has_value()) {
                run.arm = d_.write_analysis_->arm;
                run.declined = d_.write_analysis_->declined;
            }
            cursor.collected =
                std::make_shared<const WalkCursor::CollectedKeys>(std::move(run));
        }
        return std::optional<bool>{done.value()};
    }

    // **The single key a write descends to** (`exec::WriteKeyOf`), where the
    // statement's pin admits the tuple key's arms.
    std::optional<std::uint64_t> PointKey() {
        if (!Admits(exec::AccessKind::kLookup)) return std::nullopt;
        std::optional<std::uint64_t> key = exec::WriteKeyOf(ta_, predicates_);
        if (key.has_value()) Note(exec::AccessKind::kLookup, [] { return std::string(); });
        return key;
    }

    // **The tuple keys the walk visits** (DU-S1; `WalkBound`), read off the
    // statement once: `folded` is its WHERE's tuple key window
    // (`FoldTupleKeyWindow`), met with the ids an embedded primary key's
    // conjuncts name. **A WHERE holding a subquery is not bounded** (DU-Q5
    // (a)): its collection pass and its write walk stay whole until
    // `docs/pending/keyed-write-beside-a-subquery.md` is ruled on.
    //
    // **`pin`, where an administrator's plan gave the statement one, is
    // settled here** (DU-S3, DU-Q4 (a); `exec::ArmPin`): it restricts the
    // arms below to the classes it admits, by their own rules, and never
    // forces one. A pin naming a class no arm of this statement is of -
    // `INDEX` where the WHERE enters none, `CABIN`, a join's `BUILD` - is
    // **declined for the statement**, which then runs unpinned
    // (`pin_declined()`), as a read's is (CX-R2). The classes are the read
    // ladder's: the tuple key (a key, a list, a btree's bounded walk), an
    // index (a unique key, an index the WHERE enters, a heap's Keystone
    // range) and the walk, whole, which `SCAN` holds a write to.
    void BoundBy(const TupleKeyWindow& folded, const exec::ArmPin* pin = nullptr) {
        if (!predicates_.sub_chains.empty()) {
            pin_declined_ = pin != nullptr;
            return;
        }
        WalkBound bound;
        bool bounded = folded.bounded;
        if (folded.bounded) {
            bound.lo = folded.lo;
            bound.hi = folded.hi;  // at most `kIdSpaceEnd`, where the fold starts
        }
        const std::optional<exec::EmbeddedKeyWindow> embedded =
            exec::WriteEmbeddedWindowOf(ta_, predicates_);
        if (embedded.has_value()) {
            bound.lo = std::max(bound.lo, embedded->lo);
            bound.hi = std::min(bound.hi, embedded->hi + 1);  // inclusive; an id is 48 bits
            bounded = true;
        }
        if (bounded) bound_ = bound;
        embedded_window_ = embedded.has_value();
        if (pin != nullptr) {
            pin_ = pin;
            if (!PinIsMet()) {
                pin_ = nullptr;
                pin_declined_ = true;
            }
        }
    }
    bool pin_declined() const noexcept { return pin_declined_; }

    // The statement's walk: `VisitRelation` under the bound. An empty bound
    // names no row, and no page is fetched for it.
    //
    // **A heap's walk takes no resume from a key loop** (`[quiet-wrong]`
    // otherwise): a key loop parks at a key and no page, and a heap's walk
    // resumes at a page, so it would start at none and the statement would
    // answer a count short of its rows. `DescentDeclined` refuses that for
    // a descent; this refuses it for an arm that answered the first run and
    // is gone at the resume - `indexes` switched off, a plan altered -
    // which the statement, run again, answers by its walk from the head.
    Status Visit(storage::PageAccess page_access,
                 const std::function<StatusOr<storage::VisitControl>(PageId, heap::PageView&,
                                                                     std::uint16_t)>& fn,
                 WalkCursor* cursor) {
        if (bound_.has_value() && bound_->lo >= bound_->hi) {
            Note(exec::AccessKind::kRange, [] { return std::string(" range=empty"); });
            return Status::OK();
        }
        if (ta_.heap() && cursor != nullptr && cursor->active && !cursor->walked) {
            return Status::TxnConflict(
                "the key arm this write parked in no longer answers it, and a heap's walk "
                "cannot take up its rows by key; retry the statement");
        }
        // A btree's bound is the tuple key class's arm (`Range`); a heap's
        // walk has none to take.
        const WalkBound* const bound =
            bound_.has_value() && !ta_.heap() && Admits(exec::AccessKind::kRange) ? &*bound_
                                                                                 : nullptr;
        Note(bound != nullptr ? exec::AccessKind::kRange : exec::AccessKind::kScan, [&] {
            return bound != nullptr ? " range=[" + std::to_string(bound->lo) + ", " +
                                          std::to_string(bound->hi - 1) + "]"
                                    : std::string();
        });
        // DT: the write's slice, and its look before a leaf is taken for
        // writing. A locking read's walk has neither (DT-Q7 (a)): its slice
        // is empty and it fetches for read.
        return d_.VisitRelation(
            ta_, page_access, fn, cursor, bound, SliceOrNull(),
            page_access == storage::PageAccess::kWrite ? &wants_row : nullptr);
    }

    // **A key loop's descent declined at `key`** - a damaged descent or an
    // unreadable page, never the key's absence (`LocateByTupleKey`) - and
    // the walk answers from there. False, for the caller to walk; or the
    // statement's refusal.
    //
    // **A btree's walk resumes by key**, so `cursor` is set at `key` and the
    // walk skips every key below it: the rows this loop finished.
    //
    // **A heap's walk resumes by place** (`WalkCursor`), which a key loop
    // has none of: a cursor holding a key and no page would start the walk
    // at no page and write none of the rows left, the statement answering a
    // count short of its rows. So with nothing offered yet (`offered`
    // false) `cursor` stays inactive and the walk from the head is the same
    // statement; after a row was offered the statement is refused
    // `TxnConflict` and run again.
    StatusOr<bool> DescentDeclined(std::uint64_t key, bool offered, WalkCursor& cursor) const {
        if (!ta_.heap()) {
            cursor.tuple_key = key;
            cursor.active = true;
            return false;
        }
        if (!offered) return false;
        return Status::TxnConflict("the descent to tuple key " + std::to_string(key) +
                                   " declined after rows of the statement were offered; retry "
                                   "the statement");
    }

    // **A key loop gives its core back too** (DT §2.3): between two
    // descents it holds nothing, and its place is the next key - a loop
    // resumes at the first key at or above its cursor's, so every key below
    // is done and none is offered twice (DT-R3). One descent counts as one
    // leaf of `slice`. True when the loop is to stop here, `cursor` at `key`
    // and `slice.paused` set; a descent whose page would wait is read where
    // it stands (§2.5).
    bool PauseBeforeKey(std::uint32_t descents_done, std::uint64_t key, WalkCursor& cursor) {
        if (slice.leaves == 0 || descents_done < slice.leaves) return false;
        cursor.tuple_key = key;
        cursor.active = true;
        slice.paused = true;
        return true;
    }

    // **What the walk asks of a leaf before it takes it for writing**
    // (`CommandDispatcher::LookAtLeaf`): whether stage 1 passes the row at
    // `slot`, by the function the write itself judges it with. A row the
    // look passes is judged again under the exclusive hold, so the look
    // decides only which leaves are written through, never which rows.
    const LeafProbe wants_row = [this](heap::PageView& page,
                                       std::uint16_t slot) -> StatusOr<bool> {
        auto qualified = Qualify(page, slot);
        if (!qualified.ok()) return qualified.status();
        return qualified.value().has_value();
    };

    // `slice` handed to the walk, or null where this statement takes no
    // pause (`CommandDispatcher::WriteSliceFor`).
    WalkSlice* SliceOrNull() noexcept {
        return slice.leaves != 0 ? &slice : nullptr;
    }

    // **The walk stopped on a held row, so its count is not an answer**
    // (AO-S3b): it counts rows written *so far*, and returning it would be
    // a silent partial write.
    //
    // **Only a statement that has written rows resumes.** One that has not
    // is answered with its conflict and re-run whole by `DispatchAsync`
    // (AO-S3) under a fresh snapshot, which sees a holder that committed
    // meanwhile; a resume keeps the original view, under which that holder
    // stays invisible.
    DispatchOutcome ParkedOutcome(WalkCursor cursor, std::uint32_t rows_done) const {
        if (scope_.txn == nullptr || scope_.txn->trail().size() == d_.statement_trail_mark_) {
            return Refused(blocked_verdict);
        }
        DispatchOutcome parked;
        parked.parked_mid_walk = true;
        cursor.rows_done = rows_done;
        parked.walk_cursor = std::move(cursor);
        return parked;
    }

    // **What a stopped loop or walk answers**, in one place for every site
    // that runs one: the park of a held row (AO-S3b), or the pause of a
    // slice boundary (DT) - never both, a held row stopping the walk inside
    // a leaf and a pause between two. Nothing where neither stopped it.
    std::optional<DispatchOutcome> StopOutcome(const WalkCursor& cursor,
                                               std::uint32_t rows_done) const {
        if (parked_on_row) return ParkedOutcome(cursor, rows_done);
        if (slice.paused) return d_.PausedWalk(scope_, ta_.oid, cursor, rows_done);
        return std::nullopt;
    }

    // The row in hand: its bytes, copied out of the page, and its columns
    // as far as the stage reached. Statement-lived scratch - refilled per
    // scanned row, allocating only on the first.
    exec::ChainFrame frame;
    std::vector<std::byte> payload_copy;
    std::vector<exec::PendingSpill> frame_spills;
    // The collected targets (`WalkCursor::targets`): when set, a row is
    // written if its key is in them.
    std::shared_ptr<const std::unordered_set<std::uint64_t>> targets;
    // AO-S3b: set when the row callback meets a row held by a writer that
    // has not decided and the wait is one this statement may make. The
    // callback cannot park - it runs under a page span, which AO-R2 forbids
    // parking under - so it records the fact and stops the walk, and the
    // park happens in `DispatchAsync` with no span held. `blocked_verdict`
    // is the conflict it stopped on, kept because a statement that turns
    // out to have written nothing is answered with it after all.
    bool parked_on_row = false;
    Status blocked_verdict;
    // DT: where this statement's walk and its key loops give the core back,
    // and whether one did (`WalkSlice`). The statement's, set once after
    // construction; an arm's and a locking read's stay empty.
    WalkSlice slice;

private:
    // A row is decoded only as far as the WHERE needs before it is tested.
    // The mask is the compiler's; it is kAllColumns whenever a sub-chain or
    // a >64-column relation makes a partial decode unsound
    // (step_compiler.cpp's CompileWhere).
    Status DecodeWhereColumns() {
        return exec::DecodeAndResolve(d_.page_store_, ta_.schema, ta_.layout, payload_copy,
                                      frame.SlotsFor(0), predicates_.filter_columns,
                                      frame_spills);
    }

    StatusOr<bool> MatchesWhere() {
        return exec::EvaluateConjuncts(d_.catalog_, d_.page_store_, schemas_, predicates_, frame,
                                       /*stats=*/nullptr, d_.budget_, &snapshot_, first_leaf_);
    }

    // **Whether the snapshot's version decides a row whose head failed the
    // WHERE** (F4, the operator's ruling `$!a` of 2026-11-15).
    //
    // - **An undecided head's writer**: yes, at either level. Its rollback
    //   would restore the version the snapshot sees, so the row is one the
    //   statement may want.
    // - **A head committed after the view, under `REPEATABLE READ`**: yes.
    //   The statement's state says the row matches, and a newer committed
    //   version means first-updater-wins refuses it - PostgreSQL's
    //   serialization failure.
    // - **The same under `READ COMMITTED`**: no. The head is the newest
    //   committed state and fails the WHERE, which is what PostgreSQL's
    //   re-check of the newest version answers: the row is skipped.
    // - **The statement's own transaction**: no. Its write is what the
    //   statement already did, and an autocommit view owned by nobody does
    //   not see it as its own; the conflict check would admit the write.
    //
    // A writer `IsInFlight` reads as decided is committed: a rollback retires
    // its id only after the trail is undone, so its version is not the head.
    bool SnapshotVersionDecides(std::uint64_t head_writer) const {
        if (scope_.txn == nullptr || head_writer == scope_.txn->id()) return false;
        if (scope_.txn->isolation() == txn::IsolationLevel::kRepeatableRead) return true;
        return d_.txn_->IsInFlight(head_writer);
    }

    CommandDispatcher& d_;
    const WriteScope& scope_;
    const catalog::TableAccess& ta_;
    const txn::Snapshot& snapshot_;
    const exec::Step& predicates_;
    const std::vector<const catalog::Schema*> schemas_;
    bool conjuncts_checked_ = false;
    // The leaf of the WHERE's list whose value the descent in hand was made
    // for (`WriteKeySet`); null on a walk and on a single-key write.
    const exec::BoolLeafFirst* first_leaf_ = nullptr;
    // Whether the statement's pin, if it has one, lets it take an arm of
    // `kind` - by the class a read's step of that kind is
    // (`exec::ArmClassOf`), so a pin means to a write what it means to a
    // read - and an index arm over `ix`.
    bool Admits(exec::AccessKind kind) const noexcept {
        return pin_ == nullptr || pin_->Admits(exec::ArmClassOf(kind));
    }
    bool AdmitsIndex(const catalog::TableAccess::IndexRef& ix) const {
        return Admits(exec::AccessKind::kIndexProbe) &&
               (pin_ == nullptr || pin_->name.empty() || exec::SameName(ix.name, pin_->name));
    }

    // Whether an arm of the class a positive pin names fits this statement:
    // each arm's own rule, asked before a row is read. A pin that forbids a
    // class is always met - the walk is what is left - and `BUILD` names a
    // join's method, which a write has none of. **A second reading of the
    // arms `PointKey`, `WriteByKeys` and `Visit` take**: an arm added there
    // is added here, or a pin naming its class is declined for a statement
    // that could meet it.
    bool PinIsMet() const {
        using Arm = exec::ArmPin::Arm;
        if (pin_->build != exec::ArmPin::Build::kLadder) return false;
        if (pin_->arm == Arm::kLadder || pin_->forbid) return true;
        // An empty window is its class's arm too: it reads nothing.
        const bool window = bound_.has_value();
        switch (pin_->arm) {
            case Arm::kTupleKey:
                return exec::WriteKeyOf(ta_, predicates_).has_value() ||
                       exec::WriteKeySetOf(predicates_).has_value() || (window && !ta_.heap());
            case Arm::kIndex: {
                if (const auto by_key = exec::WriteIndexKeyOf(ta_, predicates_);
                    by_key.has_value() && AdmitsIndex(*by_key->index)) {
                    return true;
                }
                if (!d_.indexes_enabled_) return false;
                if (exec::WriteIndexArmOf(ta_, predicates_, pin_->name).has_value()) return true;
                const catalog::TableAccess::IndexRef* const keystone =
                    window ? exec::KeystoneIndexOf(ta_) : nullptr;
                return keystone != nullptr && AdmitsIndex(*keystone);
            }
            case Arm::kScan: return true;
            case Arm::kCabin:
            case Arm::kLadder: return false;
        }
        return false;
    }

    // The arm in hand, for `ANALYZE` of a write (`CommandDispatcher::
    // WriteAnalysis`), under the name `ANALYZE` prints a read's step of that
    // kind by: the last one named is the one that answered. `detail` is
    // built only where an `ANALYZE` asked.
    template <typename Detail>
    void Note(exec::AccessKind kind, Detail&& detail) {
        if (!d_.write_analysis_.has_value()) return;
        d_.write_analysis_->arm = std::string(exec::AccessKindName(kind)) + " " +
                                  d_.RelationNameOf(ta_.oid) + detail() +
                                  (pin_ != nullptr ? " arm=plan" : "");
    }

    // The tuple keys the walk visits (`BoundBy`); empty for the whole
    // relation.
    std::optional<WalkBound> bound_;
    // An embedded primary key's conjuncts gave the bound: its window ranks
    // above an index, as a read's does.
    bool embedded_window_ = false;
    // The statement's plan's pin, once settled met (`BoundBy`); null for
    // none, and for one declined.
    const exec::ArmPin* pin_ = nullptr;
    bool pin_declined_ = false;
};

DispatchOutcome CommandDispatcher::UpdateParsed(parser::UpdateStmt& stmt, WriteScope& scope,
                                                const txn::Snapshot& snapshot,
                                                WalkCursor resume_from,
                                                const exec::StatementContext& context,
                                                std::vector<exec::SubqueryResult>& subqueries,
                                                std::optional<std::uint64_t> arm_target,
                                                std::string_view statement) {
    if (auto refused = AnalyzeWithReturning(stmt.returning)) return Refused(*refused);
    // Resolved under the writing session's view (DT3c): a write to a
    // relation another transaction created and has not committed must not
    // find it.
    auto oid = ResolveNames(scope.session, [&](const txn::ReadView* v) {
        // The statement's namespace, carried across a park with its NOW().
        return catalog_.ResolveRelation(stmt.schema, stmt.table_name, context.default_namespace,
                                        stmt.table_byte_offset, v);
    });
    if (!oid.ok()) {
        return Refused(oid.status());
    }

    ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, &statement_binding_, oid.value(),
                      stmt.schema.empty() ? context.default_namespace : 0);  // AT-R1

    auto access = catalog_.InitTableAccess(oid.value());
    if (!access.ok()) {
        return Refused(access.status());
    }
    if (auto refused = ReturningWithoutTransaction(stmt.returning, scope.txn)) {
        return Refused(*refused);
    }
    // Borrowed from the catalog's cache, not owned: valid for this
    // statement, including across AllocateRowId() (catalog.hpp).
    const catalog::TableAccess& ta = *access.value();

    // The range-owner destination and the multi-owner refusal retired
    // (AT-S9); their history is at cf889b63. This write walks the whole
    // relation here, on the core its session is on.
    if (Status admitted = CheckWriteAdmission(ta); !admitted.ok()) {
        return Refused(admitted);
    }

    // Resolve the SET list before touching storage, so a bad target fails
    // clean with no partial update. All three refusals - an unknown column,
    // a column named twice (BJ-R2), and the tuple key (K2, `Unsupported`) -
    // live in the compiler beside
    // CompileWhere rather than here: the two halves of an UPDATE's compile
    // belong at one layer, and a check the dispatcher owns is one a second
    // write path can be written without.
    // BJ-S4: the typed expressions come back with it, and a column-reading
    // expression into a foreign-key column is refused here (BJ-Q10).
    std::vector<exec::CompiledAssignment> compiled;
    // Built only for a statement with an expression in it: a capture this wide
    // is a heap allocation, and most UPDATEs are literals.
    std::size_t subqueries_asked = 0;
    exec::SubqueryResolver resolve_subquery;
    if (std::any_of(stmt.assignments.begin(), stmt.assignments.end(),
                    [](const parser::Assignment& a) { return a.expr != nullptr; })) {
        resolve_subquery = [&](const parser::Expr& node) -> StatusOr<exec::SubqueryResult> {
            const std::size_t index = subqueries_asked++;
            if (index < subqueries.size()) return subqueries[index];  // a resume: the first run's
            auto answer = RunScalarSubquery(node, stmt, scope, snapshot, context);
            if (answer.ok()) subqueries.push_back(answer.value());
            return answer;
        };
    }
    if (Status s = exec::CompileAssignments(ta, stmt.assignments, &compiled, &resolve_subquery);
        !s.ok()) {
        return Refused(s);
    }
    // One value per assignment for the row in hand. A bare literal's slot is
    // filled once, here; an expression's is overwritten for every row. Owned
    // by the statement so no row allocates for it after the first.
    // `assigned` names the cells a row's new image re-encodes, one per
    // assignment, pointing into `values`; every other cell is carried from
    // the row's own bytes (`exec::EncodeAssigned`, BN-R3,
    // `workorder-bn-opt-read-update-path.md`).
    std::vector<parser::AstValue> values(compiled.size());
    std::vector<exec::AssignedCell> assigned(compiled.size());
    for (std::size_t i = 0; i < compiled.size(); ++i) {
        if (compiled[i].expr == nullptr) values[i] = stmt.assignments[i].val;
        assigned[i] = {compiled[i].column_no, &values[i]};
    }

    // The WHERE clause compiles to the same resolved predicates a chain
    // step carries, and is evaluated by the same evaluator (V16). UPDATE
    // reads one relation, so the frame has one step. A subquery's relations
    // resolve under the session's view, as the written relation's did.
    auto predicates = ResolveNames(scope.session, [&](const txn::ReadView* v) {
        return exec::CompileWhere(catalog_, ta, stmt.table_name, stmt.where, v, &borrow,
                                  &context);
    });
    if (!predicates.ok()) {
        return Refused(predicates.status());
    }
    // An `ON CONFLICT DO UPDATE` arm compiles this once a conflicting row,
    // inside an INSERT that compiles nothing of its own.
    if (!arm_target.has_value()) NoteStatementCompiled();
    // The walk's first stage, its claim and its park are DELETE's too
    // (`WriteWalk`). `payload_copy` is the row in hand: its bytes, copied
    // out of the page.
    WriteWalk walk(*this, scope, ta, snapshot, predicates.value(), resume_from.targets);
    // DT: an arm writes one row by its key and has nothing to pause in.
    if (!arm_target.has_value()) walk.slice = WriteSliceFor(scope);
    const std::vector<std::byte>& payload_copy = walk.payload_copy;
    // Per-row scratch, owned by the statement rather than by the row loop:
    // cleared and refilled per scanned row, so after the first row it does
    // not allocate.
    std::vector<exec::PendingSpill> spills;

    // Stage 2's decode target and what it decodes (BN-R2): every column
    // where a Cabin or an index reads the row (an assertion is asked per
    // row, below), otherwise the columns the SET expressions read.
    // `row_poisoned` says the slots outside the mask hold `kUndecoded`.
    std::vector<parser::AstValue> row(ta.schema.columns.size());
    bool row_poisoned = false;
    // The negation of `NoteCabinWrite`'s and `MaintainIndexes`' early
    // returns: loosen either and that hook is handed `kUndecoded`.
    // `CabinsWitness` is asked once per statement, so a relation with no
    // Cabin pays no per-row call (AQ's close: the call alone cost an
    // every-row UPDATE 20-30 ns a row).
    const bool witnessed = CabinsWitness(ta);
    const bool hooked = witnessed || !ta.indexes.empty();
    std::uint64_t set_read_mask = 0;
    for (const exec::CompiledAssignment& c : compiled) {
        if (c.expr != nullptr) set_read_mask |= exec::SetExpressionColumns(*c.expr);
    }

    // ---- Which Transitions this SET list touches (BV-R3) ----------------
    //
    // Resolved once, for the foreign key's reason below. A governed column
    // is decoded on every row, since its old value is half the check: in
    // the read mask, or - past the mask's 64 bits - by decoding whole.
    std::vector<std::pair<const catalog::TransitionRef*, std::size_t>> transition_assignments;
    bool transition_needs_whole_row = false;
    for (std::size_t i = 0; i < compiled.size(); ++i) {
        const catalog::TransitionRef* t = ta.TransitionOn(compiled[i].column_no);
        if (t == nullptr) continue;
        transition_assignments.emplace_back(t, i);
        if (t->column_no < 64) {
            set_read_mask |= std::uint64_t{1} << t->column_no;
        } else {
            transition_needs_whole_row = true;
        }
    }

    // ---- Which foreign keys this SET list touches (§2) -------------------
    //
    // Resolved once, here: an UPDATE that changes no fk column must cost
    // nothing, and asking per row would mean a name comparison per row per
    // foreign key to answer a question about the *statement*.
    // Each pairs a foreign key with the index of the assignment that sets its
    // column. BJ-S4: that assignment is a bare literal or an expression, and
    // `CompileAssignments` already refused one that reads a column.
    std::vector<std::pair<const catalog::ForeignKeyRef*, std::size_t>> fk_assignments;
    for (const catalog::ForeignKeyRef& fk : ta.fkeys_out) {
        if (fk.column_no >= ta.schema.columns.size()) continue;
        for (std::size_t i = 0; i < compiled.size(); ++i) {
            if (compiled[i].column_no != fk.column_no) continue;
            fk_assignments.emplace_back(&fk, i);
            break;
        }
    }

    // No view is minted here since AY-S5: each check mints its own after
    // it holds the parent row (`ResolveForeignKeyParents`).
    exec::FkParentVerdicts fk_held;
    if (!fk_assignments.empty()) {
        // ---- The extraction pass (foreign-keys.md §2a, AH-R1) -----------
        //
        // A foreign-key SET value is constant, so the parent set is a
        // property of the *statement*, resolved once before any row work.
        //
        // **Resolving is not failing**: an UPDATE matching zero rows answers
        // `UPDATED 0` even when its SET names a missing parent, so the
        // verdict is *held* here and *applied* per matched row.
        for (const auto& [fk, index] : fk_assignments) {
            // A constant expression is folded at compile (BJ-Q10); one whose
            // fold failed has nothing to resolve, and the row that meets the
            // failure raises it before any foreign-key check.
            if (!compiled[index].constant.has_value()) continue;
            std::vector<parser::AstValue> one(ta.schema.columns.size() > 0
                                                  ? ta.schema.columns.size() - 1
                                                  : 0);
            if (fk->column_no == 0 || fk->column_no > one.size()) continue;
            one[fk->column_no - 1] = *compiled[index].constant;
            if (Status s = ResolveForeignKeyParents(ta, one, fk_held, scope); !s.ok()) {
                return Refused(s);
            }
        }
        // Resolved before a single row qualifies - which is also why an
        // UPDATE matching nothing still waits here on a busy parent where it
        // would not report a violation: the resolution is what the
        // statement needs to run at all, not a verdict about a row.
    }

    std::uint32_t updated = resume_from.rows_done;  // AO-S3b: the statement's count, not this run's
    std::uint32_t pages_touched = 0;
    PageId last_page = kInvalidPageId;

    // **The unit this write declares** (AO-0 item 14), read off the
    // predicate and taken once; a coarse declaration keeps a bulk write
    // inside `max_locks_per_txn` (`DeclaredWriteBorrow` says why it is not
    // escalation).
    //
    // **A refused declaration is waited for, not demoted** (AO-S6c-c): a
    // demoted statement would write rows and then park, which the
    // re-runnability rule turns into a refusal; the coarse wait parks
    // having written nothing.
    //
    // An arm's empty WHERE would declare the whole id space, held to the
    // decide; its one row is under the caller's row unit (CG; `X` on the
    // tuple-key arm, `U` on the unique arbiter's since CP-S2b), so it declares
    // nothing.
    const std::optional<txn::LockKey> declared =
        arm_target.has_value() ? std::nullopt : DeclaredWriteBorrow(ta, stmt.where);
    // What the walk visits, off the same conjuncts (DU-S1): the window
    // above bounds the leaves read whether or not it was wide enough to
    // declare. An arm's row is never walked for. The statement's plan, where
    // an administrator gave its shape one, pins the arm it finds its rows
    // by (DU-S3); the window declared above is the statement's whatever arm
    // that is.
    const WritePlan plan =
        arm_target.has_value() ? WritePlan{} : WritePlanFor(ta.oid, statement, scope.session);
    if (!arm_target.has_value()) {
        walk.BoundBy(FoldTupleKeyWindow(ta, stmt.where), plan.pin());
        NoteWritePlan(plan, walk.pin_declined());
    }
    if (declared.has_value()) {
        // `kFutile`: a declared unit is refused by whoever conflicts with
        // it, and the table reports who and not what they hold - so a
        // holder that already wrote a row this walk will reach cannot be
        // told from a fence that wrote nothing, and a repeatable-read
        // statement keeps the exclusion rather than guessing. The row-level
        // arm below is where the two *are* distinguishable, because there
        // the header names the row's own writer.
        //
        // In `U` (CP-S2b): the window is a fence over every writer of a row
        // in it and admits a foreign key's share on any of them.
        if (std::optional<Status> held = BorrowOrWait(scope, *declared, RepeatableReadWait::kFutile,
                                                      txn::LockMode::kUpdate)) {
            return Refused(*held);
        }
    }

    // **A row that moves a unique key is checked with the span released**
    // (BX-R4). `apply` encodes its keys under the walk's span and stops
    // there with nothing of the row written (`unique_pending`); `clear_unique`
    // takes the key units and checks with no page held - the check descends
    // the clustered tree, and two user relation pages are unordered
    // (`page.md` §6) - and the walk resumes at the row, which finds its keys
    // cleared (`unique_cleared`) and writes, the units held in between.
    std::optional<std::pair<std::uint64_t, UniqueKeysOfRow>> unique_pending;
    std::optional<std::pair<std::uint64_t, UniqueKeysOfRow>> unique_cleared;
    UniqueKeyHolds unique_holds(locks_, scope.txn);
    const auto same_keys = [&ta](const UniqueKeysOfRow& a, const UniqueKeysOfRow& b) {
        return std::ranges::equal(a, b, [&ta](const auto& x, const auto& y) {
            // By value, not by encoding: a string key encodes a prefix (IX6).
            return x.first == y.first && exec::SameUniqueKey(ta, *x.first, x.second, y.second);
        });
    };

    // Applies the SET list to one slot if it matches the WHERE. Shared by
    // the probe path and the scan, for the same reason SELECT shares its
    // formatter: two copies of "how a row is updated" is two chances for
    // the probed path and the scanned path to do different things to the
    // same tuple.
    auto apply = [&](PageId page_id, heap::PageView& page, std::uint16_t slot) -> Status {
        auto qualified = walk.Qualify(page, slot);
        if (!qualified.ok()) return qualified.status();
        if (!qualified.value().has_value()) return Status::OK();
        const std::uint64_t id = qualified.value()->id;
        const std::uint64_t trx_id = qualified.value()->trx_id;
        const std::uint64_t undo_ptr = qualified.value()->undo_ptr;

        // `U`, the version claim (CP-S2b): a foreign key's share on this
        // row admits it, another writer's `U` or `X` refuses it. A held row
        // answers OK with nothing written, and the walk stops on it.
        auto claimed = walk.Claim(*qualified.value(), declared.has_value(),
                                  txn::LockMode::kUpdate);
        if (!claimed.ok()) return claimed.status();
        if (!claimed.value()) return Status::OK();

        // ---- Stage 2: what the SET list and the hooks read (BN-R2) -------
        //
        // Into `row`, the statement's, because the SET expressions and the
        // write hooks read it (the new image is encoded from `payload_copy`,
        // BN-R3). Decoded from `payload_copy`, whose bytes outlive every page
        // fetch stage 1 may have made.
        //
        // **Whole only where a hook reads it.** A Cabin, an index and an
        // assertion each take the row full-width, so a relation with any of
        // them decodes every column; one with none decodes only the columns
        // the SET expressions read (`set_read_mask`), and every other slot
        // holds `kUndecoded`, which the evaluator refuses `Corruption` rather
        // than read as a value.
        //
        // **The registry is asked here, after the conflict check, and only
        // here** - the answer is the assertion site's too (AT-S5d: an
        // assertion adopted on another core between two asks would send
        // the check an empty `previous`). After, because the check is where
        // the row's writer takes the relation's `IX`, and a build adopts its
        // assertion under `X`: asked before the grant, a build that adopts in
        // between would leave this row written unchecked.
        const bool asserted = enforcer_->AnyOn(ta.oid);
        const bool whole_row = hooked || asserted || transition_needs_whole_row;
        if (whole_row) {
            row_poisoned = false;
        } else if (!row_poisoned) {
            for (std::size_t c = 0; c < row.size(); ++c) {
                if (c >= 64 || (set_read_mask & (std::uint64_t{1} << c)) == 0) {
                    row[c] = exec::kUndecoded;
                }
            }
            row_poisoned = true;
        }
        if (Status s = exec::DecodeAndResolve(page_store_, ta.schema, ta.layout, payload_copy, row,
                                              whole_row ? exec::kAllColumnsMask : set_read_mask,
                                              spills);
            !s.ok()) {
            return s;
        }

        // ---- BJ-S4: every expression is evaluated here, against the row as
        // the walk read it (BJ-R2) ------------------------------------------
        //
        // After the row qualified and its conflict was decided, before
        // anything of it is written and before the no-refuse window opens (an
        // evaluation can fail, BJ-R10). The values are collected first and
        // written second, so a later assignment never reads an earlier one's
        // result. A failure names the expression's first byte and the row's
        // tuple key and fails the statement like every mid-statement write failure
        // (the AS9 resolution). A value that evaluates but does not fit its
        // target - a NULL into a NOT NULL column, a `char(N)` too long - is
        // the encode's verdict, further down.
        for (std::size_t i = 0; i < compiled.size(); ++i) {
            if (compiled[i].expr == nullptr) continue;
            const std::uint32_t expression_byte = stmt.assignments[i].expr->byte_offset;
            auto value = exec::EvaluateSetExpression(*compiled[i].expr, row, context);
            if (!value.ok()) {
                return value.status().WithMessage(
                    value.status().message() + " in the expression at byte " +
                    std::to_string(expression_byte) + ", row id " + std::to_string(id));
            }
            values[i] = std::move(value.value());
            // A computed value carries no position of its own; the encode's
            // refusals name this one.
            values[i].byte_offset = expression_byte;
        }

        // ---- The forward check, for an fk column this SET touches (§2) --
        //
        // Per matched row, after the row has qualified and the conflict
        // check has passed. No descent here (§2a, AH-T1): the parent was
        // resolved once above, and this applies the held verdict.
        for (const auto& [fk, index] : fk_assignments) {
            if (Status s = CheckForeignKeyOnWrite(ta, *fk, values[index], fk_held, scope);
                !s.ok()) {
                return s;
            }
        }

        // ---- The Transition check, for a governed column this SET touches
        //
        // `row` is still the version being replaced (the SET values land in
        // it below), and the head the conflict check above proved this
        // writer holds. Before the assertion reservation, the undo record
        // and the no-refuse window (BV-R3).
        for (const auto& [t, index] : transition_assignments) {
            if (Status s = exec::CheckTransitionUpdate(ta, *t, row[t->column_no], values[index],
                                                       id);
                !s.ok()) {
                return s;
            }
        }

        // The row as it stands *before* the SET list is applied - what tells
        // the Cabin, index and assertion hooks whether a column they read
        // actually moved (cabin.md §5's third row, index.md §2) - taken only
        // where a hook reads it, which is where the row was decoded whole.
        std::vector<parser::AstValue> previous;
        if (whole_row) {
            previous = row;
            for (std::size_t i = 0; i < compiled.size(); ++i) {
                row[compiled[i].column_no] = values[i];
            }
        }

        // ---- The unique check (BX-R4, BX-R5) ---------------------------
        //
        // Only the keys this SET moved. Not yet cleared, the row stops the
        // walk here, before the assertion reservation and every write. A
        // resumed row is written under the clearance only if its keys encode
        // as the checked ones did; otherwise they are checked again.
        if (!ta.indexes.empty()) {
            UniqueKeysOfRow unique_keys = UniqueKeysOf(ta, row, /*first_col_pos=*/0, previous);
            if (!unique_keys.empty() &&
                !(unique_cleared.has_value() && unique_cleared->first == id &&
                  same_keys(unique_cleared->second, unique_keys))) {
                unique_pending.emplace(id, std::move(unique_keys));
                return Status::OK();
            }
        }

        // ---- The assertion check, §4.2's delta rules --------------------
        //
        // Before the undo record and the overwrite, so a refused row is a
        // row nothing touched. `previous` holds the old values whenever an
        // assertion lives on this relation (the condition above); a refusal
        // mid-statement leaves earlier rows written and the transaction
        // poisoned - the AS9 resolution, decided 2026-08-09: uniform with
        // every other write failure, because "open and usable" cannot be
        // promised once a multi-row statement has partly happened.
        //
        // **The no-refuse window opens first** (BE-Q11): the assertion
        // reservation below is this row's first write, then its spills, and
        // the undo record, the overwrite, the indexes and an index root's
        // re-publish each fetch or create after one. A full pool refuses
        // here, with nothing of this row written; earlier rows are on the
        // trail. Closed when this row's visit returns.
        auto window = storage::NoRefuseWindow::Open(page_store_);
        if (!window.ok()) return window.status();
        if (asserted) {
            std::uint64_t reserver = 0;
            if (Status s = enforcer_->AdmitAndReserveUpdate(page_store_, wal_, WriterId(scope),
                                                           ta.oid, previous, row,
                                                           id, page_id, slot, &reserver);
                !s.ok()) {
                // AO-S6e-c, and the INSERT site states the argument.
                // **`tuple key = 0` although the tuple key is known**: the holder holds a
                // *group* reservation and may never have touched this row
                // (`assertion.md` §6.2 states the rule for both arms).
                if (reserver != 0) {
                    NoteBlockingWriter(scope.txn, reserver, /*tuple_key=*/0,
                                       RepeatableReadWait::kCapable);
                }
                return s;
            }
        }

        // **A spill this re-encode appends is noted and logged at its
        // append** (`SpillLogFor`), under the var-heap page's hold - this
        // leaf's hold outside it, the order a reader takes too: the undo
        // record that can release the value, then the records that make it
        // durable (RV3's order, wal.md §11a). With no transaction there is
        // neither, and the UPDATE logs nothing at all - so nothing is
        // collected here for a later pass.
        const auto log_spill = SpillLogFor(scope, ta.oid, id);
        // **Only the assigned cells are encoded** (BN-R3): every other cell
        // is carried from `payload_copy`, the version this walk read, so a
        // spilled value the SET list does not name is shared with the new
        // version rather than appended again - and no longer leaked by every
        // UPDATE of its row. The tuple key is the tuple's own Keystone word, never
        // assignable (rejected above).
        auto encoded = exec::EncodeAssigned(
            ta.schema, ta.layout, id, payload_copy, assigned,
            exec::VarHeapSink{&page_store_, ta.varheap_page_id, /*appended=*/nullptr, ta.oid,
                              log_spill ? &log_spill : nullptr});
        if (!encoded.ok()) return encoded.status();

        // HOT-style in-place overwrite - see PageView::OverwriteTuple's
        // comment. There is no retire+reinsert fallback because there is
        // nothing to fall back *from*: under the fixed-length rule the new
        // payload is exactly the same size as the old one, since a row's
        // size is a schema constant and not a function of its values
        // (invariant 13).
        //
        // That is the property the whole fixed-length rule exists for. An
        // UPDATE can never migrate a tuple, so combined with the immutable
        // min_key a row's (page_id, slot) is stable for life until relayout
        // moves it on purpose - which is what stops an UPDATE from burning
        // Waystone trail entries through epoch churn, and why no page's
        // min_key can be invalidated by one.
        // Re-fetched rather than written through `page`: encoding may have
        // appended to the var-heap, and a store is free to move its frames
        // when it hands out a new page (the same reason heap_chain.cpp
        // re-fetches its tail after CreateNew()).
        // ---- The before-image (docs/spec/txn.md section 3.3) ----------------
        //
        // Written **before** the page is overwritten, and the tuple is
        // stamped with the pointer it returns. A tuple carrying an
        // undo_ptr whose record was never written is a version chain that
        // dead-ends in garbage, so a failure here abandons the write.
        std::uint64_t new_trx_id = trx_id;
        std::uint64_t new_undo_ptr = undo_ptr;
        if (scope.txn != nullptr) {
            // The bytes as they stand: `payload_copy`, the version this walk
            // read - not reconstructed from `row`, which has had the SET list
            // applied and would restore the *new* values. Nothing has written
            // the slot since the copy: the walk holds this page's write
            // `PageRef` and carries no `co_await` (`WriteWalk::Claim`'s
            // argument), and the new image the carry starts from is
            // the same buffer (BN-R3).
            const std::vector<std::byte>& image = payload_copy;

            txn::UndoRecordFields rec{};
            rec.prior_trx_id = trx_id;
            rec.prior_undo_ptr = undo_ptr;
            rec.target_page_id = page_id;
            rec.target_slot = slot;
            rec.type = static_cast<std::uint8_t>(txn::UndoRecordType::kOverwrite);

            auto ptr = txn_->AppendUndo(*scope.txn, rec, id, image);
            if (!ptr.ok()) return ptr.status();
            new_trx_id = scope.txn->id();
            new_undo_ptr = ptr.value();

            // What rollback compensates from. Recorded before the
            // mutation, so an abort can undo a write a later failure
            // interrupted.
            txn_->NoteOverwrite(*scope.txn, ta.oid, page_id, slot, id, trx_id, undo_ptr,
                                image);
        }

        auto page_again = page_store_.Get(page_id);
        if (!page_again.ok()) return page_again.status();
        heap::PageView fresh(page_again.value().bytes());
        if (Status s = fresh.OverwriteTuple(slot, encoded.value(), new_trx_id, new_undo_ptr);
            !s.ok()) {
            return s;
        }

        // ---- The Cabin witness, UPDATE half (docs/spec/cabin.md §5) -----
        //
        // `row` now holds the **new** values, so this appends the tuple key
        // to v′'s set for every cabined column. The old value's set is
        // deliberately left alone: a pre-update snapshot is still entitled
        // to match through it, and for newer readers the stale entry is a
        // surplus the read-time key re-check subtracts. Removal here would
        // be incorrect, not an optimization forgone.
        //
        // The location is unchanged by construction - an UPDATE is an
        // in-place overwrite under invariant 13 - so the appended hint is
        // the row's real address.
        if (witnessed) {
            NoteCabinWrite(ta, row, /*first_col_pos=*/0, id, page_id, slot, previous);
        }

        // The index half. `previous` is what makes §2's rule work: an UPDATE
        // that moved no key and no covered column appends nothing, which is
        // what keeps an index from growing by an entry per write forever.
        std::vector<exec::IndexWrite> index_writes;
        const exec::IndexWriteLog log_index = IndexWriteLogFor(scope, index_writes);
        // A heap's entry carries the row's rowid, which an in-place
        // overwrite keeps (DN, IX1).
        bool appended = false;
        const Status maintained = exec::MaintainIndexes(
            catalog_, page_store_, ta, row,
            /*first_col_pos=*/0, encoded.value(), id, previous,
            log_index ? &log_index : nullptr,
            ta.heap() ? heap::EncodeRowid(heap::Rowid{page_id, slot}) : 0,
            count_key_updates_ ? &appended : nullptr);
        // The unasked index purge's signal (DW-Q7 (b)): the tree holds a dead
        // entry more from here, whatever becomes of the statement - counted
        // before the refusal below, which may follow an index that appended.
        if (appended) {
            stats::RelationStats::Record(core_id_, ta.oid, stats::RelationWrite::kKeyUpdate, 1);
        }
        if (!maintained.ok()) return maintained;
        // The row's entries are in, so its key units go back (BX-Q2 (a)).
        unique_holds.Release();
        unique_cleared.reset();

        // ---- HEAP_OVERWRITE (wal.md section 5.2) -----------------------
        //
        // UPDATE was unlogged **entirely** before this: it mutated a page
        // and told the log nothing, so a crash lost the change with no
        // record that it had happened. Logged now, after the undo record it
        // points at *and* after the index entries that reach the new
        // version - both for the same reason the var-heap has: a replay must
        // never reach a pointer that resolves to nothing, and a version no
        // index entry names is a row a probe cannot find
        // (docs/spec/index.md §12.1).
        if (wal_ != nullptr && scope.txn != nullptr) {
            // The var-heap's records are already in the log (`SpillLogFor`):
            // the cell in the tuple record below points into those pages, so
            // the records that create, link and fill them precede it.
            // The index entries were logged as maintenance made them, under
            // this transaction (`IndexWriteLogFor`).

            std::vector<std::byte> buf(wal::kHeapWriteFixedSize + encoded.value().size());
            const wal::HeapWritePayload fields{
                new_trx_id, new_undo_ptr, slot,
                static_cast<std::uint16_t>(encoded.value().size())};
            if (auto n = wal::EncodeHeapWrite(buf, fields, encoded.value()); !n.ok()) {
                return n.status();
            }
            auto rec = wal_->Append(
                wal::RecordSpec{wal::RecordType::kHeapOverwrite, scope.txn->id(), page_id}, buf);
            if (!rec.ok()) return rec.status();
            if (Status s = page_store_.StampPageLsn(page_id, rec.value()); !s.ok()) return s;
        }

        ++updated;
        if (after_update_row_applied_for_test_) after_update_row_applied_for_test_(id);
        if (page_id != last_page) {
            last_page = page_id;
            ++pages_touched;
        }
        return Status::OK();
    };

    // Runs with no page held: the walk or the probe has stopped at the row
    // `unique_pending` names. A refusal that is a wait parks the statement as
    // a held row does (AO-S3b); `blocking_writer_` is cleared around the
    // check so only this check's note can read as one.
    const auto clear_unique = [&]() -> Status {
        auto pending = std::move(*unique_pending);
        unique_pending.reset();
        unique_holds.Release();
        const std::uint64_t noted_before = blocking_writer_;
        blocking_writer_ = 0;
        if (std::optional<Status> refused =
                CheckUniqueKeys(scope, ta, pending.second, pending.first, unique_holds)) {
            unique_holds.Release();
            if (blocking_writer_ != 0) {
                walk.parked_on_row = true;
                walk.blocked_verdict = *refused;
                return Status::OK();
            }
            blocking_writer_ = noted_before;
            return *refused;
        }
        blocking_writer_ = noted_before;
        unique_cleared = std::move(pending);
        return Status::OK();
    };

    // Same fast path as SELECT, and the same contract: a point UPDATE by tuple key
    // is the other statement shape whose cost is otherwise linear in the
    // relation. Any reason to decline falls through to the scan, which
    // produces the identical result - the locator picks the slot to look
    // at, never which rows match: `apply` tests the row it is handed
    // against the whole WHERE, so the key's conjunct may stand beside any
    // other (CU-S3b). A WHERE holding a subquery names no target
    // (`exec::WriteKeyOf`), so a point write evaluates none under the
    // exclusive leaf (the collection pass's reason, below).
    //
    // One descent to `key` and `apply` on the slot it finds: the single-key
    // arm's body, and a list's once per value (CU-S3).
    using PointWrite = WriteWalk::PointWrite;
    const auto write_at = [&](std::uint64_t key) -> StatusOr<PointWrite> {
        // A second round only when a moved unique key sent the row round:
        // checked with the leaf released, then found and applied again under
        // the clearance (BX-R4).
        for (;;) {
            TupleKeyLookup found = LocateByTupleKey(ta, key);
            // No such row, on the tree's authority.
            if (found.kind == TupleKeyLookup::Kind::kAbsent) return PointWrite::kAbsent;
            if (found.kind != TupleKeyLookup::Kind::kAt) return PointWrite::kScan;
            // Through the leaf the descent holds exclusive and dirty (btree.hpp
            // `Location`): a shared lookup then `Get()` let a divide renumber
            // the slot, and `apply` declined another row on the WHERE.
            heap::PageView page(found.at.leaf.bytes());
            if (Status s = apply(found.at.page_id, page, found.at.slot); !s.ok()) return s;
            if (unique_pending.has_value()) {
                found.at.leaf.Release();
                if (Status s = clear_unique(); !s.ok()) return s;
                if (!walk.parked_on_row) continue;
            }
            // **`apply` answers OK for a row it declined to write**
            // (AO-S3b), so without this a held row would render as a row
            // offered and counted nothing.
            if (walk.parked_on_row) return PointWrite::kParked;
            if (logging(LogLevel::kTrace)) {
                log_->Trace("query", "tuple key " + std::to_string(key) + " updated at " +
                                         std::to_string(found.at.page_id) + ":" +
                                         std::to_string(found.at.slot));
            }
            return PointWrite::kOffered;
        }
    };
    //
    // **Not on a resume** (DT-R3, `[quiet-wrong]`): a statement resumed with
    // a place is past this arm - its key's descent declined and the walk
    // took over - and since a walk pauses between leaves it may have written
    // the key's row before it stopped. Offered here again, the row would
    // pass the `WHERE` on the statement's own version and be written twice.
    if (std::optional<std::uint64_t> tuple_key =
            arm_target.has_value() ? arm_target
            : resume_from.active   ? std::nullopt
                                   : walk.PointKey();
        tuple_key.has_value()) {
        StatusOr<PointWrite> wrote = write_at(*tuple_key);
        if (!wrote.ok()) return Refused(wrote.status());
        switch (wrote.value()) {
            case PointWrite::kAbsent:
                return {"UPDATED 0", false, 0};
            case PointWrite::kParked:
                // One key is in scope, so nothing was written: the conflict
                // is the answer, and `EndWrite` keeps the blocker that makes
                // `DispatchAsync` wait and re-run the statement.
                return Refused(walk.blocked_verdict);
            case PointWrite::kOffered:
                return WroteRows("UPDATED " + std::to_string(updated), updated, oid.value());
            case PointWrite::kScan:
                break;
        }
    }
    // An arm's row is never walked for: its WHERE is empty, so the walk would
    // write every row (CG). The caller holds the row's `X` or `U`, so the descent
    // declined only for a structural reason, which a re-run answers.
    if (arm_target.has_value()) {
        const Status s = Status::TxnConflict(
            "ON CONFLICT DO UPDATE could not locate tuple key " + std::to_string(*arm_target) +
            " to update; retry the statement");
        return Refused(s);
    }

    // AO-S3b's resume position. A first walk starts inactive, which is
    // "from the head"; a resumed statement is handed the one its park left.
    WalkCursor walk_cursor = resume_from;

    // **A list on the tuple key, a unique key named whole, a heap's tuple
    // key window and an index the WHERE enters are the point arm once per
    // key** (CU-S3, DR-S3a, DU; `WriteWalk::WriteByKeys`), under what the
    // walk of the same WHERE takes: `DeclaredWriteBorrow` reads no bound
    // off a list or off an index's columns, so each row written takes its
    // row unit, unless a bound on the tuple key beside it declared a window
    // above. Asked after a single key's descent declined, too (CU-S3b): a
    // list beside the key answers by its own descents, and the walk only
    // where they decline as well.
    {
        auto done = walk.WriteByKeys(walk_cursor, write_at);
        if (!done.ok()) return Refused(done.status());
        if (auto stopped = walk.StopOutcome(walk_cursor, updated)) return std::move(*stopped);
        if (done.value().value_or(false)) {
            return WroteRows("UPDATED " + std::to_string(updated), updated, oid.value());
        }
    }

    // The collection pass, where the WHERE holds a subquery
    // (`WriteWalk::CollectTargets`); one that collects nothing writes nothing.
    auto any = walk.CollectTargets();
    if (!any.ok()) return Refused(any.status());
    if (!any.value()) return {"UPDATED " + std::to_string(updated), false, updated};

    walk_cursor.targets = walk.targets;
    Status scan;
    for (;;) {
        scan = walk.Visit(
            storage::PageAccess::kWrite,
            [&](PageId page_id, heap::PageView& page,
                std::uint16_t slot) -> StatusOr<storage::VisitControl> {
                // UPDATE has no early exit *of its own*: it must consider every
                // row, since the WHERE is evaluated per tuple and any of them
                // may match. It stops at a row held by a writer that has not
                // decided (AO-S3b), so the page span is released and the
                // statement above can park, and at a row whose unique key it
                // must check with no span (BX-R4).
                if (Status s = apply(page_id, page, slot); !s.ok()) return s;
                if (walk.parked_on_row || unique_pending.has_value()) {
                    return storage::VisitControl::kStop;
                }
                return storage::VisitControl::kContinue;
            },
            &walk_cursor);
        // The stop left the cursor at the row, so the next walk offers it
        // again, now cleared.
        if (!scan.ok() || !unique_pending.has_value()) break;
        if (Status s = clear_unique(); !s.ok()) {
            scan = s;
            break;
        }
        if (walk.parked_on_row) break;
    }
    if (!scan.ok()) {
        // Partial **within the statement**, which is section 6's stated
        // rule rather than an exposure now. In autocommit EndWrite() aborts
        // this scope, so the rows already updated are compensated and the
        // statement is atomic after all. Inside an explicit transaction
        // they stay written and the session is poisoned - the client must
        // ROLLBACK, which undoes all of them.
        return Refused(scan);
    }

    if (auto stopped = walk.StopOutcome(walk_cursor, updated)) return std::move(*stopped);

    if (updated > 0 && logging(LogLevel::kTrace)) {
        log_->Trace("heap", "overwrite rows=" + std::to_string(updated) + " across " +
                                std::to_string(pages_touched) + " page(s) of table oid " +
                                std::to_string(oid.value()));
    }
    return WroteRows("UPDATED " + std::to_string(updated), updated, oid.value());
}

// ---- A locking read's two passes (DC; docs/spec/txn.md section 5) ------------
//
// **Lock protocol.** Under the session's explicit transaction: the
// relation's `IX`, then `U` on the declared tuple key window or on each
// qualifying row's tuple unit, every one held to the decide and released by
// nothing else (DC-R5). Leaves are fetched for read and held shared across
// one row's `Qualify` and `Claim`, with no suspension between them; no page
// is held across the two passes or across a wait, which is `DispatchAsync`'s
// on the statement.
DispatchOutcome CommandDispatcher::RunLockingRead(const parser::SelectStmt& stmt,
                                                  Session& session,
                                                  const exec::StatementContext& context,
                                                  const txn::Snapshot& snap) {
    // The session's write scope: its transaction and this statement's mark
    // on the trail, which a locking read never moves. `snap` is the
    // transaction's view at this statement's boundary, which the scope
    // takes no second time.
    auto opened = BeginWrite(session);
    if (!opened.ok()) return Refused(opened.status());
    WriteScope scope = opened.value();

    // ---- Resolve and compile ---------------------------------------------
    //
    // **Nothing is asked yet, so nothing here fails the transaction**
    // (DC-Q11): these refusals leave as a `SELECT`'s do, past `EndWrite`.
    // A block a view absorbed to carries its relation's namespace and the
    // view's columns (DP-Q10): `through` is it, or null.
    const parser::SelectStmt* through = stmt.views.empty() ? nullptr : &stmt;
    auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
        return catalog_.ResolveRelation(
            stmt.from.schema, stmt.from.table_name,
            stmt.from.namespace_oid != 0 ? stmt.from.namespace_oid : context.default_namespace,
            stmt.from.byte_offset, v);
    });
    if (!oid.ok()) return Refused(oid.status());
    if (Status s = exec::CheckViewReads(stmt.from, oid.value()); !s.ok()) return Refused(s);
    // AT-R1, and DP-R5: the views it came through declared before it.
    ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, &statement_binding_);
    for (const parser::OpenedView& opened : stmt.from.opens) {
        borrow.Position(opened.oid, opened.unqualified_in);
    }
    borrow.Position(oid.value(),
                    stmt.from.lens == 0 && stmt.from.schema.empty() ? context.default_namespace
                                                                    : 0);
    auto access = catalog_.InitTableAccess(oid.value());
    if (!access.ok()) return Refused(access.status());
    const catalog::TableAccess& ta = *access.value();

    // The WHERE by an UPDATE's compile and the select list by the chain's
    // own resolution, so the claims are an UPDATE's with this WHERE and the
    // rows the plain statement's. The WHERE first, as a chain is compiled.
    const std::string& binding = stmt.from.binding();
    auto predicates = ResolveNames(session, [&](const txn::ReadView* v) {
        return exec::CompileWhere(catalog_, ta, binding, stmt.where, v, &borrow, &context,
                                  through);
    });
    if (!predicates.ok()) return Refused(predicates.status());
    auto list = exec::CompileSelectList(ta, binding, stmt.projection, stmt.star(), through);
    if (!list.ok()) return Refused(list.status());
    NoteStatementCompiled();

    // **From here every end is the write scope's** (`EndWrite`): a refusal
    // fails the transaction unless it is one a wait gets past, which
    // `DispatchAsync` then waits on and re-runs - always whole, the trail
    // being at its mark. No row of `sys.relation_stats`: nothing is written.
    const auto ended = [&](DispatchOutcome out) {
        EndWriteWith(session, scope, out);
        return out;
    };

    // ---- The claim pass ----------------------------------------------------
    //
    // `UPDATE`'s, minus the write (DC-R3): the window it declares, then its
    // arms in its order - the tuple key, the key arms (`WriteByKeys`: a list
    // on it, a unique key, a heap's window, an index), the collection pass
    // for a WHERE holding a subquery, the walk inside its bound. No
    // `CheckWriteAdmission`, no foreign key, assertion or transition check:
    // nothing is written (DC-R6).
    WriteWalk walk(*this, scope, ta, snap, predicates.value(), /*resumed_targets=*/nullptr);
    std::vector<std::uint64_t> claimed;  // ascending: every arm meets rows in key order

    // The window is folded by column name, so through a view its conjuncts
    // are read as the relation's columns (DP-Q10): a view's column named as
    // the relation's tuple key, over another column, would declare a window
    // the rows claimed lie outside, and a row it covers takes no unit.
    const std::vector<parser::Condition>& where_on_relation =
        through != nullptr ? exec::WhereOnRelation(stmt) : stmt.where;
    const std::optional<txn::LockKey> declared = DeclaredWriteBorrow(ta, where_on_relation);
    walk.BoundBy(FoldTupleKeyWindow(ta, where_on_relation));  // DU-S1, as UPDATE's
    if (declared.has_value()) {
        // `kFutile` and `U`: `UpdateParsed`'s site states both arguments.
        if (std::optional<Status> held = BorrowOrWait(scope, *declared, RepeatableReadWait::kFutile,
                                                      txn::LockMode::kUpdate)) {
            return ended(Refused(*held));
        }
    }

    // One row: qualified and claimed under the leaf the caller holds
    // **shared** (DC-Q9). `Claim`'s no-re-read argument needs the page held
    // against writers and no suspension before the grant; a shared pin is
    // the page latch held shared, which every writer of a tuple header asks
    // exclusive, and nothing here suspends. A held row answers OK with
    // nothing kept, and the caller stops on `walk.parked_on_row`.
    const auto claim = [&](heap::PageView& page, std::uint16_t slot) -> Status {
        auto qualified = walk.Qualify(page, slot);
        if (!qualified.ok()) return qualified.status();
        if (!qualified.value().has_value()) return Status::OK();
        auto granted =
            walk.Claim(*qualified.value(), declared.has_value(), txn::LockMode::kUpdate);
        if (!granted.ok()) return granted.status();
        if (granted.value()) claimed.push_back(qualified.value()->id);
        return Status::OK();
    };
    using PointWrite = WriteWalk::PointWrite;
    const auto claim_at = [&](std::uint64_t key) -> StatusOr<PointWrite> {
        TupleKeyLookup found = LocateByTupleKey(ta, key, storage::PageAccess::kRead);
        if (found.kind == TupleKeyLookup::Kind::kAbsent) return PointWrite::kAbsent;
        if (found.kind != TupleKeyLookup::Kind::kAt) return PointWrite::kScan;
        heap::PageView page(found.at.leaf.bytes());
        if (Status s = claim(page, found.at.slot); !s.ok()) return s;
        return walk.parked_on_row ? PointWrite::kParked : PointWrite::kOffered;
    };

    // Whether an arm answered for every row, so the walk is not owed.
    bool answered = false;
    WalkCursor cursor;
    if (std::optional<std::uint64_t> key = walk.PointKey(); key.has_value()) {
        StatusOr<PointWrite> at = claim_at(*key);
        if (!at.ok()) return ended(Refused(at.status()));
        if (at.value() == PointWrite::kParked) return ended(Refused(walk.blocked_verdict));
        answered = at.value() != PointWrite::kScan;
    }
    // The key arms, as UPDATE's (CU-S3, DR-S3a, DU; `WriteByKeys`).
    if (!answered) {
        auto all = walk.WriteByKeys(cursor, claim_at);
        if (!all.ok()) return ended(Refused(all.status()));
        if (walk.parked_on_row) return ended(Refused(walk.blocked_verdict));
        answered = all.value().value_or(false);
    }
    if (!answered) {
        auto any = walk.CollectTargets();
        if (!any.ok()) return ended(Refused(any.status()));
        if (any.value()) {
            cursor.targets = walk.targets;
            const Status scan = walk.Visit(
                storage::PageAccess::kRead,
                [&](PageId, heap::PageView& page,
                    std::uint16_t slot) -> StatusOr<storage::VisitControl> {
                    if (Status s = claim(page, slot); !s.ok()) return s;
                    return walk.parked_on_row ? storage::VisitControl::kStop
                                              : storage::VisitControl::kContinue;
                },
                &cursor);
            if (!scan.ok()) return ended(Refused(scan));
            if (walk.parked_on_row) return ended(Refused(walk.blocked_verdict));
        }
    }

    // ---- The emit pass (DC-R4) ---------------------------------------------
    //
    // Only now, with every row claimed: a held row above ended the statement
    // before a row or a description left, so a re-run sends nothing twice.
    // Rendered by the `SELECT`'s own description and encoder, one renderer
    // per output shape.
    StarDescription star;
    if (stmt.star()) star = DescribeStar(ta.schema.columns);
    const auto [projection, types, type_mods] =
        RenderedThrough(stmt.star() ? &star : nullptr, list.value().projection,
                        list.value().types, list.value().type_mods);
    TextResultSink text_sink;
    ResultSink& sink = SinkFor(session, text_sink);
    if (Status s = sink.Describe(DescribeFields(list.value().names, types, type_mods, projection));
        !s.ok()) {
        return ended(Refused(s));
    }
    std::string row_scratch;
    for (const std::uint64_t key : claimed) {
        auto read = ReadRowByKey(page_store_, ta, key, walk.payload_copy);
        // **DC-R1, asked of the bytes about to leave**: the row is there,
        // and the version on its page is the one the claim admitted - this
        // transaction's, or one its view sees - because nothing else may
        // write or remove the row while the claim stands. A row that fails
        // it is refused, never returned. A descent's own refusal keeps its
        // code, a stale one being re-run.
        const bool gone = !read.ok() && read.status().code() == StatusCode::kNotFound;
        if (!read.ok() && !gone) return ended(Refused(read.status()));
        if (gone || read.value().deleted ||
            !txn_->CheckWriteConflict(*scope.txn, read.value().trx_id, key).ok()) {
            return ended(Refused(Status::Corruption(
                "row id=" + std::to_string(key) + " of relation oid " + std::to_string(ta.oid) +
                " changed under a locking read's claim")));
        }
        if (Status s = exec::DecodeAndResolve(page_store_, ta.schema, ta.layout, walk.payload_copy,
                                              walk.frame.SlotsFor(0), exec::kAllColumnsMask,
                                              walk.frame_spills);
            !s.ok()) {
            return ended(Refused(s));
        }
        if (Status s = sink.EncodeProjectedRow(projection, types, walk.frame, row_scratch);
            !s.ok()) {
            return ended(Refused(s));
        }
        if (Status s = sink.Emit(row_scratch); !s.ok()) return ended(Refused(s));
    }
    DispatchOutcome out{text_sink.Take(), false};
    out.rows_returned = claimed.size();
    return ended(std::move(out));
}

// ---- Transaction control (docs/spec/txn.md sections 1, 6) ---------------------

DispatchOutcome CommandDispatcher::HandleBegin(std::string_view line, std::string_view args,
                                               Session& session) {
    if (txn_ == nullptr) {
        return {"ERR this server was built without a transaction manager", false};
    }
    if (session.in_explicit_txn()) {
        // Not silently ignored, and not a nested transaction: there are no
        // savepoints (section 9), so a second BEGIN has no meaning that is
        // not a guess about which one a later COMMIT ends.
        return {"ERR a transaction is already open; COMMIT or ROLLBACK first", false};
    }

    // `BEGIN [TRANSACTION] [ISOLATION LEVEL <name>] [DURABILITY <class>]
    // [READ ONLY | READ WRITE]`. Each clause given here overrides the
    // session's for this transaction only - the third rung of the two
    // precedence chains, and the spelling KWP's `C_TXN_BEGIN{durability}`
    // reaches (protocol.md §9). All are optional and order-free, because
    // independent overrides that must be written in one order would be a
    // grammar rule with nothing behind it.
    txn::IsolationLevel level = session.isolation();
    std::optional<wal::DurabilityClass> durability;
    // The access mode (CS-Q2): unwritten, `READ WRITE` - except on a
    // `readonly` connection, whose transactions could only spend ids and
    // records, so its default is `READ ONLY` and `READ WRITE` is refused
    // (CS-Q3).
    std::optional<bool> read_only;
    auto [word, rest] = SplitFirstToken(args);
    if (IEquals(word, "TRANSACTION") || IEquals(word, "WORK")) {
        std::tie(word, rest) = SplitFirstToken(rest);
    }
    while (!word.empty()) {
        if (IEquals(word, "ISOLATION")) {
            auto [level_word, after] = SplitFirstToken(rest);
            if (!IEquals(level_word, "LEVEL")) {
                return Refused(Status::InvalidArgument("expected LEVEL after ISOLATION" +
                                                       AtByte(line, level_word)));
            }
            // **The level name is not one token** - `repeatable read` is two
            // - and its first word can be `READ`, the access clause's too,
            // so it is read by its own shape: `READ <word>` and
            // `REPEATABLE <word>` are two tokens, any other spelling (the
            // hyphen and underscore forms) one.
            auto [first, after_first] = SplitFirstToken(after);
            std::string_view tail = after_first;
            std::string name(first);
            if (IEquals(first, "READ") || IEquals(first, "REPEATABLE")) {
                auto [second, after_second] = SplitFirstToken(after_first);
                name += " ";
                name += second;
                tail = after_second;
            }
            auto parsed = txn::ParseIsolationLevel(Trim(name));
            if (!parsed.ok()) {
                return Refused(parsed.status().WithMessage(parsed.status().message() +
                                                           AtByte(line, first)));
            }
            level = parsed.value();
            std::tie(word, rest) = SplitFirstToken(tail);
            continue;
        }
        if (IEquals(word, "DURABILITY")) {
            // One token by construction: every accepted spelling is a
            // single word (`strict`/`group`/`relaxed`, `d1`/`d2`/`d3`).
            auto [name, tail] = SplitFirstToken(rest);
            auto parsed = wal::ParseDurabilityClass(Trim(name));
            if (!parsed.ok()) {
                return Refused(parsed.status().WithMessage(parsed.status().message() +
                                                           AtByte(line, name)));
            }
            durability = parsed.value();
            std::tie(word, rest) = SplitFirstToken(tail);
            continue;
        }
        if (IEquals(word, "READ")) {
            auto [mode, tail] = SplitFirstToken(rest);
            if (IEquals(mode, "ONLY")) {
                read_only = true;
            } else if (IEquals(mode, "WRITE")) {
                read_only = false;
            } else {
                return Refused(Status::InvalidArgument(
                    "expected ONLY or WRITE after READ, got '" + std::string(mode) + "'" +
                    AtByte(line, mode)));
            }
            std::tie(word, rest) = SplitFirstToken(tail);
            continue;
        }
        return Refused(Status::InvalidArgument(
            "expected ISOLATION LEVEL, DURABILITY, READ ONLY or READ WRITE after BEGIN, got '" +
            std::string(word) + "'" + AtByte(line, word)));
    }

    if (session.role() == Role::kReadOnly) {
        if (read_only == std::optional<bool>(false)) {
            return {"ERR permission: BEGIN READ WRITE needs readwrite; this connection is readonly",
                    false};
        }
        read_only = true;
    }
    if (read_only.value_or(false)) return BeginReadOnly(level, session);

    auto begun = txn_->Begin(level, statement_head_ns_);
    // DJ-S3: refused for a slot, the statement waits for one and runs again.
    if (!begun.ok() && txn_->InFlightFull()) slot_refused_ = true;
    // ErrorReply, not a bare "ERR ": the id this draws can fail to carve,
    // and inside an explicit transaction that refusal lands *here* rather
    // than at the INSERT - the id is drawn once, at BEGIN - so this is the
    // site a retryable refusal has to reach the wire from.
    if (!begun.ok()) return Refused(begun.status());
    session.Adopt(begun.value());
    session.NoteTxnBegan(statement_head_ns_);
    // After `Adopt`, which is what makes `EffectiveDurability` read the
    // transaction rung at all - and after `Begin`, so a refused BEGIN
    // leaves no class behind on the session.
    if (durability.has_value()) session.set_txn_durability(*durability);
    // **And re-stamp**, because the class this transaction commits under
    // was resolved at the top of the statement that opened it, when the
    // transaction rung did not yet exist. Every later statement re-reads it
    // on its own dispatch; only BEGIN's own statement can set the rung it
    // already passed.
    effective_durability_ = session.EffectiveDurability(durability_);

    return {"BEGIN trx_id=" + std::to_string(begun.value()->id()) + " isolation=" +
                txn::IsolationLevelName(level) + " durability=" +
                wal::DurabilityClassName(session.EffectiveDurability(durability_)),
            false};
}

// **A `READ ONLY` transaction** (CS, `txn.md` §1): `AutocommitSnapshot`'s
// two steps - a view minted with no owning id, then a lease that registers
// it with the horizon - held on the session across statements. No id is
// drawn, no record appended, no in-flight slot taken, and so the only
// refusal is the lease registry's `OutOfSpace`. A `DURABILITY` clause is
// accepted and binds nothing (CS-Q10): a commit that acknowledges no write
// keeps every class's promise.
DispatchOutcome CommandDispatcher::BeginReadOnly(txn::IsolationLevel level, Session& session) {
    auto leased = txn::AutocommitSnapshot(txn_, statement_head_ns_);
    if (!leased.ok()) {
        const Status& s = leased.status();
        return Refused(s.WithMessage(s.message() +
                                     " (suspended SELECT walks and READ ONLY transactions "
                                     "share them); BEGIN READ ONLY was refused"));
    }
    Session::ReadOnlyTxn ro;
    ro.view = leased.value().snap.view;
    ro.isolation = level;
    ro.lease = std::move(leased.value().lease);
    session.AdoptReadOnly(std::move(ro));
    session.NoteTxnBegan(statement_head_ns_);
    // The statement that opened it has taken its boundary: under READ
    // COMMITTED the next statement re-mints, this one already did.
    statement_boundary_taken_ = true;
    ++read_only_begins_;
    return {std::string("BEGIN trx_id=none isolation=") + txn::IsolationLevelName(level) +
                " access=read only",
            false};
}

DispatchOutcome CommandDispatcher::HandleCommit(Session& session) {
    if (!session.in_explicit_txn()) {
        return {"ERR no transaction is open", false};
    }
    if (session.failed()) {
        // Reachable only through the gate's whitelist, which does not admit
        // COMMIT - kept as a second line because "commit a failed
        // transaction" must never quietly succeed.
        return {"ERR current transaction is aborted; ROLLBACK", false};
    }

    // A `READ ONLY` transaction ends by dropping its lease (CS): nothing
    // was written, so nothing is appended - but what it read is durable at
    // the session's rung before the client hears `COMMIT` (EQ-R2), its
    // view's ceiling taken before the lease goes.
    if (session.in_read_only_txn()) {
        const wal::Lsn seen = session.read_only_txn()->view.snapshot_lsn;
        FinishExplicitTxn(session, /*read_only=*/true);
        AwaitSeenDurable(seen);
        return {"COMMIT trx_id=none", false};
    }
    // The cross-owner commit fork retired (AT-S6); its history is at
    // cf889b63. A transaction has no half on another core, so the local
    // path is the only path there is.
    return CommitLocal(session);
}

void CommandDispatcher::AwaitSeenDurable(wal::Lsn seen) {
    // **A view can hold a commit that is not yet durable** (EQ §1): a
    // `group` or `relaxed` commit is published at its append. A transaction
    // that wrote nothing is answered `COMMIT` only once the log is durable
    // up to the highest commit its views covered, at a rung that promises
    // durability (EQ-Q2 (a)) - usually so already, and then there is no
    // wait. The wait is a commit's own park (`pending_commit_lsn_`), and
    // nothing is appended for it. **The sync is asked for here**: a
    // `group` writer's would come at the next drain, but a `relaxed` one is
    // owed none and an attached peer's drain asks for nothing, so without
    // the ask the park would wait out core 0's loss window. Non-blocking
    // where a writer runs; a failed ask has stopped the log, which ends the
    // park with the refusal.
    if (wal_ == nullptr || effective_durability_ == wal::DurabilityClass::kRelaxed) return;
    if (seen == wal::kNoLsn || wal_->IsDurable(seen)) return;
    (void)wal_->RequestSyncNow();
    pending_commit_lsn_ = seen;
}

DispatchOutcome CommandDispatcher::CommitLocal(Session& session) {
    txn::Transaction* txn = session.transaction();
    const std::uint64_t id = txn->id();

    // **A transaction that wrote nothing ends with no record and no sync of
    // its own** (EQ-S1). Its begin record stands, so it ends as a rollback
    // with nothing to undo - `TXN_ABORT`, never synced (EQ-Q1 (b), revised
    // from (a)): what it read is made durable by `AwaitSeenDurable`, and
    // the client is told `COMMIT`, which for a transaction that changed
    // nothing is the same outcome. Under READ COMMITTED `view()` is the
    // last statement's, the highest its views reached.
    if (txn->wrote_nothing() && !enforcer_->HasPending(id)) {
        const wal::Lsn seen = txn->view().snapshot_lsn;
        const Status ended = txn_->Abort(*txn);
        // A refused end is the client's `ERR`, counted as the failed
        // writing commit's is (`RollbackLocal`'s `kAbort`).
        stats::TxnStats::Count(core_id_,
                               ended.ok() ? stats::TxnEnd::kCommit : stats::TxnEnd::kAbort);
        // A DDL scope opened and nothing written - no path reaches it today -
        // is closed as a rollback closes it, so no `ddl_txns_` entry outlives
        // the transaction.
        EndDdlScope(session);
        FinishExplicitTxn(session, /*read_only=*/false);
        txn_->Release(*txn);
        if (!ended.ok()) return Refused(ended);
        AwaitSeenDurable(seen);
        return {"COMMIT trx_id=" + std::to_string(id), false};
    }

    // The transaction's reservations are committed by dropping its pending
    // set (§6.2 step 4, CK-R2), **once the commit record is in the log**
    // (CL-R5): a checkpoint taken before it lists the set, so a mount that
    // finds the record missing can compensate the reservations. A commit that
    // fails first leaves the set for the abort below.
    const auto commit_reservations = [this, id] { enforcer_->CommitTxn(id); };
    const bool deferred = DefersCommit(id);
    auto committed = deferred ? txn_->CommitDeferred(*txn, commit_reservations)
                              : txn_->Commit(*txn, effective_durability_, commit_reservations);

    if (!committed.ok()) {
        // **A failed commit must abort, not merely be reported.**
        // `Commit` returns on a logging failure *before* it clears
        // `active_`, and `Release` refuses to erase an active
        // transaction - so without this the transaction sits in `live_`
        // for the life of the process: holding the instance's floor and
        // its commit window at its own id, and since DT9 answering
        // `IsInFlight` true forever, which would keep
        // every catalog row it delete-marked alive to every unfiltered
        // read. A dropped index maintained and probed for ever after.
        //
        // Aborting is what the line below already claimed - "the session
        // leaves the transaction either way" - carried through to the
        // transaction itself. It also undoes the writes the failed commit
        // never made durable, which is the only outcome that leaves the
        // instance consistent with the "ERR" the client is about to read.
        //
        // Before `EndDdlScope`, so the invalidation it does describes
        // pages the compensation has already rewritten.
        // **`RollbackLocal` itself, not a copy of it**: the reservations
        // first - a commit that failed before its record left the pending
        // set (CL-R5), and no one else gives it back - then the abort, the
        // DDL scope, the session and the release. The copy that stood here
        // discarded the reservations' status.
        const DispatchOutcome rolled = RollbackLocal(session, stats::TxnEnd::kAbort);
        // The commit failure is the client's answer; a failure to unwind
        // on top of it is a second, worse fact and is not swallowed - and
        // the answer keeps the commit's code beside its line.
        if (!rolled.status.ok()) {
            const Status both = committed.status().WithMessage(
                committed.status().message() + " (and rolling it back failed: " +
                rolled.status.message() + ")");
            return Refused(both);
        }
        return Refused(committed.status());
    }

    if (deferred) {
        // **Parked before its publish** (BA-S7 part 2): the statement parks
        // on the record's durability, and the second half runs then. No
        // catalog write is in this transaction (`DefersCommit`), so
        // `EndDdlScope` has nothing to settle and the session's own
        // bookkeeping can go now.
        FinishExplicitTxn(session, /*read_only=*/false);
        session.set_acknowledged_commit_lsn(committed.value());
        DeferCommit(txn, committed.value());
        return {"COMMIT trx_id=" + std::to_string(id), false};
    }

    // Its catalog rows are committed now, so every reader may see them
    // unfiltered again (DT3c). Before `Finish()`, which clears the
    // session's transaction pointer this reads. A drop it made is queued
    // for reclamation at this commit (BF-R9).
    EndDdlScope(session, committed.value());
    FinishExplicitTxn(session, /*read_only=*/false);
    // The session's next statement mints no snapshot below this (BA-R1c).
    session.set_acknowledged_commit_lsn(committed.value());

    // The durability wait the client is owed, for the same reason
    // LogInsert() takes it: kGroup staged the commit for the next drain,
    // and the acknowledgement means "durable". `kStrict` synced inside
    // `Commit` before it returned and `kRelaxed` stages nothing.
    if (wal_ != nullptr && effective_durability_ == wal::DurabilityClass::kGroup &&
        !wal_->IsDurable(committed.value())) {
        pending_commit_lsn_ = committed.value();
    }
    txn_->Release(*txn);
    return {"COMMIT trx_id=" + std::to_string(id), false};
}

DispatchOutcome CommandDispatcher::HandleRollback(Session& session) {
    if (!session.in_explicit_txn()) {
        return {"ERR no transaction is open", false};
    }
    if (session.expired()) {
        // The lifetime sweep already rolled it back (`Session::Expire`);
        // what is left to end is the session's failed state.
        const std::uint64_t expired = session.expired_trx_id();
        session.Finish();
        return {"ROLLBACK trx_id=" + TrxIdText(expired), false};
    }

    if (session.in_read_only_txn()) {
        FinishExplicitTxn(session, /*read_only=*/true);
        return {"ROLLBACK trx_id=none", false};
    }

    // The client's own, unless the listener named another cause first
    // (DF-Q13 (a)): its lifetime sweep, a closed connection, a failed load.
    DispatchOutcome out = RollbackLocal(session, session.rollback_cause());

    // The participants' abort notice retired (AT-S6); its history is at cf889b63.

    return out;
}

void CommandDispatcher::FinishExplicitTxn(Session& session, bool read_only) noexcept {
    if (clock_ != nullptr) {
        const sched::MonoTimeNs now_ns = NowNs();
        const std::uint64_t began_ns = session.txn_began_ns();
        stats::TxnStats::RecordLife(core_id_, read_only,
                                    now_ns > began_ns ? now_ns - began_ns : 0);
    }
    session.Finish();
}

DispatchOutcome CommandDispatcher::RollbackLocal(Session& session, stats::TxnEnd cause) {
    txn::Transaction* txn = session.transaction();
    const std::uint64_t id = txn->id();

    // The reservations first (§6.2 step 5): each one removed from its
    // group, ASSERT_ROLLBACK logged, before the undo trail replays - so the
    // directory and the pages unwind in the same statement the rows do.
    //
    // **A failed unwind does not skip the rollback**, as `AbortOwnedScope`'s
    // does not: `AbortTxn` has already taken the pending list and given some
    // reservations back, so returning here left the transaction open with
    // its rows, and a `COMMIT` after it kept the rows against totals that no
    // longer counted them - an assertion admitting a violation.
    Status unwound = enforcer_->AbortTxn(page_store_, wal_, id);
    Status aborted = txn_->Abort(*txn, RowLocatorForRollback());
    if (!unwound.ok()) aborted = unwound;
    // Its catalog rows were retired by that abort, so there is nothing
    // left for anyone to be isolated from - and nothing that may still be
    // cached about them (DT3c, DT4). Before `Finish()`, which clears the
    // pointer this reads.
    EndDdlScope(session);
    stats::TxnStats::Count(core_id_, cause);
    FinishExplicitTxn(session, /*read_only=*/false);
    txn_->Release(*txn);
    if (!aborted.ok()) return Refused(aborted);
    return {"ROLLBACK trx_id=" + std::to_string(id), false};
}

// `USE <namespace>` - the namespace an unqualified relation name means for
// every later statement of the session (namespace.md NS8). A session
// statement, routed on `DispatchInner`'s tokens as `SET` is and for
// `HandleSetDurability`'s reason; never fingerprinted.
//
// Admitted inside a transaction: it changes what a name written later
// means, not what any view sees, and is not undone by a `ROLLBACK`. The
// namespace resolves under the session's view, so one this transaction
// created can be used. `sys` is refused: its relations are catalog views,
// read only qualified.
DispatchOutcome CommandDispatcher::HandleUse(std::string_view line, std::string_view args,
                                             Session& session) {
    // One trailing `;`, as every parsed statement takes.
    std::string_view name = Trim(args);
    if (!name.empty() && name.back() == ';') name = Trim(name.substr(0, name.size() - 1));
    // `args` is empty, with no position in `line`, when nothing follows the
    // verb: the refusal points past the line's end.
    const std::string_view whole = Trim(line);
    const auto byte = static_cast<std::uint32_t>(
        (name.empty() ? whole.data() + whole.size() : name.data()) - line.data());
    const auto at = " (byte " + std::to_string(byte) + ")";
    if (!parser::IsIdentifier(name)) {
        return Refused(Status::InvalidArgument("USE takes one namespace name" + at));
    }
    auto ns = ResolveNames(session, [&](const txn::ReadView* v) {
        return catalog_.FindNamespaceOidByName(name, v);
    });
    if (!ns.ok()) {
        if (ns.status().code() != StatusCode::kNotFound) return Refused(ns.status());
        return Refused(Status::NotFound("no namespace named '" + std::string(name) + "'" + at));
    }
    if (catalog::IsSystemNamespace(ns.value())) {
        return Refused(Status::InvalidArgument(
            "namespace '" + std::string(name) +
            "' holds the catalog, whose relations are read qualified as catalog views "
            "(sys.tables); it cannot be the session's namespace" + at));
    }
    session.set_default_namespace(ns.value());
    return {"USE namespace=" + std::string(name), false};
}

// `RESET SESSION` - the session's settings back to a new connection's (DJ-S2,
// DJ-Q8 (a)): the isolation level, the namespace, the durability rung and
// the priority level (`Session::ResetToDefaults`), and - through the
// outcome's `session_reset` - the protocol session's named statements and
// portals. Routed here, on the tokens `DispatchInner` split, for
// `HandleSetDurability`'s reason: it is a session statement and the engine
// holds one model of those.
//
// **Whole or refused** (DJ-R8): inside a transaction it is refused and
// nothing changes - a level or a rung cannot change under a transaction
// that began with another - and outside one every setting goes at once. One
// spelling: `RESET` takes `SESSION` and nothing else, so `RESET ALL` or
// `RESET durability` is refused by name rather than read as a narrower or a
// wider reset than was written.
DispatchOutcome CommandDispatcher::HandleReset(std::string_view line, std::string_view args,
                                               Session& session) {
    // One trailing `;`, as every parsed statement takes.
    std::string_view body = Trim(args);
    if (!body.empty() && body.back() == ';') body = Trim(body.substr(0, body.size() - 1));
    const auto [what, tail] = SplitFirstToken(body);
    const std::string_view extra = Trim(tail);
    // A wrong or a trailing word is refused where it is; a missing one where
    // it was owed - at the `;`, or at the line's end where nothing follows
    // the verb.
    const auto byte = [&](std::string_view word) {
        const std::string_view whole = Trim(line);
        const std::string_view after = Trim(args);
        const char* at = !word.empty()    ? word.data()
                         : !after.empty() ? after.data()
                                          : whole.data() + whole.size();
        return " (byte " + std::to_string(at - line.data()) + ")";
    };
    if (!IEquals(what, "SESSION")) {
        return Refused(Status::InvalidArgument("RESET takes SESSION and nothing else" + byte(what)));
    }
    if (!extra.empty()) {
        return Refused(
            Status::InvalidArgument("RESET SESSION takes nothing after SESSION" + byte(extra)));
    }
    if (session.in_explicit_txn()) {
        return Refused(Status::InvalidArgument(
            "RESET SESSION is refused inside a transaction (byte " +
            std::to_string(Trim(line).data() - line.data()) +
            "): the session and the transaction are unchanged - COMMIT or ROLLBACK first"));
    }
    session.ResetToDefaults();
    DispatchOutcome out{"RESET SESSION", false};
    out.session_reset = true;
    return out;
}

DispatchOutcome CommandDispatcher::HandleSetIsolation(std::string_view args, Session& session) {
    auto [level_word, name] = SplitFirstToken(args);
    if (!IEquals(level_word, "LEVEL")) {
        return {"ERR expected LEVEL after SET ISOLATION", false};
    }
    auto parsed = txn::ParseIsolationLevel(Trim(name));
    if (!parsed.ok()) return Refused(parsed.status());

    // Applies to the *next* transaction, never the open one: changing what
    // a running transaction's read view means halfway through would make
    // its earlier statements unexplainable.
    if (session.in_explicit_txn()) {
        return {"ERR cannot change the isolation level inside a transaction", false};
    }
    session.set_isolation(parsed.value());
    return {std::string("SET isolation=") + txn::IsolationLevelName(parsed.value()), false};
}

// `SET DURABILITY {STRICT|GROUP|RELAXED}` - the session rung of §9's chain
// (protocol-wp.md P03).
//
// **Why this is not a `parser::Statement` arm**, which is what P03's row
// asks for. `SET ISOLATION LEVEL` and `SET CABIN_OPTIMIZER` were both built
// after that row was written, and neither reaches the parser: a session
// statement is routed here, on the tokens `DispatchInner` already split,
// and the AST has no `SET` arm for either. Adding one for `DURABILITY`
// alone would put a third session statement in a second place, so the
// engine would hold two models of what a session statement is and the
// grammar would describe one of them. P03's own acceptance survives that
// choice intact - "fingerprinting treats SET as non-pattern" is satisfied
// by a statement the fingerprinter never sees, which is the stronger
// version of the same guarantee (`FingerprintOf` excludes SET explicitly,
// and this spelling never gets that far).
//
// The class applies to the **next** transaction, never the open one, for
// `HandleSetIsolation`'s reason and one of its own: a transaction that has
// already logged writes under D3's window cannot be given D1's promise
// retroactively, because the window it spent is spent.
DispatchOutcome CommandDispatcher::HandleSetDurability(std::string_view args, Session& session) {
    auto parsed = wal::ParseDurabilityClass(Trim(args));
    if (!parsed.ok()) return Refused(parsed.status());
    if (session.in_explicit_txn()) {
        return {"ERR cannot change the durability class inside a transaction", false};
    }
    session.set_durability(parsed.value());
    return {std::string("SET durability=") + wal::DurabilityClassName(parsed.value()), false};
}

// `SET PRIORITY {TRANSACTIONAL|NORMAL|ANALYTIC|BACKGROUND}` - the session's
// level (BL-R8, `priority.hpp`), routed here for `HandleSetDurability`'s
// reason. It takes effect at the session's next transaction head, where the
// placer reads it, and in its next walk's slice; an open transaction stays
// where it is (BL-R1), so the statement is admitted inside one.
DispatchOutcome CommandDispatcher::HandleSetPriority(std::string_view line, std::string_view args,
                                                     Session& session) {
    const std::string_view word = Trim(args);
    // A missing level is refused at the line's end: `SplitFirstToken` hands
    // back a null view then, which is no position in `line`.
    const std::string at =
        " (byte " +
        std::to_string(word.empty() ? line.size()
                                    : static_cast<std::size_t>(word.data() - line.data())) +
        ")";
    auto parsed = ParsePriority(word);
    if (!parsed.ok()) {
        const Status s = parsed.status().WithMessage(parsed.status().message() + at);
        return Refused(s);
    }
    if (parsed.value() == Priority::kTransactional && session.role() != Role::kAdmin) {
        return {"ERR permission: SET PRIORITY transactional needs admin; this connection is " +
                    std::string(RoleName(session.role())) + at,
                false};
    }
    session.set_priority(parsed.value());
    return {"SET priority=" + std::string(PriorityName(parsed.value())), false};
}

// ---- Snapshots and the write scope ---------------------------------------

StatusOr<txn::LeasedSnapshot> CommandDispatcher::SnapshotFor(Session& session) {
    if (txn_ == nullptr) return txn::LeasedSnapshot{};  // sees everything, as before

    if (session.in_explicit_txn()) {
        // The statement boundary. Under READ COMMITTED this re-mints;
        // under REPEATABLE READ it is a no-op, and that one branch is the
        // whole difference between the levels.
        if (Status s = EnsureStatementBoundary(session); !s.ok()) return s;
        // No lease: the transaction is its own registration - `live_` is
        // what ReadHorizon() walks, and it holds this view until the
        // transaction resolves - or, for a `READ ONLY` one (CS), the lease
        // its session holds for the transaction's life.
        txn::LeasedSnapshot out;
        const Session::ReadOnlyTxn* ro = session.read_only_txn();
        out.snap = ro != nullptr ? txn::Snapshot{ro->view, &txn_->undo()}
                                 : txn_->SnapshotFor(*session.transaction());
        return out;
    }

    // Autocommit: a view over the committed state, owned by no
    // transaction, leased because that seam leases (manager.hpp says why,
    // and says plainly that
    // *this* holder's statement never parks with it: the dispatch path is
    // synchronous, and the statement drops this object before any wait).
    auto leased = txn::AutocommitSnapshot(txn_, statement_head_ns_);
    if (leased.ok()) session.NoteViewMinted(statement_head_ns_);
    return leased;
}

StatusOr<CommandDispatcher::WriteScope> CommandDispatcher::BeginWrite(
    Session& session, std::optional<txn::IsolationLevel> isolation) {
    WriteScope scope;
    scope.session = &session;
    if (txn_ == nullptr) return scope;  // no manager: kBootstrapXid, as before

    if (session.in_explicit_txn()) {
        // **The second line of CS-R1**, behind `DispatchInner`'s gate: a
        // route that reached a write scope past it - the KWP load stream
        // enters at `ExecuteInsert` - must not open one with no
        // transaction, which would write under `kBootstrapXid`.
        if (session.in_read_only_txn()) {
            ++read_only_write_refusals_;
            return Status::ReadOnlyTransaction(
                "a write is not admitted in a READ ONLY transaction (byte 0)");
        }
        scope.txn = session.transaction();
        scope.owned = false;
        if (Status s = EnsureStatementBoundary(session); !s.ok()) return s;
        // R6-5: where this statement's own writes begin in a trail that may
        // already hold earlier statements'. Taken after the statement
        // boundary, so a re-minted read view does not sit between the mark
        // and the writes it marks.
        statement_trail_mark_ = scope.txn->trail().size();
        if (after_write_scope_for_test_) after_write_scope_for_test_();
        return scope;
    }

    auto begun = txn_->Begin(isolation.value_or(session.isolation()), statement_head_ns_);
    if (!begun.ok()) {
        // DJ-S3: nothing is written before an owned scope opens, so a write
        // refused for a slot waits for one and runs again whole.
        if (txn_->InFlightFull()) slot_refused_ = true;
        return begun.status();
    }
    session.NoteViewMinted(statement_head_ns_);
    scope.txn = begun.value();
    scope.owned = true;
    if (after_begin_for_test_) after_begin_for_test_();
    // **EN-S2: the claim before the view.** A re-run of a statement refused
    // because the row's writer committed after its view takes that row's
    // claim first and then mints the view it runs under, so the view sees
    // the newest committed version and no writer can commit a newer one
    // before the walk's own claim, which this transaction then already
    // holds. A refusal that is a status - the cap, or the catalog moved
    // under the first intention - is the statement's, its transaction ended
    // here.
    //
    // **A claim refused here leaves nothing behind and spends nothing.** Its
    // wake registration is dropped at once: the walk asks the unit again in
    // this transaction, and a grant there erases this transaction's
    // registration unflipped - the table's release removes a holder and
    // wakes its waiters in two holds, and a grant between them takes the
    // registration out before the wake reaches it - so a block carrying
    // that slot would wait for the fault net (EN-S4's close found it: 1 s
    // stalls on a hot row at four and eight cores). The walk meets the
    // holder and registers its own wake if the unit is still held. And the
    // re-run, not having claimed first, gives back the statement's one
    // (`Session::claim_first_spent`), so a commit landing before the walk's
    // claim earns another claim-first re-run rather than the refusal; the
    // statement's fault net bounds them (`AwaitWriteBlock`).
    if (claim_first_.has_value()) {
        std::uint64_t blocker = 0;
        auto took = BorrowChain(scope, claim_first_->first, &blocker, claim_first_->second);
        if (!took.ok()) return AbortOwnedScope(scope, took.status());
        if (took.value()) {
            if (Status s = txn_->StartStatement(*scope.txn, statement_head_ns_); !s.ok()) {
                return AbortOwnedScope(scope, s);
            }
        } else {
            if (blocking_wake_.has_value()) {
                locks_->DropWake(blocking_wake_->key, blocking_wake_->slot);
                blocking_wake_.reset();
            }
            if (lock_wait_.has_value()) {
                locks_->DropWake(lock_wait_->key, lock_wait_->slot);
                lock_wait_.reset();
            }
            session.set_claim_first_spent(0);
        }
    }
    // An owned scope's trail starts empty, so this is 0 - written rather
    // than assumed, because the mark's meaning is "this statement's first
    // write" on both arms.
    statement_trail_mark_ = scope.txn->trail().size();
    if (after_write_scope_for_test_) after_write_scope_for_test_();
    return scope;
}

void CommandDispatcher::RefuseParkedWrite(DispatchOutcome& out, Session& session,
                                          const Status& refused, bool poison) {
    // **The wait ended badly and a mid-walk park still holds a scope open**
    // (AO-S3b). With no resume coming it is ended here, or never; through
    // `EndWrite`, so an owned scope aborts and releases and an explicit
    // transaction keeps its rows and poisons, like any failed statement.
    if (session.parked_write().has_value()) {
        const Session::ParkedWrite parked = *session.parked_write();
        session.clear_parked_write();
        WriteScope scope{parked.txn, parked.owned, &session};
        statement_trail_mark_ = parked.trail_mark;
        if (Status s = EndWrite(session, scope, refused); !s.ok() && logging(LogLevel::kWarn)) {
            log_->Warn("lock", "the scope of a refused mid-walk write did not end cleanly: " +
                                   s.message());
        }
    }
    out.parked_mid_walk = false;
    // A wait refused before it parked - the victim, or the net read at the
    // loop's top - still holds its unit's registration (AX-S2b).
    if (out.write_block.has_value() && out.write_block->slot != nullptr) {
        locks_->DropWake(out.write_block->key, out.write_block->slot);
    }
    out.write_block.reset();
    out.response = ErrorReply(refused);
    // The carried status, not only the rendered line - see the declaration.
    out.status = refused;
    // The poison `EndWrite` withheld while the wait was still possible.
    // Inside an explicit transaction this is a failed statement like any
    // other and the client must ROLLBACK; in autocommit the scope was
    // already unwound.
    if (poison && session.in_explicit_txn()) session.Poison();
    if (logging(LogLevel::kWarn)) log_->Warn("lock", refused.message());
}

void CommandDispatcher::NoteBlockingWriter(const txn::Transaction* waiter, std::uint64_t trx,
                                           std::uint64_t tuple_key, RepeatableReadWait rerun) {
    if (!may_park_ || clock_ == nullptr || txn_ == nullptr) return;
    // A relation-level refusal already parked this statement on the table's
    // slot (`BorrowChain`); a second wait on the same statement would be
    // one the outcome cannot carry.
    if (lock_wait_.has_value()) return;
    // **A holder the refusing unit's wake names is waited for even when it
    // is no longer in flight** (B6, AY-S3; `raft-marks-2026-09-29.md` §13).
    // A decide retires the transaction before it releases its borrows, so a
    // first encounter inside that window meets a unit still held by a
    // transaction `IsInFlight` calls decided. The refused ask has registered
    // its wake on that unit (`BorrowChain`), and the release flips it -
    // already, or imminently - so the park ends at the release rather than
    // the statement being refused for a wait that was about to end. A holder
    // with no wake behind it keeps the poll's test: nothing would flip a
    // slot for it, and a decided one has nothing left to wait for. A row
    // probe's granted wake (`WaitForRowWriter`) names a released holder the
    // same way: its re-run is at once, or at the ceiling's lift.
    const bool woken_at_release = blocking_wake_.has_value() && blocking_wake_->holder == trx;
    if (!woken_at_release && !txn_->IsInFlight(trx)) return;
    // The two guards the declaration argues for. A null `waiter` is
    // autocommit before its transaction is opened: it holds nothing and
    // will mint a fresh view, so both tests pass vacuously.
    if (waiter != nullptr) {
        // **Without a detector only a waiter holding nothing may wait**
        // (AO-S3): no cycle can then form. With a lock table the edge is
        // recorded before the park and a closing one is refused (AO-S4a).
        if (locks_ == nullptr && !waiter->trail().empty()) return;
        // A repeatable-read waiter is not parked where the re-run is futile
        // (`kFutile`: the holder wrote the row, whose commit its view cannot
        // see, or the site cannot tell). A holder of a unit that wrote
        // no version of the row is waited for (AO-S6d, item 17); if it
        // writes the row meanwhile the re-run is refused first-updater-wins
        // - the operator's ruling of 2026-09-09.
        if (waiter->isolation() == txn::IsolationLevel::kRepeatableRead &&
            rerun == RepeatableReadWait::kFutile) {
            return;
        }
    }
    blocking_writer_ = trx;
    blocked_tuple_key_ = tuple_key;
}

std::optional<Status> CommandDispatcher::BorrowRelationForDdl(txn::Transaction* holder,
                                                              catalog::Oid oid, bool poisons,
                                                              txn::LockMode mode) {
    if (locks_ == nullptr || holder == nullptr) return std::nullopt;

    // AR2 §3's DDL row: **the relation, `X`, for the DDL transaction**. It
    // meets a positioned reader's `IS` (AO-R12) and every writer's `IX`
    // (AT-S5e) by the intention rule, so no unit below it is looked at.
    const txn::LockKey unit = txn::LockKey::Relation(oid);
    std::uint64_t blocker = 0;
    txn::LockWake wake;
    // A wake is registered only where there is a reactor to park on - the
    // same condition every other wait in this file records under. Without
    // it the honest answer is the refusal itself, which is what a
    // synchronous `Dispatch()` has always had.
    auto took = locks_->TryAcquire(holder->id(), unit, mode, holder->borrows(), &blocker,
                                   may_park_ ? &wake : nullptr);
    if (!took.ok()) return took.status();
    if (took.value()) return std::nullopt;
    if (wake.slot != nullptr) {
        lock_wait_ =
            DispatchOutcome::LockWait{wake.key, blocker, std::move(wake.slot), poisons, mode};
    }
    // Retryable, and it says who rather than what to do: a client that
    // reached this over the synchronous path has the same recourse it has
    // for any conflict, and one that reached it over `DispatchAsync` never
    // sees it - the wait above swallows it and runs the statement again.
    return RelationHeld(oid, blocker);
}

std::uint64_t CommandDispatcher::NextReadHolder() noexcept {
    if (locks_ == nullptr) return 0;
    return ReadHolderId(core_id_, ++read_borrow_seq_);
}

void CommandDispatcher::TakeLockWait(std::optional<DispatchOutcome::LockWait>& into,
                                     DispatchOutcome::LockWait wait) {
    // The declaration carries the argument. Here only the order matters:
    // the outgoing registration is dropped **before** the new one is
    // installed, so a throw or an early return cannot leave two live -
    // unless it is the same slot: `TryAcquire` hands a same-key re-ask the
    // registration it already holds, and dropping that would erase the one
    // being kept and leave the wait on a slot nobody flips.
    if (into.has_value() && locks_ != nullptr && into->slot != wait.slot) {
        locks_->DropWake(into->key, into->slot);
    }
    into = std::move(wait);
}

StatusOr<bool> CommandDispatcher::BorrowChain(const WriteScope& scope,
                                             const txn::LockKey& unit,
                                             std::uint64_t* blocker, txn::LockMode mode) {
    if (locks_ == nullptr || scope.txn == nullptr) return true;
    txn::LockHoldings& holdings = scope.txn->borrows();
    const std::uint64_t id = scope.txn->id();

    // **The cap refuses the statement** (AO-S6c-c, AO-R10: a cap refuses
    // and never truncates). The ledger decides who may write, so a
    // truncated one would leave rows with no fence and no wait, silently.
    //
    // The detail is recorded rather than attached: a `Status` carries none,
    // so `DispatchOutcome::resource_detail` is how `kLockCap` reaches the
    // session that builds the wire error.
    const auto refused = [this](const Status& cap) -> Status {
        ++borrow_cap_stops_;
        last_refusal_ = cap;
        last_refusal_detail_ = static_cast<std::uint16_t>(wire::ResourceDetail::kLockCap);
        if (logging(LogLevel::kWarn)) {
            log_->Warn("lock", "core " + std::to_string(core_id_) +
                                   " refused a statement at max_locks_per_txn: " + cap.message());
        }
        return cap;
    };  // `Status`, not `StatusOr<bool>`: the cap has no granted arm to report.

    // **No unit without the intention above it.** `lock_table.hpp` states
    // the obligation and states its failure mode: a unit borrowed under a
    // relation entry this transaction has no `IX` on is invisible to a
    // relation-level ask, so the table answers a later `S`/`X` at the
    // relation "free" while a key beneath it is held - a wrong answer
    // given quietly rather than a refusal.
    //
    // **And the one ask here a DDL refuses** (AT-S5e). A relation `X` -
    // `DROP TABLE`, `CREATE`/`DROP INDEX`, a `CREATE ASSERTION`'s build -
    // refuses this `IX`, and that holder may be on any core. A refusal
    // here parks on the table's own slot, flipped by the release from
    // whichever core releases and followed by a kick -
    // `BorrowRelationForDdl`'s wait, from the other side.
    //
    // **`IS` over a shared unit** (D9(a), AY-S5): a foreign key's parent row
    // is read and held, not written, so the relation above it is declared
    // for reading - which a DDL's `X` refuses all the same (AY-Q4), and
    // another writer's `IX` does not.
    const txn::LockKey relation = txn::LockKey::Relation(unit.rel_oid);
    const txn::LockMode intention = mode == txn::LockMode::kShared
                                        ? txn::LockMode::kIntentionShared
                                        : txn::LockMode::kIntentionExclusive;
    // The first hold that covers this intention, not the first of any mode:
    // a transaction whose foreign-key parent read took this relation's `IS`
    // and which now writes it is a first writer all the same (CI §3.5 A3).
    const bool first_intention = !holdings.HoldsCovering(relation, intention);
    txn::LockWake wake;
    auto rel = locks_->TryAcquire(id, relation, intention, holdings, blocker,
                                  may_park_ ? &wake : nullptr);
    if (!rel.ok()) return refused(rel.status());
    if (!rel.value()) {
        if (wake.slot != nullptr) {
            TakeLockWait(lock_wait_, DispatchOutcome::LockWait{wake.key, *blocker,
                                                               std::move(wake.slot), true,
                                                               intention});
        }
        return false;
    }
    // **The first intention is where the statement's memo has to be
    // current** (AT-S5e). The memo was settled at the task
    // boundary, and the `IX` is asked later - after the resolution, and for
    // a per-row write after a walk - so a `CREATE INDEX` or a `CREATE
    // ASSERTION` could take the relation `X`, publish and release in
    // between, leaving this statement to write rows into a relation whose
    // new index or assertion it never resolved. From this grant on no DDL
    // can take the relation `X` until this transaction decides, so the word
    // unmoved here is the proof. An online `CREATE INDEX` (CI-S2) holds only
    // `IS` and announces its index while writers run, so it snapshots the
    // relation's `IX` holders after its own word move (CI-R2): either this
    // grant is in that snapshot, or this load sees the moved word. Moved,
    // the statement has written nothing
    // under the relation yet and runs again through a boundary that
    // re-resolves - parked on a slot already flipped, so the re-run is
    // immediate. Conservative: any catalog write anywhere moves the word.
    if (first_intention && !catalog_.MemoIsCurrent()) {
        if (may_park_) {
            auto flipped = std::make_shared<txn::LockWaitSlot>();
            flipped->ready.store(true, std::memory_order_release);
            TakeLockWait(lock_wait_, DispatchOutcome::LockWait{relation, /*holder=*/0,
                                                               std::move(flipped), true,
                                                               intention});
        }
        return Status::TxnConflict("relation oid " + std::to_string(unit.rel_oid) +
                                   ": the catalog changed between this statement's resolution "
                                   "and its first write to the relation; it runs again against "
                                   "the current schema");
    }
    // A relation unit asks for the intention alone: it is a writer
    // declaring the relation it is about to write (`InsertParsed`), never a
    // DDL's claim on the object, which asks the table itself
    // (`BorrowRelationForDdl`) because it needs its own wait.
    if (unit.unit == txn::LockUnit::kRelation) return true;
    // **With a wake, where the statement can park** (AX-S2b): a refusal
    // leaves a registration so the holder's release kicks this core, which
    // the row wait - `NoteBlockingWriter`'s - had nothing of until then.
    // Kept on `blocking_wake_`, where the statement's end either hands it to
    // the wait or drops it.
    //
    // **On the unit that refused, which since AY-S2 need not be `unit`**: a
    // declared range refused by a row's `X`, or a row refused by a range
    // fence, is found by the table's verify in another unit's entry and is
    // registered there (`lock_table.hpp`, `AcquireResult::wake`). Until
    // then that refusal came back with no slot and the wait was a poll of
    // `IsInFlight` that no release kicked.
    txn::LockWake unit_wake;
    auto under = locks_->TryAcquire(id, unit, mode, holdings, blocker,
                                    may_park_ ? &unit_wake : nullptr);
    if (!under.ok()) return refused(under.status());
    if (!under.value() && unit_wake.slot != nullptr) {
        TakeLockWait(blocking_wake_, DispatchOutcome::LockWait{unit_wake.key, *blocker,
                                                               std::move(unit_wake.slot), true,
                                                               mode});
    }
    return under.value();
}

CommandDispatcher::TupleKeyWindow CommandDispatcher::FoldTupleKeyWindow(
    const catalog::TableAccess& access, const std::vector<parser::Condition>& where) const {
    TupleKeyWindow w;
    w.hi = kIdSpaceEnd;
    // No tuple key to compare against: nothing folds, and a caller refusing what
    // did not fold must see that (BH-S3's review, C4).
    if (access.schema.columns.empty()) {
        if (!where.empty()) w.unfolded = &where.front();
        return w;
    }
    // The first conjunct the fold could not read, which a caller may refuse.
    const auto unread = [&w](const parser::Condition& cond) {
        if (w.unfolded == nullptr) w.unfolded = &cond;
    };

    for (const parser::Condition& cond : where) {
        if (cond.kind == parser::PredicateKind::kBetween) {
            // The one kind `TupleKeyLiteral` deliberately declines, because it
            // carries two bounds rather than one. Its own guards, in the
            // same order and for the same reasons.
            if (cond.rhs_kind != parser::RhsKind::kLiteral ||
                cond.val.type != parser::ValueType::kInt ||
                cond.val_high.type != parser::ValueType::kInt || cond.val.int_val < 0 ||
                cond.val_high.int_val < 0 || parser::IntLiteralWrapped(cond.val) ||
                parser::IntLiteralWrapped(cond.val_high) ||
                !NamesTupleKey(access.schema, cond.col.name)) {
                unread(cond);
                continue;
            }
            // Inclusive at both ends (`ast.hpp`), and a range lock is half-open.
            w.lo = std::max(w.lo, static_cast<std::uint64_t>(cond.val.int_val));
            w.hi = std::min(w.hi, static_cast<std::uint64_t>(cond.val_high.int_val) + 1);
            w.bounded = true;
            continue;
        }
        const std::optional<std::uint64_t> v = TupleKeyLiteral(access, cond);
        if (!v.has_value()) {
            unread(cond);
            continue;
        }
        switch (cond.op) {
            case parser::CompareOp::kEq:
                w.lo = std::max(w.lo, *v);
                w.hi = std::min(w.hi, *v + 1);
                w.bounded = true;
                break;
            case parser::CompareOp::kGt:
                w.lo = std::max(w.lo, *v + 1);
                w.bounded = true;
                break;
            case parser::CompareOp::kGte:
                w.lo = std::max(w.lo, *v);
                w.bounded = true;
                break;
            case parser::CompareOp::kLt:
                w.hi = std::min(w.hi, *v);
                w.bounded = true;
                break;
            case parser::CompareOp::kLte:
                w.hi = std::min(w.hi, *v + 1);
                w.bounded = true;
                break;
            // `kNeq` names no window, and the two null tests name no id at
            // all. Left per-row rather than widened to the relation: a
            // predicate that does not bound the tuple key is exactly the shape the
            // mark leaves alone.
            case parser::CompareOp::kNeq:
            case parser::CompareOp::kIsNull:
            case parser::CompareOp::kIsNotNull:
            case parser::CompareOp::kLike:  // never flat (BU-S2); refused all the same
                unread(cond);
                break;
        }
    }
    return w;
}

std::optional<txn::LockKey> CommandDispatcher::DeclaredWriteBorrow(
    const catalog::TableAccess& access, const std::vector<parser::Condition>& where) const {
    if (locks_ == nullptr || access.schema.columns.empty()) return std::nullopt;

    // No predicate at all: the statement touches every row of the
    // relation, so **the whole id space** is what it declares.
    //
    // Not the relation *unit* (AO-S6e-b): that is the relation as an
    // **object** - what DDL claims and a positioned reader's `IS` covers -
    // while a write's claim is over **keys**, and on the relation entry it
    // would conflict with every reader's `IS` for rows MVCC already answers.
    if (where.empty()) return txn::LockKey::Range(access.oid, 0, kIdSpaceEnd);

    // Otherwise, the tuple key window the conjuncts name - if they name one.
    //
    // **The vector is an AND-list**, so a conjunct the fold cannot read can
    // only remove rows from the set, never add one: the window derived from
    // the tuple key conjuncts alone is a *superset* of what the statement writes,
    // and a borrow over a superset covers every row written. That is what
    // makes it sound to ignore `WHERE name = 'x'` sitting beside
    // `WHERE id < 50` - `unfolded` is `PURGE`'s question, not this one's.
    const TupleKeyWindow window = FoldTupleKeyWindow(access, where);
    const std::uint64_t lo = window.lo;
    const std::uint64_t hi = window.hi;
    if (!window.bounded) return std::nullopt;
    // An empty window writes nothing, so there is nothing to declare.
    if (lo >= hi) return std::nullopt;
    // **A window of one key stays per-row**: a fence would raise the
    // relation's fence counter and send every other writer through the
    // all-partition scan AO-R3 keeps them out of, for `WHERE id = k`.
    if (hi - lo <= 1) return std::nullopt;
    // `WHERE id >= 0` borrows as no `WHERE` does: a range, not the relation.
    return txn::LockKey::Range(access.oid, lo, hi);
}

Status CommandDispatcher::HeldByHolder(std::uint64_t tuple_key, std::uint64_t holder) {
    // `HolderName`, because a holder is not always a transaction: a read
    // borrow holds under an id of its own (AO-S6e-b).
    return Status::TxnConflict("row id=" + std::to_string(tuple_key) + " is held by " +
                               HolderName(holder));
}

std::optional<Status> CommandDispatcher::BorrowOrWait(const WriteScope& scope,
                                                      const txn::LockKey& unit,
                                                      RepeatableReadWait rerun,
                                                      txn::LockMode mode,
                                                      FunctionRef<Status()> before_wait) {
    std::uint64_t blocker = 0;
    auto took = BorrowChain(scope, unit, &blocker, mode);
    if (!took.ok()) return took.status();
    if (took.value() || blocker == 0) return std::nullopt;
    // Refused at the relation: parked on the slot `BorrowChain` registered,
    // not on the holder's decide - see there. (A relation unit is only ever
    // refused there; a narrower one refused there on a path that cannot
    // park is named by its rows below, which a DDL holding the relation
    // does hold.)
    //
    // **Tested by the unit the wait names, not by a wait existing**
    // (AT-S5f). A statement asks more than one relation's intention - its
    // own, and since AY-S5 each foreign key's parent relation - so a wait
    // left by one ask is not evidence about another: a presence test would
    // name the wrong relation and skip the `NoteBlockingWriter` a narrower
    // refusal owes. `BorrowChain` installs a relation unit and nothing
    // else, so the key is exactly the question this line means to ask.
    const bool refused_at_relation = lock_wait_.has_value() &&
                                     lock_wait_->key.unit == txn::LockUnit::kRelation &&
                                     lock_wait_->key.rel_oid == unit.rel_oid;
    if (refused_at_relation || unit.unit == txn::LockUnit::kRelation) {
        return RelationHeld(unit.rel_oid, blocker);
    }
    // **A refusal of a narrower unit that is not to become a wait**
    // (AO-S6c-c's rule; a named key's judgement since BD-R5): the caller's
    // judgement, asked before anything records it as one. The
    // unit's registration goes at the statement's end, which drops a wake no
    // blocker carries. A relation refusal above stays a wait: the relation's
    // holder decides whether the statement can resolve at all.
    if (before_wait) {
        if (Status final_answer = before_wait(); !final_answer.ok()) return final_answer;
    }

    // **A refused borrow stops the write** (AO-S6c-c). An insert has no
    // header to judge, so without this a range fence (item 14's declared
    // unit) would guard against rows that exist and not rows that appear.
    //
    // `NoteBlockingWriter` is the recorder every other wait in this file
    // uses and carries the same conditions - it records nothing outside
    // `DispatchAsync`'s `may_park_`, so a synchronous dispatch still gets
    // the plain refusal rather than a park nothing would resume.
    //
    // **`rerun` comes from the caller and not from `unit`** (AO-S6d,
    // item 17). The unit asked for says nothing about who refused it: an
    // `INSERT` asks for a tuple and a range fence is what stops it, and a
    // declared range can be stopped by a tuple holder that wrote the row.
    //
    // A key unit's interval is a hash, not tuple keys (BX-R3), so it names
    // no row to the wait and none to the client.
    if (unit.unit == txn::LockUnit::kIndexKey) {
        NoteBlockingWriter(scope.txn, blocker, /*tuple_key=*/0, rerun);
        return Status::TxnConflict("a key of a unique index of relation oid " +
                                   std::to_string(unit.rel_oid) + " is being written by " +
                                   HolderName(blocker));
    }
    NoteBlockingWriter(scope.txn, blocker, unit.lo, rerun);
    if (unit.unit == txn::LockUnit::kTuple) return HeldByHolder(unit.lo, blocker);
    return Status::TxnConflict("rows id=[" + std::to_string(unit.lo) + ", " +
                               std::to_string(unit.hi) + ") are held by " + HolderName(blocker));
}

void CommandDispatcher::UniqueKeyHolds::Release() {
    if (!units_.empty() && locks_ != nullptr && txn_ != nullptr) {
        locks_->ReleaseIf(txn_->id(), txn_->borrows(), [&](const txn::LockHoldings::Held& h) {
            return std::find(units_.begin(), units_.end(), h.key) != units_.end();
        });
    }
    units_.clear();
}

CommandDispatcher::UniqueKeysOfRow CommandDispatcher::UniqueKeysOf(
    const catalog::TableAccess& ta, std::span<const parser::AstValue> values,
    std::uint16_t first_col_pos, std::span<const parser::AstValue> previous) {
    UniqueKeysOfRow out;
    for (const catalog::TableAccess::IndexRef& ix : ta.indexes) {
        // A heap's Keystone index is unique by its key's own placement
        // check, under the row's unit (DN), never by this one's.
        if (!ix.unique || ix.keystone) continue;
        auto key = exec::EncodeUniqueKey(ta, ix, values, first_col_pos, previous);
        // **A key that does not encode is not checked**: the row cannot be
        // written with it - the row's own encode refuses a NULL in a NOT NULL
        // column or a mistyped literal, and the index append any value its
        // encoder refuses - so the write keeps the refusal it always had,
        // with its own wording and byte, rather than the key encoder's.
        if (!key.ok()) return UniqueKeysOfRow{};
        if (key.value().has_value()) out.emplace_back(&ix, std::move(*key.value()));
    }
    return out;
}

std::optional<Status> CommandDispatcher::CheckUniqueKeys(const WriteScope& scope,
                                                         const catalog::TableAccess& ta,
                                                         const UniqueKeysOfRow& keys,
                                                         std::uint64_t self,
                                                         UniqueKeyHolds& holds) {
    for (const auto& [ix, key] : keys) {
        // The refusal's byte: the first key value the statement wrote. A key
        // column an UPDATE did not assign carries 0, a decoded value's.
        std::uint32_t byte = 0;
        for (const parser::AstValue& v : key.values) {
            if (v.byte_offset != 0) {
                byte = v.byte_offset;
                break;
            }
        }
        auto verdict = CheckUniqueKeyLatest(scope, ta, *ix, key, self, holds);
        if (!verdict.ok()) return verdict.status();
        if (verdict.value().kind == exec::UniqueVerdict::Kind::kHeld) {
            return exec::UniqueViolation(ta, *ix, key, verdict.value().tuple_key, byte);
        }
    }
    return std::nullopt;
}

StatusOr<exec::UniqueVerdict> CommandDispatcher::CheckUniqueKeyLatest(
    const WriteScope& scope, const catalog::TableAccess& ta,
    const catalog::TableAccess::IndexRef& ix, const exec::UniqueKey& key, std::uint64_t self,
    UniqueKeyHolds& holds) {
    // The unit before the check, held until the row's entry is in
    // (BX-Q2 (a)): two writers of one key cannot both find it free.
    // `kCapable`: the check reads latest state, never the waiter's view,
    // so a repeatable-read re-run is not futile.
    const txn::LockKey unit = exec::UniqueKeyUnit(ta, ix, key);
    if (std::optional<Status> held =
            BorrowOrWait(scope, unit, RepeatableReadWait::kCapable)) {
        return *held;
    }
    holds.Add(unit);

    // A busy writer that decided between the check and here is asked
    // again rather than waited for: nothing would flip a wait on a
    // transaction that is gone. Bounded, since each round is a decide.
    StatusOr<exec::UniqueVerdict> verdict = exec::UniqueVerdict{};
    for (int round = 0; round < kUniqueCheckRounds; ++round) {
        const txn::ReadView view = txn_ != nullptr
                                       ? txn_->MintCheckView(WriterId(scope))
                                       : txn::ReadView::Everything();
        verdict = exec::CheckUniqueKey(page_store_, ta, ix, key, view, self);
        if (!verdict.ok()) return verdict.status();
        if (verdict.value().kind != exec::UniqueVerdict::Kind::kBusy ||
            txn_->IsInFlight(verdict.value().writer)) {
            break;
        }
    }
    switch (verdict.value().kind) {
        case exec::UniqueVerdict::Kind::kFree:
        case exec::UniqueVerdict::Kind::kHeld:
            return verdict;
        case exec::UniqueVerdict::Kind::kBusy:
            // Its decide answers: a commit makes the key held, a rollback
            // frees it (BX-Q3 (a)). Waited for where nothing of the
            // statement is written yet; refused where something is.
            //
            // **On the named row's wake**: the key unit is this writer's
            // own, so nothing it asked was refused, and the holder is known
            // only by the row's header. The row's probe parks on the unit
            // the holder writes it under, whose release kicks this core.
            //
            // A writer that has released but sits above the check view's
            // ceiling still answers busy here; the probe's grant arm waits
            // for the ceiling.
            WaitForRowWriter(scope, ta.oid, verdict.value().tuple_key, verdict.value().writer);
            return Status::TxnConflict(exec::UniqueKeyText(ta, ix, key) +
                                       " is being written by " +
                                       HolderName(verdict.value().writer) + " in tuple key " +
                                       std::to_string(verdict.value().tuple_key));
    }
    return Status::Corruption("a unique check answered a verdict it has no kind for");
}

Status CommandDispatcher::CheckWriteConflictBlocking(const WriteScope& scope, std::uint64_t cur,
                                                     std::uint64_t tuple_key,
                                                     std::uint64_t& blocker,
                                                     const std::optional<txn::LockKey>& unit,
                                                     txn::LockMode mode) {
    Status verdict = txn_->CheckWriteConflict(*scope.txn, cur, tuple_key);

    // **A writer that committed after this `READ COMMITTED` statement's view
    // is answered by one re-run that claims the row first** (EN-S2,
    // `txn.md` §5). The claim was granted (`blocker` 0) and the row's writer
    // has decided, so nothing is to be waited for; refused here, the
    // statement could lose the same race on every retry - the other core's
    // whole statement fitting between this one's view and its claim. The
    // re-run takes the claim before it mints its view (`BeginWrite`), so no
    // writer can commit a newer version of the row between the two, and it
    // judges the row on the newest committed version. Recorded only where a
    // re-run is possible and not yet spent - `Session::claim_first_spent`,
    // so no wait that re-dispatches the statement renews it - **and only
    // while the statement has written nothing**: `EndWrite` would drop the
    // note from one that wrote a row, but the walk stops on a noted blocker
    // first and parks mid-walk (`ParkedOutcome`), and the "re-run" would be
    // a resume under the old view, refused again. Only with a lock table:
    // without one there is no claim to take first. `REPEATABLE READ` keeps
    // the refusal: its view is the transaction's. **And, in autocommit,
    // only for a starving session** (`kClaimFirstAfterLosses`). An explicit
    // transaction already holds the row's claim from this attempt, so its
    // re-run is no handoff and is taken at once.
    if (!verdict.ok() && blocker == 0 && unit.has_value() && locks_ != nullptr &&
        may_park_ && clock_ != nullptr && !lock_wait_.has_value() &&
        scope.txn->trail().size() == statement_trail_mark_ &&
        scope.session->claim_first_spent() != parking_statement_ &&
        scope.txn->isolation() == txn::IsolationLevel::kReadCommitted &&
        !txn_->IsInFlight(cur)) {
        Session& loser = *scope.session;
        if (scope.owned && loser.committed_after_view_losses() < kClaimFirstAfterLosses) {
            loser.set_committed_after_view_losses(loser.committed_after_view_losses() + 1);
            return verdict;
        }
        blocking_writer_ = cur;
        blocked_tuple_key_ = tuple_key;
        blocked_claim_first_.emplace(*unit, mode);
        blocker = cur;
        return verdict;
    }

    // **A refused borrow is a conflict in its own right** (AO-S6c-b). The
    // MVCC check answers about the row's last *writer* and is silent about
    // a transaction holding a **range** over the key that has not reached
    // the row yet - the lost update item 14's coarse units prevent.
    //
    // The message follows `CheckWriteConflict`'s, which `txn/manager.cpp`
    // calls part of the wire contract rather than a diagnostic: same shape,
    // and it names the holder rather than the writer because that is who
    // the client is waiting for.
    if (verdict.ok() && blocker != 0) verdict = HeldByHolder(tuple_key, blocker);
    if (verdict.ok()) return verdict;
    // **The row is held by an undecided writer, so the statement waits
    // instead of refusing** (AO-S3; AR2-A §1: a client retry loop is a
    // wait in the wrong place). Noted, not acted on: this is inside a page
    // span and a row callback, so `DispatchAsync` waits on the statement
    // once it is known that nothing was written.
    //
    // **The blocker is not a diagnostic**: it tells `EndWrite` to withhold
    // the poison, so recording one nothing will re-run would leave a failed
    // transaction committable (§6). `NoteBlockingWriter` holds every
    // condition on recording it.
    //
    // **The holder is the table's where the table names one, the header's
    // where it does not** (AO-S6c-b): the table names range holders the
    // header cannot. Still a union because a dispatcher with no lock table
    // grants every borrow vacuously, and reading the table alone would
    // delete its waits (`WithoutATableTheNarrowGuardIsWhatKeepsTheStageSafe`).
    //
    // Written back rather than kept local, because the write sites tell
    // this row's own recording from a leftover on the same member by
    // comparing against it - and what they must compare against is the
    // holder that was recorded, not the half of it the table supplied.
    //
    // **And the role is read before the fallback overwrites it**
    // (AO-S6d, item 17): a blocker the table named that is not `cur` is a
    // holder of a unit over this key which has written no version of it,
    // and that is the one case a repeatable-read waiter may wait on. Where
    // the table named nobody the blocker *becomes* `cur`, which is the
    // row's own writer and the case the exclusion still covers.
    const RepeatableReadWait rerun = (blocker != 0 && blocker != cur)
                                         ? RepeatableReadWait::kCapable
                                         : RepeatableReadWait::kFutile;
    if (blocker == 0) blocker = cur;
    NoteBlockingWriter(scope.txn, blocker, tuple_key, rerun);
    return verdict;
}

Status CommandDispatcher::EndWrite(Session& session, WriteScope& scope, const Status& result) {
    if (scope.txn == nullptr) {
        // No manager: every statement is its own transaction under
        // kBootstrapXid, and this is its end - so its assertion
        // reservations settle here, exactly as a real transaction's do
        // below. One statement at a time per registry is what makes the shared
        // id safe.
        if (result.ok()) {
            enforcer_->CommitTxn(catalog::kBootstrapXid);
            return Status::OK();
        }
        return enforcer_->AbortTxn(page_store_, wal_, catalog::kBootstrapXid);
    }

    // **R6-5: was this refusal one a wait could get past, and is the
    // statement still re-runnable?** Both halves, decided here because this
    // is the one place that sees the scope's trail after the statement ran.
    // A statement that wrote rows before it hit the conflict is not
    // re-runnable at any price - re-applying `SET v = v + 1` to the rows it
    // did write would be a second increment - so the blocker is dropped and
    // the client gets the conflict now. Only a statement that wrote nothing
    // reaches `DispatchAsync`'s wait.
    // (`scope.txn` is non-null here: the no-manager arm returned above.)
    if (blocking_writer_ != 0 &&
        (result.ok() || scope.txn->trail().size() != statement_trail_mark_)) {
        ClearBlocker();
    }
    // **And the relation-lock wait (AO-S6e-b), on the same test**, its
    // registration dropped with it so it cannot outlive a statement that
    // will not be re-run.
    if (lock_wait_.has_value() &&
        (result.ok() || scope.txn->trail().size() != statement_trail_mark_)) {
        if (locks_ != nullptr) locks_->DropWake(lock_wait_->key, lock_wait_->slot);
        lock_wait_.reset();
    }
    // **A structural refusal from a statement that wrote nothing is re-run**
    // (BA-S14): `DispatchAsync` and `Dispatch` wait a turn and run it again,
    // so it does not poison - the refusal that ends the re-runs does, there.
    // Any other end - rows written (BA-R11's "who it reaches"), or a caller
    // that re-runs nothing (`ExecuteInsert`, `RefuseParkedWrite`) - clears
    // the note, so the refusal is answered as before. Not
    // a test on `result`'s code: the write paths hand this an
    // `InvalidArgument` verdict built from the rendered line.
    const bool structural_rerun = (may_park_ || reruns_structural_) && !result.ok() &&
                                  storage::StructuralRefusalNoted() &&
                                  scope.txn->trail().size() == statement_trail_mark_;
    if (!structural_rerun) storage::ClearStructuralRefusal();
    // **A pool refusal before the statement wrote a row is re-run** (DX-S2),
    // on the same test, by `DispatchAsync` only: a synchronous dispatcher
    // has nowhere to wait and keeps the refusal (DX §2.3). A statement that
    // wrote rows keeps it too (DX-R1). **So does an explicit transaction
    // holding an assertion reservation** (`[quiet-wrong]`): a `DELETE`
    // reserves its row's departure outside any no-refuse window and before
    // its trail entry, so a refusal at its undo append - or at a second
    // assertion's chain - leaves a reservation the trail does not show, and
    // the re-run would reserve the departure again, kept by the `COMMIT`. An
    // owned scope's abort unwinds it, so autocommit re-runs.
    pool_refused_ = may_park_ && !result.ok() && storage::PoolRefusalNoted() &&
                    scope.txn->trail().size() == statement_trail_mark_ &&
                    (scope.owned || !enforcer_->HasPending(scope.txn->id()));
    storage::ClearPoolRefusal();
    const bool rerun_due = structural_rerun || pool_refused_;

    if (!scope.owned) {
        // Inside an explicit transaction. A failure does **not** unwind:
        // failure atomicity is per transaction, not per statement (section
        // 6), so the rows already written stay and the client must
        // ROLLBACK. That is the deviation from SQL savepoints would close.
        // An assertion violation poisons like any other write failure (the
        // AS9 resolution, assertion.md §4.4); the statement's
        // reservations stay pending and ROLLBACK's hook unwinds them with
        // everything else.
        //
        // **The failures that do not poison yet**: a write refused by an
        // undecided holder before it wrote anything (R6-5), a refused
        // relation borrow (AO-S6e-b), and a structural refusal due a re-run
        // (BA-S14). The transaction is as it was, and poisoning would turn
        // the wait `DispatchAsync` is about to take into a forced ROLLBACK;
        // the refusal that ends the wait poisons like any other.
        if (!result.ok() && blocking_writer_ == 0 && !lock_wait_.has_value()) {
            if (rerun_due) {
                structural_poison_withheld_ = true;
            } else {
                session.Poison();
            }
        }
        return Status::OK();
    }

    // Autocommit: this statement is the whole transaction, so behaviour
    // here *is* statement-atomic - reservations included, on both arms.
    if (!result.ok()) {
        // **Given up to wait, or failed** (DF-Q13 (a)): a blocker, a lock
        // wait or a structural re-run still standing here is a statement
        // that wrote nothing and is about to wait or run again - the tests
        // above dropped each where it wrote a row.
        const bool waits = blocking_writer_ != 0 || lock_wait_.has_value() || rerun_due;
        return AbortOwnedScope(scope, /*reported=*/Status::OK(),
                               waits ? stats::TxnEnd::kWaitAbort : stats::TxnEnd::kAbort);
    }

    // The reservations commit by dropping the pending set (§6.2 step 4,
    // CK-R2), **once the commit record is in the log** (CL-R5), so a commit
    // that fails first leaves the set for `AbortOwnedScope`'s `AbortTxn`, and a
    // checkpoint before the record lists it (CL-R1).
    const std::uint64_t committing_id = scope.txn->id();
    const auto commit_reservations = [this, committing_id] {
        enforcer_->CommitTxn(committing_id);
    };
    const bool deferred = DefersCommit(committing_id);
    auto committed = deferred ? txn_->CommitDeferred(*scope.txn, commit_reservations)
                              : txn_->Commit(*scope.txn, effective_durability_, commit_reservations);
    if (!committed.ok()) {
        return AbortOwnedScope(scope, committed.status());
    }
    // The session's next statement mints no snapshot below this (BA-R1c).
    session.set_acknowledged_commit_lsn(committed.value());
    session.set_committed_after_view_losses(0);  // `kClaimFirstAfterLosses`
    if (deferred) {
        // Parked before its publish (BA-S7 part 2; `CommitLocal` says how).
        DeferCommit(scope.txn, committed.value());
        scope.txn = nullptr;
        return Status::OK();
    }
    if (wal_ != nullptr && effective_durability_ == wal::DurabilityClass::kGroup &&
        !wal_->IsDurable(committed.value())) {
        pending_commit_lsn_ = committed.value();
    }
    txn_->Release(*scope.txn);
    scope.txn = nullptr;
    return Status::OK();
}

Status CommandDispatcher::AbortOwnedScope(WriteScope& scope, const Status& reported,
                                          stats::TxnEnd cause) {
    const std::uint64_t id = scope.txn->id();
    stats::TxnStats::Count(core_id_, cause);

    // **The enforcer's failure does not skip the transaction's own unwind**
    // (AO-S6d): unsettled assertion entries say nothing about whether the
    // trail can be compensated. After a failed commit it gives back the
    // reservations the commit left (CL-R5: the pending set is dropped only once
    // the record is logged); on the other two callers it is the whole assertion
    // unwind.
    Status unwound = enforcer_->AbortTxn(page_store_, wal_, id);
    if (Status s = txn_->Abort(*scope.txn, RowLocatorForRollback()); unwound.ok()) {
        unwound = s;
    }
    txn_->Release(*scope.txn);
    scope.txn = nullptr;

    // **The statement's answer is the failure it was called with**, not
    // the compensation's: a client told "the abort's record could not be
    // appended" would be reading about the recovery from its problem
    // instead of the problem. What the unwind could not finish is the
    // mount's undo phase to complete (`recovery_undo.hpp`), so it is
    // logged here and nowhere claimed to have succeeded.
    if (reported.ok()) return unwound;
    if (!unwound.ok() && logging(LogLevel::kWarn)) {
        log_->Warn("txn", "transaction " + std::to_string(id) +
                              " could not commit and its unwind did not complete either: " +
                              unwound.message());
    }
    return reported;
}

std::uint64_t CommandDispatcher::WriterId(const WriteScope& scope) {
    // No manager means no transaction, and every row carries the
    // always-visible id - which is exactly what the engine did before
    // MVCC, and why a dispatcher without one behaves identically.
    return scope.txn != nullptr ? scope.txn->id() : catalog::kBootstrapXid;
}

DispatchOutcome CommandDispatcher::HandleDelete(std::string_view line, Session& session) {
    return RunWalkWrite(line, session, /*is_delete=*/true);
}

namespace {

// PU10's conjunct rows: a negative literal on the tuple key is simply wrong, and
// every other conjunct the fold could not read is a form nobody built. The
// byte is the conjunct's function, column or literal - or, for a conjunct
// with no position of its own (a bare subquery), the `WHERE` token.
Status PurgeConjunctRefusal(const catalog::TableAccess& access, const parser::Condition& cond,
                            std::uint32_t where_byte) {
    // A name matching two live columns ignoring case is why the fold could
    // not read it (`NamesTupleKey`), and PURGE has no compiler behind it to
    // say so: the refusal is the ambiguity, not a form nobody built.
    bool on_tuple_key = false;
    if (!cond.col.name.empty()) {
        auto found = access.schema.FindColumn(cond.col.name, cond.col.byte_offset);
        if (!found.ok()) return found.status();
        on_tuple_key = found.value() != nullptr && found.value()->pos == 0;
    }
    const bool literal = cond.rhs_kind == parser::RhsKind::kLiteral &&
                         (cond.kind == parser::PredicateKind::kCompareValue ||
                          cond.kind == parser::PredicateKind::kBetween);
    if (on_tuple_key && literal) {
        for (const parser::AstValue* v : {&cond.val, &cond.val_high}) {
            if (parser::IntLiteralWrapped(*v)) {
                return Status::InvalidArgument(
                    "tuple key literal " + v->raw_int_text +
                    " is outside the Keystone id space [" +
                    std::to_string(catalog::kFirstRowId) + ", " + std::to_string(kMaxKeystoneId) +
                    "] (byte " +
                    std::to_string(v->byte_offset) + ")");
            }
            if (v->type == parser::ValueType::kInt && v->int_val < 0) {
                return Status::InvalidArgument(
                    "tuple key literal " + std::to_string(v->int_val) +
                    " is negative, and no key is below 1 (byte " + std::to_string(v->byte_offset) +
                    ")");
            }
            if (cond.kind != parser::PredicateKind::kBetween) break;
        }
    }
    const std::uint32_t at = cond.lhs_fn.has_value() ? cond.lhs_fn->byte_offset
                             : cond.tree != nullptr   ? cond.tree->byte_offset
                             : !cond.col.name.empty() ? cond.col.byte_offset
                                                      : where_byte;
    return Status::NotImplemented(
        "PURGE admits only comparisons of the tuple key with an integer literal (=, <, <=, >, "
        ">=, BETWEEN); this conjunct is not one (byte " +
        std::to_string(at) + ")");
}

// Every keyed slot of `ta`'s leaves from tuple key `from` up, live and
// delete-marked, in key order, with its key: the read walk both PURGEs judge
// by. A retired slot carries no key and is passed over.
Status VisitKeyedSlotsFrom(
    storage::PageStore& store, const catalog::TableAccess& ta, std::uint64_t from,
    FunctionRef<StatusOr<storage::VisitControl>(std::uint64_t, const heap::PageView::Tuple&)>
        visit) {
    // A heap's rows are in no key order (DN): every page is walked, and the
    // keys below `from` passed over where they lie.
    auto first = ta.heap()
                     ? StatusOr<PageId>(ta.desc_page_id)
                     : btree::BtreeSeekLeaf(store, ta.desc_page_id, from);
    if (!first.ok()) return first.status();
    return btree::BtreeVisitFrom(
        store, first.value(), storage::PageAccess::kRead,
        [&](PageId, heap::PageView& page, std::uint16_t slot) -> StatusOr<storage::VisitControl> {
            auto tuple = page.ReadTuple(slot);
            if (!tuple.ok()) {
                if (tuple.status().code() == StatusCode::kNotFound) {
                    return storage::VisitControl::kContinue;  // a retired slot: absent
                }
                return tuple.status();
            }
            auto tuple_key = KeystoneIdOfPayload(tuple.value().payload);
            if (!tuple_key.ok()) return tuple_key.status();
            if (tuple_key.value() < from) return storage::VisitControl::kContinue;
            return visit(tuple_key.value(), tuple.value());
        });
}

}  // namespace

namespace {

// The first byte position a refusal's message names (`"byte N"`), if any.
// A query-layer decline is answered at where the native path declined,
// which the native refusal already says in its own words.
std::optional<std::size_t> ByteNamedIn(const Status& s) {
    const std::string& m = s.message();
    for (std::size_t at = m.find("byte "); at != std::string::npos; at = m.find("byte ", at + 1)) {
        std::size_t value = 0;
        const char* first = m.data() + at + 5;
        const auto [end, ec] = std::from_chars(first, m.data() + m.size(), value);
        if (ec == std::errc() && end != first) return value;
    }
    return std::nullopt;
}

// `s`, positioned at `byte` unless it already names one.
Status AtByte(const Status& s, std::size_t byte) {
    if (ByteNamedIn(s).has_value()) return s;
    return s.WithMessage(s.message() + " (byte " + std::to_string(byte) + ")");
}

// `OFF <fetch_id>`'s number: decimal, or `0x` and 1-16 hex digits - the
// lexer has no hex literal, and ANALYZE prints a `fetch_id` in hex while
// the views print it in decimal, so both are read here, by hand.
std::optional<std::uint64_t> ParseFetchId(std::string_view text) {
    int base = 10;
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        text.remove_prefix(2);
        if (text.size() > 16) return std::nullopt;
        base = 16;
    }
    std::uint64_t value = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value, base);
    if (ec != std::errc() || end != text.data() + text.size() || text.empty()) {
        return std::nullopt;
    }
    return value;
}

}  // namespace

DispatchOutcome CommandDispatcher::HandleWaystone(std::string_view line, Session& session) {
    const auto at = [&line](std::string_view word) {
        return static_cast<std::size_t>(word.data() - line.data());
    };

    // CF-O-Q7 (a): autocommit only, refused before anything is read, so the
    // transaction it meets is not poisoned - `PURGE`'s and `BACKUP`'s shape.
    // The writes are outside any user transaction (an insert at
    // `kBootstrapXid`, an overwrite at `kNoTxnId`), and an advisory bit gains
    // nothing from atomicity with user writes.
    if (session.in_explicit_txn()) {
        return Refused(Status::NotImplemented(
            "WAYSTONE inside a transaction is not implemented; run it in autocommit (byte 0)"));
    }

    const std::string_view rest = SplitFirstToken(line).second;
    const auto [mode, example] = SplitFirstToken(rest);
    const bool on = IEquals(mode, "ON");
    if (!on && !IEquals(mode, "OFF")) {
        return Refused(Status::InvalidArgument(
            (mode.empty() ? std::string("WAYSTONE expects ON or OFF")
                          : "WAYSTONE expects ON or OFF, not '" + std::string(mode) + "'") +
            " (byte " + std::to_string(mode.empty() ? line.size() : at(mode)) + ")"));
    }
    const std::string verb = on ? "WAYSTONE ON" : "WAYSTONE OFF";
    if (example.empty()) {
        return Refused(Status::InvalidArgument(
            verb + (on ? " expects a SELECT" : " expects a SELECT or a fetch_id") + " (byte " +
            std::to_string(line.size()) + ")"));
    }
    const std::size_t example_at = at(example);
    const std::string_view lead = SplitFirstToken(example).first;

    std::uint64_t fetch_id = 0;
    std::uint8_t stmt_class = catalog::kStmtClassUnclassified;
    PageId root = kInvalidPageId;
    // **What the example bound** (DI-S3, DI-Q13 (a)): an opt-in names the
    // shape under the relations its example resolved to, in the session's
    // namespace. Unset for `OFF <fetch_id>`, which clears every binding of
    // the shape, and for an `OFF <select>` whose example resolves to nothing
    // now - there is no opt-in it could name.
    std::optional<stats::StatementBinding> bound;
    bool by_number = false;
    // `ON`'s read borrow of the example's relations, **held across its
    // write**: released before it, a `DROP TABLE` could take its `X`, commit
    // and end the opt-ins naming the relation in the gap, and the row
    // written after would be opted over a dropped oid until the next mount.
    // A lock, not a `TableAccess*`, so it may span the schema word's move.
    stats::StatementBinding example_binding;
    std::optional<ReadBorrow> example_borrow;
    const char first = example.front();
    if (std::isdigit(static_cast<unsigned char>(first)) != 0 || first == '-' || first == '+') {
        // **`ON` names its pattern by example only** (CF-O-Q1 (a)): a number
        // would accept a shape this check never saw, a spelling that
        // enforces nothing.
        if (on) {
            return Refused(Status::InvalidArgument(
                "WAYSTONE ON takes a SELECT to opt in, not a fetch_id; WAYSTONE OFF takes "
                "either (byte " + std::to_string(example_at) + ")"));
        }
        const auto parsed = ParseFetchId(example);
        if (!parsed.has_value()) {
            return Refused(Status::InvalidArgument(
                "WAYSTONE OFF's fetch_id is a decimal, or 0x and 1 to 16 hex digits, that fits "
                "64 bits; '" + std::string(example) + "' is not (byte " +
                std::to_string(example_at) + ")"));
        }
        fetch_id = *parsed;
        by_number = true;
    } else {
        // ---- The example's leading word, before any parse ----------------
        if (IEquals(lead, "INSERT") || IEquals(lead, "UPDATE") || IEquals(lead, "DELETE")) {
            return Refused(Status::NotImplemented(
                verb + " over " + std::string(lead) + " is not implemented: only a SELECT "
                "records a trail (byte " + std::to_string(example_at) + ")"));
        }
        // The statement text every layer below sees is the whole command's,
        // with the prefix blanked: a byte a parser or compiler names is then
        // the command's own, and the fingerprint - over tokens, never over
        // whitespace - is the bare SELECT's, as ANALYZE's is.
        std::string padded(line);
        std::fill(padded.begin(), padded.begin() + static_cast<std::ptrdiff_t>(example_at), ' ');
        const auto layer_reads = [&padded] {
            parser::Parser layered(padded);
            return layered.ParseQuery().ok();
        };
        if (IEquals(lead, "WITH") || (!IEquals(lead, "SELECT") && layer_reads())) {
            return Refused(Status::NotImplemented(
                verb + " over a statement the query layer answers is not implemented: Waystone "
                "records only a native SELECT's step chain (byte " +
                std::to_string(example_at) + ")"));
        }
        if (!IEquals(lead, "SELECT")) {
            return Refused(Status::InvalidArgument(
                verb + " expects a SELECT" + (on ? "" : " or a fetch_id") + ", not '" +
                std::string(lead) + "' (byte " + std::to_string(example_at) + ")"));
        }

        // **The `?` placeholders.** The native text grammar takes none - a
        // `?` arrives through KWP's PARSE and BIND - but the literal and `?`
        // forms share a `fetch_id` (fingerprint.hpp), so an example may be
        // written either way. CF-O-Q11 (a): ON refuses one, since its
        // compile is what makes its refusals truthful for the example, and
        // OFF, which only fingerprints, takes it - fingerprinting the text
        // as written and parsing it with each `?` read as a literal of the
        // same width, so every byte a refusal names is still the command's.
        std::optional<std::size_t> param_at;
        std::string parseable = padded;
        {
            parser::Lexer lexer(padded);
            for (parser::Token tok = lexer.Next(); tok.type != parser::TokenType::kEof;
                 tok = lexer.Next()) {
                if (tok.type != parser::TokenType::kParam) continue;
                if (!param_at.has_value()) param_at = tok.byte_offset;
                parseable[tok.byte_offset] = '0';
            }
        }
        if (on && param_at.has_value()) {
            return Refused(Status::NotImplemented(
                "WAYSTONE ON over a '?' placeholder is not implemented: write the example "
                "with a literal, whose fetch_id the placeholder form shares (byte " +
                std::to_string(*param_at) + ")"));
        }

        parser::Parser parser(parseable);
        auto parsed = parser.Parse();
        if (!parsed.ok()) {
            // BU-Q9's fork: what the native grammar refuses, the query layer
            // may read - and a statement only it answers has no step chain
            // to record. `OFF` never had such a shape opted, so it answers
            // with the parser's own refusal.
            if (on && layer_reads()) {
                return Refused(Status::NotImplemented(
                    "WAYSTONE ON over a SELECT the query layer answers is not implemented: "
                    "Waystone records only a native step chain; the native grammar declined "
                    "it (byte " +
                    std::to_string(ByteNamedIn(parsed.status()).value_or(example_at)) + ")"));
            }
            return Refused(parsed.status());
        }
        const auto fingerprint =
            param_at.has_value() ? parser::FingerprintOf(padded) : parser.fingerprint();
        if (!std::holds_alternative<parser::SelectStmt>(parsed.value()) ||
            !fingerprint.has_value()) {
            return Refused(Status::InvalidArgument(verb + " expects one SELECT (byte " +
                                                  std::to_string(example_at) + ")"));
        }
        fetch_id = fingerprint->fetch_id;

        // **`OFF <select>` resolves its example and nothing more** (DI-S3):
        // it clears the opt-in of what the example binds under the session's
        // namespace, so none of ON's shape or D2 refusals apply. An example
        // that resolves to nothing - its relation dropped, which ended the
        // opt-in (`EndOptInsNaming`), or never there - names no opt-in, and
        // is answered `unchanged`; `OFF <fetch_id>` is the form that needs
        // no relation.
        if (!on) {
            const exec::StatementContext context = StatementContextFor(session);
            auto& stmt = std::get<parser::SelectStmt>(parsed.value());
            stats::StatementBinding resolved;
            ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, &resolved);
            auto chain = ResolveNames(session, [&](const txn::ReadView* v) {
                resolved = {};
                return exec::Compile(catalog_, stmt, v, &borrow, &context, nullptr);
            });
            // Whether or not the compile answered: an example whose
            // relations resolved names their shape, and a `?` read as a
            // literal can be refused past the bind.
            (void)chain;
            if (!resolved.over && resolved.n != 0) bound = resolved;
        }
        if (on) {
            // ---- Compile, never execute --------------------------------
            //
            // The path `SelectBody` takes, under the session's namespace.
            // The borrow is declared at the bind (AT-R1), and like every read
            // borrow a refused one is recorded and fails nothing
            // (`read_borrow.hpp`): ON compiles beside a DDL's `X` as the same
            // SELECT runs beside it. A refusal the compile itself answers
            // `TxnConflict` is positioned at the example.
            //
            // **The chain is scoped** and goes before the write, which moves
            // the schema word: no `TableAccess*` may be held across that
            // (catalog.hpp's `BumpVersion`). The borrow stays (above).
            const exec::StatementContext context = StatementContextFor(session);
            auto& stmt = std::get<parser::SelectStmt>(parsed.value());
            stats::StatementBinding& resolved = example_binding;
            ReadBorrow& borrow =
                example_borrow.emplace(locks_, NextReadHolder(), &read_borrows_, &resolved);
            {
                auto chain = ResolveNames(session, [&](const txn::ReadView* v) {
                    resolved = {};
                    return exec::Compile(catalog_, stmt, v, &borrow, &context, nullptr);
                });
                if (!chain.ok()) {
                    if (chain.status().code() == StatusCode::kNotImplemented && layer_reads()) {
                        return Refused(Status::NotImplemented(
                            "WAYSTONE ON over a SELECT the query layer answers is not "
                            "implemented: Waystone records only a native step chain; the "
                            "native compile declined it (byte " +
                            std::to_string(ByteNamedIn(chain.status()).value_or(example_at)) +
                            ")"));
                    }
                    return Refused(AtByte(chain.status(), example_at));
                }
                const exec::StepChain& compiled = chain.value();

                // **D2 neither records nor replays** (AR1 §3), so an opt-in
                // would enforce nothing: refused at the row-volatile call.
                if (compiled.determinism == exec::DeterminismClass::kD2) {
                    std::size_t call_at = example_at;
                    parser::Lexer lexer(padded);
                    for (parser::Token tok = lexer.Next(); tok.type != parser::TokenType::kEof;
                         tok = lexer.Next()) {
                        const exec::FunctionEntry* fn = exec::FindFunction(tok.text);
                        if ((tok.type == parser::TokenType::kIdent ||
                             tok.type == parser::TokenType::kKeyword) &&
                            fn != nullptr && lexer.Peek().type == parser::TokenType::kLParen &&
                            exec::ClassOf(fn->purity) == exec::DeterminismClass::kD2) {
                            call_at = tok.byte_offset;
                            break;
                        }
                    }
                    return Refused(Status::Unsupported(
                        "WAYSTONE ON over a statement calling a row-volatile function: its "
                        "instance names no stable set of rows, so it never records or replays "
                        "(byte " + std::to_string(call_at) + ")"));
                }
                // **Drawn at the shape, never at this plan** (`status.hpp`'s
                // test): a shape with no tuple key equality has no step
                // Waystone records under any plan, for good (invariant 9);
                // one that admits a descent and compiles to none now is
                // accepted, and the run-time `HasReplayableStep` keeps such
                // a run from recording.
                if (!exec::ShapeAdmitsDescent(compiled)) {
                    return Refused(Status::Unsupported(
                        "WAYSTONE ON over a SELECT with no tuple key equality: no step of it "
                        "is a tuple key lookup or probe under any plan, and a trail replaces "
                        "only those, never a search (invariant 9) (byte " +
                        std::to_string(example_at) + ")"));
                }
                stmt_class = exec::StoredStatementClass(compiled.klass);
            }
            // A binding that is not held names no shape to opt in
            // (`statement_binding.hpp`): more relations than it holds.
            if (resolved.over) {
                return Refused(Status::NotImplemented(
                    "WAYSTONE ON over a SELECT that binds more than " +
                    std::to_string(stats::StatementBinding::kMaxRelations) +
                    " relations is not implemented (byte " + std::to_string(example_at) + ")"));
            }
            bound = resolved;

            // ---- The directory, before page 9's hold --------------------
            //
            // Read with no hold: a row that already has its directory needs
            // none. With `waystone_recording` off there is no recorder, so
            // nothing would record into one whatever `waystone_replay`
            // says; the mount roots the row once recording is on. A race
            // with a concurrent ON is settled under the hold, and the loser's
            // page is logged as leaked there.
            if (recorder_ != nullptr) {
                auto row = catalog_.GetSysPatternRow(fetch_id, *bound);
                if (!row.ok() && row.status().code() != StatusCode::kNotFound) {
                    return Refused(AtByte(row.status(), 0));
                }
                if (!row.ok() || !catalog::HasWaystoneDirectory(row.value())) {
                    auto made = stats::CreateDirPage(page_store_);
                    if (!made.ok()) {
                        return Refused(made.status().WithMessage(
                            "WAYSTONE ON: no page for the pattern's directory: " +
                            made.status().message() + " (byte 0)"));
                    }
                    root = made.value();
                }
            }
        }
    }

    // `OFF <fetch_id>`: every binding of the shape. An example: the opt-in
    // of what it bound. An `OFF` whose example binds nothing now asks with
    // no binding, which no row holds: nothing is written and the answer is
    // `unchanged` - **through the same hold**, so it waits, as every
    // `unchanged` does, for whatever earlier record set the state it
    // reports (a drop's end of the opt-in among them).
    auto wrote = by_number ? catalog_.ClearPatternWaystone(fetch_id)
                           : catalog_.SetPatternWaystone(
                                 fetch_id, bound.value_or(stats::StatementBinding{}), stmt_class,
                                 on, root);
    if (!wrote.ok()) return Refused(AtByte(wrote.status(), 0));

    // **The named park** (§8.3, Durability of OK): the hold is released, and
    // the answer waits where a `group` commit does, on the record it rests
    // on - this write's, or for `unchanged` the one that set the state
    // found. `relaxed` answers at once, as a relaxed commit does; a crash
    // inside its interval can lose the opt-in, which costs performance only
    // (invariant 8).
    const wal::Lsn durable_at = wrote.value().durable_at;
    if (wal_ != nullptr && durable_at != wal::kNoLsn &&
        effective_durability_ != wal::DurabilityClass::kRelaxed && !wal_->IsDurable(durable_at)) {
        // Asked for first, as `Checkpointer::ParkOnLog` does: nothing staged
        // a commit, so no drain would otherwise sync for this park. **A
        // refusal here comes after the write**, which nothing undoes: the
        // state stands on every core for this run, so the reply says so
        // rather than reading as an opt-in that did not happen.
        if (Status s = wal_->RequestSyncNow(); !s.ok()) {
            return Refused(s.WithMessage(
                verb + " is in effect for this run but its record is not durable, so the "
                "state may be lost at a restart: " + s.message() + " (byte 0)"));
        }
        pending_commit_lsn_ = durable_at;
    }

    std::string reply = "OK " + verb + " fetch_id=" + std::to_string(fetch_id);
    if (on) {
        // The instance's boot ceilings, under their keys' own names: an
        // opt-in under an off ceiling is accepted and records nothing.
        reply += std::string(" waystone_recording=") + (recorder_ != nullptr ? "on" : "off") +
                 " waystone_replay=" + (replay_enabled_ ? "on" : "off");
    }
    if (!wrote.value().written) reply += " unchanged";
    return {reply, false};
}

namespace {

std::string ByteSuffix(std::size_t byte) { return " (byte " + std::to_string(byte) + ")"; }

// `(a, b)`: an order's relations by the names in `bindings`.
std::string OrderText(const exec::CapturedOrder& order, const std::vector<std::string>& bindings) {
    std::string out = "(";
    for (std::size_t k = 0; k < bindings.size(); ++k) {
        if (k != 0) out += ", ";
        out += bindings[order[k]];
    }
    return out + ")";
}

}  // namespace

StatusOr<std::optional<std::string>> CommandDispatcher::EnabledPlanNaming(
    catalog::Oid oid, std::string_view what) {
    // Read off the rows only once the table says some enabled plan names it.
    // **A plan that can match no statement restricts nothing** (DI-S4):
    // after a rename of a name its statement writes, its key is out of every
    // statement's reach (`exec::PlanRowCanMatch`).
    if (!admin_plans_->EnabledNaming(oid).has_value()) return std::optional<std::string>();
    auto plans = exec::ListPlans(catalog_, page_store_);
    if (!plans.ok()) return plans.status();
    auto tables = catalog_.ListTables(nullptr);
    if (!tables.ok()) return tables.status();
    for (const exec::PlanRow& plan : plans.value()) {
        if (plan.captured || !plan.readable || !plan.enabled || !plan.key.Names(oid)) continue;
        // The newest row of a name is the plan (`LoadPlans`): an `ALTER
        // PLAN` whose delete of the old row failed leaves it beside the new
        // one, and it speaks for nothing.
        const bool superseded =
            std::any_of(plans.value().begin(), plans.value().end(), [&](const exec::PlanRow& other) {
                return !other.captured && other.id > plan.id &&
                       exec::SameName(other.name, plan.name);
            });
        if (superseded || !exec::PlanRowCanMatch(catalog_, plan, tables.value())) continue;
        return std::optional<std::string>("plan '" + plan.name + "' names this " +
                                          std::string(what) + "; DROP PLAN or ALTER PLAN " +
                                          plan.name + " DISABLE first");
    }
    return std::optional<std::string>();
}

void CommandDispatcher::ForgetDropped(catalog::Oid oid) {
    // CX-Q24: the dropped object's captured plans can match nothing again;
    // forgotten here and their rows removed by the persisting task
    // (`exec/plan_catalog.hpp`). A disabled administrator's plan naming it
    // is forgotten in the table, its row kept.
    captured_plans_->ForgetRelation(oid);
    admin_plans_->ForgetRelation(oid);
    ForgetRelationStatistics(oid);
    EndOptInsNaming(oid);
}

Status CommandDispatcher::KeyViews(const parser::SelectStmt& block, exec::CapturedKey& key) {
    if (exec::FillKeyViews(block, key)) return Status::OK();
    return Status::Unsupported("a plan is made through at most " +
                               std::to_string(exec::kMaxPlannedRelations) + " views");
}

StatusOr<std::optional<parser::SelectStmt>> CommandDispatcher::AbsorbFor(
    Session& session, const parser::SelectStmt& stmt, catalog::Oid default_namespace) {
    if (!catalog_.AnyView()) return std::optional<parser::SelectStmt>();
    return ResolveNames(session, [&](const txn::ReadView* v) {
        std::uint32_t lens = stmt.lens_high;
        return exec::AbsorbViews(catalog_, stmt, v, default_namespace, lens);
    });
}

Status CommandDispatcher::HoldPlanRelations(const exec::CapturedKey& key,
                                            std::optional<ReadBorrow>& hold) {
    // A borrow of its own, so what is counted is these asks and nothing a
    // compile declared: a compile can run twice (`ResolveNames`) and bind a
    // name to two relations, and a grant on one must not stand for the
    // other. Each oid is asked once; `read_borrows_` moves by one a grant.
    const std::uint64_t holder = NextReadHolder();
    const std::uint64_t before = read_borrows_;
    hold.emplace(locks_, holder, &read_borrows_, nullptr);
    std::size_t distinct = 0;
    for (std::size_t i = 0; i < key.n; ++i) {
        const auto* const seen = std::find(key.oids.data(), key.oids.data() + i, key.oids[i]);
        if (seen == key.oids.data() + i) ++distinct;
        hold->Position(key.oids[i], 0);
    }
    // And the views it was made through (DP-Q6): a `DROP VIEW` takes the
    // view's `X`, so it meets the plan under it.
    for (std::size_t i = 0; i < key.v; ++i) {
        const auto* const seen = std::find(key.views.data(), key.views.data() + i, key.views[i]);
        if (seen == key.views.data() + i) ++distinct;
        hold->Position(key.views[i], 0);
    }
    if (holder != 0 && read_borrows_ - before < distinct) {
        hold.reset();
        return Status::TxnConflict("a DDL holds one of the plan's relations; retry (byte 0)");
    }
    return Status::OK();
}

StatusOr<std::string> CommandDispatcher::PlanExampleText(std::string_view line, std::size_t at,
                                                         std::size_t size,
                                                         std::string_view head, bool writes) {
    // The command's text with everything around the SELECT blanked, so a
    // byte a parser or the compiler names is the command's own
    // (`HandleWaystone`'s shape).
    std::string padded(line);
    const auto begin = padded.begin() + static_cast<std::ptrdiff_t>(at);
    std::fill(padded.begin(), begin, ' ');
    std::fill(begin + static_cast<std::ptrdiff_t>(size), padded.end(), ' ');
    const std::string_view verb = SplitFirstToken(Trim(padded)).first;
    if (!IEquals(verb, "SELECT") &&
        !(writes && (IEquals(verb, "UPDATE") || IEquals(verb, "DELETE")))) {
        return Status::InvalidArgument(std::string(head) +
                                       (writes ? " takes a SELECT, an UPDATE or a DELETE"
                                               : " takes a SELECT") +
                                       ByteSuffix(at));
    }
    // The statement's two words, `CREATE PLAN` or `ADVISE PLAN`.
    const std::string_view command = head.substr(0, head.find(' ', head.find(' ') + 1));
    parser::Lexer lexer(padded);
    for (parser::Token tok = lexer.Next(); tok.type != parser::TokenType::kEof;
         tok = lexer.Next()) {
        if (tok.type != parser::TokenType::kParam) continue;
        return Status::NotImplemented(
            std::string(command) +
            " over a '?' placeholder is not implemented: write the statement with literals, "
            "whose fetch id the placeholder form shares" +
            ByteSuffix(tok.byte_offset));
    }
    return padded;
}

StatusOr<exec::PlanRow> CommandDispatcher::InstallAdminPlan(exec::PlanRow row,
                                                            const exec::CreatePlanStmt& create) {
    const exec::PlanDdlClaim claim(*admin_plans_);
    if (!claim.held()) return PlanDdlBusy();
    // One administrator's plan a shape (CX-S1).
    if (const auto other = admin_plans_->Holder(row.key); other.has_value()) {
        return Status::AlreadyExists("plan '" + *other +
                                     "' already holds this statement's shape; ALTER PLAN "
                                     "or DROP PLAN it" +
                                     ByteSuffix(create.name_at));
    }
    auto created = exec::CreateAdminPlan(catalog_, page_store_, wal_, *admin_plans_,
                                         std::move(row), exec::StatementContextNow().now_us);
    if (!created.ok()) return AtByte(created.status(), create.name_at);
    return created;
}

Status CommandDispatcher::WritePinAdmitted(const exec::PlanVariantSpec& spec,
                                           const exec::ArmPin& pin) {
    if (pin.build != exec::ArmPin::Build::kLadder) {
        return Status::InvalidArgument("variant '" + spec.name +
                                       "': BUILD pins a join's method, and a write has no join" +
                                       ByteSuffix(spec.order_at));
    }
    if (pin.arm == exec::ArmPin::Arm::kCabin && !pin.forbid) {
        return Status::InvalidArgument("variant '" + spec.name +
                                       "': a write reads through no Cabin, so no arm of it "
                                       "meets a CABIN pin" +
                                       ByteSuffix(spec.order_at));
    }
    return Status::OK();
}

StatusOr<exec::PlanRow> CommandDispatcher::WritePlanRow(const exec::CreatePlanStmt& create,
                                                        const std::string& example,
                                                        const parser::Statement& statement,
                                                        std::uint64_t fetch_id,
                                                        std::uint32_t arguments, Session& session,
                                                        std::optional<ReadBorrow>& hold) {
    const auto* const update = std::get_if<parser::UpdateStmt>(&statement);
    const auto* const remove = std::get_if<parser::DeleteStmt>(&statement);
    const auto& [table, schema, table_at, where] =
        update != nullptr ? std::tie(update->table_name, update->schema,
                                     update->table_byte_offset, update->where)
                          : std::tie(remove->table_name, remove->schema,
                                     remove->table_byte_offset, remove->where);
    if (create.searched) {
        return Status::Unsupported(
            "CREATE PLAN ... AS SEARCHED takes a join: a write names one relation and has no "
            "join order to search; state its plan as VARIANT ... ORDER (...) ACCESS ..." +
            ByteSuffix(create.statement_at));
    }

    exec::PlanRow row;
    row.name = create.name;
    row.arguments = arguments;
    row.statement = parser::ShapeText(example);
    row.bindings.push_back(table);

    const exec::StatementContext context = StatementContextFor(session);
    auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
        return catalog_.ResolveRelation(schema, table, context.default_namespace, table_at, v);
    });
    if (!oid.ok()) return AtByte(oid.status(), create.statement_at);
    row.key.fetch_id = fetch_id;
    row.key.n = 1;
    row.key.oids[0] = oid.value();
    if (Status s = HoldPlanRelations(row.key, hold); !s.ok()) return s;
    auto access = catalog_.InitTableAccess(oid.value());
    if (!access.ok()) {
        return access.status().code() == StatusCode::kNotFound
                   ? Status::TxnConflict("the statement's relation was dropped while the plan "
                                         "was made; retry (byte 0)")
                   : access.status();
    }
    const catalog::TableAccess& ta = *access.value();
    ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, nullptr);
    auto predicates = ResolveNames(session, [&](const txn::ReadView* v) {
        return exec::CompileWhere(catalog_, ta, table, where, v, &borrow, &context);
    });
    if (!predicates.ok()) return AtByte(predicates.status(), create.statement_at);
    // The statement's own refusals before anything is said of its variants,
    // as a `SELECT`'s example gives them: a `SET` list that does not compile
    // - an unknown column, the tuple key, a mistyped expression - is a
    // statement no plan can serve. (A subquery in a `SET` value is run by
    // its statement, and there is none here: it keeps that refusal.)
    if (update != nullptr) {
        if (Status s = exec::CompileAssignments(ta, update->assignments); !s.ok()) {
            return AtByte(s, create.statement_at);
        }
    }
    // DU-Q5 (a): such a write collects its rows by a walk and takes no arm.
    if (!predicates.value().sub_chains.empty()) {
        return Status::Unsupported(
            "a write whose WHERE holds a subquery walks its relation whatever a plan says, "
            "and takes none" +
            ByteSuffix(create.statement_at));
    }

    // Settled as a statement's pin is at its run - no row is read for it.
    const WriteScope no_scope;
    const txn::Snapshot no_snapshot;
    for (const exec::PlanVariantSpec& spec : create.variants) {
        auto variant = exec::ResolvePlanVariant(row.bindings, row.arguments, spec);
        if (!variant.ok()) return variant.status();
        if (!variant.value().access.empty()) {
            const exec::ArmPin& pin = variant.value().access[0];
            if (Status s = WritePinAdmitted(spec, pin); !s.ok()) return s;
            // A pinned index is one the relation has, by name.
            if (pin.arm == exec::ArmPin::Arm::kIndex && !pin.name.empty() &&
                std::none_of(ta.indexes.begin(), ta.indexes.end(), [&](const auto& ix) {
                    return exec::SameName(ix.name, pin.name);
                })) {
                return Status::NotFound("variant '" + spec.name + "': '" + table +
                                        "' has no index named '" + pin.name + "'" +
                                        ByteSuffix(spec.access.front().name_at));
            }
            WriteWalk walk(*this, no_scope, ta, no_snapshot, predicates.value(),
                           /*resumed_targets=*/nullptr);
            walk.BoundBy(FoldTupleKeyWindow(ta, where), &pin);
            if (walk.pin_declined()) {
                return Status::InvalidArgument(
                    "variant '" + spec.name +
                    "' cannot run for this statement: no arm the write can take is of the "
                    "class its pin names" +
                    ByteSuffix(spec.order_at));
            }
        }
        row.variants.push_back(std::move(variant.value()));
    }
    return row;
}

DispatchOutcome CommandDispatcher::HandleCreatePlan(std::string_view line, Session& session) {
    // CX-S1b (`exec/plan_ddl.hpp`, `exec/admin_plans.hpp`): `CREATE PLAN
    // <name> FOR <select>` with its variants, or `AS SEARCHED`. Admin
    // (`RequiredRole`), under every `join_order` (CX-R9). Autocommit only: a
    // declaration's row is written outside every transaction, so a
    // `ROLLBACK` could not take it back. Answered once durable.
    //
    // **By example, with literals** (`WAYSTONE ON`'s rule, CF-O-Q11 (a)):
    // every variant's order is compiled for the statement as written, which
    // is what makes "this order runs" true of something (CX-R2), and the
    // native grammar reads no `?`. The row keeps the shape text, so no
    // literal of the example is stored.
    if (session.in_explicit_txn()) {
        return Refused(Status::NotImplemented(
            "CREATE PLAN inside a transaction is not implemented; run it in autocommit (byte 0)"));
    }
    auto ddl = exec::ParseCreatePlan(line);
    if (!ddl.ok()) return Refused(ddl.status());
    const exec::CreatePlanStmt& create = ddl.value();
    if (create.name.size() >= exec::kCapturedPlanPrefix.size() &&
        IEquals(std::string_view(create.name).substr(0, exec::kCapturedPlanPrefix.size()),
                exec::kCapturedPlanPrefix)) {
        return Refused(Status::InvalidArgument(
            "a plan's name does not begin 'captured_': those names are the captured plans'" +
            ByteSuffix(create.name_at)));
    }

    auto example = PlanExampleText(line, create.statement_at, create.statement_size,
                                   "CREATE PLAN ... FOR", /*writes=*/true);
    if (!example.ok()) return Refused(example.status());
    const std::string& padded = example.value();
    parser::Parser parser(padded);
    auto parsed = parser.Parse();
    if (!parsed.ok()) return Refused(parsed.status());
    const auto fingerprint = parser.fingerprint();
    // **A write's plan** (DU-S3): an `UPDATE` or a `DELETE` is a statement
    // over one relation with an arm to pin, as a one-relation `SELECT` is
    // (CX-S3b). Nothing below is its - no block is absorbed, ordered or
    // compiled for a write - but the install and the reply.
    if (fingerprint.has_value() && (std::holds_alternative<parser::UpdateStmt>(parsed.value()) ||
                                    std::holds_alternative<parser::DeleteStmt>(parsed.value()))) {
        const auto create_row = [&]() -> StatusOr<exec::PlanRow> {
            // The relation's `IS`, held to the row's install and no further
            // (`HoldPlanRelations`): not across the durability wait.
            std::optional<ReadBorrow> hold;
            auto row = WritePlanRow(create, padded, parsed.value(), fingerprint->fetch_id,
                                    fingerprint->literal_count, session, hold);
            if (!row.ok()) return row.status();
            return InstallAdminPlan(std::move(row.value()), create);
        };
        return CreatedPlan(create_row(), create);
    }
    if (!std::holds_alternative<parser::SelectStmt>(parsed.value()) || !fingerprint.has_value()) {
        return Refused(Status::InvalidArgument(
            "CREATE PLAN ... FOR takes one SELECT, UPDATE or DELETE" +
            ByteSuffix(create.statement_at)));
    }
    const auto& written_stmt = std::get<parser::SelectStmt>(parsed.value());
    // **Through a view, the plan is the absorbed block's** (DP-R4, DP-Q7):
    // its relations are the base relations, named by their view's path, and
    // its key carries the views it was made through.
    auto absorbed =
        AbsorbFor(session, written_stmt, StatementContextFor(session).default_namespace);
    if (!absorbed.ok()) return Refused(AtByte(absorbed.status(), create.statement_at));
    const parser::SelectStmt& stmt =
        absorbed.value().has_value() ? *absorbed.value() : written_stmt;
    if (Status s = exec::PlannableBlock(stmt); !s.ok()) {
        return Refused(AtByte(s, create.statement_at));
    }
    // A statement over one relation has an arm to pin and no order (CX-S3b).
    if (create.searched && stmt.joins.empty()) {
        return Refused(Status::Unsupported(
            "CREATE PLAN ... AS SEARCHED takes a join: a statement over one relation has no "
            "join order to search; state its plan as VARIANT ... ORDER (...) ACCESS ..." +
            ByteSuffix(create.statement_at)));
    }

    exec::PlanRow row;
    row.name = create.name;
    row.arguments = fingerprint->literal_count;
    row.statement = parser::ShapeText(padded);
    row.bindings.push_back(stmt.from.display());
    for (const parser::JoinClause& join : stmt.joins) row.bindings.push_back(join.relation.display());
    if (row.bindings.size() > exec::kMaxPlannedRelations) {
        return Refused(Status::Unsupported(
            "a plan orders at most " + std::to_string(exec::kMaxPlannedRelations) +
            " relations" + ByteSuffix(create.statement_at)));
    }

    const exec::StatementContext context = StatementContextFor(session);
    const auto create_row = [&]() -> StatusOr<exec::PlanRow> {
        ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, nullptr);
        const auto compile = [&](const exec::PlanOptions* options) {
            return ResolveNames(session, [&](const txn::ReadView* v) {
                return exec::Compile(catalog_, stmt, v, &borrow, &context, options);
            });
        };
        // The written order first: its refusal is the statement's - an
        // unknown relation, a binding two relations share - and is given
        // before anything is said of the variants.
        auto written = compile(nullptr);
        if (!written.ok()) return AtByte(written.status(), create.statement_at);
        for (const exec::PlanVariantSpec& spec : create.variants) {
            auto variant = exec::ResolvePlanVariant(row.bindings, row.arguments, spec);
            if (!variant.ok()) return variant.status();
            row.variants.push_back(std::move(variant.value()));
        }
        row.key.fetch_id = fingerprint->fetch_id;
        row.key.n = static_cast<std::uint8_t>(row.bindings.size());
        for (std::size_t w = 0; w < row.bindings.size(); ++w) {
            row.key.oids[w] = written.value().steps[w].rel_oid;
        }
        if (Status s = KeyViews(stmt, row.key); !s.ok()) return AtByte(s, create.statement_at);
        // **The relations' `IS`, held to the row's install**, asked of the
        // key's own oids: so no plan is installed for a relation whose drop
        // then commits, and a drop that comes after waits and meets the
        // plan under its `X` (CX-Q24's RESTRICT). A drop that committed
        // between the compile's bind and this hold is seen by the catalog.
        std::optional<ReadBorrow> hold;
        if (Status s = HoldPlanRelations(row.key, hold); !s.ok()) return s;
        for (std::size_t w = 0; w < row.key.n; ++w) {
            auto access = catalog_.InitTableAccess(row.key.oids[w]);
            if (!access.ok() && access.status().code() == StatusCode::kNotFound) {
                return Status::TxnConflict(
                    "a relation of the statement was dropped while the plan was made; retry "
                    "(byte 0)");
            }
        }

        exec::PlanOptions options;
        options.join_build_max_rows = budget_.join_build_max_rows();
        options.sort_max_rows = sort_max_rows_;
        options.fetch_id = fingerprint->fetch_id;
        options.statement = padded;
        if (create.searched) {
            // CX-Q28 (a): the search, once, with the statistics of this
            // moment - whatever `join_order` is, and with no memo and no
            // captured order between it and its answer.
            options.statistics = plan_stats_ != nullptr ? &plan_source_ : nullptr;
            auto searched = compile(&options);
            if (!searched.ok()) return AtByte(searched.status(), create.statement_at);
            exec::PlanVariant variant;
            variant.name = "searched";
            for (std::size_t k = 0; k < row.bindings.size(); ++k) {
                variant.order[k] = static_cast<std::uint8_t>(searched.value().steps[k].step_id);
            }
            row.variants.push_back(std::move(variant));
        } else {
            // CX-R2: each variant's order through the compile's own plan
            // path, alone, for the statement as written. One that is
            // declined here would be declined at every statement like it.
            options.search = false;
            exec::AdminPlans probe;
            options.admin = &probe;
            for (std::size_t i = 0; i < row.variants.size(); ++i) {
                auto candidate = std::make_shared<exec::AdminPlan>();
                candidate->name = row.name;
                candidate->key = row.key;
                candidate->variants.push_back(exec::PlanVariant{
                    row.variants[i].name, {}, row.variants[i].order, row.variants[i].access});
                probe.Install(std::move(candidate), /*enabled=*/true);
                auto chain = compile(&options);
                if (!chain.ok()) return AtByte(chain.status(), create.statement_at);
                const std::optional<exec::PlanNote>& note = chain.value().plan_note;
                if (!note.has_value() || note->source != exec::PlanSource::kAdmin) {
                    // Why, in the compile's own words: its order does not
                    // compile, a pin no arm of the step meets, or a sort the
                    // LIMIT does not bound. One byte: the compile's where
                    // its refusal names one, the variant's order otherwise.
                    return AtByte(Status::InvalidArgument(
                                      "variant '" + row.variants[i].name +
                                      "' cannot run for this statement: " +
                                      (note.has_value() ? note->declined_because
                                                        : "the compile asked for no plan")),
                                  create.variants[i].order_at);
                }
            }
        }

        return InstallAdminPlan(std::move(row), create);
    };
    return CreatedPlan(create_row(), create);
}

DispatchOutcome CommandDispatcher::CreatedPlan(StatusOr<exec::PlanRow> created,
                                               const exec::CreatePlanStmt& create) {
    if (!created.ok()) return Refused(created.status());
    if (Status s = AwaitDdlDurability(); !s.ok()) return Refused(s);
    const exec::PlanRow& plan = created.value();
    if (logging(LogLevel::kInfo)) log_->Info("ddl", "created plan '" + plan.name + "'");
    std::string reply = "CREATED PLAN name=" + plan.name + " plan_id=" + std::to_string(plan.id) +
                        " fetch_id=" + std::to_string(plan.key.fetch_id) +
                        " variants=" + std::to_string(plan.variants.size());
    // `AS SEARCHED` shows the order it fixed (CX-Q28 (a)).
    if (create.searched) {
        reply += " order=" + OrderText(plan.variants.back().order, plan.bindings);
    }
    return {reply, false};
}

DispatchOutcome CommandDispatcher::HandleAlterPlan(std::string_view line, Session& session) {
    // CX-S1b: `ALTER PLAN <name> ENABLE | DISABLE | REPLACE VARIANT ...`.
    // Admin, autocommit only, answered once durable. Each is the plan's row
    // written again under a new id and the old row removed
    // (`exec::ReplaceAdminPlan`), under the plan DDL's claim.
    //
    // **`REPLACE VARIANT` is checked against the plan, not compiled**: the
    // row holds the statement's shape and no literal, so there is no
    // statement to compile the new order for. Its `ORDER` must name each of
    // the plan's bindings once and its rule read no argument the statement
    // lacks; whether the order fits a statement is asked at that statement's
    // compile, where one that does not is declined (CX-R2).
    if (session.in_explicit_txn()) {
        return Refused(Status::NotImplemented(
            "ALTER PLAN inside a transaction is not implemented; run it in autocommit (byte 0)"));
    }
    auto ddl = exec::ParseAlterPlan(line);
    if (!ddl.ok()) return Refused(ddl.status());
    const exec::AlterPlanStmt& alter = ddl.value();

    const auto alter_row = [&]() -> StatusOr<exec::PlanRow> {
        const exec::PlanDdlClaim claim(*admin_plans_);
        if (!claim.held()) return PlanDdlBusy();
        auto found = exec::FindPlan(catalog_, page_store_, alter.name);
        if (!found.ok()) return AtByte(found.status(), alter.name_at);
        exec::PlanRow row = std::move(found.value());
        if (row.captured) {
            return Status::NotImplemented(
                "ALTER PLAN on a captured plan is not implemented: DROP PLAN re-arms its "
                "capture and CREATE PLAN for its statement overrides it" +
                ByteSuffix(alter.name_at));
        }
        // The relations' `IS`, as `CREATE PLAN` holds it, and - once it is
        // granted, so an open `DROP TABLE` reads as the retryable conflict
        // it is and not as a relation that is gone - whether the plan can
        // serve anything at all.
        std::optional<ReadBorrow> hold;
        if (row.readable) {
            if (Status s = HoldPlanRelations(row.key, hold); !s.ok()) return s;
        }
        if (!exec::PlanRowIsValid(catalog_, row)) {
            return Status::Unsupported(
                "plan '" + row.name +
                "' is invalid - a relation it names is gone, or its row is not this build's - "
                "and can serve no statement; DROP PLAN it" +
                ByteSuffix(alter.name_at));
        }
        switch (alter.action) {
            case exec::AlterPlanStmt::Action::kEnable:
            case exec::AlterPlanStmt::Action::kDisable: {
                const bool enable = alter.action == exec::AlterPlanStmt::Action::kEnable;
                if (row.enabled == enable) return row;  // already so: nothing is written
                row.enabled = enable;
                break;
            }
            case exec::AlterPlanStmt::Action::kReplaceVariant: {
                const exec::PlanVariantSpec& spec = alter.variant;
                const auto old = std::find_if(row.variants.begin(), row.variants.end(),
                                              [&](const exec::PlanVariant& v) {
                                                  return IEquals(v.name, spec.name);
                                              });
                if (old == row.variants.end()) {
                    return Status::NotFound("plan '" + row.name + "' has no variant named '" +
                                            spec.name + "'" + ByteSuffix(spec.name_at));
                }
                // CX-R4: the list keeps its `ELSE`, and keeps it last.
                if (old->rule.is_else() != spec.rule.is_else()) {
                    return Status::InvalidArgument(
                        std::string(old->rule.is_else()
                                        ? "the plan's ELSE variant is replaced by an ELSE"
                                        : "a WHEN variant is replaced by a WHEN") +
                        ": every statement must keep a variant" + ByteSuffix(spec.name_at));
                }
                auto variant = exec::ResolvePlanVariant(row.bindings, row.arguments, spec);
                if (!variant.ok()) return variant.status();
                // A write's plan (DU-S3) keeps `CREATE PLAN`'s refusals: the
                // row holds the statement's shape, whose first word says so.
                const std::string_view verb = SplitFirstToken(Trim(row.statement)).first;
                if ((IEquals(verb, "UPDATE") || IEquals(verb, "DELETE")) &&
                    !variant.value().access.empty()) {
                    if (Status s = WritePinAdmitted(spec, variant.value().access[0]); !s.ok()) {
                        return s;
                    }
                }
                // A pinned index is one the relation has, by name, and a
                // named Cabin one its column carries: the one thing of a
                // pin that can be asked with no statement.
                for (const exec::PlanVariantSpec::Access& written : spec.access) {
                    if (written.pin.name.empty()) continue;
                    // `ResolvePlanVariant` placed the binding already.
                    const std::size_t w = exec::BindingPosition(row.bindings, written.binding);
                    auto access = catalog_.InitTableAccess(row.key.oids[w]);
                    if (!access.ok()) return access.status();
                    if (written.pin.arm == exec::ArmPin::Arm::kCabin) {
                        auto column = access.value()->schema.FindColumn(
                            written.pin.name, static_cast<std::uint32_t>(written.name_at));
                        if (!column.ok()) return column.status();
                        if (column.value() == nullptr ||
                            access.value()
                                    ->CabinOn(static_cast<std::uint16_t>(column.value()->pos))
                                    .id == 0) {
                            return Status::NotFound("variant '" + spec.name + "': '" +
                                                    row.bindings[w] + "' has no cabin on '" +
                                                    written.pin.name + "'" +
                                                    ByteSuffix(written.name_at));
                        }
                        continue;
                    }
                    const auto& indexes = access.value()->indexes;
                    if (std::none_of(indexes.begin(), indexes.end(), [&](const auto& ix) {
                            return exec::SameName(ix.name, written.pin.name);
                        })) {
                        return Status::NotFound("variant '" + spec.name + "': '" +
                                                row.bindings[w] + "' has no index named '" +
                                                written.pin.name + "'" +
                                                ByteSuffix(written.name_at));
                    }
                }
                *old = std::move(variant.value());
                break;
            }
        }
        const std::uint64_t old_id = row.id;
        return exec::ReplaceAdminPlan(catalog_, page_store_, wal_, *admin_plans_, old_id,
                                      std::move(row), exec::StatementContextNow().now_us);
    };
    auto altered = alter_row();
    if (!altered.ok()) return Refused(altered.status());
    if (Status s = AwaitDdlDurability(); !s.ok()) return Refused(s);
    const exec::PlanRow& plan = altered.value();
    if (logging(LogLevel::kInfo)) log_->Info("ddl", "altered plan '" + plan.name + "'");
    return {"ALTERED PLAN name=" + plan.name + " plan_id=" + std::to_string(plan.id) +
                " state=" + (plan.enabled ? "enabled" : "disabled"),
            false};
}

DispatchOutcome CommandDispatcher::HandleAdvisePlan(std::string_view line, Session& session) {
    // CX-S7 (`exec/plan_advice.hpp`): the join order search, run once for
    // the statement as written with the statistics of this moment - whatever
    // `join_order` is, with no memo, captured order or administrator's plan
    // between it and its answer - proposed as a `CREATE PLAN` text and
    // priced against the plan in force (CX-Q32). Admin (CX-Q29, by
    // `RequiredRole`'s default). **Advice is never applied** (CX-R5): it
    // captures nothing, memoises nothing, counts in no plan counter and
    // writes no log; its one effect is its `sys.plan_advice` row.
    auto ddl = exec::ParseAdvisePlan(line);
    if (!ddl.ok()) return Refused(ddl.status());
    const std::size_t at = ddl.value().statement_at;
    auto example = PlanExampleText(line, at, ddl.value().statement_size, "ADVISE PLAN FOR");
    if (!example.ok()) return Refused(example.status());
    const std::string& padded = example.value();
    parser::Parser parser(padded);
    auto parsed = parser.Parse();
    if (!parsed.ok()) return Refused(parsed.status());
    const auto fingerprint = parser.fingerprint();
    if (!std::holds_alternative<parser::SelectStmt>(parsed.value()) || !fingerprint.has_value()) {
        return Refused(Status::InvalidArgument("ADVISE PLAN FOR takes one SELECT" +
                                               ByteSuffix(at)));
    }
    const auto& written_stmt = std::get<parser::SelectStmt>(parsed.value());
    // **Through a view, the plan is the absorbed block's** (DP-R4, DP-Q7):
    // its relations are the base relations, named by their view's path, and
    // its key carries the views it was made through.
    auto absorbed =
        AbsorbFor(session, written_stmt, StatementContextFor(session).default_namespace);
    if (!absorbed.ok()) return Refused(AtByte(absorbed.status(), at));
    const parser::SelectStmt& stmt =
        absorbed.value().has_value() ? *absorbed.value() : written_stmt;
    // CX-Q33 (a): a statement over one relation has no order to propose.
    if (stmt.joins.empty()) {
        return Refused(Status::Unsupported(
            "ADVISE PLAN takes a join: a statement over one relation has no join order to "
            "search" + ByteSuffix(at)));
    }
    std::vector<std::string> bindings{stmt.from.display()};
    for (const parser::JoinClause& join : stmt.joins) bindings.push_back(join.relation.display());
    if (bindings.size() > exec::kMaxPlannedRelations) {
        return Refused(Status::Unsupported("a plan orders at most " +
                                           std::to_string(exec::kMaxPlannedRelations) +
                                           " relations" + ByteSuffix(at)));
    }

    const exec::StatementContext context = StatementContextFor(session);
    ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, nullptr);
    const auto compile = [&](const exec::PlanOptions* options) {
        return ResolveNames(session, [&](const txn::ReadView* v) {
            return exec::Compile(catalog_, stmt, v, &borrow, &context, options);
        });
    };
    // The written order first: its refusal is the statement's, and its
    // steps name the shape's relations in written order.
    auto written = compile(nullptr);
    if (!written.ok()) return Refused(AtByte(written.status(), at));
    exec::CapturedKey key;
    key.fetch_id = fingerprint->fetch_id;
    key.n = static_cast<std::uint8_t>(bindings.size());
    for (std::size_t w = 0; w < bindings.size(); ++w) {
        key.oids[w] = written.value().steps[w].rel_oid;
    }
    if (Status s = KeyViews(stmt, key); !s.ok()) return Refused(AtByte(s, at));

    // ---- The plan in force (CX-Q32 (a)) ----------------------------------
    exec::CapturedOrder in_force_order{};
    for (std::size_t k = 0; k < bindings.size(); ++k) {
        in_force_order[k] = static_cast<std::uint8_t>(k);
    }
    const std::vector<exec::ArmPin>* in_force_pins = nullptr;
    bool priced_against = true;
    std::string in_force = "written";
    const std::shared_ptr<const exec::AdminPlan> managed =
        admin_plans_->any() ? admin_plans_->Find(key) : nullptr;
    const exec::JoinOrder join_order = this->join_order();
    if (managed != nullptr) {
        const exec::PlanVariant& variant = managed->Choose(padded);
        in_force_order = variant.order;
        if (!variant.access.empty()) in_force_pins = &variant.access;
        in_force = "admin:" + managed->name + "/" + variant.name;
    } else if (join_order == exec::JoinOrder::kFixed) {
        if (const auto captured = captured_plans_->Find(key); captured.has_value()) {
            in_force_order = *captured;
            in_force = "captured";
        } else if (!captured_plans_->full()) {
            // The next compile searches and captures: the search's answer.
            in_force = "uncaptured";
            priced_against = false;
        }
        // Past the ceiling a new shape runs as written (CX-Q21): `written`.
    } else if (join_order == exec::JoinOrder::kPlanned) {
        in_force = "searched";
        priced_against = false;
    }

    exec::PlanOptions options;
    options.join_build_max_rows = budget_.join_build_max_rows();
    options.sort_max_rows = sort_max_rows_;
    options.statistics = plan_stats_ != nullptr ? &plan_source_ : nullptr;
    options.fetch_id = fingerprint->fetch_id;
    options.statement = padded;
    if (priced_against) {
        options.advise_against = &in_force_order;
        options.advise_pins = in_force_pins;
    }
    auto advised = compile(&options);
    if (!advised.ok()) return Refused(AtByte(advised.status(), at));

    exec::PlanAdvice advice;
    advice.key = key;
    const std::optional<exec::PlanNote>& note = advised.value().plan_note;
    advice.searched = note.has_value();
    for (std::size_t k = 0; k < bindings.size(); ++k) {
        advice.order[k] = static_cast<std::uint8_t>(advised.value().steps[k].step_id);
    }
    // CX-Q33 (a): why the search did not order the block - a block
    // `CREATE PLAN` takes (tuple key descents alone) is advised its written
    // order and a plan text; one it refuses (a subquery predicate) gets the
    // reason and no text, so the engine never proposes a plan it refuses.
    std::string why;
    bool plannable = true;
    if (note.has_value()) {
        advice.cost_ratio = note->in_force_ratio.value_or(1.0);
        advice.generation = note->generation;
    } else {
        if (managed == nullptr) in_force = "written";  // the block runs as written
        const Status refusal = exec::PlannableBlock(stmt);
        plannable = refusal.ok();
        why = plannable ? "a chain of tuple key descents is not searched"
                        : std::string(refusal.message());
    }
    advice.in_force = in_force;
    advice.advised_at_us = exec::StatementContextNow().now_us;
    const auto plan_text = [&](std::string_view statement) {
        return "CREATE PLAN advised_" + std::to_string(key.fetch_id) + " FOR " +
               std::string(statement) + " VARIANT advised ELSE ORDER " +
               OrderText(advice.order, bindings);
    };
    if (plannable) advice.proposal = plan_text(parser::ShapeText(padded));
    std::string reply = "ADVISED PLAN fetch_id=" + std::to_string(key.fetch_id) +
                        " in_force=" + in_force + " searched=" + (advice.searched ? "1" : "0") +
                        " cost_ratio=" + exec::RatioText(advice.cost_ratio) +
                        " generation=" + std::to_string(advice.generation) +
                        " order=" + OrderText(advice.order, bindings);
    if (!why.empty()) reply += " why=" + why;
    if (plannable) reply += " plan=" + plan_text(Trim(padded));
    plan_advices_->Record(std::move(advice));
    return {reply, false};
}

DispatchOutcome CommandDispatcher::HandlePurge(std::string_view line, Session& session) {

    // PU9, BH-Q4: autocommit only, refused before anything opens, so the
    // transaction it meets is not poisoned.
    if (session.in_explicit_txn()) {
        return Refused(Status::NotImplemented(
            "PURGE inside a transaction is not implemented; run it in autocommit (byte 0)"));
    }
    auto parsed = parser::Parse(line);
    if (!parsed.ok()) return Refused(parsed.status());
    if (!std::holds_alternative<parser::PurgeStmt>(parsed.value())) {
        return {"ERR expected a PURGE statement", false};
    }
    const auto& stmt = std::get<parser::PurgeStmt>(parsed.value());
    if (stmt.dropped_columns) return HandlePurgeDroppedColumns(stmt, session);
    if (stmt.index) return HandlePurgeIndex(stmt, session);
    const std::string at_name = " (byte " + std::to_string(stmt.table_byte_offset) + ")";

    // A system relation never resolves (`Catalog::ResolveRelation` refuses
    // `sys`), so the catalog's marks - the engine's own purge - are out of
    // reach before anything calls `InitTableAccess`, which has no columns
    // for one.
    auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
        return catalog_.ResolveRelation(stmt.schema, stmt.table_name,
                                        session.default_namespace(), stmt.table_byte_offset, v);
    });
    if (!oid.ok()) return Refused(oid.status());
    ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, nullptr, oid.value(), 0);  // IS, AT-R1
    auto access = catalog_.InitTableAccess(oid.value());
    if (!access.ok()) return Refused(access.status());
    const catalog::TableAccess& ta = *access.value();
    // BZ-R4: a heap whose Keystone is hidden releases its own slots
    // (`exec::HeapSlotRelease`), and a row purge has nothing to free there.
    // **A btree whose Keystone is hidden is purged** (DR-Q19, DR-Q20): it
    // keeps its delete-marked rows as any btree does and has no other
    // release. Its window is written in `keyidentity` comparisons, or - an
    // embedded key - in the key's own, below.
    if (ta.schema.hidden_keystone() && ta.heap()) {
        return Refused(Status::Unsupported("'" + stmt.table_name +
                                          "' is a heap, whose tuple key is hidden; PURGE's "
                                          "window names tuple keys, so it frees none on a heap" +
                                          at_name));
    }
    // DN-Q6 (a): a heap whose Keystone is its declared primary key is purged
    // by Keystone, its tombstone found through the Keystone index
    // (`exec::PurgeKey`); the hidden Keystone's heap is refused above.
    // BV-Q4 (a): a freed key could be inserted again in an initial state,
    // restarting a row's history under its old identity - the one way past
    // the induction a Transition's path property rests on (CN-4 §2, §9.1).
    // Refused, so a key on a governed relation stays bound for life. A
    // Transition created after this read takes the relation `X`, which the
    // purge's `IX` waits for, and the memo check re-runs this statement.
    if (!ta.transitions.empty()) {
        return Refused(Status::Unsupported(
            "'" + stmt.table_name + "' carries transition '" + ta.transitions.front().name +
            "', whose state history a freed key would restart; PURGE frees no key of a "
            "relation that carries a Transition" +
            at_name));
    }

    // **A qualifier is part of what was written.** PURGE has no compiler
    // behind it and the fold reads a conjunct's column by its name alone, so
    // `WHERE other.id = 5` folded as this relation's tuple key and freed it.
    // Refused as `DELETE`'s compiler refuses it, with its code and wording;
    // the relation's own name qualifies its columns.
    for (const parser::Condition& cond : stmt.where) {
        if (cond.col.qualified() && !IEquals(cond.col.qualifier, stmt.table_name)) {
            return Refused(Status::InvalidArgument(
                "'" + cond.col.qualifier + "." + cond.col.name +
                "' names no relation in scope (byte " + std::to_string(cond.col.byte_offset) +
                ")"));
        }
    }

    // PU1: the one recognizer of the window, refusing what it cannot read
    // rather than skipping it (BH-R2), clamped to the key space.
    TupleKeyWindow window;
    // **An embedded key's window is written in the key's own comparisons**
    // (DR-Q20): the ids ascend as the keys do, so the leading columns'
    // values and an inclusive range on the next are one window of ids. A
    // deleted key stays bound until this frees it (K1), and the client
    // knows the key, not the id.
    const bool by_key =
        !ta.schema.embedded_key.empty() &&
        std::any_of(stmt.where.begin(), stmt.where.end(), [&](const parser::Condition& cond) {
            return !NamesTupleKey(ta.schema, cond.col.name);
        });
    if (by_key) {
        auto keyed = EmbeddedPurgeWindow(ta, stmt.where, stmt.where_byte_offset);
        if (!keyed.ok()) return Refused(keyed.status());
        if (!keyed.value().has_value()) return {"PURGED 0", false, 0};  // names no key
        window.lo = keyed.value()->lo;
        window.hi = keyed.value()->hi + 1;  // the fold's window is half open
        window.bounded = true;
    } else {
        window = FoldTupleKeyWindow(ta, stmt.where);
        if (window.unfolded != nullptr) {
            return Refused(PurgeConjunctRefusal(ta, *window.unfolded, stmt.where_byte_offset));
        }
    }
    const std::uint64_t lo = std::max(window.lo, catalog::kFirstRowId);
    const std::uint64_t hi = std::min(window.hi, kIdSpaceEnd);
    if (lo >= hi) return {"PURGED 0", false, 0};  // names no key

    // **An owned transaction per attempt** (BH-R5): a re-run after a wait
    // begins afresh, so the view it registers never predates the deleter
    // it waited for, and between attempts it holds nothing - no view to
    // keep the horizon down, no `IX` to keep a DDL out.
    auto opened = BeginWrite(session);
    if (!opened.ok()) return Refused(opened.status());
    WriteScope scope = opened.value();
    // `purged` keys are written whatever the decide does - their records
    // are no transaction's - so a commit that fails after them still says
    // how many (PU6).
    const auto partly = [](const Status& s, std::uint64_t purged) {
        return s.WithMessage(s.message() + "; this PURGE purged " + std::to_string(purged) +
                             " key(s) of its window before it, and running it again finishes "
                             "the window");
    };
    const auto ended = [&](DispatchOutcome out, std::uint64_t purged = 0) {
        const Status verdict = out.status.ok() && out.response.rfind("ERR", 0) != 0
                                   ? Status::OK()
                                   : (out.status.ok() ? Status::InvalidArgument(out.response)
                                                      : out.status);
        if (Status s = EndWrite(session, scope, verdict); !s.ok() && verdict.ok()) {
            return Refused(purged == 0 ? s : partly(s, purged));
        }
        return out;
    };

    // BH-R4: the relation's `IX` and no row or range unit. Held to the end
    // of the attempt, through the last spill release, because `CREATE
    // INDEX`'s backfill and an assertion build are safe only while their
    // `X` keeps this out (Census A).
    if (std::optional<Status> held =
            BorrowOrWait(scope, txn::LockKey::Relation(ta.oid), RepeatableReadWait::kCapable)) {
        return ended(Refused(*held));
    }

    // ---- Phase 1: judge the whole window, writing nothing (BH-R6) ------
    //
    // BH-R3: a target is a delete-marked slot whose deleter is decided and
    // resolved for every reader. A slot whose latest writer is in flight,
    // or whose deleter some reader cannot see yet, is a wait (PU4, PU5) -
    // the first one found ends the walk, since the attempt re-runs whole.
    struct Target {
        std::uint64_t tuple_key;
        std::uint64_t deleter;
    };
    std::vector<Target> targets;
    std::optional<DispatchOutcome::PurgeWait> pending;
    bool one_key_live = false;
    const bool one_key = hi - lo == 1;
    Status walked = VisitKeyedSlotsFrom(
        page_store_, ta, lo,
        [&](std::uint64_t tuple_key,
            const heap::PageView::Tuple& tuple) -> StatusOr<storage::VisitControl> {
            // A heap's walk is in no key order (DN): a key past the window
            // ends nothing there.
            if (tuple_key >= hi) {
                return ta.heap() ? storage::VisitControl::kContinue
                                 : storage::VisitControl::kStop;
            }
            const std::uint64_t trx = tuple.trx_id;
            const bool in_flight = txn_ != nullptr && txn_->IsInFlight(trx);
            if (tuple.deleted) {
                if (in_flight) {
                    pending = DispatchOutcome::PurgeWait{tuple_key, trx, /*horizon=*/false};
                    return storage::VisitControl::kStop;
                }
                if (txn_ != nullptr && !txn_->ResolvedForEveryReader(trx)) {
                    pending = DispatchOutcome::PurgeWait{tuple_key, trx, /*horizon=*/true};
                    return storage::VisitControl::kStop;
                }
                targets.push_back({tuple_key, trx});
                return storage::VisitControl::kContinue;
            }
            // PU3, BH-Q2: a live key refuses a window of one key - once its
            // writer has decided, since an undecided insert may yet roll
            // back - and a wider window passes over it.
            if (one_key) {
                if (in_flight) {
                    pending = DispatchOutcome::PurgeWait{tuple_key, trx, /*horizon=*/false};
                } else {
                    one_key_live = true;
                }
                return storage::VisitControl::kStop;
            }
            return storage::VisitControl::kContinue;
        });
    if (!walked.ok()) return ended(Refused(walked));
    if (one_key_live) {
        const std::uint32_t at = stmt.where.front().val.byte_offset;
        return ended(Refused(Status::InvalidArgument(
            "tuple key " + std::to_string(lo) +
            " is live; PURGE frees only a key whose row was deleted (byte " + std::to_string(at) +
            ")")));
    }
    if (pending.has_value()) {
        const std::string why =
            pending->horizon
                ? "a snapshot older than its DELETE's commit is still open"
                : "its latest writer, transaction " + std::to_string(pending->trx_id) +
                      ", has not decided";
        DispatchOutcome out = ended(Refused(Status::TxnConflict(
            "PURGE cannot free tuple key " + std::to_string(pending->tuple_key) + " yet: " + why +
            "; nothing was purged, and running it again once that ends will")));
        out.purge_wait = pending;
        return out;
    }

    if (purge_seam_for_test_) purge_seam_for_test_();

    // ---- Phase 2: each key whole, in key order (BH-R6, BH-R7) ----------
    //
    // Drain mode, as a rollback's: a pass that is not one row's mutation and
    // holds no latch between its keys. A refusal now keeps every key already
    // purged - each is whole - and says so (PU6, BH-Q5).
    std::uint64_t purged = 0;
    Status keyed = Status::OK();
    // In key order on a heap too, whose walk found them in page order.
    std::sort(targets.begin(), targets.end(),
              [](const Target& a, const Target& b) { return a.tuple_key < b.tuple_key; });
    {
        const storage::DrainOnPressure drain(page_store_);  // the keys, not the decide
        for (const Target& t : targets) {
            auto one = exec::PurgeKey(page_store_, wal_, ta, t.tuple_key, t.deleter);
            if (!one.ok()) {
                keyed = one.status();
                break;
            }
            if (one.value() == exec::PurgeOutcome::kPurged) ++purged;
        }
    }
    // A heap's purged slots are released once no index names them (DN-R2).
    if (purged > 0 && ta.heap()) heap_space().NoteDead(ta.oid);
    // `sys.relation_stats`' count (BO-S6), whatever the decide does: a
    // purged key is no transaction's (PU6).
    stats::RelationStats::Record(core_id_, ta.oid, stats::RelationWrite::kPurge, purged);
    if (!keyed.ok()) return ended(Refused(partly(keyed, purged)));
    return ended({"PURGED " + std::to_string(purged), false, purged}, purged);
}

DispatchOutcome CommandDispatcher::HandlePurgeIndex(const parser::PurgeStmt& stmt,
                                                     Session& session) {
    const std::string name_at = " (byte " + std::to_string(stmt.table_byte_offset) + ")";
    // DD-R8: the fence is a row's tuple unit (DD-R3), and the judge's horizon
    // the transaction manager's. Without either nothing keeps a writer off a
    // row while its entries go, so the statement is refused, never answered
    // a count of 0.
    if (locks_ == nullptr || txn_ == nullptr) {
        return Refused(Status::Unsupported(
            "PURGE INDEX needs the lock table and the transaction manager, and this dispatcher "
            "has " +
            std::string(locks_ == nullptr ? "no lock table" : "no transaction manager") +
            ": no unit would fence a row's writer while its entries are removed" + name_at));
    }
    auto named = ResolveNames(
        session, [&](const txn::ReadView* v) -> StatusOr<std::optional<catalog::SysIndexRow>> {
            return catalog_.LookupIndexByName(stmt.table_name, v);
        });
    if (!named.ok()) return Refused(named.status());
    if (!named.value().has_value()) {
        return Refused(Status::NotFound("no index named '" + stmt.table_name + "'" + name_at));
    }
    auto run = std::make_shared<PurgeIndexRun>(*this, session, named.value()->table_oid,
                                               named.value()->index_oid, stmt.table_name,
                                               stmt.table_byte_offset);
    return run->Start();
}

DispatchOutcome CommandDispatcher::HandlePurgeDroppedColumns(const parser::PurgeStmt& stmt,
                                                              Session& session) {
    const std::string at_name = " (byte " + std::to_string(stmt.table_byte_offset) + ")";

    auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
        return catalog_.ResolveRelation(stmt.schema, stmt.table_name,
                                        session.default_namespace(), stmt.table_byte_offset, v);
    });
    if (!oid.ok()) return Refused(oid.status());
    ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, nullptr, oid.value(), 0);  // IS, AT-R1

    // **A DDL transaction, though S2 writes no catalog row**: CD-S3's flag is
    // written in it, under the same `IX` (CD-OI-9). The cleans are no
    // transaction's - `kNoTxnId` - so a refusal or an abort keeps every row
    // already cleaned, and a re-run reads it clean and moves on.
    return InDdlStatement(session, [&](WriteScope& scope) -> DispatchOutcome {
        // The relation's `IX`, PURGE's (BH-R4): writers and readers proceed,
        // a column DDL waits. Its first grant is where a memo that moved
        // since this statement's head re-runs the statement
        // (`BorrowChain`, AT-S5e), so the layout read below, the word `W`
        // and the dropped flags it shows are one schema, every drop in it
        // committed.
        if (std::optional<Status> held = BorrowOrWait(
                scope, txn::LockKey::Relation(oid.value()), RepeatableReadWait::kCapable)) {
            return Refused(*held);
        }
        auto access = catalog_.InitTableAccess(oid.value());
        if (!access.ok()) return Refused(access.status());
        const catalog::TableAccess& ta = *access.value();
        const std::vector<std::uint16_t> targets = exec::DroppedColumns(ta);
        if (targets.empty()) {
            return Refused(Status::NotImplemented("'" + stmt.table_name +
                                                 "' has no dropped column, so PURGE DROPPED "
                                                 "COLUMNS has nothing to clean" +
                                                 at_name));
        }

        // **The statement epoch** (CD §3 point 3, `[quiet-wrong]`): a
        // statement whose `IS` a drop's `X` refused may read on with the
        // layout it bound, in which the column is live (`txn.md` §5), and
        // would read a zeroed cell as NULL or follow a released spill. `W`
        // is the word this statement's head published - nothing below the
        // `IX` revalidates - and at or above every drop the layout shows, so
        // every statement at or above it bound the column as dropped. With
        // no epochs there is no other core to wait for (the synchronous
        // path).
        const std::uint64_t word = catalog_.cache_built_at();
        if (epochs_ != nullptr && !epochs_->AllAtLeast(word)) {
            DispatchOutcome out = Refused(Status::TxnConflict(
                "PURGE DROPPED COLUMNS cannot clean '" + stmt.table_name +
                "' yet: an older statement may still read its dropped columns as live; nothing "
                "was cleaned, and running it again once that statement ends will"));
            out.purge_wait = DispatchOutcome::PurgeWait{0, 0, false, word};
            return out;
        }

        // ---- Batches: a read walk judges, then each dirty row is cleaned --
        //
        // The walk holds each leaf shared and writes nothing; the clean
        // re-reads every row under its own exclusive hold, so what the walk
        // saw is a hint. A batch bounds what is remembered between the two.
        constexpr std::size_t kCleanBatch = 512;
        std::uint64_t cleaned = 0;
        std::uint64_t released = 0;
        std::uint64_t blocked = 0;
        std::optional<DispatchOutcome::PurgeWait> pending;
        const auto partly = [&](const Status& s) {
            return s.WithMessage(s.message() + "; this PURGE cleaned " + std::to_string(cleaned) +
                                 " row(s) before it, and running it again finishes the relation");
        };
        const auto resolved = [this](std::uint64_t trx) {
            return txn_ == nullptr || txn_->ResolvedForEveryReader(trx);
        };
        std::vector<std::uint64_t> dirty;
        std::uint64_t from = catalog::kFirstRowId;
        for (;;) {
            dirty.clear();
            std::optional<std::uint64_t> resume;
            Status walked = VisitKeyedSlotsFrom(
                page_store_, ta, from,
                [&](std::uint64_t tuple_key,
                    const heap::PageView::Tuple& tuple) -> StatusOr<storage::VisitControl> {
                    if (exec::DroppedCellsClean(ta, targets, tuple.payload)) {
                        return storage::VisitControl::kContinue;
                    }
                    // A heap's walk is in no key order, so a key is no place
                    // to resume from (DN): its dirty rows are taken in one walk.
                    if (dirty.size() == kCleanBatch &&
                        !ta.heap()) {
                        resume = tuple_key;
                        return storage::VisitControl::kStop;
                    }
                    dirty.push_back(tuple_key);
                    return storage::VisitControl::kContinue;
                });
            if (!walked.ok()) return Refused(partly(walked));

            if (purge_seam_for_test_) purge_seam_for_test_();
            {
                const storage::DrainOnPressure drain(page_store_);  // PURGE's phase 2
                for (const std::uint64_t key : dirty) {
                    auto one = exec::CleanDroppedCells(page_store_, wal_, ta, targets, key,
                                                       resolved);
                    if (!one.ok()) return Refused(partly(one.status()));
                    switch (one.value().outcome) {
                        case exec::CleanOutcome::kCleaned:
                            ++cleaned;
                            released += one.value().spills_released;
                            break;
                        case exec::CleanOutcome::kUnresolved: {
                            ++blocked;
                            if (pending.has_value()) break;
                            const std::uint64_t trx = one.value().trx_id;
                            const bool in_flight = txn_ != nullptr && txn_->IsInFlight(trx);
                            pending = DispatchOutcome::PurgeWait{key, trx, !in_flight};
                            break;
                        }
                        case exec::CleanOutcome::kAlreadyClean:
                        case exec::CleanOutcome::kAbsent: break;
                    }
                }
            }
            if (!resume.has_value()) break;
            from = *resume;
        }

        if (pending.has_value()) {
            const std::string why =
                pending->horizon
                    ? "a snapshot older than its writer's commit is still open"
                    : "its writer, transaction " + std::to_string(pending->trx_id) +
                          ", has not decided";
            DispatchOutcome out = Refused(Status::TxnConflict(
                "PURGE DROPPED COLUMNS cannot clean tuple key " +
                std::to_string(pending->tuple_key) + " of '" + stmt.table_name + "' yet: " + why +
                "; " + std::to_string(blocked) + " row(s) are blocked, " +
                std::to_string(cleaned) + " were cleaned, and running it again finishes it"));
            out.purge_wait = pending;
            return out;
        }

        // ---- CD-S3: every reachable version clean - sweep, then flag ------
        //
        // Reached only by an attempt whose epoch gate passed and whose walk
        // met no dirty row it could not clean. A dirty head was cleaned only
        // under its writer's resolution, so no reader reaches below it; and a
        // clean head's older versions are clean, because no writer but this
        // gated pass turns a dirty image clean - an UPDATE copies the dropped
        // cells and a rollback restores what its writer copied (CD-S0 P3).
        // `ta` is not read past the flag check below: a drop or the flag
        // moves the memo it lives in.
        const bool all_flagged =
            std::all_of(targets.begin(), targets.end(), [&](std::uint16_t pos) {
                return ta.schema.columns[pos].slot_clean();
            });
        //
        // (a) A column Cabin on a target position (CD-OI-10 (a)): a column
        // CREATE CABIN takes no relation lock, so the controller's or an
        // operator's can land between a DROP's restrict and its write, or on
        // a reusing ADD that then rolls back to the dropped row (CD-S0 P5).
        // No statement can name the column to drop it, and a reuse would
        // inherit it. Asked of every target, flagged already or not, so a
        // re-run removes one. Transactionless, as DROP CABIN is: a Cabin on a
        // dropped position is never served, so dropping it is always right.
        auto swept = SweepColumnCabins(oid.value(), targets);
        if (!swept.ok()) return Refused(partly(swept.status()));
        // (b) The flag, in this statement's DDL transaction under its `IX`
        // (CD-OI-9 (a)), so a rollback - here or at mount - clears it. A
        // re-run with every target flagged opens no DDL and moves no word.
        if (!all_flagged) {
            DdlScope ddl = DdlScopeFor(scope);
            std::vector<catalog::CatalogRowChange> changed;
            auto flagged =
                catalog_.MarkColumnsSlotClean(oid.value(), targets, ddl.trx_id, &changed);
            NoteCatalogRowChanges(ddl, changed);
            if (!flagged.ok()) return Refused(partly(flagged.status()));
        }

        std::string reply = "PURGED DROPPED COLUMNS " + stmt.table_name + ": " +
                            std::to_string(targets.size()) + " column(s) clean, " +
                            std::to_string(cleaned) + " row(s) cleaned, " +
                            std::to_string(released) + " spill(s) released";
        for (const std::uint64_t cabin_id : swept.value()) {
            reply += ", cabin " + std::to_string(cabin_id) + " dropped";
        }
        return {reply, false, cleaned};
    });
}

DispatchOutcome CommandDispatcher::DeleteInner(std::string_view line, WriteScope& scope,
                                               const txn::Snapshot& snapshot,
                                               WalkCursor resume_from,
                                               const exec::StatementContext& context) {
    // Keyed by its shape, as an INSERT and an UPDATE are (DF-Q11 (a)).
    auto parsed = ParseKeepingShape(line, scope.session);
    if (!parsed.ok()) return Refused(parsed.status());
    if (!std::holds_alternative<parser::DeleteStmt>(parsed.value())) {
        return {"ERR expected a DELETE statement", false};
    }
    const auto& stmt = std::get<parser::DeleteStmt>(parsed.value());
    if (auto refused = AnalyzeWithReturning(stmt.returning)) return Refused(*refused);

    // As INSERT and UPDATE (DT3c): a write resolves under its session.
    auto oid = ResolveNames(scope.session, [&](const txn::ReadView* v) {
        // The statement's namespace, carried across a park with its NOW().
        return catalog_.ResolveRelation(stmt.schema, stmt.table_name, context.default_namespace,
                                        stmt.table_byte_offset, v);
    });
    if (!oid.ok()) return Refused(oid.status());
    ReadBorrow borrow(locks_, NextReadHolder(), &read_borrows_, &statement_binding_, oid.value(),
                      stmt.schema.empty() ? context.default_namespace : 0);  // AT-R1

    auto access = catalog_.InitTableAccess(oid.value());
    if (!access.ok()) return Refused(access.status());
    const catalog::TableAccess& ta = *access.value();
    if (auto refused = ReturningWithoutTransaction(stmt.returning, scope.txn)) {
        return Refused(*refused);
    }

    // Before anything is marked: UPDATE's rule and UPDATE's reason. A
    // delete-mark is a write.
    if (Status admitted = CheckWriteAdmission(ta); !admitted.ok()) {
        return Refused(admitted);
    }

    // The same WHERE compilation UPDATE uses, so a DELETE's predicate means
    // exactly what the SELECT that found the rows meant.
    auto predicates = ResolveNames(scope.session, [&](const txn::ReadView* v) {
        return exec::CompileWhere(catalog_, ta, stmt.table_name, stmt.where, v, &borrow,
                                  &context);
    });
    if (!predicates.ok()) return Refused(predicates.status());
    NoteStatementCompiled();
    // The walk's first stage, its claim and its park are UPDATE's too
    // (`WriteWalk`). Stage 1 decodes only what the WHERE reads; `mark`
    // completes a row that qualified.
    WriteWalk walk(*this, scope, ta, snapshot, predicates.value(), resume_from.targets);
    walk.slice = WriteSliceFor(scope);  // DT, as UPDATE
    exec::ChainFrame& frame = walk.frame;
    const std::vector<std::byte>& payload_copy = walk.payload_copy;
    const std::uint64_t filter_mask = predicates.value().filter_columns;
    // The reverse hoist retired with the fan-out (AT-S5f); its history is
    // at cf889b63. The check runs per row inside the walk, because a walk
    // that sees every chain has nothing to ask anyone - and it mints its
    // own view, after the row's `X` (`CheckNoChildrenBeforeDelete`).

    std::uint32_t deleted = resume_from.rows_done;  // AO-S3b, as UPDATE

    // The unit this write declares, as UPDATE - `UpdateParsed`'s site
    // states the argument.
    const std::optional<txn::LockKey> declared = DeclaredWriteBorrow(ta, stmt.where);
    // DU-S1 and DU-S3, as UPDATE's: the bound, and the plan's pin.
    const WritePlan plan = WritePlanFor(ta.oid, line, scope.session);
    walk.BoundBy(FoldTupleKeyWindow(ta, stmt.where), plan.pin());
    NoteWritePlan(plan, walk.pin_declined());
    if (declared.has_value()) {
        // `kFutile`, and `UpdateParsed`'s site states the argument.
        if (std::optional<Status> held =
                BorrowOrWait(scope, *declared, RepeatableReadWait::kFutile)) {
            return Refused(*held);
        }
    }

    auto mark = [&](PageId page_id, heap::PageView& page, std::uint16_t slot) -> Status {
        auto qualified = walk.Qualify(page, slot);
        if (!qualified.ok()) return qualified.status();
        if (!qualified.value().has_value()) return Status::OK();
        const std::uint64_t id = qualified.value()->id;
        const std::uint64_t trx_id = qualified.value()->trx_id;
        const std::uint64_t undo_ptr = qualified.value()->undo_ptr;

        // ---- Stage 2: complete the row that qualified -------------------
        //
        // **The frame is read after this point** - the assertion enforcer
        // takes the departing row's values from it - so a masked row must
        // be finished before anything downstream sees it, or a slot outside
        // the mask would hand over the *previous* row's value. The step VM
        // completes a matched row with the same complement decode.
        //
        // The complement needs no width arithmetic of its own: the decoder
        // clamps the mask to the relation's column count, so `~filter_mask`
        // names the rest and nothing beyond it. Deliberately not gated on
        // whether an assertion exists - that would couple the decode to one
        // downstream reader, and the next reader added here would silently
        // get stale slots.
        if (filter_mask != exec::kAllColumnsMask) {
            if (Status s = exec::DecodeAndResolve(page_store_, ta.schema, ta.layout, payload_copy,
                                                  frame.SlotsFor(0), ~filter_mask,
                                                  walk.frame_spills);
                !s.ok()) {
                return s;
            }
        }

        // `X`: the row goes. A held row answers OK with nothing marked, and
        // the walk stops on it.
        auto claimed = walk.Claim(*qualified.value(), declared.has_value(),
                                  txn::LockMode::kExclusive);
        if (!claimed.ok()) return claimed.status();
        if (!claimed.value()) return Status::OK();

        // ---- The Transition check (BV-R3) ------------------------------
        //
        // The departing row's state must be a deletable one. After the
        // conflict check - the frame is the head this writer holds - and
        // before the reverse check, which may wait: a refusal the row alone
        // decides waits for nobody.
        if (!ta.transitions.empty()) {
            if (Status s = exec::CheckTransitionDelete(ta, frame.SlotsFor(0), id); !s.ok()) {
                return s;
            }
        }

        // ---- The reverse check (docs/spec/foreign-keys.md §3) ----------
        //
        // RESTRICT: a row still referenced may not be deleted. Run per
        // qualifying row, since the id being deleted *is* the value every
        // child is checked against, and before the mark - the same
        // check-before-write ordering INSERT uses, and here it also means a
        // refused delete leaves no undo record behind.
        if (!ta.fkeys_in.empty()) {
            if (Status s = CheckNoChildrenBeforeDelete(ta, id, scope); !s.ok()) {
                // AY-Q8: a child row whose writer has not decided parks the
                // walk here, as a held row does above - nothing of this row
                // is written yet. The check recorded the writer; a held row
                // above would have returned before reaching it.
                if (blocking_writer_ != 0) {
                    walk.parked_on_row = true;
                    walk.blocked_verdict = s;
                    return Status::OK();
                }
                return s;
            }
        }

        // ---- The assertion departure (§4.2's DELETE row) ----------------
        //
        // Check-free (AS11: strictly decreasing cannot violate an upper
        // bound) but **not** maintenance-free: §5's coverage contract is
        // "100% of live rows", and a header that kept counting deleted rows
        // would overstate forever - nothing prunes - refusing valid writes
        // without bound. The departure entry is what keeps
        // header == Σ(entries) true while the aggregate goes down. Before
        // the undo record, so a failure here leaves none behind.
        if (enforcer_->AnyOn(ta.oid)) {
            if (Status s = enforcer_->ReserveDelete(page_store_, wal_, WriterId(scope), ta.oid,
                                                   frame.SlotsFor(0), id, page_id, slot);
                !s.ok()) {
                return s;
            }
        }

        std::uint64_t new_trx_id = trx_id;
        std::uint64_t new_undo_ptr = undo_ptr;
        if (scope.txn != nullptr) {
            // **An empty image.** A delete-mark changes no tuple bytes, so
            // there are none to restore; stepping back over this record
            // keeps whatever payload the reader already had (section 4.3).
            txn::UndoRecordFields rec{};
            rec.prior_trx_id = trx_id;
            rec.prior_undo_ptr = undo_ptr;
            rec.target_page_id = page_id;
            rec.target_slot = slot;
            rec.type = static_cast<std::uint8_t>(txn::UndoRecordType::kDeleteMark);

            auto ptr = txn_->AppendUndo(*scope.txn, rec, id, {});
            if (!ptr.ok()) return ptr.status();
            new_trx_id = scope.txn->id();
            new_undo_ptr = ptr.value();

            txn_->NoteDeleteMark(*scope.txn, ta.oid, page_id, slot, id, trx_id, undo_ptr);
        }

        auto again = page_store_.Get(page_id);
        if (!again.ok()) return again.status();
        heap::PageView fresh(again.value().bytes());

        // Two writes, and both are needed: the header carries the link back
        // to the version this supersedes, and the slot flag is what makes
        // the row gone for newer readers. DeleteMark re-stamps the writer,
        // so the header write goes first.
        auto reread = fresh.ReadTuple(slot);
        if (!reread.ok()) return reread.status();
        const std::vector<std::byte> same(reread.value().payload.begin(),
                                          reread.value().payload.end());
        if (Status s = fresh.OverwriteTuple(slot, same, new_trx_id, new_undo_ptr); !s.ok()) {
            return s;
        }
        if (Status s = fresh.DeleteMark(slot, new_trx_id); !s.ok()) return s;

        if (wal_ != nullptr && scope.txn != nullptr) {
            std::array<std::byte, wal::kDeleteMarkPayloadSize> buf{};
            const wal::HeapDeleteMarkPayload fields{new_trx_id, slot};
            if (auto n = wal::EncodeHeapDeleteMark(buf, fields); !n.ok()) return n.status();
            auto rec = wal_->Append(
                wal::RecordSpec{wal::RecordType::kHeapDeleteMark, scope.txn->id(), page_id}, buf);
            if (!rec.ok()) return rec.status();
            if (Status s = page_store_.StampPageLsn(page_id, rec.value()); !s.ok()) return s;
        }

        // No Cabin write hook, and no index one either: removal is
        // forbidden (cabin.md section 5, index.md IX2), because an
        // older snapshot may still match this row through the undo chain.
        // The entry stays and the read-time check subtracts it - which is
        // the visibility predicate as well as the key re-check.
        //
        // Stated rather than left as an omission: a DELETE calling
        // MaintainIndexes with nothing to do would read as maintenance that
        // happens to be empty, when the truth is that maintenance here would
        // be a defect.

        // A heap's slot is released later, once no reader needs the row
        // and no index names it (DN-R2): queued for the release's driver.
        if (ta.heap()) {
            heap_space().NoteDead(ta.oid);
        }
        ++deleted;
        return Status::OK();
    };

    // The same point-lookup fast path SELECT and UPDATE take, and the same
    // contract: the locator picks the slot to look at, never which rows
    // match, so falling through to the scan produces the identical answer.
    // `mark` tests the row against the whole WHERE, and a WHERE holding a
    // subquery names no target, as UPDATE's point arm states.
    //
    // One descent to `key` and `mark` on the slot it finds: the single-key
    // arm's body, and a list's once per value (CU-S3).
    using PointWrite = WriteWalk::PointWrite;
    const auto mark_at = [&](std::uint64_t key) -> StatusOr<PointWrite> {
        TupleKeyLookup found = LocateByTupleKey(ta, key);
        if (found.kind == TupleKeyLookup::Kind::kAbsent) return PointWrite::kAbsent;
        if (found.kind != TupleKeyLookup::Kind::kAt) return PointWrite::kScan;
        // Through the held leaf, as UPDATE's point arm (btree.hpp `Location`).
        heap::PageView page(found.at.leaf.bytes());
        if (Status s = mark(found.at.page_id, page, found.at.slot); !s.ok()) return s;
        // AO-S3b, and UPDATE's point arm states the argument: a held row
        // leaves `mark` answering OK with nothing marked.
        return walk.parked_on_row ? PointWrite::kParked : PointWrite::kOffered;
    };
    // Not on a resume, and UPDATE's point arm states the argument (DT-R3).
    if (std::optional<std::uint64_t> tuple_key =
            resume_from.active ? std::nullopt : walk.PointKey();
        tuple_key.has_value()) {
        StatusOr<PointWrite> marked = mark_at(*tuple_key);
        if (!marked.ok()) return Refused(marked.status());
        switch (marked.value()) {
            case PointWrite::kAbsent:
                return {"DELETED 0", false, 0};
            case PointWrite::kParked:
                // Rendering the count would answer `DELETED 0` for a row
                // this statement is waiting on.
                return Refused(walk.blocked_verdict);
            case PointWrite::kOffered:
                return WroteRows("DELETED " + std::to_string(deleted), deleted, oid.value());
            case PointWrite::kScan:
                break;
        }
    }

    // AO-S3b, and `UpdateParsed`'s site states the argument.
    WalkCursor walk_cursor = resume_from;

    // The key arms, as UPDATE's (CU-S3, DR-S3a, DU; `WriteByKeys`).
    {
        auto done = walk.WriteByKeys(walk_cursor, mark_at);
        if (!done.ok()) return Refused(done.status());
        if (auto stopped = walk.StopOutcome(walk_cursor, deleted)) return std::move(*stopped);
        if (done.value().value_or(false)) {
            return WroteRows("DELETED " + std::to_string(deleted), deleted, oid.value());
        }
    }

    auto any = walk.CollectTargets();
    if (!any.ok()) return Refused(any.status());
    if (!any.value()) return {"DELETED " + std::to_string(deleted), false, deleted};

    walk_cursor.targets = walk.targets;
    Status scan = walk.Visit(
        storage::PageAccess::kWrite,
        [&](PageId page_id, heap::PageView& page,
            std::uint16_t slot) -> StatusOr<storage::VisitControl> {
            if (Status s = mark(page_id, page, slot); !s.ok()) return s;
            // AO-S3b, and UPDATE's walk states the argument.
            if (walk.parked_on_row) return storage::VisitControl::kStop;
            return storage::VisitControl::kContinue;
        },
        &walk_cursor);
    if (!scan.ok()) return Refused(scan);

    if (auto stopped = walk.StopOutcome(walk_cursor, deleted)) return std::move(*stopped);

    return WroteRows("DELETED " + std::to_string(deleted), deleted, oid.value());
}

}  // namespace kds::server
