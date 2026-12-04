#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

// RocksDB-Status-style explicit error type. rules.md #1: `throw` is
// forbidden everywhere in the engine; every fallible function returns one
// of these instead, and constructors must not fail (fallible construction
// goes through a static factory returning StatusOr<T>).

namespace kds {

enum class StatusCode {
    kOk = 0,
    kInvalidArgument,
    kOutOfSpace,
    kNotFound,
    kAlreadyExists,
    kOutOfRange,
    kCorruption,
    kIoError,
    // A write lost a first-updater-wins race (docs/spec/txn.md §5): the row was
    // written by a transaction still in flight, or one that committed after
    // the writer's read view. Appending is free - nothing persists a
    // StatusCode, and no on-disk format encodes one.
    //
    // The only **retryable** code in this enum, and the distinction matters
    // outward: it maps to wire::ErrorCategory::kTxnConflict with
    // retryable = 1, which docs/spec/protocol.md §11 calls part of the
    // compatibility surface because client libraries build retry loops on
    // that bit. Every other code here means "this will fail the same way
    // again".
    kTxnConflict,
    // A form this engine's architecture cannot admit, ever (operator rule,
    // 2026-08-31). Distinct from kInvalidArgument on purpose - the statement
    // is well-formed and the position it carries points at what the engine
    // will not do, not at a typo - and distinct from kNotImplemented below,
    // which is the whole point of the pair.
    //
    // **The test is whether a later release could lift it without changing
    // the architecture.** If it could, the refusal is kNotImplemented. This
    // code is for the refusals where it could not: one falls out of a hard
    // invariant (an UPDATE of `keyidentity`, invariant 11 - the id is the engine's
    // and the relation's key is a column over it), out of a fixed structure's ceiling (the
    // subquery nesting depth), out of a format
    // (comparing decimals of different width or scale, which are different
    // types), or out of a protocol's shape (a `$name` bind on a wire that
    // has no bind step). A client seeing this must rewrite the statement,
    // on this release and on every later one.
    kUnsupported,
    // A scalar subquery returned more than one row (docs/spec/parser-v2.md §2).
    // Parse time cannot prove cardinality in general, so this is per
    // execution; zero rows is NULL and not an error. Picking a first row
    // instead would make the answer depend on physical order.
    kCardinalityViolation,
    // A caller spent a bound the engine sets on it. Two today, and the
    // wire detail says which (protocol.md section 11): a statement's
    // per-statement work budget (exec/budget.hpp), and a transaction's
    // borrow cap (txn/lock_table.hpp, AO-R10 - max_locks_per_txn).
    // Distinct from kOutOfSpace, which is about storage: nothing is full
    // here, the caller was simply going to use more than it is allowed to.
    // Not retryable - re-running does the same work and stops at the same
    // place; the fix is a different statement, or a shorter transaction.
    //
    // It exists because a cooperative core yields mid-statement only at a
    // `SELECT`'s slice boundary (BA-S15), so an unbounded statement holds
    // that core, or its view and its borrow, against every other client.
    // Failing after a bounded amount of work is the kinder answer than a
    // connection that never replies.
    kResourceExhausted,
    // A write would leave a foreign key unsatisfied (docs/spec/foreign-keys.md
    // F2): a child row referencing a parent that is not there, or a parent
    // delete with a child still referencing it. RESTRICT, the only action v1
    // has.
    //
    // **Not retryable, and its sibling case deliberately is.** A check that
    // meets a *committed* absence will meet it again, so this code says
    // "wrong statement". A check that meets an **in-flight** writer instead
    // answers kTxnConflict, because that one may succeed on a retry - which
    // is the whole of F3's fail-fast rule, and why it needs no code of its
    // own: the retryable case already had one, and clients already retry on
    // it. Splitting the two verdicts across an existing retryable code and a
    // new non-retryable one keeps the wire's `retryable` bit - a
    // compatibility surface (docs/spec/protocol.md §11) - one code wide.
    kFkViolation,
    // A write would take a declared assertion's group aggregate past its
    // bound (docs/spec/assertion.md §4.4, AS9): the admission check refused
    // the statement before anything was mutated.
    //
    // **Not retryable, and the near-miss is deliberate.** The aggregate a
    // check reads counts committed *and* reserved rows (§4.1), so there is
    // one race where a retry could succeed: a refusal caused by a
    // reservation whose transaction later aborts. §4.3 accepts that as a
    // bounded false rejection precisely because it can only happen where at
    // most one contender could have won anyway - so granting the code the
    // retryable bit would buy that sliver at the price of every client
    // spinning on a group that is genuinely full, which is the common case
    // a bound exists for. A violation against committed state answers the
    // same way forever, kFkViolation's argument exactly.
    kAssertionViolation,
    // **A statement whose outcome nobody can state**: it may have
    // committed, it may never have run. Produced since EL-S1 by a commit
    // whose record was appended and whose durability the log then refused
    // (`WalManager::Commit`'s inline sync,
    // `CommandDispatcher::CommitDurabilityRefusal`; `txn.md` §6). Statement
    // shipping, its first producer, retired at AT-S6 (cf889b63).
    //
    // **Its whole reason for existing is that it is not retryable.** Every
    // other refusal in this enum means "nothing happened" - a retry is at
    // worst wasted work. This one does not, and the engine issues tuple
    // keys, so a client that retried on it would insert the row twice with
    // two different ids and no way to notice. Folding it into
    // kTxnConflict, which is where a timeout would naturally land, is
    // precisely the mistake: that code carries the wire's `retryable` bit
    // and clients build retry loops on it (docs/spec/protocol.md §11).
    //
    // It is also not kIoError, though that is where an unrecognised code
    // decodes to. IoError says the engine failed to do something; this
    // says the engine may well have *done* it. A client seeing this must
    // read its own data back before deciding anything - which is advice
    // no other code in this enum needs to carry.
    kUnknownOutcome,
    // A form the design admits and nobody has built yet (operator rule,
    // 2026-08-31). The sibling of kUnsupported above, and the two are
    // separated because they tell a client two different things: this one
    // says *this release*, and a client may feature-detect and try again
    // against a later server; kUnsupported says *this engine*, and a client
    // that waits for it is waiting forever.
    //
    // Everything an owning doc calls "out of scope for v1", "deferred", or
    // names as an open task in a workplan spells itself here: outer joins,
    // `NOT` outside `NOT IN`/`NOT EXISTS`, CTEs, derived tables, UNIQUE
    // indexes, multi-column cabins, ALTER TABLE's data-moving verbs. What it
    // does **not** mean is "try again in a moment": within one process both
    // codes are equally permanent, and every caller that treats kUnsupported
    // as a settled refusal (exec/cabin_optimizer_exec.cpp's BUILDING park is
    // the live one) must treat this identically. The difference is across
    // releases, not across retries - neither code is retryable.
    kNotImplemented,
    // **A statement its client cancelled** (docs/spec/protocol.md §10,
    // BA-S15): an out-of-band `C_CANCEL` set the session's flag and the walk
    // saw it at a slice boundary. Not retryable - the client asked for the
    // statement to stop - and it means "nothing this statement would have
    // returned was returned", never "nothing happened": a cancel is observed
    // only where a read yields, so nothing it ends has written.
    kCancelled,
    // **A Transition the write broke** (BV-Q3,
    // `instructions/v3.2.0/workorder-bv-transition-constraints.md`): an
    // INSERT in a state outside the initial set, an UPDATE along no declared
    // edge, a DELETE from a state outside the deletable set. The fourth
    // constraint code, beside kFkViolation and kAssertionViolation and for
    // their reason: a violation against the row as it stands answers the
    // same way forever, so it is not retryable, and folding it into
    // kInvalidArgument would give a client nothing to switch on.
    kTransitionViolation,
    // **A write inside a `READ ONLY` transaction** (CS, `docs/spec/txn.md`
    // §1): refused at the statement head, before anything is touched. Its
    // own code rather than kInvalidArgument, because the statement is
    // well-formed and would run outside the transaction - a client must be
    // able to tell "wrong statement" from "wrong transaction" - and not
    // kUnsupported/kNotImplemented, because the engine admits the write and
    // the transaction's declaration is what refuses it. Not retryable: the
    // same statement in the same transaction is refused the same way.
    kReadOnlyTransaction,
    // **A page the device could not hand over without waiting** (DE,
    // `storage/miss_refusal.hpp`): a fetch made under an armed refusal, or
    // with the walk's refusing access kind, found the page outside the pool
    // and outside the operating system's cache. **Internal, and never a
    // client's**: the statement that receives it is discarded and run again
    // once the page has been read off its reactor, and its last run reads
    // synchronously, so this code ends at the dispatcher or at the walk's
    // page loop. Its own code so that no test of another code - `NotFound`
    // as "absent", `TxnConflict` as "descend again", `ResourceExhausted` as
    // "the pool is full" - can match it. Not retryable by a client: a
    // client never sees it.
    kNotResident,
    // **A statement's `PLAN STRICT (...)` this execution cannot meet**
    // (FO-S1, FO-Q2 (a)): the clause is right on its face, and these values
    // leave its order or a pin nothing to run - a refusal that is neither
    // the statement being wrong (`InvalidArgument`, refused for every
    // value) nor a feature (`NotImplemented`). Not retryable: the same
    // values meet the same clause.
    kPlanUnmet,
    // **A templated transaction's `CHECK` that did not hold** (GB-S2, GB-Q5;
    // `docs/spec/template.md` §4a): the guard's predicate over the call's
    // parameters and carried values answered false or unknown. The fifth
    // constraint code, for the reason of the other four: the same call over
    // the same rows is refused the same way, so it is not retryable, and a
    // client switches on it to tell "insufficient funds" from a statement
    // being wrong.
    kCheckViolation,
};

// True for a Status a caller may sensibly re-issue the same statement for.
// Spelled out here rather than at each call site so the wire layer's
// `retryable` bit and the engine's notion of retryable cannot drift.
//
// **One code, by decision** (docs/spec/protocol.md section 11: the bit is a
// compatibility surface). Everything the engine means by "wait and retry"
// spells itself kTxnConflict - a lost write race, a lock wait past the fault
// net. kResourceExhausted stays for what a retry cannot fix: a
// cap, a budget, a ring's backpressure.
constexpr bool IsRetryable(StatusCode code) noexcept { return code == StatusCode::kTxnConflict; }

class [[nodiscard]] Status {
public:
    Status() noexcept : code_(StatusCode::kOk) {}

