#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "kds/base/latch.hpp"
#include "kds/catalog/oid.hpp"
#include "kds/exec/captured_plans.hpp"
#include "kds/exec/plan_rule.hpp"
#include "kds/parser/plan_clause.hpp"

// **The administrator's plans** (CX-S1b, instructions/v3.4.0/
// workorder-cx-managed-plans.md CX-R1, CX-R9): the plan a DBA or an agent
// attached to a statement shape with `CREATE PLAN`. An enabled one is the
// first source of a matching statement's join order under every value of
// `join_order` - it outranks the shape's captured order, the search and the
// written order - and nothing but `ALTER PLAN` or `DROP PLAN` changes it.
//
// **A plan is variants** (CX-R4): each a join order and, but for the last,
// a rule over the statement's arguments (`plan_rule.hpp`). The first
// variant whose rule holds is the statement's; the last has no rule
// (`ELSE`), so every statement of the shape has one. The choice is made at
// every compile from that statement's literals and is never remembered.
//
// **A variant holds an order and, per relation, at most one access pin**
// (CX-S3a). The order is all a captured plan holds (`captured_plans.hpp`,
// CX-Q12 (a)); each step's access arm and build annotation are the
// compile's, through the full ladder. **A pin restricts that ladder and
// never replaces it** (`ArmPin`): it names the one class of arm the step
// may take, or one it may not, and the ladder then chooses among what is
// left by its own rules - so a pinned step runs an arm the ladder could
// legally take for it, located rows are re-checked against the whole
// residual as under any arm, and a variant cannot force an arm a statement
// cannot use (CX-R2). A variant whose order does not compile for a
// statement, whose pin the statement's step cannot meet, or which adds a
// sort its LIMIT does not bound (CC-Q10), is **declined for that
// statement** and the written order runs with the ladder unrestricted,
// counted and named in `ANALYZE`; the plan stays as it is.
//
// **Exact matching** (CX-R3) `[quiet-wrong]-adjacent`: the captured plans'
// key - the fetch id, the relation count and every relation's oid in
// written order, compared whole.
//
// **One table for the instance**, loaded at a mount from `sys.plans`
// (`plan_catalog.hpp`) and written by the plan DDL alone. It holds every
// administrator's plan whose relations exist, enabled or not, so "does this
// shape have a plan" is asked of memory; only an enabled one is served.
//
// **Cost** (CX-R6): a compile asks `any()` - one relaxed load - and probes
// only while at least one plan is enabled, and only for a top-level block
// of two relations or more with a fetch id. Unlike the captured table, a
// block of tuple key descents **is** probed while a plan is enabled: W4
// makes an administrator's plan always possible, and a plan created and
// then silently not applied would be a spelling that enforces nothing.
//
// **A statement over one relation has a plan too** (CX-S3b): no order to
// state, but an arm to pin - which is how a controller-made Cabin, whose
// candidates are one-relation filters, is read through at all. Its compile
// asks `any_single()` - one relaxed load - and probes only while a
// one-relation plan is enabled; with none, a point read never reaches the
// table, and with one, every top-level one-relation `SELECT` with a fetch
// id pays the probe, a point read's included, for the reason above.
//
// **Latch protocol** (`docs/rules/rules.md` §3): a partition's latch guards
// its map and is held for one lookup, install or erase, across no I/O;
// nothing is taken under it. A plan is immutable once installed and handed
// out by shared pointer, so a compile reads it with no latch held. **The
// DDL claim** is one flag, taken by `CREATE PLAN`, `ALTER PLAN` and `DROP
// PLAN` for their check and their writes and never waited for: a second
// plan DDL meanwhile is refused `TxnConflict`. It is what makes "one plan a
// shape" and an `ALTER`'s replace-then-remove one act across cores.

namespace kds::exec {

// The variants one plan may hold: a rule list a compile walks, so bounded.
inline constexpr std::size_t kMaxPlanVariants = 16;

// **One relation's access pin** (CX-S3a, CX-R2): the class of arm the
// ladder is held to for that relation's step, or - `forbid` - the one it
// is kept from. The classes are the ladder's own ranks
// (`step_compiler.cpp`, section 4): the tuple key (a lookup, a probe, a key
// set, a range), a secondary index (`index` naming which, or any -
// an index union is met by the unnamed one alone), a Cabin
// (every Cabin arm), and the walk (a filter scan or a bare scan, with or
// without the statement-local build). `kLadder` is no pin.
//
// A pin is met when the step's arm is of its class - and, for a named
// index, is that index. `SCAN` cannot be forbidden: the walk is what every
// other arm falls back to.
//
// **A pinned `kCabin` may name a Cabin, by the column it is on** (CX-S3b,
// CX-Q6 (a)): `CABIN (<column>)`. It is then met only by that column
// Cabin's arm, and it is **the one way a controller-made Cabin reaches the
// ladder** - a Cabin of `auto` origin is tried by no rank of an unpinned
// step and by no rank under `CABIN` unnamed, which admits the declared
// Cabins alone. The cabin optimizer builds; a plan that names what it built
// is what reads through it.
//
// **A relation's join method may be pinned too** (CX-S5): `BUILD <binding>
// ON` holds the step to the statement-local inner build
// (`join-inner-build.md`) - every keyed class stands aside, so the walk's
// ranks are what the ladder has left, and the pin is met only where the
// step ends with the build annotation; `OFF` takes the build's rank away,
// so the step walks per outer row, or takes what ranks below it - and from
// a correlated Cabin probe, its miss's fallback (DQ-Q5), so each miss walks
// as it did before DQ. Neither
// forces a build: the build's own rule (`BuildKeyOf`) and the filter scan's
// rank above it are unchanged, and `join_build_max_rows`' run-time decline
// is a resource limit, not a plan change (CX-Q8 (a)).
struct ArmPin {
    enum class Arm : std::uint8_t { kLadder, kTupleKey, kIndex, kCabin, kScan };
    enum class Build : std::uint8_t { kLadder, kOn, kOff };
    // FO-S2's forms: the arm of its class the pin is met by
    // (`parser::PlanForm`'s values). A form is a met test, not a rank: the
    // ladder chooses within the class by its own rules, and a step whose
    // arm is of another form leaves the pin unmet - declined, never forced.
    // **`kSkip` is the one arm the ladder never takes unasked** (PLAN-AG-001):
    // an index entered without its leading column (`IndexProbe::skip_width`),
    // whose cost hangs on how many values that column holds.
    enum class Form : std::uint8_t { kAny, kPoint, kSet, kRange, kProbe, kIndexRange, kOrdered, kSkip };
    Arm arm = Arm::kLadder;
    bool forbid = false;
    // What a pin names: a pinned `kIndex`'s index, or a pinned `kCabin`'s
    // column. Empty: any index, or any declared Cabin. Never set on another
    // arm, nor on a forbidden one.
    std::string name;
    Build build = Build::kLadder;
    Form form = Form::kAny;  // after `build`, so the three-field spelling reads as before
    // **`CAP n`** (PLAN-AG-001): the most descents a pinned `kIndex`'s step
    // makes through its index, past which it walks the relation; 0, none. A
    // bound on cost and never a fact about the data. Whether a step takes one
    // is the compile's (`Step::Boxed::cap`): the driving step alone, never
    // beside `kOrdered`, and on a heap under no `LIMIT` `[quiet-wrong]`. The
    // fall is the plan, not a departure from it: no decline counts it.
    std::uint32_t cap = 0;