    static Status OK() { return Status(); }
    static Status InvalidArgument(std::string msg) {
        return Status(StatusCode::kInvalidArgument, std::move(msg));
    }
    static Status OutOfSpace(std::string msg) {
        return Status(StatusCode::kOutOfSpace, std::move(msg));
    }
    static Status NotFound(std::string msg) {
        return Status(StatusCode::kNotFound, std::move(msg));
    }
    static Status AlreadyExists(std::string msg) {
        return Status(StatusCode::kAlreadyExists, std::move(msg));
    }
    static Status OutOfRange(std::string msg) {
        return Status(StatusCode::kOutOfRange, std::move(msg));
    }
    static Status Corruption(std::string msg) {
        return Status(StatusCode::kCorruption, std::move(msg));
    }
    static Status IoError(std::string msg) { return Status(StatusCode::kIoError, std::move(msg)); }
    static Status TxnConflict(std::string msg) {
        return Status(StatusCode::kTxnConflict, std::move(msg));
    }
    static Status Unsupported(std::string msg) {
        return Status(StatusCode::kUnsupported, std::move(msg));
    }
    static Status CardinalityViolation(std::string msg) {
        return Status(StatusCode::kCardinalityViolation, std::move(msg));
    }
    static Status ResourceExhausted(std::string msg) {
        return Status(StatusCode::kResourceExhausted, std::move(msg));
    }
    static Status FkViolation(std::string msg) {
        return Status(StatusCode::kFkViolation, std::move(msg));
    }
    static Status AssertionViolation(std::string msg) {
        return Status(StatusCode::kAssertionViolation, std::move(msg));
    }
    static Status UnknownOutcome(std::string msg) {
        return Status(StatusCode::kUnknownOutcome, std::move(msg));
    }
    static Status NotImplemented(std::string msg) {
        return Status(StatusCode::kNotImplemented, std::move(msg));
    }
    static Status Cancelled(std::string msg) {
        return Status(StatusCode::kCancelled, std::move(msg));
    }
    static Status TransitionViolation(std::string msg) {
        return Status(StatusCode::kTransitionViolation, std::move(msg));
    }
    static Status ReadOnlyTransaction(std::string msg) {
        return Status(StatusCode::kReadOnlyTransaction, std::move(msg));
    }
    static Status PlanUnmet(std::string msg) {
        return Status(StatusCode::kPlanUnmet, std::move(msg));
    }
    static Status CheckViolation(std::string msg) {
        return Status(StatusCode::kCheckViolation, std::move(msg));
    }
    static Status NotResident(std::string msg) {
        return Status(StatusCode::kNotResident, std::move(msg));
    }