    // Whether the relation's step is pinned at all - its arm, its build, or
    // both.
    bool pins() const noexcept { return arm != Arm::kLadder || build != Build::kLadder; }
    // Whether the pin holds the step to a keyed class - the tuple key, an
    // index, a Cabin - which leaves `BUILD ON` nothing to take.
    bool keyed() const noexcept {
        return arm != Arm::kLadder && arm != Arm::kScan && !forbid;
    }
    // Whether the ladder may try arms of class `tried`. Under `BUILD ON` the
    // walk is the one class left.
    bool Admits(Arm tried) const noexcept {
        if (build == Build::kOn && tried != Arm::kScan) return false;
        return arm == Arm::kLadder || (forbid ? arm != tried : arm == tried);
    }
    bool operator==(const ArmPin&) const = default;
};

// The grammar's arm and build values are these (`parser/plan_clause.hpp`).
static_assert(static_cast<int>(ArmPin::Arm::kLadder) == static_cast<int>(parser::PlanArm::kLadder) &&
              static_cast<int>(ArmPin::Arm::kTupleKey) == static_cast<int>(parser::PlanArm::kTupleKey) &&
              static_cast<int>(ArmPin::Arm::kIndex) == static_cast<int>(parser::PlanArm::kIndex) &&
              static_cast<int>(ArmPin::Arm::kCabin) == static_cast<int>(parser::PlanArm::kCabin) &&
              static_cast<int>(ArmPin::Arm::kScan) == static_cast<int>(parser::PlanArm::kScan));
static_assert(static_cast<int>(ArmPin::Form::kAny) == static_cast<int>(parser::PlanForm::kAny) &&
              static_cast<int>(ArmPin::Form::kPoint) == static_cast<int>(parser::PlanForm::kPoint) &&
              static_cast<int>(ArmPin::Form::kSet) == static_cast<int>(parser::PlanForm::kSet) &&
              static_cast<int>(ArmPin::Form::kRange) == static_cast<int>(parser::PlanForm::kRange) &&
              static_cast<int>(ArmPin::Form::kProbe) == static_cast<int>(parser::PlanForm::kProbe) &&
              static_cast<int>(ArmPin::Form::kIndexRange) == static_cast<int>(parser::PlanForm::kIndexRange) &&
              static_cast<int>(ArmPin::Form::kOrdered) == static_cast<int>(parser::PlanForm::kOrdered) &&
              static_cast<int>(ArmPin::Form::kSkip) == static_cast<int>(parser::PlanForm::kSkip));
static_assert(static_cast<int>(ArmPin::Build::kLadder) == static_cast<int>(parser::PlanBuild::kLadder) &&
              static_cast<int>(ArmPin::Build::kOn) == static_cast<int>(parser::PlanBuild::kOn) &&
              static_cast<int>(ArmPin::Build::kOff) == static_cast<int>(parser::PlanBuild::kOff));

// A pin's word - `TUPLE_KEY`, `INDEX`, `CABIN`, `SCAN` - the one spelling
// the DDL reads, a `sys.plans` row stores and `ANALYZE` and the view print;
// and the arm a word names, case-insensitively, or nullopt.
std::string_view ArmName(ArmPin::Arm arm) noexcept;
std::optional<ArmPin::Arm> ArmFromName(std::string_view word) noexcept;
// A build pin's word, `ON` or `OFF` - the DDL's, the row's and the view's
// (CX-S5); empty for none.
std::string_view BuildName(ArmPin::Build build) noexcept;

// The class of arm a step's kind is: what a pin naming a class is met by.
// No `default`, so a new kind is judged here too.
constexpr ArmPin::Arm ArmClassOf(AccessKind kind) noexcept {
    switch (kind) {
        case AccessKind::kLookup:
        case AccessKind::kProbe:
        case AccessKind::kRange: return ArmPin::Arm::kTupleKey;
        case AccessKind::kIndexProbe:
        case AccessKind::kIndexRange:
        case AccessKind::kIndexUnion: return ArmPin::Arm::kIndex;
        case AccessKind::kCabinProbe: return ArmPin::Arm::kCabin;
        case AccessKind::kFilterScan:
        case AccessKind::kScan: return ArmPin::Arm::kScan;
    }
    return ArmPin::Arm::kScan;
}

// **The form of the arm a step took** (FO-S2): what a pinned form is met by
// and what `ANALYZE`'s `plan_clause=` prints - one function, so the printed
// line always reads back as a pin the same step meets. `kAny` for a Cabin,
// a walk or an index union, which have no forms.
inline ArmPin::Form FormOf(const Step& step) noexcept {
    // On an index kind every order but `kAny` is a walk in the index's own.
    const bool ordered = step.emit_order != EmitOrder::kAny;
    if (step.index.has_value() && step.index->skip_width != 0) return ArmPin::Form::kSkip;
    switch (step.kind) {
        case AccessKind::kLookup:
            return step.key_set.has_value() ? ArmPin::Form::kSet : ArmPin::Form::kPoint;
        case AccessKind::kProbe: return ArmPin::Form::kPoint;
        case AccessKind::kRange: return ArmPin::Form::kRange;
        case AccessKind::kIndexProbe: return ordered ? ArmPin::Form::kOrdered : ArmPin::Form::kProbe;
        case AccessKind::kIndexRange:
            return ordered ? ArmPin::Form::kOrdered : ArmPin::Form::kIndexRange;
        case AccessKind::kCabinProbe:
        case AccessKind::kFilterScan:
        case AccessKind::kScan:
        case AccessKind::kIndexUnion: return ArmPin::Form::kAny;
    }
    return ArmPin::Form::kAny;
}

struct PlanVariant {
    std::string name;
    PlanRule rule;          // empty: `ELSE`
    CapturedOrder order{};  // written positions in executed order
    // By written position; empty where the variant pins nothing, else one
    // entry a relation.
    std::vector<ArmPin> access;
};

// **Whose a plan made by the plan DDL is** (FR-S2,
// instructions/v3.6.0/workorder-fr-agent-role.md FR-R3, FR-R4): an
// administrator's, or a **holder's** - made by a session the `plan`
// capability admitted (`server/role.hpp`). A shape holds at most one of
// each. The administrator's stands over the holder's: a shape with an
// administrator's plan, enabled or not, is served nothing of a holder's,
// and **a holder's plan RESTRICTs nothing** - no `DROP TABLE`, `DROP INDEX`
// or Cabin drop asks it, so a holder cannot hold an administrator's DDL.
enum class PlanOrigin : std::uint8_t { kAdmin = 0, kHolder = 1 };

struct AdminPlan {
    std::string name;
    CapturedKey key;
    PlanOrigin origin = PlanOrigin::kAdmin;
    // In rule order; the last is `ELSE`. Never empty.
    std::vector<PlanVariant> variants;

    // The variant `statement` runs: the first whose rule holds for its
    // arguments. The statement is lexed only where a rule must be asked.
    const PlanVariant& Choose(std::string_view statement) const;
    // The same, with the arguments already in hand: a kept parse's, its
    // holes' values in place (EA-S2), so the statement is not lexed.
    const PlanVariant& Choose(std::span<const parser::StatementArgument> args) const;
    // `args` where given, else `statement` lexed for them.
    const PlanVariant& Choose(std::string_view statement,
                              const std::vector<parser::StatementArgument>* args) const {
        return args != nullptr ? Choose(std::span<const parser::StatementArgument>(*args))
                               : Choose(statement);
    }
};

// **One lever statement a holder ran** (FR-S4, FR-R6): when, who, which
// statement and how it ended. `statement` is the words up to its `FOR`,
// one space between, cut at `kLeverTextBytes` - the verb, the plan's name
// and an `ALTER`'s action - so it holds no literal of the example; a
// replaced variant's rule constants are kept, as `sys.plans`' `variants`
// shows them. The plan's shape is in `sys.plans` under that name. `outcome` is `ok`,
// `permission` (FR-R3's refusal), `resource_exhausted` (FR-R5's) or
// `refused`.
struct LeverRecord {
    std::uint64_t seq = 0;  // assigned by the log, 1-based, never reused in a run
    std::int64_t at_us = 0;
    std::string user;
    std::string lever;
    std::string outcome;
    std::string statement;
};
inline constexpr std::size_t kLeverTextBytes = 256;

class AdminPlans {
    struct Entry {
        std::shared_ptr<const AdminPlan> plan;
        bool enabled = false;
    };
    // A shape's plans, one an origin, by `PlanOrigin`.
    using Slots = std::array<Entry, 2>;
    template <typename S>
    static auto& Slot(S& slots, PlanOrigin origin) noexcept {
        return slots[static_cast<std::size_t>(origin)];
    }
    struct Partition {
        Latch latch{LatchKind::kPlanTable};
        std::unordered_map<CapturedKey, Slots, CapturedKeyHash> plans;
    };

public:
    static constexpr std::size_t kPartitions = 16;

    // Whether any plan is enabled. A hint a compile gates its probe on: a
    // plan enabled this instant is served from the next compile.
    bool any() const noexcept { return enabled_.load(std::memory_order_relaxed) != 0; }
    // Whether any enabled plan is for a statement over one relation
    // (CX-S3b): what a one-relation compile gates its probe on, so it asks
    // the table only while such a plan exists.
    bool any_single() const noexcept {
        return enabled_single_.load(std::memory_order_relaxed) != 0;
    }