    // A status decoded off a wire: the code as the integer it travelled as,
    // and a message the receiver chose. **A code outside the enum degrades
    // to IoError** rather than being trusted - nothing persists a
    // StatusCode and no on-disk format encodes one, so a stray integer is a
    // build disagreeing with itself. The one decode for every wire that
    // carries a code (an error reply's `code=` token): two switches drifted once
    // - one read kAlreadyExists as IoError - and this is what keeps a third
    // from drifting.
    static Status FromWire(std::uint32_t code, std::string msg) {
        switch (static_cast<StatusCode>(code)) {
            case StatusCode::kOk: return OK();
            case StatusCode::kInvalidArgument: return InvalidArgument(std::move(msg));
            case StatusCode::kOutOfSpace: return OutOfSpace(std::move(msg));
            case StatusCode::kNotFound: return NotFound(std::move(msg));
            case StatusCode::kAlreadyExists: return AlreadyExists(std::move(msg));
            case StatusCode::kOutOfRange: return OutOfRange(std::move(msg));
            case StatusCode::kCorruption: return Corruption(std::move(msg));
            case StatusCode::kIoError: return IoError(std::move(msg));
            case StatusCode::kTxnConflict: return TxnConflict(std::move(msg));
            case StatusCode::kUnsupported: return Unsupported(std::move(msg));
            case StatusCode::kCardinalityViolation: return CardinalityViolation(std::move(msg));
            case StatusCode::kResourceExhausted: return ResourceExhausted(std::move(msg));
            case StatusCode::kFkViolation: return FkViolation(std::move(msg));
            case StatusCode::kAssertionViolation: return AssertionViolation(std::move(msg));
            case StatusCode::kUnknownOutcome: return UnknownOutcome(std::move(msg));
            case StatusCode::kNotImplemented: return NotImplemented(std::move(msg));
            case StatusCode::kCancelled: return Cancelled(std::move(msg));
            case StatusCode::kTransitionViolation: return TransitionViolation(std::move(msg));
            case StatusCode::kReadOnlyTransaction: return ReadOnlyTransaction(std::move(msg));
            case StatusCode::kNotResident: return NotResident(std::move(msg));
            case StatusCode::kPlanUnmet: return PlanUnmet(std::move(msg));
            case StatusCode::kCheckViolation: return CheckViolation(std::move(msg));
        }
        return IoError(std::move(msg));
    }