    // The plan a statement of `key` is served, or null: the administrator's
    // where the shape has one and it is enabled, **nothing where it has one
    // disabled**, and else the holder's where enabled (FR-R4).
    std::shared_ptr<const AdminPlan> Find(const CapturedKey& key);

    // The name of the plan of `origin` holding `key`, enabled or not, or
    // nullopt.
    std::optional<std::string> Holder(const CapturedKey& key, PlanOrigin origin);

    // Installs `plan` for its key under its origin, replacing that origin's
    // plan for the key, served or not.
    void Install(std::shared_ptr<const AdminPlan> plan, bool enabled);

    // Forgets the key's plan of `origin`. False where it held none.
    bool Erase(const CapturedKey& key, PlanOrigin origin);

    // The name of an enabled plan naming `oid`, or nullopt: what RESTRICTs
    // a `DROP TABLE` (CX-Q24).
    std::optional<std::string> EnabledNaming(catalog::Oid oid);

    // The name of an enabled plan a variant of which pins the index named
    // `index` on relation `oid`, or nullopt: what RESTRICTs a `DROP INDEX`
    // (CX-Q4 (a)).
    std::optional<std::string> EnabledPinningIndex(catalog::Oid oid, std::string_view index);

    // The same for the Cabin on relation `oid`'s column named `column`
    // (CX-S3b): what RESTRICTs a `DROP CABIN` and the cabin optimizer's own
    // DROP of a Cabin a plan reads through.
    std::optional<std::string> EnabledPinningCabin(catalog::Oid oid, std::string_view column);

private:
    // The name of the first enabled administrator's plan `test` holds for,
    // or nullopt. A holder's plan is never asked: it RESTRICTs nothing.
    template <typename Test>
    std::optional<std::string> EnabledWhere(Test&& test) {
        for (Partition& partition : partitions_) {
            const LatchGuard hold(&partition.latch);
            for (const auto& [key, slots] : partition.plans) {
                const Entry& entry = Slot(slots, PlanOrigin::kAdmin);
                if (entry.enabled && test(key, *entry.plan)) return entry.plan->name;
            }
        }
        return std::nullopt;
    }

public:

    // A committed `DROP TABLE`'s: forgets every plan naming `oid`. Their
    // rows stay, shown `invalid` - an oid is never reissued, so they can
    // match nothing again.
    void ForgetRelation(catalog::Oid oid);

    // ---- The DDL claim -----------------------------------------------------
    bool TryBeginDdl() noexcept { return !ddl_busy_.exchange(true, std::memory_order_acquire); }
    void EndDdl() noexcept { ddl_busy_.store(false, std::memory_order_release); }

    // ---- A holder's bounds (FR-S3, FR-R5) -----------------------------------
    //
    // What one holder of the `plan` capability may own and how fast it may
    // issue plan DDL: `plan_holder_max_plans` and
    // `plan_holder_ddl_per_minute`, the instance's, set once at boot. Both
    // are provisional figures (FR-Q5 (a)); 0 admits nothing. An
    // administrator is bound by neither.
    static constexpr std::size_t kDefaultHolderMaxPlans = 64;
    static constexpr std::size_t kDefaultHolderDdlPerMinute = 60;
    void set_holder_bounds(std::size_t max_plans, std::size_t ddl_per_minute) noexcept {
        holder_max_plans_ = max_plans;
        holder_ddl_per_minute_ = ddl_per_minute;
    }
    std::size_t holder_max_plans() const noexcept { return holder_max_plans_; }
    std::size_t holder_ddl_per_minute() const noexcept { return holder_ddl_per_minute_; }

    // Charges one plan DDL statement to `user` at `now_us`; false, charging
    // nothing, where the user has been charged `holder_ddl_per_minute`
    // statements in the minute that began at its first. A fixed window: it
    // opens at a user's first statement and is replaced by a new one at the
    // first statement a minute or more later (or at a clock that went
    // back). Called where a holder's plan DDL statement begins, before its
    // parse and outside the DDL claim, so a statement refused for what it
    // says is charged too; the windows have their own latch, held for the
    // one charge. One window a user, so the map is bounded by the users file.
    bool ChargeHolderDdl(std::string_view user, std::int64_t now_us);

    // ---- The lever log (FR-S4, FR-R6) ---------------------------------------
    //
    // The instance's record of what holders did: the last `kLeverLogCapacity`
    // lever statements, memory-resident, emptied by a restart - a record for
    // operation, not an audit trail (FR-Q4 (a); each is also a line of the
    // server's log at Info). Its own latch, held for one append or one copy.
    static constexpr std::size_t kLeverLogCapacity = 1024;
    void RecordLever(LeverRecord record);
    std::vector<LeverRecord> LeverLog();  // oldest first

    // ---- Counters, for `sys.meta` ------------------------------------------
    // Plans the table holds, of either origin, and how many of them are
    // enabled; `holder_plans` is how many of the first are a holder's.
    std::uint64_t plans() const noexcept { return plans_.load(std::memory_order_relaxed); }
    std::uint64_t holder_plans() const noexcept {
        return holder_plans_.load(std::memory_order_relaxed);
    }
    std::uint64_t enabled() const noexcept { return enabled_.load(std::memory_order_relaxed); }
    // Compiles that found an enabled plan, whether its variant then ran or
    // was declined.
    std::uint64_t served() const noexcept { return served_.load(std::memory_order_relaxed); }
    // Variants declined for a statement, which ran its written order.
    std::uint64_t declined() const noexcept { return declined_.load(std::memory_order_relaxed); }
    void CountServed() noexcept { served_.fetch_add(1, std::memory_order_relaxed); }
    void CountDeclined() noexcept { declined_.fetch_add(1, std::memory_order_relaxed); }

private:
    Partition& PartitionOf(const CapturedKey& key) noexcept;
    // One enabled plan more, or one fewer, for `key`.
    void CountEnabled(const CapturedKey& key, bool enabled) noexcept;
    // One plan of `origin` more (`+1`) or fewer.
    void CountPlan(PlanOrigin origin, bool more) noexcept;
    // The name of an enabled plan a variant of which pins, by name, the
    // index (`arm == kIndex`) or the column's Cabin (`kCabin`) on `oid`.
    std::optional<std::string> EnabledPinning(catalog::Oid oid, ArmPin::Arm arm,
                                              std::string_view name);

    std::array<Partition, kPartitions> partitions_;
    std::atomic<std::uint64_t> plans_{0};
    std::atomic<std::uint64_t> holder_plans_{0};  // of `plans_`, a holder's
    std::atomic<std::uint64_t> enabled_{0};
    std::atomic<std::uint64_t> enabled_single_{0};  // of `enabled_`, those with `key.n == 1`
    std::atomic<std::uint64_t> served_{0};
    std::atomic<std::uint64_t> declined_{0};
    std::atomic<bool> ddl_busy_{false};

    struct DdlWindow {
        std::int64_t began_us = 0;
        std::size_t charged = 0;
    };
    std::size_t holder_max_plans_ = kDefaultHolderMaxPlans;
    std::size_t holder_ddl_per_minute_ = kDefaultHolderDdlPerMinute;
    Latch lever_latch_{LatchKind::kPlanTable};
    std::deque<LeverRecord> lever_log_;  // under `lever_latch_`
    std::uint64_t lever_seq_ = 0;        // under `lever_latch_`
    Latch holder_ddl_latch_{LatchKind::kPlanTable};
    std::unordered_map<std::string, DdlWindow> holder_ddl_;  // under `holder_ddl_latch_`
};

// Holds the DDL claim for a scope; `held()` is false where another plan DDL
// has it.
class PlanDdlClaim {
public:
    explicit PlanDdlClaim(AdminPlans& plans) noexcept
        : plans_(plans), held_(plans.TryBeginDdl()) {}
    ~PlanDdlClaim() {
        if (held_) plans_.EndDdl();
    }
    PlanDdlClaim(const PlanDdlClaim&) = delete;
    PlanDdlClaim& operator=(const PlanDdlClaim&) = delete;
    bool held() const noexcept { return held_; }

private:
    AdminPlans& plans_;
    bool held_;
};

}  // namespace kds::exec