    // The same failure, said with more context: "<prefix>: <message>",
    // keeping the code. For a layer that knows *which* column or relation a
    // lower layer's failure was about and would otherwise have to choose
    // between losing that fact and hard-coding the code it re-wraps with -
    // and re-wrapping with the wrong code is how a retryable failure stops
    // being retryable. Returns OK unchanged; there is nothing to say about
    // a success.
    Status WithContext(std::string_view prefix) const {
        return WithMessage(std::string(prefix) + ": " + message_);
    }

    // The same code under a message this layer composed. `WithContext` is
    // the prefix form of it; a layer that must *append* - a byte position
    // belongs at the end of a sentence, not buried in the middle - needs
    // this one, and the alternative is a call site that switches on the
    // code to pick a factory, which is the re-wrapping-with-the-wrong-code
    // mistake in slower motion.
    Status WithMessage(std::string msg) const {
        if (ok()) return *this;
        return Status(code_, std::move(msg));
    }

    bool ok() const noexcept { return code_ == StatusCode::kOk; }
    StatusCode code() const noexcept { return code_; }
    const std::string& message() const noexcept { return message_; }

    // Whether re-issuing the statement that produced this could succeed.
    bool retryable() const noexcept { return IsRetryable(code_); }

private:
    Status(StatusCode code, std::string message) : code_(code), message_(std::move(message)) {}

    StatusCode code_;
    std::string message_;
};

// Holds either a T or a non-ok Status, never both. Mirrors absl/RocksDB
// StatusOr: fallible constructors/factories return this instead of
// throwing or returning a half-valid T.
template <typename T>
class [[nodiscard]] StatusOr {
public:
    StatusOr(Status status) : status_(std::move(status)) {
        // A StatusOr built from a Status must carry an error: constructing
        // one from Status::OK() with no value would leave value() UB-prone.
    }
    StatusOr(T value) : status_(Status::OK()), value_(std::move(value)) {}

    bool ok() const noexcept { return status_.ok(); }
    const Status& status() const noexcept { return status_; }

    // Whether a T is actually held. This agrees with ok() for every
    // StatusOr built as the two constructors document, and disagrees in
    // exactly one case: one built from Status::OK(), which the Status
    // constructor forbids in a comment and nothing enforces. value() would
    // dereference an empty optional there.
    //
    // It exists because of the relation walks
    // (storage/heap/heap_chain.hpp): they hand out a caller-written
    // callback returning StatusOr<VisitControl>, and `return
    // Status::OK();` is the natural thing to write in one - it is what
    // every visitor said before the walks became stoppable. Checking here
    // turns that mistake into a reported error rather than undefined
    // behaviour inside a scan.
    bool has_value() const noexcept { return value_.has_value(); }

    T& value() { return *value_; }
    const T& value() const { return *value_; }

private:
    Status status_;
    std::optional<T> value_;
};

}  // namespace kds
